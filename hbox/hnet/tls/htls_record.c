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

static uint16_t htls_record_version(const htls_context_t *context)
{
    return (context->negotiated_version!=0)?context->negotiated_version:context->max_version;
}

static uint16_t htls_wire_record_version(const htls_context_t *context)
{
    if(context->flags.dtls)
    {
        return HTLS_DTLS_VERSION_1_2;
    }
    uint16_t version=htls_record_version(context);
    if(version>=HTLS_VERSION_TLS13)
    {
        return HTLS_VERSION_TLS12;
    }
    return version;
}

static bool htls_record_version_valid(const htls_context_t *context,uint16_t version)
{
    if((context==NULL) || context->flags.dtls)
    {
        return true;
    }
    if(context->flags.tls13 || (context->negotiated_version==HTLS_VERSION_TLS13))
    {
        return version==HTLS_VERSION_TLS12;
    }
    if(context->negotiated_version!=0)
    {
        return version==context->negotiated_version;
    }
    return (version>=HTLS_VERSION_TLS10) && (version<=HTLS_VERSION_TLS12);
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

static void htls_cbc_encrypt_blocks(htls_context_t *context,uint8_t *data,size_t length,uint8_t *iv)
{
    if(context->htls_tls_protection.cbc.is_aria)
    {
        uint8_t chain[16];
        memcpy(chain,iv,16);
        for(size_t offset=0; offset<length; offset+=16)
        {
            uint8_t block[16];
            for(size_t i=0; i<16; i++) block[i]=(uint8_t)(data[offset+i]^chain[i]);
            haria_encrypt_block(&((htls_block_cipher_keys_t *)context->htls_tls_protection.cbc.keys.dynamic_keys)->schedule.aria.write,block,data+offset);
            memcpy(chain,data+offset,16);
        }
    }
    else if(context->htls_tls_protection.cbc.is_camellia)
    {
        uint8_t chain[16];
        memcpy(chain,iv,16);
        for(size_t offset=0; offset<length; offset+=16)
        {
            uint8_t block[16];
            for(size_t i=0; i<16; i++) block[i]=(uint8_t)(data[offset+i]^chain[i]);
            hcamellia_encrypt_block(&((htls_block_cipher_keys_t *)context->htls_tls_protection.cbc.keys.dynamic_keys)->schedule.camellia.write,block,data+offset);
            memcpy(chain,data+offset,16);
        }
    }
    else if(context->htls_tls_protection.cbc.is_seed)
    {
        uint8_t chain[16];
        memcpy(chain,iv,16);
        for(size_t offset=0; offset<length; offset+=16)
        {
            uint8_t block[16];
            for(size_t i=0; i<16; i++) block[i]=(uint8_t)(data[offset+i]^chain[i]);
            hseed_encrypt_block(&((htls_block_cipher_keys_t *)context->htls_tls_protection.cbc.keys.dynamic_keys)->schedule.seed.write,block,data+offset);
            memcpy(chain,data+offset,16);
        }
    }
    else if(context->htls_tls_protection.cbc.is_idea)
    {
        uint8_t chain[8];
        memcpy(chain,iv,8);
        for(size_t offset=0; offset<length; offset+=8)
        {
            uint8_t block[8];
            for(size_t i=0; i<8; i++) block[i]=(uint8_t)(data[offset+i]^chain[i]);
            hidea_encrypt_block(&((htls_block_cipher_keys_t *)context->htls_tls_protection.cbc.keys.dynamic_keys)->schedule.idea.write,block,data+offset);
            memcpy(chain,data+offset,8);
        }
    }
    else if(context->htls_tls_protection.cbc.is_sm4)
    {
        hsm4_cbc_encrypt(data,data,length,&context->htls_tls_protection.cbc.keys.symmetric.write_sm4,iv,true);
    }
    else if(context->htls_tls_protection.cbc.is_des3)
    {
        uint8_t chain[8];
        memcpy(chain,iv,8);
        for(size_t offset=0; offset<length; offset+=8)
        {
            uint8_t block[8];
            for(size_t i=0; i<8; i++)
            {
                block[i]=(uint8_t)(data[offset+i]^chain[i]);
            }
            hdes3_encrypt_block(context->write_des3,block,data+offset);
            memcpy(chain,data+offset,8);
        }
    }
    else
    {
        haes_cbc_encrypt(data,data,length,&context->htls_tls_protection.cbc.keys.symmetric.write_aes,iv,true);
    }
}

static void htls_cbc_decrypt_blocks(htls_context_t *context,uint8_t *data,size_t length,uint8_t *iv)
{
    if(context->htls_tls_protection.cbc.is_aria)
    {
        uint8_t chain[16];
        memcpy(chain,iv,16);
        for(size_t offset=0; offset<length; offset+=16)
        {
            uint8_t cipher[16];
            uint8_t block[16];
            memcpy(cipher,data+offset,16);
            haria_decrypt_block(&((htls_block_cipher_keys_t *)context->htls_tls_protection.cbc.keys.dynamic_keys)->schedule.aria.read,cipher,block);
            for(size_t i=0; i<16; i++) data[offset+i]=(uint8_t)(block[i]^chain[i]);
            memcpy(chain,cipher,16);
        }
    }
    else if(context->htls_tls_protection.cbc.is_camellia)
    {
        uint8_t chain[16];
        memcpy(chain,iv,16);
        for(size_t offset=0; offset<length; offset+=16)
        {
            uint8_t cipher[16];
            uint8_t block[16];
            memcpy(cipher,data+offset,16);
            hcamellia_decrypt_block(&((htls_block_cipher_keys_t *)context->htls_tls_protection.cbc.keys.dynamic_keys)->schedule.camellia.read,cipher,block);
            for(size_t i=0; i<16; i++) data[offset+i]=(uint8_t)(block[i]^chain[i]);
            memcpy(chain,cipher,16);
        }
    }
    else if(context->htls_tls_protection.cbc.is_seed)
    {
        uint8_t chain[16];
        memcpy(chain,iv,16);
        for(size_t offset=0; offset<length; offset+=16)
        {
            uint8_t cipher[16];
            uint8_t block[16];
            memcpy(cipher,data+offset,16);
            hseed_decrypt_block(&((htls_block_cipher_keys_t *)context->htls_tls_protection.cbc.keys.dynamic_keys)->schedule.seed.read,cipher,block);
            for(size_t i=0; i<16; i++) data[offset+i]=(uint8_t)(block[i]^chain[i]);
            memcpy(chain,cipher,16);
        }
    }
    else if(context->htls_tls_protection.cbc.is_idea)
    {
        uint8_t chain[8];
        memcpy(chain,iv,8);
        for(size_t offset=0; offset<length; offset+=8)
        {
            uint8_t cipher[8];
            uint8_t block[8];
            memcpy(cipher,data+offset,8);
            hidea_decrypt_block(&((htls_block_cipher_keys_t *)context->htls_tls_protection.cbc.keys.dynamic_keys)->schedule.idea.read,cipher,block);
            for(size_t i=0; i<8; i++) data[offset+i]=(uint8_t)(block[i]^chain[i]);
            memcpy(chain,cipher,8);
        }
    }
    else if(context->htls_tls_protection.cbc.is_sm4)
    {
        hsm4_cbc_encrypt(data,data,length,&context->htls_tls_protection.cbc.keys.symmetric.read_sm4,iv,false);
    }
    else if(context->htls_tls_protection.cbc.is_des3)
    {
        uint8_t chain[8];
        memcpy(chain,iv,8);
        for(size_t offset=0; offset<length; offset+=8)
        {
            uint8_t cipher[8];
            uint8_t block[8];
            memcpy(cipher,data+offset,8);
            hdes3_decrypt_block(context->read_des3,cipher,block);
            for(size_t i=0; i<8; i++)
            {
                data[offset+i]=(uint8_t)(block[i]^chain[i]);
            }
            memcpy(chain,cipher,8);
        }
    }
    else
    {
        haes_cbc_encrypt(data,data,length,&context->htls_tls_protection.cbc.keys.symmetric.read_aes,iv,false);
    }
}

static void htls_dtls_record_aad(uint8_t type,uint16_t version,uint16_t epoch,uint64_t sequence,size_t length,uint8_t output[13])
{
    output[0]=(uint8_t)(epoch>>8);
    output[1]=(uint8_t)epoch;
    for(size_t i=0; i<6; i++)
    {
        output[2+i]=(uint8_t)(sequence>>((5-i)*8));
    }
    output[8]=type;
    output[9]=(uint8_t)(version>>8);
    output[10]=(uint8_t)version;
    output[11]=(uint8_t)(length>>8);
    output[12]=(uint8_t)length;
}

static void htls_dtls_record_nonce(const uint8_t *iv,uint16_t epoch,uint64_t sequence,uint8_t nonce[12])
{
    uint8_t seq_bytes[8];
    seq_bytes[0]=(uint8_t)(epoch>>8);
    seq_bytes[1]=(uint8_t)epoch;
    for(size_t i=0; i<6; i++)
    {
        seq_bytes[2+i]=(uint8_t)(sequence>>((5-i)*8));
    }
    memcpy(nonce,iv,12);
    for(size_t i=0; i<8; i++)
    {
        nonce[4+i]^=seq_bytes[i];
    }
}

static uint64_t htls_cbc_mac_sequence(const htls_context_t *context,bool write)
{
    if(context->flags.dtls)
    {
        uint16_t epoch=write?context->dtls_epoch:context->dtls_read_epoch;
        uint64_t sequence=(write?context->dtls_write_sequence:context->dtls_read_sequence)&0xFFFFFFFFFFFFULL;
        return ((uint64_t)epoch<<48)|sequence;
    }
    return write?context->write_sequence:context->read_sequence;
}

static void htls_cbc_advance_sequence(htls_context_t *context,bool write)
{
    if(context->flags.dtls)
    {
        if(write)
        {
            context->dtls_write_sequence++;
        }
        else
        {
            context->dtls_read_sequence++;
        }
    }
    else if(write)
    {
        context->write_sequence++;
    }
    else
    {
        context->read_sequence++;
    }
}

static bool htls_record_protect_cbc(htls_context_t *context,uint8_t type,const uint8_t *fragment,size_t fragment_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    size_t block_size=context->htls_tls_protection.cbc.block_size;
    if(block_size==0)
    {
        block_size=16;
    }
    bool implicit_iv=!context->flags.dtls && (context->negotiated_version<=HTLS_VERSION_TLS10);
    uint16_t mac_version=context->flags.dtls?HTLS_DTLS_VERSION_1_2:htls_record_version(context);
    uint64_t mac_sequence=htls_cbc_mac_sequence(context,true);
    size_t explicit_iv_length=implicit_iv?0:block_size;
    if(context->flags.encrypt_then_mac)
    {
        size_t content_length=fragment_length;
        size_t padding_length=(block_size-((content_length+1)%block_size))%block_size;
        size_t padded_length=content_length+1+padding_length;
        size_t total_length=explicit_iv_length+padded_length+context->mac_key_length;
        if(total_length > output_capacity)
        {
            return false;
        }
        uint8_t *plain=output+explicit_iv_length;
        uint8_t *iv=NULL;
        if(implicit_iv)
        {
            iv=context->write_iv;
        }
        else
        {
            htls_random(context,context->iv_buffer,block_size);
            memcpy(output,context->iv_buffer,explicit_iv_length);
            iv=context->iv_buffer;
        }
        memcpy(plain,fragment,fragment_length);
        for(size_t i=0; i<=padding_length; i++)
        {
            plain[content_length+i]=(uint8_t)padding_length;
        }
        htls_cbc_encrypt_blocks(context,plain,padded_length,iv);
        if(implicit_iv)
        {
            memcpy(context->write_iv,plain+padded_length-block_size,block_size);
        }
        if(!htls_mac_compute(context,context->write_mac_key,context->mac_key_length,mac_sequence,type,mac_version,output,explicit_iv_length+padded_length,output+explicit_iv_length+padded_length))
        {
            return false;
        }
        *output_length=total_length;
        htls_cbc_advance_sequence(context,true);
        return true;
    }

    size_t content_length=fragment_length+context->mac_key_length;
    size_t padding_length=(block_size-((content_length+1)%block_size))%block_size;
    size_t padded_length=content_length+1+padding_length;
    if((explicit_iv_length+padded_length) > output_capacity)
    {
        return false;
    }
    uint8_t *plain=output+explicit_iv_length;
    uint8_t *iv=NULL;
    if(implicit_iv)
    {
        iv=context->write_iv;
    }
    else
    {
        htls_random(context,context->iv_buffer,block_size);
        memcpy(output,context->iv_buffer,explicit_iv_length);
        iv=context->iv_buffer;
    }
    memcpy(plain,fragment,fragment_length);
    if(!htls_mac_compute(context,context->write_mac_key,context->mac_key_length,mac_sequence,type,mac_version,fragment,fragment_length,plain+fragment_length))
    {
        return false;
    }
    for(size_t i=0; i<=padding_length; i++)
    {
        plain[content_length+i]=(uint8_t)padding_length;
    }
    htls_cbc_encrypt_blocks(context,plain,padded_length,iv);
    if(implicit_iv)
    {
        memcpy(context->write_iv,plain+padded_length-block_size,block_size);
    }
    *output_length=explicit_iv_length+padded_length;
    htls_cbc_advance_sequence(context,true);
    return true;
}

static bool htls_record_protect_rc4(htls_context_t *context,uint8_t type,const uint8_t *fragment,size_t fragment_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    size_t total_length=fragment_length+context->mac_key_length;
    if(total_length > output_capacity)
    {
        return false;
    }
    memcpy(output,fragment,fragment_length);
    if(!htls_mac_compute(context,context->write_mac_key,context->mac_key_length,context->write_sequence,type,htls_record_version(context),fragment,fragment_length,output+fragment_length))
    {
        return false;
    }
    hrc4_rc4(&context->htls_tls_protection.rc4.htls_tls_write,total_length,output,output);
    *output_length=total_length;
    context->write_sequence++;
    return true;
}

/*
 * NULL加密：不提供机密性，仅按TLS1.0-1.2 MAC-then-encrypt语义附加MAC。
 * 记录格式为 fragment||MAC，无填充。仅用于兼容性测试。
 */
static bool htls_record_protect_null(htls_context_t *context,uint8_t type,const uint8_t *fragment,size_t fragment_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    size_t total_length=fragment_length+context->mac_key_length;
    if(total_length > output_capacity)
    {
        return false;
    }
    if(fragment_length>0)
    {
        memcpy(output,fragment,fragment_length);
    }
    if(!htls_mac_compute(context,context->write_mac_key,context->mac_key_length,context->write_sequence,type,htls_record_version(context),fragment,fragment_length,output+fragment_length))
    {
        return false;
    }
    *output_length=total_length;
    context->write_sequence++;
    return true;
}

static bool htls_record_gcm_encrypt(htls_context_t *context,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *input,size_t length,uint8_t *output,uint8_t *tag)
{
    if(context->htls_tls_protection.gcm.write_is_aria)
    {
        return haria_gcm_encrypt(&context->htls_tls_protection.gcm.aria_write,nonce,nonce_length,aad,aad_length,input,length,output,tag);
    }
    if(context->htls_tls_protection.gcm.write_is_camellia)
    {
        return hcamellia_gcm_encrypt(&context->htls_tls_protection.gcm.camellia_write,nonce,nonce_length,aad,aad_length,input,length,output,tag);
    }
    return haes_gcm_encrypt(&context->htls_tls_protection.gcm.htls_tls_write,nonce,nonce_length,aad,aad_length,input,length,output,tag);
}

static bool htls_record_gcm_decrypt(htls_context_t *context,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *input,size_t length,const uint8_t *tag,uint8_t *output)
{
    if(context->htls_tls_protection.gcm.read_is_aria)
    {
        return haria_gcm_decrypt(&context->htls_tls_protection.gcm.aria_read,nonce,nonce_length,aad,aad_length,input,length,tag,output);
    }
    if(context->htls_tls_protection.gcm.read_is_camellia)
    {
        return hcamellia_gcm_decrypt(&context->htls_tls_protection.gcm.camellia_read,nonce,nonce_length,aad,aad_length,input,length,tag,output);
    }
    return haes_gcm_decrypt(&context->htls_tls_protection.gcm.htls_tls_read,nonce,nonce_length,aad,aad_length,input,length,tag,output);
}

static bool htls_record_protect_gcm(htls_context_t *context,uint8_t type,const uint8_t *fragment,size_t fragment_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(context->flags.dtls)
    {
        if((8+fragment_length+context->tag_length) > output_capacity)
        {
            return false;
        }
        uint64_t seq=context->dtls_write_sequence & 0xFFFFFFFFFFFFULL;
        uint8_t explicit_nonce[8];
        explicit_nonce[0]=(uint8_t)(context->dtls_epoch>>8);
        explicit_nonce[1]=(uint8_t)context->dtls_epoch;
        for(size_t i=0; i<6; i++)
        {
            explicit_nonce[2+i]=(uint8_t)(seq>>((5-i)*8));
        }
        memcpy(output,explicit_nonce,sizeof(explicit_nonce));
        uint8_t nonce[12];
        memcpy(nonce,context->write_iv,4);
        memcpy(nonce+4,explicit_nonce,sizeof(explicit_nonce));
        uint8_t aad[13];
        htls_dtls_record_aad(type,HTLS_DTLS_VERSION_1_2,context->dtls_epoch,seq,fragment_length,aad);
        uint8_t *ciphertext=output+8;
        uint8_t *tag=ciphertext+fragment_length;
        if(!htls_record_gcm_encrypt(context,nonce,sizeof(nonce),aad,sizeof(aad),fragment,fragment_length,ciphertext,tag))
        {
            return false;
        }
        *output_length=8+fragment_length+context->tag_length;
        context->dtls_write_sequence++;
        return true;
    }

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
    htls_record_aad(context->write_sequence,type,htls_record_version(context),fragment_length,aad);
    uint8_t *ciphertext=output+8;
    uint8_t *tag=ciphertext+fragment_length;
    if(!htls_record_gcm_encrypt(context,nonce,sizeof(nonce),aad,sizeof(aad),fragment,fragment_length,ciphertext,tag))
    {
        return false;
    }
    *output_length=8+fragment_length+context->tag_length;
    context->write_sequence++;
    return true;
}

static bool htls_record_protect_ccm(htls_context_t *context,uint8_t type,const uint8_t *fragment,size_t fragment_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(context->flags.dtls)
    {
        if((8+fragment_length+context->tag_length) > output_capacity)
        {
            return false;
        }
        uint64_t seq=context->dtls_write_sequence & 0xFFFFFFFFFFFFULL;
        uint8_t explicit_nonce[8];
        explicit_nonce[0]=(uint8_t)(context->dtls_epoch>>8);
        explicit_nonce[1]=(uint8_t)context->dtls_epoch;
        for(size_t i=0; i<6; i++)
        {
            explicit_nonce[2+i]=(uint8_t)(seq>>((5-i)*8));
        }
        memcpy(output,explicit_nonce,sizeof(explicit_nonce));
        uint8_t nonce[12];
        memcpy(nonce,context->write_iv,4);
        memcpy(nonce+4,explicit_nonce,sizeof(explicit_nonce));
        uint8_t aad[13];
        htls_dtls_record_aad(type,HTLS_DTLS_VERSION_1_2,context->dtls_epoch,seq,fragment_length,aad);
        uint8_t *ciphertext=output+8;
        uint8_t *tag=ciphertext+fragment_length;
        if(!hccm_encrypt(&context->htls_tls_protection.ccm.htls_tls_write,nonce,sizeof(nonce),aad,sizeof(aad),fragment,fragment_length,ciphertext,tag))
        {
            return false;
        }
        *output_length=8+fragment_length+context->tag_length;
        context->dtls_write_sequence++;
        return true;
    }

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
    htls_record_aad(context->write_sequence,type,htls_record_version(context),fragment_length,aad);
    uint8_t *ciphertext=output+8;
    uint8_t *tag=ciphertext+fragment_length;
    if(!hccm_encrypt(&context->htls_tls_protection.ccm.htls_tls_write,nonce,sizeof(nonce),aad,sizeof(aad),fragment,fragment_length,ciphertext,tag))
    {
        return false;
    }
    *output_length=8+fragment_length+context->tag_length;
    context->write_sequence++;
    return true;
}

static bool htls_record_protect_chacha20_poly1305(htls_context_t *context,uint8_t type,const uint8_t *fragment,size_t fragment_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(context->flags.dtls)
    {
        if((fragment_length+context->tag_length) > output_capacity)
        {
            return false;
        }
        uint64_t seq=context->dtls_write_sequence & 0xFFFFFFFFFFFFULL;
        uint8_t nonce[12];
        htls_dtls_record_nonce(context->write_iv,context->dtls_epoch,seq,nonce);
        uint8_t aad[13];
        htls_dtls_record_aad(type,HTLS_DTLS_VERSION_1_2,context->dtls_epoch,seq,fragment_length,aad);
        if(!hchacha20_poly1305_encrypt(context->write_enc_key,nonce,aad,sizeof(aad),fragment,fragment_length,output,output+fragment_length))
        {
            return false;
        }
        *output_length=fragment_length+context->tag_length;
        context->dtls_write_sequence++;
        return true;
    }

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
    htls_record_aad(context->write_sequence,type,htls_record_version(context),fragment_length,aad);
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
    if(!context->flags.write_encrypted)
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
    if(context->flags.dtls && (context->suite_info->htls_tls_protection==HTLS_PROTECTION_RC4))
    {
        return false;
    }
    switch(context->suite_info->htls_tls_protection)
    {
    case HTLS_PROTECTION_CBC:
        return htls_record_protect_cbc(context,type,fragment,fragment_length,output,output_capacity,output_length);
    case HTLS_PROTECTION_GCM:
        return htls_record_protect_gcm(context,type,fragment,fragment_length,output,output_capacity,output_length);
    case HTLS_PROTECTION_CHACHA20_POLY1305:
        return htls_record_protect_chacha20_poly1305(context,type,fragment,fragment_length,output,output_capacity,output_length);
    case HTLS_PROTECTION_CCM:
        return htls_record_protect_ccm(context,type,fragment,fragment_length,output,output_capacity,output_length);
    case HTLS_PROTECTION_RC4:
        return htls_record_protect_rc4(context,type,fragment,fragment_length,output,output_capacity,output_length);
    case HTLS_PROTECTION_NULL:
        return htls_record_protect_null(context,type,fragment,fragment_length,output,output_capacity,output_length);
    case HTLS_PROTECTION_GOST_CTR_OMAC:
        if(htls_gost_ctr_omac_protect(context,true,context->write_sequence,type,htls_record_version(context),fragment,fragment_length,output,output_capacity,output_length))
        {
            context->write_sequence++;
            return true;
        }
        return false;
    case HTLS_PROTECTION_GOST_CNT_IMIT:
        if(htls_gost_cnt_imit_protect(context,true,context->write_sequence,type,htls_record_version(context),fragment,fragment_length,output,output_capacity,output_length))
        {
            context->write_sequence++;
            return true;
        }
        return false;
    default:
        break;
    }
    return false;
}

static bool htls_record_unprotect_cbc(htls_context_t *context,uint8_t type,uint16_t version,const uint8_t *payload,size_t payload_length,const uint8_t **fragment,size_t *fragment_length)
{
    if(context->cbc_mac_failures>=HTLS_CBC_MAX_MAC_FAILURES)
    {
        /* 预算耗尽后直接失败，不再为恶意坏记录执行常数时间MAC循环。 */
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    size_t block_size=context->htls_tls_protection.cbc.block_size;
    if(block_size==0)
    {
        block_size=16;
    }
    bool implicit_iv=!context->flags.dtls && (context->negotiated_version<=HTLS_VERSION_TLS10);
    size_t explicit_iv_length=implicit_iv?0:block_size;
    uint64_t mac_sequence=htls_cbc_mac_sequence(context,false);
    if(context->flags.encrypt_then_mac)
    {
        if(payload_length < (explicit_iv_length+block_size+context->mac_key_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        size_t cipher_length=payload_length-explicit_iv_length-context->mac_key_length;
        if((cipher_length==0) || ((cipher_length%block_size)!=0))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        uint8_t iv[16];
        if(implicit_iv)
        {
            memcpy(iv,context->read_iv,block_size);
        }
        else
        {
            memcpy(iv,payload,explicit_iv_length);
        }
        uint8_t last_block[16];
        memcpy(last_block,payload+explicit_iv_length+cipher_length-block_size,block_size);
        const uint8_t *received_mac=payload+explicit_iv_length+cipher_length;
        uint8_t mac[HTLS_MAX_HASH_LENGTH];
        if(!htls_mac_compute(context,context->read_mac_key,context->mac_key_length,mac_sequence,type,version,payload,explicit_iv_length+cipher_length,mac))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        if(!htls_secure_equal(mac,received_mac,context->mac_key_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        uint8_t *plain=(uint8_t *)(payload+explicit_iv_length);
        htls_cbc_decrypt_blocks(context,plain,cipher_length,iv);
        if(implicit_iv)
        {
            memcpy(context->read_iv,last_block,block_size);
        }
        size_t padding_total=0;
        if(!htls_cbc_padding_check(plain,cipher_length,&padding_total))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        size_t data_length=cipher_length-padding_total;
        htls_cbc_advance_sequence(context,false);
        if((type==HTLS_CONTENT_APPLICATION_DATA) && (context->htls_tls_state==HTLS_STATE_CONNECTED))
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
    if((payload_length < (explicit_iv_length+block_size)) || (((payload_length-explicit_iv_length)%block_size)!=0))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    uint8_t iv[16];
    if(implicit_iv)
    {
        memcpy(iv,context->read_iv,block_size);
    }
    else
    {
        memcpy(iv,payload,explicit_iv_length);
    }
    size_t cipher_length=payload_length-explicit_iv_length;
    uint8_t last_block[16];
    memcpy(last_block,payload+explicit_iv_length+cipher_length-block_size,block_size);
    uint8_t *plain=(uint8_t *)(payload+explicit_iv_length);
    htls_cbc_decrypt_blocks(context,plain,cipher_length,iv);
    if(implicit_iv)
    {
        memcpy(context->read_iv,last_block,block_size);
    }
    /*
     * 非EtM CBC：不因padding检查提前返回。对每个可能的padding长度完整计算MAC并
     * 常量时间比较，最后再选择匹配的数据长度，消除padding oracle的早退时序。
     */
    bool found=false;
    size_t data_length=0;
    for(uint32_t candidate=0; candidate<256; candidate++)
    {
        size_t total=(size_t)candidate+1;
        if(total>cipher_length)
        {
            break;
        }
        if((cipher_length-total)<context->mac_key_length)
        {
            continue;
        }
        size_t candidate_data_length=cipher_length-total-context->mac_key_length;
        uint8_t padding_difference=plain[cipher_length-1]^(uint8_t)candidate;
        for(size_t i=0; i<total; i++)
        {
            padding_difference|=(uint8_t)(plain[cipher_length-1-i]^(uint8_t)candidate);
        }
        uint8_t mac[HTLS_MAX_HASH_LENGTH];
        if(!htls_mac_compute(context,context->read_mac_key,context->mac_key_length,mac_sequence,type,version,plain,candidate_data_length,mac))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        bool mac_ok=htls_secure_equal(mac,plain+candidate_data_length,context->mac_key_length);
        if((padding_difference==0) && mac_ok)
        {
            found=true;
            data_length=candidate_data_length;
        }
    }
    if(!found)
    {
        context->cbc_mac_failures++;
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    htls_cbc_advance_sequence(context,false);
    if((type==HTLS_CONTENT_APPLICATION_DATA) && (context->htls_tls_state==HTLS_STATE_CONNECTED))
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

static bool htls_record_unprotect_rc4(htls_context_t *context,uint8_t type,uint16_t version,const uint8_t *payload,size_t payload_length,const uint8_t **fragment,size_t *fragment_length)
{
    if(payload_length < context->mac_key_length)
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    uint8_t *plain=(uint8_t *)payload;
    hrc4_rc4(&context->htls_tls_protection.rc4.htls_tls_read,payload_length,payload,plain);
    size_t data_length=payload_length-context->mac_key_length;
    uint8_t mac[HTLS_MAX_HASH_LENGTH];
    if(!htls_mac_compute(context,context->read_mac_key,context->mac_key_length,context->read_sequence,type,version,plain,data_length,mac))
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
    if((type==HTLS_CONTENT_APPLICATION_DATA) && (context->htls_tls_state==HTLS_STATE_CONNECTED))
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

static bool htls_record_unprotect_null(htls_context_t *context,uint8_t type,uint16_t version,const uint8_t *payload,size_t payload_length,const uint8_t **fragment,size_t *fragment_length)
{
    if(payload_length < context->mac_key_length)
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    size_t data_length=payload_length-context->mac_key_length;
    uint8_t mac[HTLS_MAX_HASH_LENGTH];
    if(!htls_mac_compute(context,context->read_mac_key,context->mac_key_length,context->read_sequence,type,version,payload,data_length,mac))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    if(!htls_secure_equal(mac,payload+data_length,context->mac_key_length))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    context->read_sequence++;
    if((type==HTLS_CONTENT_APPLICATION_DATA) && (context->htls_tls_state==HTLS_STATE_CONNECTED))
    {
        if(data_length>context->handshake_capacity)
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        memcpy(context->handshake_buffer,payload,data_length);
        *fragment=context->handshake_buffer;
    }
    else
    {
        *fragment=payload;
    }
    *fragment_length=data_length;
    return true;
}

static bool htls_record_unprotect_gcm(htls_context_t *context,uint8_t type,uint16_t version,const uint8_t *payload,size_t payload_length,const uint8_t **fragment,size_t *fragment_length)
{
    if(context->flags.dtls)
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
        htls_dtls_record_aad(type,version,context->dtls_read_epoch,context->dtls_read_sequence,cipher_length,aad);
        uint8_t *plain=(uint8_t *)(payload+8);
        if(!htls_record_gcm_decrypt(context,nonce,sizeof(nonce),aad,sizeof(aad),payload+8,cipher_length,tag,plain))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        context->dtls_read_sequence++;
        if((type==HTLS_CONTENT_APPLICATION_DATA) && (context->htls_tls_state==HTLS_STATE_CONNECTED))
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
    if(!htls_record_gcm_decrypt(context,nonce,sizeof(nonce),aad,sizeof(aad),payload+8,cipher_length,tag,plain))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    context->read_sequence++;
    if((type==HTLS_CONTENT_APPLICATION_DATA) && (context->htls_tls_state==HTLS_STATE_CONNECTED))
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

static bool htls_record_unprotect_ccm(htls_context_t *context,uint8_t type,uint16_t version,const uint8_t *payload,size_t payload_length,const uint8_t **fragment,size_t *fragment_length)
{
    if(context->flags.dtls)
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
        htls_dtls_record_aad(type,version,context->dtls_read_epoch,context->dtls_read_sequence,cipher_length,aad);
        uint8_t *plain=(uint8_t *)(payload+8);
        if(!hccm_decrypt(&context->htls_tls_protection.ccm.htls_tls_read,nonce,sizeof(nonce),aad,sizeof(aad),payload+8,cipher_length,tag,plain))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        context->dtls_read_sequence++;
        if((type==HTLS_CONTENT_APPLICATION_DATA) && (context->htls_tls_state==HTLS_STATE_CONNECTED))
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
    if(!hccm_decrypt(&context->htls_tls_protection.ccm.htls_tls_read,nonce,sizeof(nonce),aad,sizeof(aad),payload+8,cipher_length,tag,plain))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    context->read_sequence++;
    if((type==HTLS_CONTENT_APPLICATION_DATA) && (context->htls_tls_state==HTLS_STATE_CONNECTED))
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
    if(context->flags.dtls)
    {
        if(payload_length < (size_t)context->tag_length)
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        size_t cipher_length=payload_length-context->tag_length;
        const uint8_t *tag=payload+cipher_length;
        uint8_t nonce[12];
        htls_dtls_record_nonce(context->read_iv,context->dtls_read_epoch,context->dtls_read_sequence,nonce);
        uint8_t aad[13];
        htls_dtls_record_aad(type,version,context->dtls_read_epoch,context->dtls_read_sequence,cipher_length,aad);
        uint8_t *plain=(uint8_t *)payload;
        if(!hchacha20_poly1305_decrypt(context->read_enc_key,nonce,aad,sizeof(aad),payload,cipher_length,tag,plain))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        context->dtls_read_sequence++;
        if((type==HTLS_CONTENT_APPLICATION_DATA) && (context->htls_tls_state==HTLS_STATE_CONNECTED))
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
    if((type==HTLS_CONTENT_APPLICATION_DATA) && (context->htls_tls_state==HTLS_STATE_CONNECTED))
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

static bool htls_record_unprotect_gost(htls_context_t *context,uint8_t type,uint16_t version,const uint8_t *payload,size_t payload_length,const uint8_t **fragment,size_t *fragment_length)
{
    if(context->flags.dtls)
    {
        return false;
    }
    uint8_t *plain=(uint8_t *)payload;
    size_t plain_length=0;
    bool imit=(context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_CNT_IMIT);
    bool ok=imit
            ?htls_gost_cnt_imit_unprotect(context,false,context->read_sequence,type,version,payload,payload_length,plain,payload_length,&plain_length)
            :htls_gost_ctr_omac_unprotect(context,false,context->read_sequence,type,version,payload,payload_length,plain,payload_length,&plain_length);
    if(!ok)
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    context->read_sequence++;
    if((type==HTLS_CONTENT_APPLICATION_DATA) && (context->htls_tls_state==HTLS_STATE_CONNECTED))
    {
        if(plain_length>context->handshake_capacity)
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        memcpy(context->handshake_buffer,plain,plain_length);
        *fragment=context->handshake_buffer;
    }
    else
    {
        *fragment=plain;
    }
    *fragment_length=plain_length;
    return true;
}

static bool htls_record_unprotect(htls_context_t *context,uint8_t type,uint16_t version,const uint8_t *payload,size_t payload_length,const uint8_t **fragment,size_t *fragment_length)
{
    if(!context->flags.read_encrypted)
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
    if(context->flags.dtls && (context->suite_info->htls_tls_protection==HTLS_PROTECTION_RC4))
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return false;
    }
    switch(context->suite_info->htls_tls_protection)
    {
    case HTLS_PROTECTION_CBC:
        return htls_record_unprotect_cbc(context,type,version,payload,payload_length,fragment,fragment_length);
    case HTLS_PROTECTION_GCM:
        return htls_record_unprotect_gcm(context,type,version,payload,payload_length,fragment,fragment_length);
    case HTLS_PROTECTION_CHACHA20_POLY1305:
        return htls_record_unprotect_chacha20_poly1305(context,type,version,payload,payload_length,fragment,fragment_length);
    case HTLS_PROTECTION_CCM:
        return htls_record_unprotect_ccm(context,type,version,payload,payload_length,fragment,fragment_length);
    case HTLS_PROTECTION_RC4:
        return htls_record_unprotect_rc4(context,type,version,payload,payload_length,fragment,fragment_length);
    case HTLS_PROTECTION_NULL:
        return htls_record_unprotect_null(context,type,version,payload,payload_length,fragment,fragment_length);
    case HTLS_PROTECTION_GOST_CTR_OMAC:
    case HTLS_PROTECTION_GOST_CNT_IMIT:
        return htls_record_unprotect_gost(context,type,version,payload,payload_length,fragment,fragment_length);
    default:
        break;
    }
    htls_set_error(context,HTLS_ERROR_DECRYPT);
    return false;
}

/* DTLS单条记录的保守开销（记录头+显式nonce/IV+MAC/tag+CBC填充）。 */
static size_t htls_dtls_record_overhead(const htls_context_t *context)
{
    size_t overhead=HTLS_DTLS_RECORD_HEADER_LENGTH;
    if(context->flags.dtls13)
    {
        /* 0-RTT使用独立密钥，无论write_encrypted均按受保护记录预留开销。 */
        size_t cid_length=(context->dtls_state!=NULL)?context->dtls_state->dtls13_peer_cid_length:0;
        size_t tag_length=(context->suite_info!=NULL)?context->suite_info->tag_length:16;
        overhead=1+cid_length+2+2+1+tag_length;
        return overhead;
    }
    if(!context->flags.write_encrypted)
    {
        return overhead;
    }
    size_t tag_length=(context->suite_info!=NULL)?context->suite_info->tag_length:16;
    size_t mac_length=context->mac_key_length;
    htls_protection_t protection=(context->suite_info!=NULL)?context->suite_info->htls_tls_protection:HTLS_PROTECTION_CBC;
    switch(protection)
    {
    case HTLS_PROTECTION_GCM:
    case HTLS_PROTECTION_CCM:
        overhead+=8+tag_length;
        break;
    case HTLS_PROTECTION_CHACHA20_POLY1305:
        overhead+=tag_length;
        break;
    case HTLS_PROTECTION_CBC:
    {
        size_t block_size=context->htls_tls_protection.cbc.block_size;
        if(block_size==0)
        {
            block_size=16;
        }
        overhead+=block_size+block_size+mac_length;
    }
    break;
    case HTLS_PROTECTION_RC4:
        overhead+=mac_length;
        break;
    case HTLS_PROTECTION_NULL:
        overhead+=mac_length;
        break;
    default:
        overhead+=8+tag_length+mac_length;
        break;
    }
    return overhead;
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
    if(context->flags.dtls)
    {
        size_t max_datagram=context->dtls_max_datagram_size;
        if(max_datagram==0)
        {
            max_datagram=1200;
        }
        size_t overhead=htls_dtls_record_overhead(context);
        size_t limit=(max_datagram>overhead)?(max_datagram-overhead):1;
        if(limit<size)
        {
            size=limit;
        }
    }
    return size;
}

/*
 * TLS1.3仅完整性保护（无加密）：tag = HMAC(key, nonce || 记录头 || inner plaintext)。
 * nonce长度与tag/key/IV长度一致，均为套件摘要长度（32或48）。
 */
static bool htls_tls13_integrity_tag(uint8_t prf_hash,const uint8_t *key,size_t key_length,
                                     const uint8_t *nonce,size_t nonce_length,
                                     const uint8_t *header,size_t header_length,
                                     const uint8_t *data,size_t data_length,
                                     uint8_t *tag,size_t tag_length)
{
    if((prf_hash==HTLS_PRF_SHA384) && (tag_length==48))
    {
        hhmac_sha2_sha384_context_t context;
        if((hhmac_sha2_sha384_starts(&context,key,key_length)!=0)
                || ((nonce_length>0) && (hhmac_sha2_sha384_update(&context,nonce,nonce_length)!=0))
                || ((header_length>0) && (hhmac_sha2_sha384_update(&context,header,header_length)!=0))
                || ((data_length>0) && (hhmac_sha2_sha384_update(&context,data,data_length)!=0))
                || (hhmac_sha2_sha384_finish(&context)!=0))
        {
            return false;
        }
        memcpy(tag,context.hash_result,tag_length);
        return true;
    }
    if((prf_hash==HTLS_PRF_SHA256) && (tag_length==32))
    {
        hhmac_sha2_sha256_context_t context;
        if((hhmac_sha2_sha256_starts(&context,key,key_length)!=0)
                || ((nonce_length>0) && (hhmac_sha2_sha256_update(&context,nonce,nonce_length)!=0))
                || ((header_length>0) && (hhmac_sha2_sha256_update(&context,header,header_length)!=0))
                || ((data_length>0) && (hhmac_sha2_sha256_update(&context,data,data_length)!=0))
                || (hhmac_sha2_sha256_finish(&context)!=0))
        {
            return false;
        }
        memcpy(tag,context.hash_result,tag_length);
        return true;
    }
    return false;
}

static bool htls_tls13_integrity_tag_equal(const uint8_t *expected,const uint8_t *actual,size_t length)
{
    uint8_t difference=0;
    for(size_t i=0; i<length; i++)
    {
        difference|=(uint8_t)(expected[i]^actual[i]);
    }
    return difference==0;
}

/* RFC 8446 5.3：nonce为静态IV与序号异或，序号占用末尾8字节。 */
static void htls_tls13_nonce(const uint8_t *iv,size_t iv_length,uint64_t sequence,uint8_t *output)
{
    memcpy(output,iv,iv_length);
    for(size_t i=0; i<8; i++)
    {
        output[iv_length-8+i]^=(uint8_t)(sequence>>((7-i)*8));
    }
}

static bool htls_tls13_sn_mask(htls_context_t *context,bool write,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t mask[16])
{
    if((context==NULL) || (context->suite_info==NULL) || (context->tls13_state==NULL)
            || (ciphertext==NULL) || (ciphertext_length<16))
    {
        return false;
    }
    const uint8_t *sn_key=write?context->tls13_state->write_sn_key:context->tls13_state->read_sn_key;
    if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_GCM || context->suite_info->htls_tls_protection==HTLS_PROTECTION_CCM)
    {
        haes_key_t aes_key;
        memset(&aes_key,0,sizeof(aes_key));
        if(haes_set_encrypt_key(sn_key,(int)(context->tls13_key_length*8),&aes_key)!=0)
        {
            return false;
        }
        haes_encrypt(ciphertext,mask,&aes_key);
        memset(&aes_key,0,sizeof(aes_key));
        return true;
    }
    if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_GCM
            || context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_CCM)
    {
        hsm4_key_t sm4_key;
        memset(&sm4_key,0,sizeof(sm4_key));
        if(hsm4_set_encrypt_key(sn_key,&sm4_key)!=0)
        {
            return false;
        }
        hsm4_encrypt(ciphertext,mask,&sm4_key);
        memset(&sm4_key,0,sizeof(sm4_key));
        return true;
    }
    if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CHACHA20_POLY1305)
    {
        uint8_t zeros[16];
        memset(zeros,0,sizeof(zeros));
        uint32_t counter=(uint32_t)ciphertext[0]|((uint32_t)ciphertext[1]<<8)|((uint32_t)ciphertext[2]<<16)|((uint32_t)ciphertext[3]<<24);
        return hchacha20_crypt(sn_key,ciphertext+4,counter,sizeof(zeros),zeros,mask)==0;
    }
    return false;
}

static bool htls_tls13_record_protect(htls_context_t *context,uint8_t inner_type,const uint8_t *fragment,size_t fragment_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((context->suite_info==NULL) || (context->tag_length==0))
    {
        return false;
    }
    size_t inner_length=fragment_length+1;
    size_t cipher_length=inner_length+context->tag_length;
    if((cipher_length>0xFFFF) || ((5+cipher_length)>output_capacity))
    {
        return false;
    }
    uint8_t *header=output;
    uint8_t *plaintext=output+5;
    memcpy(plaintext,fragment,fragment_length);
    plaintext[fragment_length]=inner_type;
    header[0]=HTLS_CONTENT_APPLICATION_DATA;
    header[1]=0x03;
    header[2]=0x03;
    header[3]=(uint8_t)(cipher_length>>8);
    header[4]=(uint8_t)cipher_length;
    uint8_t nonce[HTLS_MAX_HASH_LENGTH];
    size_t nonce_length=context->fixed_iv_length;
    htls_tls13_nonce(context->write_iv,nonce_length,context->write_sequence,nonce);
    bool ok=false;
    if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_GCM)
    {
        ok=haes_gcm_encrypt(&context->htls_tls_protection.gcm.htls_tls_write,nonce,nonce_length,header,5,plaintext,inner_length,plaintext,plaintext+inner_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CHACHA20_POLY1305)
    {
        ok=hchacha20_poly1305_encrypt(context->write_enc_key,nonce,header,5,plaintext,inner_length,plaintext,plaintext+inner_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CCM)
    {
        ok=hccm_encrypt(&context->htls_tls_protection.ccm.htls_tls_write,nonce,nonce_length,header,5,plaintext,inner_length,plaintext,plaintext+inner_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_INTEGRITY_ONLY)
    {
        ok=htls_tls13_integrity_tag(context->prf_hash,context->write_enc_key,context->tls13_key_length,
                                    nonce,nonce_length,header,5,plaintext,inner_length,
                                    plaintext+inner_length,context->tag_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_GCM)
    {
        ok=hsm4_gcm_encrypt(&context->htls_tls_protection.sm4_gcm.htls_tls_write,nonce,nonce_length,header,5,plaintext,inner_length,plaintext,plaintext+inner_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_CCM)
    {
        ok=hsm4_ccm_encrypt(&context->htls_tls_protection.sm4_ccm.htls_tls_write,nonce,nonce_length,header,5,plaintext,inner_length,plaintext,plaintext+inner_length);
    }
    else if((context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_MGM_L)
            || (context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_MGM_S))
    {
        size_t written=0;
        ok=htls_gost_mgm_protect(context,true,context->write_sequence,header,5,plaintext,inner_length,plaintext,cipher_length,&written)
           && (written==cipher_length);
    }
    if(!ok)
    {
        return false;
    }
    *output_length=5+cipher_length;
    context->write_sequence++;
    return true;
}

static bool htls_dtls13_record_protect(htls_context_t *context,uint8_t inner_type,const uint8_t *fragment,size_t fragment_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((context->suite_info==NULL) || (context->tag_length==0) || (context->dtls_state==NULL)
            || (output_length==NULL))
    {
        return false;
    }
    htls_dtls_state_t *state=context->dtls_state;
    size_t header_length=1+state->dtls13_peer_cid_length+2+2;
    size_t inner_length=fragment_length+1;
    /* RFC 9147 §4.2.3：header protection需至少16字节密文采样。 */
    if((context->tag_length<16) && ((inner_length+context->tag_length)<16))
    {
        inner_length=16-context->tag_length;
    }
    size_t cipher_length=inner_length+context->tag_length;
    if((cipher_length>0xFFFF) || ((header_length+cipher_length)>output_capacity))
    {
        return false;
    }
    uint8_t *header=output;
    uint8_t *ciphertext=output+header_length;
    uint64_t sequence=context->write_sequence;
    uint16_t epoch=state->dtls13_write_epoch;
    size_t written=0;
    if(!htls_dtls13_record_header_build(header,header_length,epoch,sequence,
                                        state->dtls13_peer_cid,state->dtls13_peer_cid_length,
                                        cipher_length,true,&written)
            || (written!=header_length))
    {
        return false;
    }
    memcpy(ciphertext,fragment,fragment_length);
    ciphertext[fragment_length]=inner_type;
    if(inner_length>fragment_length+1)
    {
        memset(ciphertext+fragment_length+1,0,inner_length-fragment_length-1);
    }
    uint8_t nonce[12];
    htls_tls13_nonce(context->write_iv,sizeof(nonce),sequence,nonce);
    bool ok=false;
    if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_GCM)
    {
        ok=haes_gcm_encrypt(&context->htls_tls_protection.gcm.htls_tls_write,nonce,sizeof(nonce),header,header_length,ciphertext,inner_length,ciphertext,ciphertext+inner_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CHACHA20_POLY1305)
    {
        ok=hchacha20_poly1305_encrypt(context->write_enc_key,nonce,header,header_length,ciphertext,inner_length,ciphertext,ciphertext+inner_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CCM)
    {
        ok=hccm_encrypt(&context->htls_tls_protection.ccm.htls_tls_write,nonce,sizeof(nonce),header,header_length,ciphertext,inner_length,ciphertext,ciphertext+inner_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_GCM)
    {
        ok=hsm4_gcm_encrypt(&context->htls_tls_protection.sm4_gcm.htls_tls_write,nonce,sizeof(nonce),header,header_length,ciphertext,inner_length,ciphertext,ciphertext+inner_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_CCM)
    {
        ok=hsm4_ccm_encrypt(&context->htls_tls_protection.sm4_ccm.htls_tls_write,nonce,sizeof(nonce),header,header_length,ciphertext,inner_length,ciphertext,ciphertext+inner_length);
    }
    if(!ok)
    {
        return false;
    }
    uint8_t mask[16];
    uint8_t sample[16];
    memset(sample,0,sizeof(sample));
    memcpy(sample,ciphertext,(cipher_length<sizeof(sample))?cipher_length:sizeof(sample));
    if(!htls_tls13_sn_mask(context,true,sample,sizeof(sample),mask))
    {
        return false;
    }
    size_t sequence_offset=1+state->dtls13_peer_cid_length;
    header[sequence_offset]^=mask[0];
    header[sequence_offset+1]^=mask[1];
    if(inner_type==HTLS_CONTENT_HANDSHAKE)
    {
        if(state->dtls13_flight_record_count>=HTLS_DTLS_FLIGHT_MAX_RECORDS)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        state->dtls13_flight_epochs[state->dtls13_flight_record_count]=epoch;
        state->dtls13_flight_sequences[state->dtls13_flight_record_count]=sequence;
        state->dtls13_flight_record_count++;
    }
    state->dtls13_last_write_epoch=epoch;
    state->dtls13_last_write_sequence=sequence;
    state->flags.dtls13_last_write_handshake=(inner_type==HTLS_CONTENT_HANDSHAKE);
    *output_length=header_length+cipher_length;
    context->write_sequence++;
    return true;
}

static htls_result_t htls_flush(htls_context_t *context);
static void htls_dtls13_try_send_key_update_reply(htls_context_t *context);
static bool htls_dtls_flight_grow(htls_dtls_state_t *state,size_t required)
{
    if((state==NULL) || (required<=state->flight_capacity))
    {
        return state!=NULL;
    }
    size_t new_capacity=state->flight_capacity;
    if(new_capacity<256)
    {
        new_capacity=256;
    }
    while(new_capacity<required)
    {
        if(new_capacity>(SIZE_MAX/2))
        {
            new_capacity=required;
            break;
        }
        new_capacity*=2;
    }
    uint8_t *buffer=(uint8_t *)hmalloc(new_capacity);
    if(buffer==NULL)
    {
        return false;
    }
    if(state->flight_length>0)
    {
        memcpy(buffer,state->flight_data,state->flight_length);
    }
    if(state->flight_extra!=NULL)
    {
        hfree(state->flight_extra);
    }
    state->flight_extra=buffer;
    state->flight_data=buffer;
    state->flight_capacity=new_capacity;
    return true;
}

static void htls_dtls_flight_capture_record(htls_context_t *context,uint8_t type,uint16_t epoch,bool encrypted,const uint8_t *data,size_t length);

static bool htls_tls13_early_protect(htls_context_t *context,uint8_t inner_type,const uint8_t *fragment,size_t fragment_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((context->suite_info==NULL) || (context->tls13_state==NULL) || !context->tls13_state->early_flags.initialized)
    {
        return false;
    }
    if(context->flags.dtls13)
    {
        if(context->dtls_state==NULL)
        {
            return false;
        }
        htls_dtls_state_t *state=context->dtls_state;
        size_t tag_length=context->suite_info->tag_length;
        size_t header_length=1+state->dtls13_peer_cid_length+2+2;
        size_t inner_length=fragment_length+1;
        /* RFC 9147 §4.2.3：header protection需至少16字节密文采样。 */
        if((tag_length<16) && ((inner_length+tag_length)<16))
        {
            inner_length=16-tag_length;
        }
        size_t cipher_length=inner_length+tag_length;
        if((tag_length==0) || (cipher_length>0xFFFF) || ((header_length+cipher_length)>output_capacity))
        {
            return false;
        }
        uint8_t *header=output;
        uint8_t *ciphertext=output+header_length;
        uint64_t sequence=context->tls13_state->early_write_sequence;
        size_t written=0;
        if(!htls_dtls13_record_header_build(header,header_length,1,sequence,
                                            state->dtls13_peer_cid,state->dtls13_peer_cid_length,
                                            cipher_length,true,&written)
                || (written!=header_length))
        {
            return false;
        }
        memcpy(ciphertext,fragment,fragment_length);
        ciphertext[fragment_length]=inner_type;
        if(inner_length>fragment_length+1)
        {
            memset(ciphertext+fragment_length+1,0,inner_length-fragment_length-1);
        }
        uint8_t nonce[12];
        htls_tls13_nonce(context->tls13_state->early_write_iv,sizeof(nonce),sequence,nonce);
        bool ok=false;
        if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_GCM)
        {
            ok=haes_gcm_encrypt(&context->tls13_state->early_protection.gcm.htls_tls_write,nonce,sizeof(nonce),header,header_length,ciphertext,inner_length,ciphertext,ciphertext+inner_length);
        }
        else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CHACHA20_POLY1305)
        {
            ok=hchacha20_poly1305_encrypt(context->tls13_state->early_key,nonce,header,header_length,ciphertext,inner_length,ciphertext,ciphertext+inner_length);
        }
        else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CCM)
        {
            ok=hccm_encrypt(&context->tls13_state->early_protection.ccm.htls_tls_write,nonce,sizeof(nonce),header,header_length,ciphertext,inner_length,ciphertext,ciphertext+inner_length);
        }
        else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_GCM)
        {
            ok=hsm4_gcm_encrypt(&context->tls13_state->early_protection.sm4_gcm.htls_tls_write,nonce,sizeof(nonce),header,header_length,ciphertext,inner_length,ciphertext,ciphertext+inner_length);
        }
        else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_CCM)
        {
            ok=hsm4_ccm_encrypt(&context->tls13_state->early_protection.sm4_ccm.htls_tls_write,nonce,sizeof(nonce),header,header_length,ciphertext,inner_length,ciphertext,ciphertext+inner_length);
        }
        if(!ok)
        {
            return false;
        }
        uint8_t mask[16];
        const uint8_t *sn_key=context->tls13_state->early_sn_key;
        if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_GCM || context->suite_info->htls_tls_protection==HTLS_PROTECTION_CCM)
        {
            haes_key_t aes_key;
            memset(&aes_key,0,sizeof(aes_key));
            if(haes_set_encrypt_key(sn_key,(int)(context->tls13_state->early_key_length*8),&aes_key)!=0)
            {
                return false;
            }
            haes_encrypt(ciphertext,mask,&aes_key);
            memset(&aes_key,0,sizeof(aes_key));
        }
        else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_GCM
                || context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_CCM)
        {
            hsm4_key_t sm4_key;
            memset(&sm4_key,0,sizeof(sm4_key));
            if(hsm4_set_encrypt_key(sn_key,&sm4_key)!=0)
            {
                return false;
            }
            hsm4_encrypt(ciphertext,mask,&sm4_key);
            memset(&sm4_key,0,sizeof(sm4_key));
        }
        else
        {
            uint8_t zeros[16];
            memset(zeros,0,sizeof(zeros));
            uint32_t counter=(uint32_t)ciphertext[0]|((uint32_t)ciphertext[1]<<8)|((uint32_t)ciphertext[2]<<16)|((uint32_t)ciphertext[3]<<24);
            if(hchacha20_crypt(sn_key,ciphertext+4,counter,sizeof(zeros),zeros,mask)!=0)
            {
                return false;
            }
        }
        size_t sequence_offset=1+state->dtls13_peer_cid_length;
        header[sequence_offset]^=mask[0];
        header[sequence_offset+1]^=mask[1];
        *output_length=header_length+cipher_length;
        context->tls13_state->early_write_sequence++;
        return true;
    }
    size_t tag_length=context->suite_info->tag_length;
    size_t inner_length=fragment_length+1;
    size_t cipher_length=inner_length+tag_length;
    if((tag_length==0) || (cipher_length>0xFFFF) || ((5+cipher_length)>output_capacity))
    {
        return false;
    }
    uint8_t *header=output;
    uint8_t *plaintext=output+5;
    memcpy(plaintext,fragment,fragment_length);
    plaintext[fragment_length]=inner_type;
    header[0]=HTLS_CONTENT_APPLICATION_DATA;
    header[1]=0x03;
    header[2]=0x03;
    header[3]=(uint8_t)(cipher_length>>8);
    header[4]=(uint8_t)cipher_length;
    uint8_t nonce[HTLS_MAX_HASH_LENGTH];
    size_t nonce_length=context->fixed_iv_length;
    htls_tls13_nonce(context->tls13_state->early_write_iv,nonce_length,context->tls13_state->early_write_sequence,nonce);
    bool ok=false;
    if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_GCM)
    {
        ok=haes_gcm_encrypt(&context->tls13_state->early_protection.gcm.htls_tls_write,nonce,nonce_length,header,5,plaintext,inner_length,plaintext,plaintext+inner_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CHACHA20_POLY1305)
    {
        ok=hchacha20_poly1305_encrypt(context->tls13_state->early_key,nonce,header,5,plaintext,inner_length,plaintext,plaintext+inner_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CCM)
    {
        ok=hccm_encrypt(&context->tls13_state->early_protection.ccm.htls_tls_write,nonce,nonce_length,header,5,plaintext,inner_length,plaintext,plaintext+inner_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_INTEGRITY_ONLY)
    {
        ok=htls_tls13_integrity_tag(context->prf_hash,context->tls13_state->early_key,
                                    context->tls13_state->early_key_length,
                                    nonce,nonce_length,header,5,plaintext,inner_length,
                                    plaintext+inner_length,context->tag_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_GCM)
    {
        ok=hsm4_gcm_encrypt(&context->tls13_state->early_protection.sm4_gcm.htls_tls_write,nonce,nonce_length,header,5,plaintext,inner_length,plaintext,plaintext+inner_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_CCM)
    {
        ok=hsm4_ccm_encrypt(&context->tls13_state->early_protection.sm4_ccm.htls_tls_write,nonce,nonce_length,header,5,plaintext,inner_length,plaintext,plaintext+inner_length);
    }
    else if((context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_MGM_L)
            || (context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_MGM_S))
    {
        size_t written=0;
        ok=htls_gost_mgm_protect_key(context,context->suite_info->htls_tls_identifier,
                                     context->tls13_state->early_key,context->tls13_state->early_write_iv,
                                     context->tls13_state->early_write_sequence,
                                     header,5,plaintext,inner_length,plaintext,cipher_length,&written)
           && (written==cipher_length);
    }
    if(!ok)
    {
        return false;
    }
    *output_length=5+cipher_length;
    context->tls13_state->early_write_sequence++;
    return true;
}

static bool htls_tls13_early_unprotect(htls_context_t *context,uint8_t type,uint16_t version,const uint8_t *payload,size_t payload_length,uint8_t *inner_type,uint8_t *plaintext,size_t plaintext_capacity,size_t *content_length)
{
    if((context->suite_info==NULL) || (context->tls13_state==NULL) || !context->tls13_state->early_flags.initialized)
    {
        return false;
    }
    size_t tag_length=context->suite_info->tag_length;
    if((tag_length==0) || (type!=HTLS_CONTENT_APPLICATION_DATA) || (payload_length<tag_length+1))
    {
        return false;
    }
    size_t cipher_length=payload_length-tag_length;
    if(cipher_length>plaintext_capacity)
    {
        return false;
    }
    uint8_t header[5];
    header[0]=HTLS_CONTENT_APPLICATION_DATA;
    header[1]=(uint8_t)(version>>8);
    header[2]=(uint8_t)version;
    header[3]=(uint8_t)(payload_length>>8);
    header[4]=(uint8_t)payload_length;
    uint8_t nonce[HTLS_MAX_HASH_LENGTH];
    size_t nonce_length=context->fixed_iv_length;
    htls_tls13_nonce(context->tls13_state->early_read_iv,nonce_length,context->tls13_state->early_read_sequence,nonce);
    bool ok=false;
    if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_GCM)
    {
        ok=haes_gcm_decrypt(&context->tls13_state->early_protection.gcm.htls_tls_read,nonce,nonce_length,header,5,payload,cipher_length,payload+cipher_length,plaintext);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CHACHA20_POLY1305)
    {
        ok=hchacha20_poly1305_decrypt(context->tls13_state->early_key,nonce,header,5,payload,cipher_length,payload+cipher_length,plaintext);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CCM)
    {
        ok=hccm_decrypt(&context->tls13_state->early_protection.ccm.htls_tls_read,nonce,nonce_length,header,5,payload,cipher_length,payload+cipher_length,plaintext);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_INTEGRITY_ONLY)
    {
        uint8_t tag[HTLS_MAX_HASH_LENGTH];
        ok=htls_tls13_integrity_tag(context->prf_hash,context->tls13_state->early_key,
                                    context->tls13_state->early_key_length,
                                    nonce,nonce_length,header,5,payload,cipher_length,
                                    tag,context->tag_length)
           && htls_tls13_integrity_tag_equal(tag,payload+cipher_length,context->tag_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_GCM)
    {
        ok=hsm4_gcm_decrypt(&context->tls13_state->early_protection.sm4_gcm.htls_tls_read,nonce,nonce_length,header,5,payload,cipher_length,payload+cipher_length,plaintext);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_CCM)
    {
        ok=hsm4_ccm_decrypt(&context->tls13_state->early_protection.sm4_ccm.htls_tls_read,nonce,nonce_length,header,5,payload,cipher_length,payload+cipher_length,plaintext);
    }
    else if((context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_MGM_L)
            || (context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_MGM_S))
    {
        size_t written=0;
        ok=htls_gost_mgm_unprotect_key(context,context->suite_info->htls_tls_identifier,
                                       context->tls13_state->early_key,context->tls13_state->early_read_iv,
                                       context->tls13_state->early_read_sequence,
                                       header,5,payload,payload_length,plaintext,plaintext_capacity,&written)
           && (written==cipher_length);
    }
    if(!ok)
    {
        return false;
    }
    size_t length=0;
    bool found=false;
    for(size_t i=cipher_length; i>0; i--)
    {
        if(plaintext[i-1]!=0)
        {
            if((plaintext[i-1]!=HTLS_CONTENT_APPLICATION_DATA)
                    && (plaintext[i-1]!=HTLS_CONTENT_HANDSHAKE)
                    && (plaintext[i-1]!=HTLS_CONTENT_ALERT))
            {
                return false;
            }
            *inner_type=plaintext[i-1];
            length=i-1;
            found=true;
            break;
        }
    }
    if(!found)
    {
        return false;
    }
    context->tls13_state->early_read_sequence++;
    *content_length=length;
    return true;
}

static bool htls_record_append_early(htls_context_t *context,uint8_t inner_type,const uint8_t *fragment,size_t fragment_length)
{
    size_t tag_length=(context->suite_info!=NULL)?context->suite_info->tag_length:16;
    size_t max_body=fragment_length+tag_length+1;
    if(context->flags.dtls13 && (tag_length<16) && (max_body<16))
    {
        max_body=16;
    }
    size_t header_length=5;
    if(context->flags.dtls13 && (context->dtls_state!=NULL))
    {
        header_length=1+context->dtls_state->dtls13_peer_cid_length+2+2;
    }
    if(!htls_tx_reserve(context,header_length+max_body))
    {
        return false;
    }
    uint8_t *record=context->tx_buffer+context->tx_length;
    size_t body_length=0;
    if(!htls_tls13_early_protect(context,inner_type,fragment,fragment_length,record,context->tx_capacity-context->tx_length,&body_length))
    {
        return false;
    }
    context->tx_length+=body_length;
    return true;
}

htls_result_t htls_send_handshake_early(htls_context_t *context,uint8_t type,const uint8_t *body,size_t body_length)
{
    uint8_t *message=context->message_buffer;
    if(body_length+4 > context->message_capacity)
    {
        return HTLS_ERROR;
    }
    if((body!=NULL) && (body_length>0) && (body!=message+4))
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
    while(offset<total)
    {
        size_t chunk=total-offset;
        size_t tx_record_size=htls_tx_record_size(context);
        if(chunk>tx_record_size)
        {
            chunk=tx_record_size;
        }
        if(!htls_record_append_early(context,HTLS_CONTENT_HANDSHAKE,message+offset,chunk))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return HTLS_ERROR;
        }
        offset+=chunk;
    }
    return htls_flush(context);
}

static bool htls_tls13_record_unprotect(htls_context_t *context,uint8_t type,uint16_t version,const uint8_t *payload,size_t payload_length,uint8_t *inner_type,const uint8_t **fragment,size_t *fragment_length)
{
    if((context->suite_info==NULL) || (context->tag_length==0)
            || (type!=HTLS_CONTENT_APPLICATION_DATA) || (payload_length<context->tag_length+1))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    size_t cipher_length=payload_length-context->tag_length;
    uint8_t header[5];
    header[0]=HTLS_CONTENT_APPLICATION_DATA;
    header[1]=(uint8_t)(version>>8);
    header[2]=(uint8_t)version;
    header[3]=(uint8_t)(payload_length>>8);
    header[4]=(uint8_t)payload_length;
    uint8_t nonce[HTLS_MAX_HASH_LENGTH];
    size_t nonce_length=context->fixed_iv_length;
    htls_tls13_nonce(context->read_iv,nonce_length,context->read_sequence,nonce);
    uint8_t *plaintext=(uint8_t *)payload;
    bool ok=false;
    if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_GCM)
    {
        ok=haes_gcm_decrypt(&context->htls_tls_protection.gcm.htls_tls_read,nonce,nonce_length,header,5,payload,cipher_length,payload+cipher_length,plaintext);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CHACHA20_POLY1305)
    {
        ok=hchacha20_poly1305_decrypt(context->read_enc_key,nonce,header,5,payload,cipher_length,payload+cipher_length,plaintext);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CCM)
    {
        ok=hccm_decrypt(&context->htls_tls_protection.ccm.htls_tls_read,nonce,nonce_length,header,5,payload,cipher_length,payload+cipher_length,plaintext);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_INTEGRITY_ONLY)
    {
        uint8_t tag[HTLS_MAX_HASH_LENGTH];
        ok=htls_tls13_integrity_tag(context->prf_hash,context->read_enc_key,context->tls13_key_length,
                                    nonce,nonce_length,header,5,payload,cipher_length,
                                    tag,context->tag_length)
           && htls_tls13_integrity_tag_equal(tag,payload+cipher_length,context->tag_length);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_GCM)
    {
        ok=hsm4_gcm_decrypt(&context->htls_tls_protection.sm4_gcm.htls_tls_read,nonce,nonce_length,header,5,payload,cipher_length,payload+cipher_length,plaintext);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_CCM)
    {
        ok=hsm4_ccm_decrypt(&context->htls_tls_protection.sm4_ccm.htls_tls_read,nonce,nonce_length,header,5,payload,cipher_length,payload+cipher_length,plaintext);
    }
    else if((context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_MGM_L)
            || (context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_MGM_S))
    {
        size_t written=0;
        ok=htls_gost_mgm_unprotect(context,false,context->read_sequence,header,5,payload,payload_length,plaintext,payload_length,&written)
           && (written==cipher_length);
    }
    if(!ok)
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    size_t content_length=0;
    bool found=false;
    for(size_t i=cipher_length; i>0; i--)
    {
        if(plaintext[i-1]!=0)
        {
            *inner_type=plaintext[i-1];
            content_length=i-1;
            found=true;
            break;
        }
    }
    if(!found)
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    if((*inner_type!=HTLS_CONTENT_ALERT) && (*inner_type!=HTLS_CONTENT_HANDSHAKE) && (*inner_type!=HTLS_CONTENT_APPLICATION_DATA))
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    context->read_sequence++;
    if((*inner_type==HTLS_CONTENT_APPLICATION_DATA) && (content_length>context->handshake_capacity))
    {
        htls_set_error(context,HTLS_ERROR_RECORD_TOO_LARGE);
        return false;
    }
    if(*inner_type==HTLS_CONTENT_APPLICATION_DATA)
    {
        memcpy(context->handshake_buffer,plaintext,content_length);
        *fragment=context->handshake_buffer;
    }
    else
    {
        *fragment=plaintext;
    }
    *fragment_length=content_length;
    return true;
}

static bool htls_dtls13_record_unprotect(htls_context_t *context,uint8_t *record,size_t record_length,const htls_dtls13_record_header_t *parsed,uint8_t *inner_type,const uint8_t **content,size_t *content_length,uint64_t *record_epoch,uint64_t *record_sequence)
{
    if((context==NULL) || (record==NULL) || (parsed==NULL) || (inner_type==NULL)
            || (content==NULL) || (content_length==NULL) || (context->suite_info==NULL)
            || (context->tag_length==0) || (context->dtls_state==NULL))
    {
        return false;
    }
    htls_dtls_state_t *state=context->dtls_state;
    if((parsed->header_length+parsed->length)!=record_length)
    {
        return false;
    }
    uint8_t *payload=record+parsed->header_length;
    size_t payload_length=parsed->length;
    if(payload_length<(context->tag_length+1))
    {
        return false;
    }
    bool early=(parsed->epoch==1) && !context->flags.tls13_early_data_ended
               && (context->tls13_state!=NULL) && context->tls13_state->early_flags.initialized;
    bool previous=false;
    if(!early)
    {
        uint16_t wire_epoch=(uint16_t)(parsed->epoch&0x03);
        if(wire_epoch==(uint16_t)(state->dtls13_read_epoch&0x03))
        {
            /* 当前epoch。 */
        }
        else if(state->flags.dtls13_old_read_valid
                && (wire_epoch==(uint16_t)(state->dtls13_old_read_epoch&0x03)))
        {
            /* 仅接受保留的上一代读密钥；更旧或未来epoch拒绝。 */
            previous=true;
        }
        else
        {
            return false;
        }
    }
    uint64_t expected=early?context->tls13_state->early_read_sequence
                           :(previous?state->dtls13_old_read_sequence:context->read_sequence);
    uint64_t wire_mask=parsed->has_sequence16?0xFFFFULL:0xFFULL;
    uint8_t header[64];
    if(parsed->header_length>sizeof(header))
    {
        return false;
    }
    memcpy(header,record,parsed->header_length);
    uint8_t mask[16];
    uint8_t sample[16];
    memset(sample,0,sizeof(sample));
    memcpy(sample,payload,(payload_length<sizeof(sample))?payload_length:sizeof(sample));
    const uint8_t *sn_key=early?context->tls13_state->early_sn_key
                          :(previous?state->dtls13_old_read_sn_key:context->tls13_state->read_sn_key);
    size_t sn_key_length=early?context->tls13_state->early_key_length:context->tls13_key_length;
    if((context->suite_info->htls_tls_protection==HTLS_PROTECTION_GCM) || (context->suite_info->htls_tls_protection==HTLS_PROTECTION_CCM))
    {
        haes_key_t aes_key;
        memset(&aes_key,0,sizeof(aes_key));
        if(haes_set_encrypt_key(sn_key,(int)(sn_key_length*8),&aes_key)!=0)
        {
            return false;
        }
        haes_encrypt(sample,mask,&aes_key);
        memset(&aes_key,0,sizeof(aes_key));
    }
    else if((context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_GCM)
            || (context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_CCM))
    {
        hsm4_key_t sm4_key;
        memset(&sm4_key,0,sizeof(sm4_key));
        if(hsm4_set_encrypt_key(sn_key,&sm4_key)!=0)
        {
            return false;
        }
        hsm4_encrypt(sample,mask,&sm4_key);
        memset(&sm4_key,0,sizeof(sm4_key));
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CHACHA20_POLY1305)
    {
        uint8_t zeros[16];
        memset(zeros,0,sizeof(zeros));
        uint32_t counter=(uint32_t)sample[0]|((uint32_t)sample[1]<<8)|((uint32_t)sample[2]<<16)|((uint32_t)sample[3]<<24);
        if(hchacha20_crypt(sn_key,sample+4,counter,sizeof(zeros),zeros,mask)!=0)
        {
            return false;
        }
    }
    else
    {
        return false;
    }
    size_t sequence_offset=1+parsed->connection_id_length;
    header[sequence_offset]^=mask[0];
    header[sequence_offset+1]^=mask[1];
    uint64_t wire_sequence=parsed->has_sequence16
                            ?(uint64_t)(((uint16_t)header[sequence_offset]<<8)|header[sequence_offset+1])
                            :(uint64_t)header[sequence_offset];
    uint64_t candidate=(expected&(~wire_mask))|(wire_sequence&wire_mask);
    uint64_t half=(wire_mask+1)/2;
    if((candidate<expected) && ((expected-candidate)>half))
    {
        candidate+=wire_mask+1;
    }
    else if((candidate>expected) && ((candidate-expected)>half) && (candidate>=(wire_mask+1)))
    {
        candidate-=wire_mask+1;
    }
    size_t cipher_length=payload_length-context->tag_length;
    uint8_t nonce[12];
    if(early)
    {
        htls_tls13_nonce(context->tls13_state->early_read_iv,sizeof(nonce),candidate,nonce);
    }
    else if(previous)
    {
        htls_tls13_nonce(state->dtls13_old_read_iv,sizeof(nonce),candidate,nonce);
    }
    else
    {
        htls_tls13_nonce(context->read_iv,sizeof(nonce),candidate,nonce);
    }
    bool ok=false;    if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_GCM)
    {
        ok=early?haes_gcm_decrypt(&context->tls13_state->early_protection.gcm.htls_tls_read,nonce,sizeof(nonce),header,parsed->header_length,payload,cipher_length,payload+cipher_length,payload)
           :(previous?haes_gcm_decrypt(&state->dtls13_old_read_protection.gcm.htls_tls_read,nonce,sizeof(nonce),header,parsed->header_length,payload,cipher_length,payload+cipher_length,payload)
                     :haes_gcm_decrypt(&context->htls_tls_protection.gcm.htls_tls_read,nonce,sizeof(nonce),header,parsed->header_length,payload,cipher_length,payload+cipher_length,payload));
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CHACHA20_POLY1305)
    {
        ok=hchacha20_poly1305_decrypt(early?context->tls13_state->early_key
                                      :(previous?state->dtls13_old_read_enc_key:context->read_enc_key),nonce,header,parsed->header_length,payload,cipher_length,payload+cipher_length,payload);
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CCM)
    {
        ok=early?hccm_decrypt(&context->tls13_state->early_protection.ccm.htls_tls_read,nonce,sizeof(nonce),header,parsed->header_length,payload,cipher_length,payload+cipher_length,payload)
           :(previous?hccm_decrypt(&state->dtls13_old_read_protection.ccm.htls_tls_read,nonce,sizeof(nonce),header,parsed->header_length,payload,cipher_length,payload+cipher_length,payload)
                     :hccm_decrypt(&context->htls_tls_protection.ccm.htls_tls_read,nonce,sizeof(nonce),header,parsed->header_length,payload,cipher_length,payload+cipher_length,payload));
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_GCM)
    {
        ok=early?hsm4_gcm_decrypt(&context->tls13_state->early_protection.sm4_gcm.htls_tls_read,nonce,sizeof(nonce),header,parsed->header_length,payload,cipher_length,payload+cipher_length,payload)
           :(previous?hsm4_gcm_decrypt(&state->dtls13_old_read_protection.sm4_gcm.htls_tls_read,nonce,sizeof(nonce),header,parsed->header_length,payload,cipher_length,payload+cipher_length,payload)
                     :hsm4_gcm_decrypt(&context->htls_tls_protection.sm4_gcm.htls_tls_read,nonce,sizeof(nonce),header,parsed->header_length,payload,cipher_length,payload+cipher_length,payload));
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_CCM)
    {
        ok=early?hsm4_ccm_decrypt(&context->tls13_state->early_protection.sm4_ccm.htls_tls_read,nonce,sizeof(nonce),header,parsed->header_length,payload,cipher_length,payload+cipher_length,payload)
           :(previous?hsm4_ccm_decrypt(&state->dtls13_old_read_protection.sm4_ccm.htls_tls_read,nonce,sizeof(nonce),header,parsed->header_length,payload,cipher_length,payload+cipher_length,payload)
                     :hsm4_ccm_decrypt(&context->htls_tls_protection.sm4_ccm.htls_tls_read,nonce,sizeof(nonce),header,parsed->header_length,payload,cipher_length,payload+cipher_length,payload));
    }
    if(!ok)
    {
        return false;
    }
    size_t length=0;
    bool found=false;
    for(size_t i=cipher_length; i>0; i--)
    {
        if(payload[i-1]!=0)
        {
            uint8_t type=payload[i-1];
            if((type!=HTLS_CONTENT_APPLICATION_DATA) && (type!=HTLS_CONTENT_HANDSHAKE)
                    && (type!=HTLS_CONTENT_ALERT) && (type!=HTLS_DTLS13_CONTENT_ACK))
            {
                return false;
            }
            *inner_type=type;
            length=i-1;
            found=true;
            break;
        }
    }
    if(!found)
    {
        return false;
    }
    if(early)
    {
        context->tls13_state->early_read_sequence=candidate+1;
    }
    else if(previous)
    {
        state->dtls13_old_read_sequence=candidate+1;
    }
    else
    {
        context->read_sequence=candidate+1;
    }
    *content=payload;
    *content_length=length;
    if(record_epoch!=NULL)
    {
        *record_epoch=early?1:(previous?state->dtls13_old_read_epoch:state->dtls13_read_epoch);
    }
    if(record_sequence!=NULL)
    {
        *record_sequence=candidate;
    }
    return true;
}

static bool htls_record_append(htls_context_t *context,uint8_t type,const uint8_t *fragment,size_t fragment_length)
{
    if(context->htls_tls_config.msg_callback!=NULL)
    {
        context->htls_tls_config.msg_callback(context->htls_tls_config.msg_usr,true,type,fragment,fragment_length);
    }
    htls_ops_metric_add(context,HTLS_OPS_METRIC_RECORDS_SENT,1);
    htls_ops_metric_add(context,HTLS_OPS_METRIC_BYTES_SENT,(uint64_t)fragment_length);
    if(context->flags.dtls && ((type==HTLS_CONTENT_HANDSHAKE) || (type==HTLS_CONTENT_CHANGE_CIPHER_SPEC)))
    {
        uint16_t capture_epoch=context->dtls_epoch;
        if(context->flags.dtls13 && (context->dtls_state!=NULL))
        {
            capture_epoch=context->dtls_state->dtls13_write_epoch;
        }
        bool capture_encrypted=context->flags.write_encrypted && (type!=HTLS_CONTENT_CHANGE_CIPHER_SPEC);
        htls_dtls_flight_capture_record(context,type,capture_epoch,capture_encrypted,fragment,fragment_length);
    }
    if(context->flags.dtls && context->flags.dtls13)
    {
        if(fragment_length > htls_tx_record_size(context))
        {
            htls_set_error(context,HTLS_ERROR_RECORD_TOO_LARGE);
            return false;
        }
        if(context->flags.write_encrypted && (type!=HTLS_CONTENT_CHANGE_CIPHER_SPEC))
        {
            size_t capacity=context->tx_capacity-context->tx_length;
            size_t output_length=0;
            if(!htls_dtls13_record_protect(context,type,fragment,fragment_length,context->tx_buffer+context->tx_length,capacity,&output_length))
            {
                return false;
            }
            context->tx_length+=output_length;
            return true;
        }
        size_t header_length=HTLS_DTLS_RECORD_HEADER_LENGTH;
        if(!htls_tx_reserve(context,header_length+fragment_length))
        {
            return false;
        }
        uint8_t *record=context->tx_buffer+context->tx_length;
        record[0]=type;
        record[1]=(uint8_t)(HTLS_DTLS_VERSION_1_2>>8);
        record[2]=(uint8_t)HTLS_DTLS_VERSION_1_2;
        record[3]=0;
        record[4]=0;
        uint64_t sequence=context->dtls_write_sequence & 0xFFFFFFFFFFFFULL;
        for(size_t i=0; i<6; i++)
        {
            record[5+i]=(uint8_t)(sequence>>((5-i)*8));
        }
        record[11]=(uint8_t)(fragment_length>>8);
        record[12]=(uint8_t)fragment_length;
        if(fragment_length>0)
        {
            memcpy(record+header_length,fragment,fragment_length);
        }
        if((type==HTLS_CONTENT_HANDSHAKE) && (context->dtls_state!=NULL)
                && (context->dtls_state->dtls13_flight_record_count<HTLS_DTLS_FLIGHT_MAX_RECORDS))
        {
            context->dtls_state->dtls13_flight_epochs[context->dtls_state->dtls13_flight_record_count]=0;
            context->dtls_state->dtls13_flight_sequences[context->dtls_state->dtls13_flight_record_count]=sequence;
            context->dtls_state->dtls13_flight_record_count++;
        }
        context->dtls_state->dtls13_last_write_epoch=0;
        context->dtls_state->dtls13_last_write_sequence=sequence;
        context->dtls_state->flags.dtls13_last_write_handshake=(type==HTLS_CONTENT_HANDSHAKE);
        context->dtls_write_sequence++;
        context->tx_length+=header_length+fragment_length;
        return true;
    }
    if(context->flags.tls13 && context->flags.write_encrypted)
    {
        if(type==HTLS_CONTENT_CHANGE_CIPHER_SPEC)
        {
            return true;
        }
        if(fragment_length > htls_tx_record_size(context))
        {
            htls_set_error(context,HTLS_ERROR_RECORD_TOO_LARGE);
            return false;
        }
        size_t capacity=context->tx_capacity-context->tx_length;
        size_t output_length=0;
        if(!htls_tls13_record_protect(context,type,fragment,fragment_length,context->tx_buffer+context->tx_length,capacity,&output_length))
        {
            return false;
        }
        context->tx_length+=output_length;
        return true;
    }
    if(fragment_length > htls_tx_record_size(context))
    {
        htls_set_error(context,HTLS_ERROR_RECORD_TOO_LARGE);
        return false;
    }
    size_t max_body=fragment_length+context->mac_key_length+64;
    size_t header_length=context->flags.dtls?13:5;
    if(!htls_tx_reserve(context,header_length+max_body))
    {
        return false;
    }
    uint8_t *record=context->tx_buffer+context->tx_length;
    uint64_t dtls_record_sequence=context->dtls_write_sequence & 0xFFFFFFFFFFFFULL;
    size_t body_length=0;
    if(!htls_record_protect(context,type,fragment,fragment_length,record+header_length,context->tx_capacity-context->tx_length-header_length,&body_length))
    {
        return false;
    }
    uint16_t wire_version=htls_wire_record_version(context);
    if(context->flags.dtls)
    {
        uint64_t seq=dtls_record_sequence;
        record[0]=type;
        record[1]=(uint8_t)(wire_version>>8);
        record[2]=(uint8_t)wire_version;
        record[3]=(uint8_t)(context->dtls_epoch>>8);
        record[4]=(uint8_t)context->dtls_epoch;
        for(size_t i=0; i<6; i++)
        {
            record[5+i]=(uint8_t)(seq>>((5-i)*8));
        }
        record[11]=(uint8_t)(body_length>>8);
        record[12]=(uint8_t)body_length;
        if(!context->flags.write_encrypted)
        {
            context->dtls_write_sequence++;
        }
        context->tx_length+=13+body_length;
        return true;
    }
    record[0]=type;
    record[1]=(uint8_t)(wire_version>>8);
    record[2]=(uint8_t)wire_version;
    record[3]=(uint8_t)(body_length>>8);
    record[4]=(uint8_t)body_length;
    context->tx_length+=5+body_length;
    return true;
}

static uint64_t htls_dtls_now_ms(void)
{
    return htls_internal_monotonic_now_ms();
}

static void htls_dtls_flight_reset(htls_context_t *context)
{
    htls_dtls_state_t *state=context->dtls_state;
    if(state==NULL)
    {
        return;
    }
    state->flags.flight_active=false;
    state->flags.flight_overflow=false;
    state->retransmit_count=0;
    state->flight_length=0;
    state->flight_count=0;
    state->flight_offsets[0]=0;
    state->flight_sent_time=0;
    state->rto_ms=context->dtls_retransmit_timeout_ms;
    state->dtls13_flight_record_count=0;
    state->dtls13_ack_count=0;
    state->flags.dtls13_key_update_ack_received=false;
    memset(state->dtls13_flight_epochs,0,sizeof(state->dtls13_flight_epochs));
    memset(state->dtls13_flight_sequences,0,sizeof(state->dtls13_flight_sequences));
    if(state->rto_ms==0)
    {
        state->rto_ms=1000;
    }
}

static void htls_dtls13_abandon_flight(htls_context_t *context)
{
    htls_dtls_state_t *state=context->dtls_state;
    if(state==NULL)
    {
        return;
    }
    /* 不再等待KeyUpdate的ACK，允许后续重新发起。 */
    state->flags.dtls13_key_update_pending=false;
    state->flags.dtls13_key_update_reply_pending=false;
    state->dtls13_key_update_epoch=0;
    state->dtls13_key_update_sequence=0;
    state->dtls13_key_update_sequence_count=0;
    htls_dtls_flight_reset(context);
}

static void htls_dtls_stop_timer(htls_context_t *context)
{
    if((context==NULL) || !context->flags.dtls)
    {
        return;
    }
    htls_dtls_state_t *state=context->dtls_state;
    if(state==NULL)
    {
        return;
    }
    htls_dtls13_abandon_flight(context);
    state->flags.handshake_tx_pending=false;
    state->flags.handshake_tx_encrypted=false;
    state->handshake_tx_body_length=0;
    state->handshake_tx_offset=0;
    state->handshake_tx_message_seq=0;
    state->handshake_tx_epoch=0;
    state->handshake_tx_type=0;
}

#define HTLS_DTLS_FLIGHT_RECORD_HEADER 6

static void htls_dtls_flight_capture_record(htls_context_t *context,uint8_t type,uint16_t epoch,bool encrypted,const uint8_t *data,size_t length)
{
    htls_dtls_state_t *state=context->dtls_state;
    if((state==NULL) || (data==NULL) || (length==0) || state->flags.flight_replaying)
    {
        return;
    }
    if((type!=HTLS_CONTENT_HANDSHAKE) && (type!=HTLS_CONTENT_CHANGE_CIPHER_SPEC))
    {
        return;
    }
    if((context->htls_tls_state==HTLS_STATE_CONNECTED) && (type!=HTLS_CONTENT_HANDSHAKE))
    {
        /* CONNECTED后仅捕获后握手flight（NST/KeyUpdate/PHA）。 */
        return;
    }
    if(length>0xFFFF)
    {
        state->flags.flight_overflow=true;
        return;
    }
    if(!state->flags.flight_active && (state->flight_length!=0))
    {
        /* 上一flight已结束但未清理：从空flight重新开始。 */
        state->flight_length=0;
        state->flight_count=0;
        state->flight_offsets[0]=0;
    }
    size_t required=HTLS_DTLS_FLIGHT_RECORD_HEADER+length;
    if(state->flags.flight_overflow || (state->flight_count>=HTLS_DTLS_FLIGHT_MAX_RECORDS))
    {
        state->flags.flight_overflow=true;
        return;
    }
    if(required>(state->flight_capacity-state->flight_length))
    {
        size_t needed=state->flight_length+required;
        if(!htls_dtls_flight_grow(state,needed))
        {
            state->flags.flight_overflow=true;
            return;
        }
    }
    uint8_t *destination=state->flight_data+state->flight_length;
    destination[0]=type;
    destination[1]=(uint8_t)(epoch>>8);
    destination[2]=(uint8_t)epoch;
    destination[3]=encrypted?1:0;
    destination[4]=(uint8_t)(length>>8);
    destination[5]=(uint8_t)length;
    memcpy(destination+HTLS_DTLS_FLIGHT_RECORD_HEADER,data,length);
    state->flight_length+=required;
    state->flight_count++;
    state->flight_offsets[state->flight_count]=state->flight_length;
    state->flags.flight_active=true;
    if(state->flight_sent_time==0)
    {
        state->flight_sent_time=htls_dtls_now_ms();
    }
}

static bool htls_dtls_replay_flight_internal(htls_context_t *context,bool allow_stale_key_update)
{
    htls_dtls_state_t *state=context->dtls_state;
    if((state==NULL) || !state->flags.flight_active || (state->flight_count==0)
            || (state->flight_length==0))
    {
        return false;
    }
    bool saved_write_encrypted=context->flags.write_encrypted;
    uint16_t saved_epoch=context->dtls_epoch;
    uint16_t saved_dtls13_epoch=(state!=NULL)?state->dtls13_write_epoch:0;
    state->flags.flight_replaying=true;
    /* 新记录使用新序号，重新填充DTLS1.3 ACK跟踪。 */
    state->dtls13_flight_record_count=0;
    size_t position=0;
    size_t replayed=0;
    size_t skipped=0;
    bool ok=true;
    bool keys_switched=false;
    size_t hash_length=(context->tls13_state!=NULL)?context->tls13_hash_length:0;
    while(((position+HTLS_DTLS_FLIGHT_RECORD_HEADER)<=state->flight_length)
            && (replayed<state->flight_count))
    {
        uint8_t type=state->flight_data[position];
        uint16_t epoch=(uint16_t)(((uint16_t)state->flight_data[position+1]<<8)|state->flight_data[position+2]);
        bool encrypted=(state->flight_data[position+3]!=0);
        size_t length=(size_t)(((uint16_t)state->flight_data[position+4]<<8)|state->flight_data[position+5]);
        if((position+HTLS_DTLS_FLIGHT_RECORD_HEADER+length)>state->flight_length)
        {
            ok=false;
            break;
        }
        const uint8_t *fragment=state->flight_data+position+HTLS_DTLS_FLIGHT_RECORD_HEADER;
        bool key_update_record=(type==HTLS_CONTENT_HANDSHAKE) && (length>0)
                               && (fragment[0]==HTLS_HANDSHAKE_KEY_UPDATE);
        if(context->flags.dtls13 && key_update_record
                && !state->flags.dtls13_key_update_pending && !allow_stale_key_update)
        {
            /* 写epoch已推进后不得重放旧KeyUpdate，避免接收端二次更新密钥。 */
            position+=HTLS_DTLS_FLIGHT_RECORD_HEADER+length;
            skipped++;
            continue;
        }
        context->flags.write_encrypted=encrypted;
        if(context->flags.dtls13)
        {
            state->dtls13_write_epoch=epoch;
            if((epoch==2) && (hash_length>0) && (context->tls13_state!=NULL))
            {
                /* 握手flight可能已在应用密钥安装后重传：临时恢复握手写密钥。 */
                const uint8_t *secret=(context->htls_tls_role==HTLS_ROLE_SERVER)?context->tls13_server_hs_secret:context->tls13_client_hs_secret;
                if(htls_tls13_install_traffic_keys(context,true,secret,hash_length))
                {
                    keys_switched=true;
                }
            }
        }
        else
        {
            context->dtls_epoch=epoch;
        }
        if(!htls_record_append(context,type,fragment,length))
        {
            ok=false;
            break;
        }
        if(htls_flush(context)!=HTLS_OK)
        {
            ok=false;
            break;
        }
        if(context->flags.dtls13 && state->flags.dtls13_key_update_pending
                && (type==HTLS_CONTENT_HANDSHAKE) && (length>0)
                && (fragment[0]==HTLS_HANDSHAKE_KEY_UPDATE))
        {
            /* KeyUpdate重传后ACK匹配新的记录序号。 */
            state->dtls13_key_update_epoch=state->dtls13_last_write_epoch;
            state->dtls13_key_update_sequence=state->dtls13_last_write_sequence;
            if(state->dtls13_key_update_sequence_count<(sizeof(state->dtls13_key_update_sequences)/sizeof(state->dtls13_key_update_sequences[0])))
            {
                state->dtls13_key_update_sequences[state->dtls13_key_update_sequence_count]=state->dtls13_last_write_sequence;
                state->dtls13_key_update_sequence_count++;
            }
        }
        position+=HTLS_DTLS_FLIGHT_RECORD_HEADER+length;
        replayed++;
    }
    if(keys_switched && (hash_length>0))
    {
        (void)htls_tls13_install_traffic_keys(context,true,context->tls13_write_traffic_secret,hash_length);
    }
    context->flags.write_encrypted=saved_write_encrypted;
    context->dtls_epoch=saved_epoch;
    state->dtls13_write_epoch=saved_dtls13_epoch;
    state->flags.flight_replaying=false;
    if(ok && (replayed==0) && (skipped>0))
    {
        /* flight中仅剩已确认的KeyUpdate：清理，避免定时器反复空重放。 */
        htls_dtls_flight_reset(context);
        return true;
    }
    return ok && (replayed>0);
}

static bool htls_dtls_replay_flight(htls_context_t *context)
{
    return htls_dtls_replay_flight_internal(context,false);
}

static htls_result_t htls_dtls_retransmit_flight(htls_context_t *context)
{
    htls_dtls_state_t *state=context->dtls_state;
    if(state==NULL)
    {
        return HTLS_OK;
    }
    if(state->flags.handshake_tx_pending)
    {
        return HTLS_OK;
    }
    htls_dtls13_try_send_key_update_reply(context);
    if(!state->flags.flight_active || (state->flight_count==0))
    {
        /* 无可用flight时无需处理；溢出时仍重传已捕获部分。 */
        return HTLS_OK;
    }
    if((context->htls_tls_state==HTLS_STATE_CLOSED) || (context->htls_tls_state==HTLS_STATE_ERROR))
    {
        return HTLS_OK;
    }
    if(state->retransmit_count>=context->dtls_max_retransmit)
    {
        if(context->htls_tls_state==HTLS_STATE_CONNECTED)
        {
            /* 后握手flight达到重传上限：放弃并释放，不影响已建立连接。 */
            htls_ops_emit_timeout(context,HTLS_OPS_REASON_TIMEOUT,0);
            htls_dtls13_abandon_flight(context);
            return HTLS_OK;
        }
        htls_ops_emit_timeout(context,HTLS_OPS_REASON_TIMEOUT,HTLS_ERROR_IO);
        htls_set_error(context,HTLS_ERROR_IO);
        htls_ops_emit_handshake_failure(context,(uint32_t)HTLS_ERROR_IO);
        context->htls_tls_state=HTLS_STATE_ERROR;
        htls_net_close(&context->htls_tls_net);
        return HTLS_ERROR;
    }
    uint64_t now=htls_dtls_now_ms();
    if(now==0)
    {
        return HTLS_OK;
    }
    if((now<state->flight_sent_time)
            || ((now-state->flight_sent_time)<state->rto_ms))
    {
        return HTLS_OK;
    }
    if(!htls_dtls_replay_flight(context))
    {
        return HTLS_WANT_WRITE;
    }
    state->retransmit_count++;
    state->rto_ms*=2;
    if(state->rto_ms==0)
    {
        state->rto_ms=context->dtls_retransmit_timeout_ms;
    }
    state->flight_sent_time=now;
    return HTLS_OK;
}

htls_result_t htls_internal_dtls_check_timers(htls_context_t *context)
{
    return htls_dtls_retransmit_flight(context);
}

static void htls_dtls_retransmit_flight_now(htls_context_t *context)
{
    htls_dtls_state_t *state=context->dtls_state;
    if((state==NULL) || state->flags.handshake_tx_pending || !state->flags.flight_active || (state->flight_count==0))
    {
        return;
    }
    if(state->retransmit_count>=context->dtls_max_retransmit)
    {
        /* 已重传足够次数，避免双方互相触发无限重传。 */
        if(context->htls_tls_state==HTLS_STATE_CONNECTED)
        {
            htls_dtls13_abandon_flight(context);
        }
        return;
    }
    if(!htls_dtls_replay_flight(context))
    {
        return;
    }
    state->retransmit_count++;
    state->flight_sent_time=htls_dtls_now_ms();
}

static void htls_dtls_cookie_compute(htls_context_t *context,const uint8_t *client_random,uint8_t *output,size_t *output_length)
{
    *output_length=0;
    if((context->dtls_cookie_secret==NULL) || (context->dtls_cookie_secret_length==0))
    {
        return;
    }
    uint8_t hash[32];
    if(!htls_hmac_sha256(context->dtls_cookie_secret,context->dtls_cookie_secret_length,
                         client_random,32,
                         context->htls_tls_net.peer_address,context->htls_tls_net.peer_address_length,
                         hash))
    {
        return;
    }
    memcpy(output,hash,sizeof(hash));
    *output_length=sizeof(hash);
}

static bool htls_dtls_replay_window_check(uint16_t epoch,uint64_t sequence,size_t window,bool commit,
                                          uint16_t *window_epoch,uint64_t *window_highest,uint64_t *window_bitmap)
{
    if((window==0) || (window>64))
    {
        return false;
    }
    if(epoch>*window_epoch)
    {
        if(commit)
        {
            *window_epoch=epoch;
            *window_highest=sequence;
            *window_bitmap=1;
        }
        return true;
    }
    if(epoch<*window_epoch)
    {
        return false;
    }
    if(sequence>*window_highest)
    {
        if(commit)
        {
            uint64_t difference=sequence-*window_highest;
            if(difference>=64)
            {
                *window_bitmap=0;
            }
            else
            {
                *window_bitmap <<= difference;
            }
            *window_bitmap|=1;
            *window_highest=sequence;
        }
        return true;
    }
    uint64_t difference=*window_highest-sequence;
    if(difference>=window)
    {
        return false;
    }
    uint64_t bit=((uint64_t)1)<<difference;
    if(*window_bitmap & bit)
    {
        return false;
    }
    if(commit)
    {
        *window_bitmap|=bit;
    }
    return true;
}

static bool htls_dtls_replay_check_ex(htls_context_t *context,uint16_t epoch,uint64_t sequence,bool commit)
{
    htls_dtls_state_t *state=context->dtls_state;
    if(state==NULL)
    {
        return true;
    }
    return htls_dtls_replay_window_check(epoch,sequence,context->dtls_anti_replay_window,commit,
                                         &state->replay_epoch,&state->replay_highest,&state->replay_bitmap);
}

static bool htls_dtls13_old_replay_check(htls_context_t *context,uint64_t sequence,bool commit)
{
    htls_dtls_state_t *state=context->dtls_state;
    if((state==NULL) || !state->flags.dtls13_old_read_valid)
    {
        return false;
    }
    return htls_dtls_replay_window_check(state->dtls13_old_read_epoch,sequence,
                                         context->dtls_anti_replay_window,commit,
                                         &state->dtls13_old_read_epoch,
                                         &state->dtls13_old_replay_highest,
                                         &state->dtls13_old_replay_bitmap);
}

static bool htls_dtls_replay_check(htls_context_t *context,uint16_t epoch,uint64_t sequence)
{
    return htls_dtls_replay_check_ex(context,epoch,sequence,true);
}

static htls_result_t htls_flush(htls_context_t *context)
{
    while(context->tx_offset < context->tx_length)
    {
        size_t remaining=context->tx_length-context->tx_offset;
        int written=htls_net_write(&context->htls_tls_net,context->tx_buffer+context->tx_offset,remaining);
        if(written < 0)
        {
            htls_set_error(context,HTLS_ERROR_IO);
            context->htls_tls_state=HTLS_STATE_ERROR;
            htls_net_close(&context->htls_tls_net);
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

static uint8_t htls_quic_handshake_level(const htls_context_t *context,uint8_t type)
{
    if((type==HTLS_HANDSHAKE_CLIENT_HELLO) || (type==HTLS_HANDSHAKE_SERVER_HELLO))
    {
        return 0;
    }
    if((context->htls_tls_state==HTLS_STATE_CONNECTED) || (type==HTLS_HANDSHAKE_NEW_SESSION_TICKET)
            || (type==HTLS_HANDSHAKE_KEY_UPDATE))
    {
        return 3;
    }
    return 2;
}

static size_t htls_dtls_handshake_max_fragment(const htls_context_t *context)
{
    size_t max_datagram=context->dtls_max_datagram_size;
    if(max_datagram==0)
    {
        max_datagram=1200;
    }
    size_t overhead=HTLS_DTLS_RECORD_HEADER_LENGTH+HTLS_DTLS_HANDSHAKE_HEADER_LENGTH+64;
    size_t max_fragment=(max_datagram>overhead)?(max_datagram-overhead):1;
    if(max_fragment>HTLS_DTLS_FLIGHT_DATAGRAM_SIZE)
    {
        max_fragment=HTLS_DTLS_FLIGHT_DATAGRAM_SIZE;
    }
    if(max_fragment>0xFFFFFF)
    {
        max_fragment=0xFFFFFF;
    }
    return max_fragment;
}

static bool htls_dtls_send_handshake_fragment(htls_context_t *context,uint8_t type,const uint8_t *body,uint32_t body_length,uint16_t message_seq,uint32_t offset,uint32_t *next_offset)
{
    size_t max_fragment=htls_dtls_handshake_max_fragment(context);
    size_t chunk=(size_t)(body_length-offset);
    if(chunk>max_fragment)
    {
        chunk=max_fragment;
    }
    uint8_t fragment_buffer[HTLS_DTLS_HANDSHAKE_HEADER_LENGTH+HTLS_DTLS_FLIGHT_DATAGRAM_SIZE];
    htls_dtls_handshake_header_t handshake_header;
    memset(&handshake_header,0,sizeof(handshake_header));
    handshake_header.type=type;
    handshake_header.length=body_length;
    handshake_header.message_seq=message_seq;
    handshake_header.fragment_offset=offset;
    handshake_header.fragment_length=(uint32_t)chunk;
    size_t header_length=0;
    if(!htls_dtls_handshake_header_build(fragment_buffer,HTLS_DTLS_HANDSHAKE_HEADER_LENGTH,&handshake_header,&header_length))
    {
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return false;
    }
    if(chunk>0)
    {
        memcpy(fragment_buffer+header_length,body+offset,chunk);
    }
    if(!htls_record_append(context,HTLS_CONTENT_HANDSHAKE,fragment_buffer,header_length+chunk))
    {
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return false;
    }
    if(next_offset!=NULL)
    {
        *next_offset=offset+(uint32_t)chunk;
    }
    return true;
}

static htls_result_t h_htls_dtls_resume_handshake_send(htls_context_t *context)
{
    if((context==NULL) || !context->flags.dtls)
    {
        return HTLS_OK;
    }
    htls_dtls_state_t *state=context->dtls_state;
    if((state==NULL) || !state->flags.handshake_tx_pending)
    {
        return HTLS_OK;
    }
    htls_result_t result=htls_flush(context);
    if(result!=HTLS_OK)
    {
        return result;
    }
    bool saved_write_encrypted=context->flags.write_encrypted;
    uint16_t saved_dtls_epoch=context->dtls_epoch;
    uint16_t saved_dtls13_epoch=(state!=NULL)?state->dtls13_write_epoch:0;
    context->flags.write_encrypted=state->flags.handshake_tx_encrypted?true:false;
    if(context->flags.dtls13)
    {
        state->dtls13_write_epoch=state->handshake_tx_epoch;
    }
    else
    {
        context->dtls_epoch=state->handshake_tx_epoch;
    }
    result=HTLS_OK;
    while(state->handshake_tx_offset < state->handshake_tx_body_length)
    {
        uint32_t next_offset=state->handshake_tx_offset;
        if(!htls_dtls_send_handshake_fragment(context,state->handshake_tx_type,
                                              state->handshake_tx_buffer,
                                              state->handshake_tx_body_length,
                                              state->handshake_tx_message_seq,
                                              state->handshake_tx_offset,
                                              &next_offset))
        {
            result=HTLS_ERROR;
            break;
        }
        state->handshake_tx_offset=next_offset;
        result=htls_flush(context);
        if(result!=HTLS_OK)
        {
            break;
        }
    }
    context->flags.write_encrypted=saved_write_encrypted;
    if(context->flags.dtls13)
    {
        state->dtls13_write_epoch=saved_dtls13_epoch;
    }
    else
    {
        context->dtls_epoch=saved_dtls_epoch;
    }
    if((result==HTLS_ERROR) || (state->handshake_tx_offset>=state->handshake_tx_body_length))
    {
        if(result!=HTLS_ERROR)
        {
            state->flight_sent_time=htls_dtls_now_ms();
        }
        state->flags.handshake_tx_pending=false;
        state->flags.handshake_tx_encrypted=false;
        state->handshake_tx_body_length=0;
        state->handshake_tx_offset=0;
        state->handshake_tx_message_seq=0;
        state->handshake_tx_epoch=0;
        state->handshake_tx_type=0;
    }
    return result;
}

static htls_result_t htls_send_handshake_internal(htls_context_t *context,uint8_t type,const uint8_t *body,size_t body_length,bool update_transcript)
{
    if(context->flags.dtls)
    {
        htls_result_t pending_result=h_htls_dtls_resume_handshake_send(context);
        if(pending_result!=HTLS_OK)
        {
            return pending_result;
        }
    }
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
    uint16_t dtls_message_seq=0;
    if(context->flags.dtls)
    {
        if((body_length+HTLS_DTLS_HANDSHAKE_HEADER_LENGTH)>context->message_capacity)
        {
            htls_set_error(context,HTLS_ERROR_HANDSHAKE_TOO_LARGE);
            return HTLS_ERROR;
        }
        dtls_message_seq=context->dtls_write_message_seq++;
        if(update_transcript)
        {
            if(context->flags.dtls13)
            {
                /* DTLS1.3 transcript只包含TLS1.3格式握手消息。 */
                if(!htls_transcript_update(context,message,total))
                {
                    htls_set_error(context,HTLS_ERROR_INTERNAL);
                    return HTLS_ERROR;
                }
            }
            else
            {
                uint8_t transcript_header[HTLS_DTLS_HANDSHAKE_HEADER_LENGTH];
                htls_dtls_handshake_header_t handshake_header;
                memset(&handshake_header,0,sizeof(handshake_header));
                handshake_header.type=type;
                handshake_header.length=(uint32_t)body_length;
                handshake_header.message_seq=dtls_message_seq;
                handshake_header.fragment_offset=0;
                handshake_header.fragment_length=(uint32_t)body_length;
                size_t transcript_header_length=0;
                if(!htls_dtls_handshake_header_build(transcript_header,sizeof(transcript_header),&handshake_header,&transcript_header_length)
                        || !htls_transcript_update(context,transcript_header,transcript_header_length)
                        || !htls_transcript_update(context,message+4,body_length))
                {
                    htls_set_error(context,HTLS_ERROR_INTERNAL);
                    return HTLS_ERROR;
                }
            }
        }
    }
    else if(update_transcript && !htls_transcript_update(context,message,total))
    {
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return HTLS_ERROR;
    }
    htls_ops_metric_add(context,HTLS_OPS_METRIC_MESSAGES_SENT,1);
    if(context->flags.quic)
    {
        if(context->quic_crypto_write==NULL)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return HTLS_ERROR;
        }
        uint8_t level=htls_quic_handshake_level(context,type);
        if(!context->quic_crypto_write(context,level,message,total))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return HTLS_ERROR;
        }
        if(type==HTLS_HANDSHAKE_KEY_UPDATE)
        {
            htls_ops_emit_key_update(context,false,(body_length>0)&&(body[0]==1));
        }
        return HTLS_OK;
    }
    if(context->flags.dtls)
    {
        htls_dtls_state_t *state=context->dtls_state;
        if(state==NULL)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return HTLS_ERROR;
        }
        uint16_t message_epoch=context->dtls_epoch;
        if(context->flags.dtls13)
        {
            message_epoch=state->dtls13_write_epoch;
        }
        bool message_encrypted=context->flags.write_encrypted;
        uint32_t offset=0;
        do
        {
            uint32_t next_offset=offset;
            if(!htls_dtls_send_handshake_fragment(context,type,message+4,(uint32_t)body_length,dtls_message_seq,offset,&next_offset))
            {
                return HTLS_ERROR;
            }
            offset=next_offset;
            htls_result_t flush_result=htls_flush(context);
            if(flush_result!=HTLS_OK)
            {
                if((flush_result==HTLS_WANT_WRITE) && (offset<(uint32_t)body_length))
                {
                    if(body_length>state->handshake_tx_capacity)
                    {
                        htls_set_error(context,HTLS_ERROR_HANDSHAKE_TOO_LARGE);
                        return HTLS_ERROR;
                    }
                    memcpy(state->handshake_tx_buffer,message+4,body_length);
                    state->handshake_tx_body_length=(uint32_t)body_length;
                    state->handshake_tx_offset=offset;
                    state->handshake_tx_message_seq=dtls_message_seq;
                    state->handshake_tx_epoch=message_epoch;
                    state->handshake_tx_type=type;
                    state->flags.handshake_tx_encrypted=message_encrypted?1:0;
                    state->flags.handshake_tx_pending=true;
                }
                if((type==HTLS_HANDSHAKE_KEY_UPDATE) && (flush_result!=HTLS_ERROR))
                {
                    htls_ops_emit_key_update(context,false,(body_length>0)&&(body[0]==1));
                }
                return flush_result;
            }
        }
        while(offset<(uint32_t)body_length);
        if(type==HTLS_HANDSHAKE_KEY_UPDATE)
        {
            htls_ops_emit_key_update(context,false,(body_length>0)&&(body[0]==1));
        }
        return HTLS_OK;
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
    htls_result_t result=htls_flush(context);
    if((type==HTLS_HANDSHAKE_KEY_UPDATE) && (result!=HTLS_ERROR))
    {
        htls_ops_emit_key_update(context,false,(body_length>0)&&(body[0]==1));
    }
    return result;
}

static htls_result_t htls_send_handshake(htls_context_t *context,uint8_t type,const uint8_t *body,size_t body_length)
{
    return htls_send_handshake_internal(context,type,body,body_length,true);
}

static htls_result_t htls_send_post_handshake(htls_context_t *context,uint8_t type,const uint8_t *body,size_t body_length)
{
    return htls_send_handshake_internal(context,type,body,body_length,false);
}

static htls_result_t htls_dtls13_send_key_update(htls_context_t *context,bool request_update)
{
    htls_dtls_state_t *state=(context!=NULL)?context->dtls_state:NULL;
    if((state==NULL) || !context->flags.dtls13
            || (context->htls_tls_state!=HTLS_STATE_CONNECTED)
            || state->flags.dtls13_key_update_pending)
    {
        return HTLS_ERROR;
    }
    uint8_t body=request_update?1:0;
    htls_result_t result=htls_send_post_handshake(context,HTLS_HANDSHAKE_KEY_UPDATE,&body,1);
    if(result==HTLS_ERROR)
    {
        return HTLS_ERROR;
    }
    /* 发送时不切换写密钥：收到ACK后才推进generation，与接收端保持一致。 */
    state->flags.dtls13_key_update_pending=true;
    state->flags.dtls13_key_update_ack_received=false;
    state->dtls13_key_update_epoch=state->dtls13_last_write_epoch;
    state->dtls13_key_update_sequence=state->dtls13_last_write_sequence;
    state->dtls13_key_update_sequence_count=1;
    state->dtls13_key_update_sequences[0]=state->dtls13_last_write_sequence;
    return result;
}

static void htls_dtls13_try_send_key_update_reply(htls_context_t *context)
{
    htls_dtls_state_t *state=(context!=NULL)?context->dtls_state:NULL;
    if((state==NULL) || !state->flags.dtls13_key_update_reply_pending
            || state->flags.dtls13_key_update_pending)
    {
        return;
    }
    state->flags.dtls13_key_update_reply_pending=false;
    if(htls_dtls13_send_key_update(context,false)==HTLS_ERROR)
    {
        /* 发送失败时保留待回复标记，由后续定时器/ACK处理重试。 */
        state->flags.dtls13_key_update_reply_pending=true;
    }
}

static htls_result_t htls_send_compat_change_cipher_spec(htls_context_t *context)
{
    if(context->flags.dtls13 || context->flags.quic)
    {
        /* DTLS1.3/QUIC不使用ChangeCipherSpec兼容模式。 */
        return HTLS_OK;
    }
    uint8_t value=1;
    if(!htls_record_append(context,HTLS_CONTENT_CHANGE_CIPHER_SPEC,&value,1))
    {
        return HTLS_ERROR;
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
    if(context->flags.renegotiating && !context->flags.dtls)
    {
        /* CCS本身使用旧密钥；发送后切换到新写密钥。 */
        htls_renegotiation_switch_write(context);
    }
    else
    {
        context->write_sequence=0;
    }
    context->flags.write_encrypted=true;
    context->flags.sent_change_cipher_spec=true;
    if(context->flags.dtls)
    {
        context->dtls_epoch++;
        context->dtls_write_sequence=0;
    }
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
    case HTLS_ERROR_ILLEGAL_PARAMETER:
        return 47; /* illegal_parameter */
    case HTLS_ERROR_UNSUPPORTED:
    case HTLS_ERROR_NO_CIPHER:
        return 40; /* handshake_failure */
    case HTLS_ERROR_UNSUPPORTED_CERTIFICATE:
    case HTLS_ERROR_WRONG_CERTIFICATE_TYPE:
        return 43; /* unsupported_certificate */
    case HTLS_ERROR_CERTIFICATE_REQUIRED:
        return 116; /* certificate_required */
    case HTLS_ERROR_PROTOCOL:
        return 10; /* unexpected_message */
    case HTLS_ERROR_PROTOCOL_VERSION:
        return 70; /* protocol_version */
    case HTLS_ERROR_INSUFFICIENT_SECURITY:
        return 71; /* insufficient_security */
    case HTLS_ERROR_NO_APPLICATION_PROTOCOL:
        return 120; /* no_application_protocol */
    case HTLS_ERROR_ECH_REJECTED:
        return 121; /* ech_required */
    case HTLS_ERROR_MISSING_EXTENSION:
        return 109; /* missing_extension */
    case HTLS_ERROR_UNSUPPORTED_EXTENSION:
        return 110; /* unsupported_extension */
    case HTLS_ERROR_UNKNOWN_PSK_IDENTITY:
        return 115; /* unknown_psk_identity */
    case HTLS_ERROR_HSM:
    case HTLS_ERROR_HSM_PENDING:
    case HTLS_ERROR_ALERT_RECEIVED:
    default:
        break;
    }
    if(error==HTLS_ERROR_ALERT_RECEIVED)
    {
        return 0;
    }
    return 80; /* internal_error */
}

static bool htls_alert_record_append(htls_context_t *context,uint8_t level,uint8_t description)
{
    uint8_t alert[2]= {level,description};
#if HTLS_ENABLE_INTERNAL_TEST_API
    context->last_alert_level=level;
    context->last_alert_description=description;
    context->last_alert_valid=true;
#endif
    if(!htls_record_append(context,HTLS_CONTENT_ALERT,alert,sizeof(alert)))
    {
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return false;
    }
    htls_ops_emit_alert_sent(context,level,description);
    return true;
}

static htls_result_t htls_send_alert(htls_context_t *context,uint8_t level,uint8_t description)
{
    if(context->flags.quic)
    {
        return HTLS_OK;
    }
    if(!htls_alert_record_append(context,level,description))
    {
        return HTLS_ERROR;
    }
    return htls_flush(context);
}

static bool htls_fatal_alert_wire_description(const htls_context_t *context,uint8_t alert,uint8_t *description)
{
    if((context==NULL) || (description==NULL))
    {
        return false;
    }
    switch(alert)
    {
    case 10: /* unexpected_message */
    case 20: /* bad_record_mac */
    case 21: /* decryption_failed */
    case 22: /* record_overflow */
    case 30: /* decompression_failure */
    case 40: /* handshake_failure */
    case 42: /* bad_certificate */
    case 43: /* unsupported_certificate */
    case 44: /* certificate_revoked */
    case 45: /* certificate_expired */
    case 46: /* certificate_unknown */
    case 47: /* illegal_parameter */
    case 48: /* unknown_ca */
    case 49: /* access_denied */
    case 50: /* decode_error */
    case 51: /* decrypt_error */
    case 60: /* export_restriction */
    case 70: /* protocol_version */
    case 71: /* insufficient_security */
    case 80: /* internal_error */
    case 86: /* inappropriate_fallback */
    case 100: /* no_renegotiation */
    case 110: /* unsupported_extension */
    case 111: /* certificate_unobtainable */
    case 112: /* unrecognized_name */
    case 113: /* bad_certificate_status_response */
    case 114: /* bad_certificate_hash_value */
    case 115: /* unknown_psk_identity */
    case 120: /* no_application_protocol */
    case 121: /* ech_required */
        *description=alert;
        return true;
    case 109: /* missing_extension */
    case 116: /* certificate_required */
        if(context->flags.tls13 || context->flags.dtls13
                || (context->negotiated_version>=HTLS_VERSION_TLS13)
                || (!context->flags.dtls && (context->min_version>=HTLS_VERSION_TLS13)))
        {
            *description=alert;
        }
        else
        {
            /* TLS1.2及更早版本不支持这两个描述，映射为handshake_failure。 */
            *description=40;
        }
        return true;
    default:
        /* close_notify、user_canceled及未知描述不是可主动发送的fatal告警。 */
        return false;
    }
}

static htls_result_t htls_fatal_alert_dispatch(htls_context_t *context)
{
    if(context==NULL)
    {
        return HTLS_ERROR;
    }
    if(!context->flags.fatal_alert_queued)
    {
        if(context->tx_length > context->tx_offset)
        {
            /* 先写完此前未完成的记录，再排队fatal告警。 */
            htls_result_t flush_result=htls_flush(context);
            if(flush_result!=HTLS_OK)
            {
                return flush_result;
            }
        }
        if(!htls_alert_record_append(context,2,(uint8_t)context->flags.fatal_alert_description))
        {
            return HTLS_ERROR;
        }
        context->flags.fatal_alert_queued=true;
    }
    htls_result_t result=htls_flush(context);
    if(result!=HTLS_WANT_WRITE)
    {
        context->flags.fatal_alert_queued=false;
    }
    return result;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_send_alert(htls_context_t *context,uint8_t level,uint8_t description,const uint8_t *extra,size_t extra_length)
{
    if((context==NULL) || ((extra==NULL) && (extra_length>0)) || (extra_length>16))
    {
        return false;
    }
    uint8_t alert[2+16];
    alert[0]=level;
    alert[1]=description;
    if(extra_length>0)
    {
        memcpy(alert+2,extra,extra_length);
    }
    if(!htls_record_append(context,HTLS_CONTENT_ALERT,alert,2+extra_length))
    {
        return false;
    }
    return htls_flush(context)==HTLS_OK;
}
#endif

static void htls_try_send_fatal_alert(htls_context_t *context)
{
    if((context==NULL) || context->flags.alert_sent || context->flags.peer_fatal_alert)
    {
        return;
    }
    /*
     * 记录层AEAD/CBC校验失败必须发送bad_record_mac(20)；
     * 握手密码校验（如Finished）失败仍按decrypt_error(51)映射。
     */
    uint8_t description=context->flags.record_bad_mac?20:htls_alert_from_error(context->htls_tls_error);
    if(description==0)
    {
        return;
    }
    context->flags.alert_sent=true;
    context->flags.app_fatal_alert=false;
    context->flags.fatal_alert_queued=false;
    context->flags.fatal_alert_description=description;
    if(context->flags.quic)
    {
        return;
    }
    htls_session_cache_invalidate_context(context);
    htls_dtls_stop_timer(context);
    if(context->htls_tls_state!=HTLS_STATE_CLOSED)
    {
        context->htls_tls_state=HTLS_STATE_ERROR;
    }
    (void)htls_fatal_alert_dispatch(context);
    htls_ops_emit_connection_close(context,HTLS_OPS_REASON_FATAL_ALERT,description);
}


static void htls_dtls_reassembly_add(htls_dtls_state_t *state,uint32_t offset,uint32_t length)
{
    if((state==NULL) || (length==0))
    {
        return;
    }
    uint32_t begin=offset;
    uint32_t end=offset+length;
    size_t i=0;
    while((i<state->reassembly_interval_count)
            && ((state->reassembly_intervals[i].htls_dtls_offset+state->reassembly_intervals[i].htls_dtls_length)<begin))
    {
        i++;
    }
    size_t j=i;
    while((j<state->reassembly_interval_count)
            && (state->reassembly_intervals[j].htls_dtls_offset<=end))
    {
        uint32_t interval_begin=state->reassembly_intervals[j].htls_dtls_offset;
        uint32_t interval_end=interval_begin+state->reassembly_intervals[j].htls_dtls_length;
        if(interval_begin<begin)
        {
            begin=interval_begin;
        }
        if(interval_end>end)
        {
            end=interval_end;
        }
        j++;
    }
    size_t old_count=state->reassembly_interval_count;
    if(j==i)
    {
        if(old_count>=HTLS_DTLS_REASSEMBLY_INTERVALS)
        {
            return;
        }
        memmove(&state->reassembly_intervals[i+1],&state->reassembly_intervals[i],
                (old_count-i)*sizeof(htls_dtls_interval_t));
        state->reassembly_intervals[i].htls_dtls_offset=begin;
        state->reassembly_intervals[i].htls_dtls_length=end-begin;
        state->reassembly_interval_count=old_count+1;
        return;
    }
    state->reassembly_intervals[i].htls_dtls_offset=begin;
    state->reassembly_intervals[i].htls_dtls_length=end-begin;
    memmove(&state->reassembly_intervals[i+1],&state->reassembly_intervals[j],
            (old_count-j)*sizeof(htls_dtls_interval_t));
    state->reassembly_interval_count=i+1+(old_count-j);
}

static int htls_process_record(htls_context_t *context,uint8_t type,uint16_t version,uint16_t record_epoch,const uint8_t *payload,size_t payload_length)
{
    const uint8_t *data=payload;
    size_t data_length=payload_length;
    bool predecrypted=context->flags.dtls_inner;
    context->flags.dtls_inner=false;

    if(context->flags.tls13)
    {
        if(type==HTLS_CONTENT_CHANGE_CIPHER_SPEC)
        {
            /* TLS 1.3兼容模式下的哑CCS,忽略。 */
            context->flags.tls13_client_ccs_seen=true;
            return 0;
        }
        if((context->htls_tls_role==HTLS_ROLE_SERVER)
                && !predecrypted
                && context->flags.tls13_early_data_offered && (context->tls13_max_early_data>0)
                && !context->flags.tls13_early_data_ended
                && (context->htls_tls_state!=HTLS_STATE_CONNECTED) && (type==HTLS_CONTENT_APPLICATION_DATA)
                && (context->tls13_state!=NULL) && context->tls13_state->early_flags.initialized
                && (context->tls13_state->early_data_buffer!=NULL))
        {
            size_t base=context->flags.tls13_early_data_accepted?context->tls13_state->early_data_length:0;
            size_t remaining=context->tls13_state->early_data_capacity-base;
            size_t early_length=0;
            uint8_t early_inner_type=0;
            if((remaining>0)
                    && htls_tls13_early_unprotect(context,type,version,payload,payload_length,
                                                  &early_inner_type,
                                                  context->tls13_state->early_data_buffer+base,
                                                  remaining,&early_length))
            {
                if(early_inner_type==HTLS_CONTENT_APPLICATION_DATA)
                {
                    if(context->flags.tls13_early_data_accepted)
                    {
                        context->tls13_state->early_data_length+=early_length;
                    }
                    return 0;
                }
                if(early_inner_type==HTLS_CONTENT_HANDSHAKE)
                {
                    if((context->handshake_length+early_length)>context->handshake_capacity)
                    {
                        return htls_protocol_fail(context,HTLS_ERROR_DECODE);
                    }
                    memcpy(context->handshake_buffer+context->handshake_length,
                           context->tls13_state->early_data_buffer+base,early_length);
                    context->handshake_length+=early_length;
                    return 0;
                }
                return htls_protocol_fail(context,HTLS_ERROR_PROTOCOL);
            }
        }
        if((context->htls_tls_role==HTLS_ROLE_SERVER)
                && !predecrypted
                && ((context->flags.tls13_early_data_offered && !context->flags.tls13_early_data_accepted)
                    || ((context->tls13_state!=NULL) && context->tls13_state->ech_reject_early_skip))
                && !context->flags.tls13_client_ccs_seen
                && (context->htls_tls_state!=HTLS_STATE_CONNECTED)
                && (type==HTLS_CONTENT_APPLICATION_DATA))
        {
            /* 无法解密的0-RTT记录：在客户端CCS前跳过。 */
            return 0;
        }
        if(context->flags.read_encrypted && !predecrypted)
        {
            if(context->flags.dtls13 && (record_epoch==0) && (type==HTLS_CONTENT_HANDSHAKE))
            {
                /* RFC 9147：epoch 0明文握手重传按明文处理，不交给应用数据密钥解密。 */
                predecrypted=true;
            }
            else
            {
                uint8_t inner_type=0;
                if(!htls_tls13_record_unprotect(context,type,version,payload,payload_length,&inner_type,&data,&data_length))
                {
                    if(!context->flags.dtls13)
                    {
                        context->flags.record_bad_mac=true;
                    }
                    return -1;
                }
                type=inner_type;
            }
        }
    }
    else
    {
        if(type==HTLS_CONTENT_CHANGE_CIPHER_SPEC)
        {
            if(!context->flags.dtls && context->flags.renegotiating && context->flags.read_encrypted)
            {
                /* 重协商：CCS使用旧读密钥加密，解密校验后切换到新读密钥。 */
                const uint8_t *plain=NULL;
                size_t plain_length=0;
                if(!htls_record_unprotect(context,type,version,payload,payload_length,&plain,&plain_length))
                {
                    if(!context->flags.dtls)
                    {
                        context->flags.record_bad_mac=true;
                    }
                    return -1;
                }
                if((plain_length!=1) || (plain[0]!=1))
                {
                    return htls_protocol_fail(context,HTLS_ERROR_PROTOCOL);
                }
                htls_renegotiation_switch_read(context);
                context->flags.read_encrypted=true;
                context->flags.peer_change_cipher_spec=true;
                return 0;
            }
            if((payload_length!=1) || (payload[0]!=1))
            {
                return htls_protocol_fail(context,HTLS_ERROR_PROTOCOL);
            }
            if(context->flags.dtls)
            {
                /* RFC 6347 4.1：CCS必须使用当前epoch，不得从线上头推导读epoch。 */
                if(record_epoch!=context->dtls_read_epoch)
                {
                    return 0;
                }
                if(context->flags.read_encrypted)
                {
                    /* 重传的CCS：忽略，不重复递增epoch。 */
                    return 0;
                }
                bool expected=!context->flags.dtls13
                              && ((context->htls_tls_role==HTLS_ROLE_CLIENT)
                                  ?((context->htls_tls_state==HTLS_STATE_CLIENT_WAIT_CHANGE_CIPHER_SPEC)
                                    || (context->htls_tls_state==HTLS_STATE_CLIENT_RESUME_WAIT_CHANGE_CIPHER_SPEC))
                                  :((context->htls_tls_state==HTLS_STATE_SERVER_WAIT_CHANGE_CIPHER_SPEC)
                                    || (context->htls_tls_state==HTLS_STATE_SERVER_RESUME_WAIT_CHANGE_CIPHER_SPEC)));
                if(!expected)
                {
                    /* 非预期握手状态下的CCS：静默丢弃，不改变读状态。 */
                    return 0;
                }
            }
            else
            {
                if(context->flags.read_encrypted)
                {
                    /* 不支持重协商。 */
                    return htls_protocol_fail(context,HTLS_ERROR_PROTOCOL);
                }
                bool expected=(context->htls_tls_role==HTLS_ROLE_CLIENT)
                              ?((context->htls_tls_state==HTLS_STATE_CLIENT_WAIT_CHANGE_CIPHER_SPEC)
                                || (context->htls_tls_state==HTLS_STATE_CLIENT_RESUME_WAIT_CHANGE_CIPHER_SPEC))
                              :((context->htls_tls_state==HTLS_STATE_SERVER_WAIT_CHANGE_CIPHER_SPEC)
                                || (context->htls_tls_state==HTLS_STATE_SERVER_RESUME_WAIT_CHANGE_CIPHER_SPEC));
                if(!expected)
                {
                    /* 非预期状态下的CCS：忽略，不切换加密状态。 */
                    return 0;
                }
            }
            context->flags.read_encrypted=true;
            context->read_sequence=0;
            if(context->flags.dtls)
            {
                context->dtls_read_epoch=(uint16_t)(context->dtls_read_epoch+1);
            }
            context->flags.peer_change_cipher_spec=true;
            return 0;
        }

        if(!htls_record_unprotect(context,type,version,payload,payload_length,&data,&data_length))
        {
            if(!context->flags.dtls)
            {
                context->flags.record_bad_mac=true;
            }
            return -1;
        }
    }
    if(data_length > context->max_record_size)
    {
        return htls_protocol_fail(context,HTLS_ERROR_RECORD_TOO_LARGE);
    }
    htls_ops_metric_add(context,HTLS_OPS_METRIC_RECORDS_RECEIVED,1);
    htls_ops_metric_add(context,HTLS_OPS_METRIC_BYTES_RECEIVED,(uint64_t)data_length);

    if(context->htls_tls_config.msg_callback!=NULL)
    {
        context->htls_tls_config.msg_callback(context->htls_tls_config.msg_usr,false,type,data,data_length);
    }

    if(type==HTLS_CONTENT_ALERT)
    {
        if(data_length!=2)
        {
            return htls_protocol_fail(context,HTLS_ERROR_DECODE);
        }
        uint8_t level=data[0];
        uint8_t description=data[1];
        htls_ops_emit_alert_received(context,level,description);
        if(description==0)
        {
            context->flags.closed=true;
            context->htls_tls_state=HTLS_STATE_CLOSED;
            htls_net_close(&context->htls_tls_net);
            htls_ops_emit_connection_close(context,HTLS_OPS_REASON_PEER,0);
            return 0;
        }
        if(level==1)
        {
            if((context->flags.tls13 || context->flags.dtls13) && (description!=90))
            {
                /* RFC 8446 6：仅close_notify与user_canceled可作为警告忽略。 */
                context->flags.peer_fatal_alert=true;
                context->htls_tls_state=HTLS_STATE_ERROR;
                htls_ops_emit_connection_close(context,HTLS_OPS_REASON_PEER,description);
                return htls_protocol_fail(context,HTLS_ERROR_ALERT_RECEIVED);
            }
            /* warning级别告警不终止连接，user_canceled按RFC 8446忽略。 */
            if(context->ignored_warning_alerts>=HTLS_MAX_IGNORED_WARNING_ALERTS)
            {
                /* 过多被忽略的warning告警视为协议滥用。 */
                context->htls_tls_state=HTLS_STATE_ERROR;
                htls_ops_emit_connection_close(context,HTLS_OPS_REASON_PEER,description);
                return htls_protocol_fail(context,HTLS_ERROR_PROTOCOL);
            }
            context->ignored_warning_alerts++;
            if((description==100) && context->flags.renegotiating
                    && !context->flags.tls13 && !context->flags.dtls)
            {
                /* 对端拒绝重协商：中止重协商并恢复已建立连接。 */
                htls_renegotiation_free(context);
                context->flags.renegotiating=false;
                context->flags.reneg_read_switched=false;
                context->flags.reneg_write_switched=false;
                context->flags.sent_change_cipher_spec=false;
                context->flags.peer_change_cipher_spec=false;
                context->handshake_length=0;
                context->application_offset=0;
                context->application_length=0;
                context->htls_tls_state=HTLS_STATE_CONNECTED;
            }
            return 0;
        }
        if(level!=2)
        {
            return htls_protocol_fail(context,HTLS_ERROR_DECODE);
        }
        context->flags.peer_fatal_alert=true;
        context->htls_tls_state=HTLS_STATE_ERROR;
        htls_ops_emit_connection_close(context,HTLS_OPS_REASON_PEER,description);
        return htls_protocol_fail(context,HTLS_ERROR_ALERT_RECEIVED);
    }

    if(type==HTLS_CONTENT_HANDSHAKE)
    {
        if(context->flags.dtls && !(context->flags.dtls13 && (context->htls_tls_state==HTLS_STATE_CONNECTED)))
        {
            if(context->htls_tls_state==HTLS_STATE_CONNECTED)
            {
                if((data_length>=HTLS_DTLS_HANDSHAKE_HEADER_LENGTH) && (context->dtls_state!=NULL))
                {
                    htls_dtls_handshake_header_t handshake_header;
                    if(htls_dtls_handshake_header_parse(data,data_length,&handshake_header)
                            && (handshake_header.message_seq!=context->dtls_read_message_seq))
                    {
                        /* 对端重传旧flight：重发本端最后一个flight（如Finished）。 */
                        htls_dtls_retransmit_flight_now(context);
                    }
                }
                return 0;
            }
            htls_dtls_state_t *dtls_state=context->dtls_state;
            if(dtls_state==NULL)
            {
                return htls_protocol_fail(context,HTLS_ERROR_INTERNAL);
            }
            size_t offset=0;
            while((offset+HTLS_DTLS_HANDSHAKE_HEADER_LENGTH)<=data_length)
            {
                htls_dtls_handshake_header_t handshake_header;
                if(!htls_dtls_handshake_header_parse(data+offset,data_length-offset,&handshake_header))
                {
                    return htls_protocol_fail(context,HTLS_ERROR_DECODE);
                }
                size_t fragment_end=offset+HTLS_DTLS_HANDSHAKE_HEADER_LENGTH+handshake_header.fragment_length;
                if(fragment_end>data_length)
                {
                    return htls_protocol_fail(context,HTLS_ERROR_DECODE);
                }
                if(handshake_header.message_seq!=context->dtls_read_message_seq)
                {
                    /* 重复或乱序消息：忽略，由对端重传恢复。 */
                    if(context->flags.dtls13
                            && (handshake_header.message_seq>context->dtls_read_message_seq))
                    {
                        /* 丢弃的乱序记录不得ACK，否则发送端会跳过重传。 */
                        context->flags.dtls13_skip_ack=true;
                    }
                    offset=fragment_end;
                    continue;
                }
                if(!dtls_state->flags.reassembly_active)
                {
                    dtls_state->flags.reassembly_active=true;
                    dtls_state->reassembly_message_seq=handshake_header.message_seq;
                    dtls_state->reassembly_length=handshake_header.length;
                    dtls_state->reassembly_type=handshake_header.type;
                    dtls_state->reassembly_interval_count=0;
                }
                else if((dtls_state->reassembly_message_seq!=handshake_header.message_seq)
                        || (dtls_state->reassembly_length!=handshake_header.length)
                        || (dtls_state->reassembly_type!=handshake_header.type))
                {
                    return htls_protocol_fail(context,HTLS_ERROR_DECODE);
                }
                size_t transcript_header_length=context->flags.dtls13?4:HTLS_DTLS_HANDSHAKE_HEADER_LENGTH;
                if((context->handshake_length+transcript_header_length+handshake_header.length)>context->handshake_capacity)
                {
                    return htls_protocol_fail(context,HTLS_ERROR_HANDSHAKE_TOO_LARGE);
                }
                if(handshake_header.fragment_length>0)
                {
                    memcpy(context->handshake_buffer+context->handshake_length+transcript_header_length+handshake_header.fragment_offset,
                           data+offset+HTLS_DTLS_HANDSHAKE_HEADER_LENGTH,
                           handshake_header.fragment_length);
                    htls_dtls_reassembly_add(dtls_state,handshake_header.fragment_offset,handshake_header.fragment_length);
                }
                bool complete=(handshake_header.length==0)
                              || ((dtls_state->reassembly_interval_count==1)
                                  && (dtls_state->reassembly_intervals[0].htls_dtls_offset==0)
                                  && (dtls_state->reassembly_intervals[0].htls_dtls_length==handshake_header.length));
                if(complete)
                {
                    uint8_t *destination=context->handshake_buffer+context->handshake_length;
                    if(context->flags.dtls13)
                    {
                        destination[0]=handshake_header.type;
                        destination[1]=(uint8_t)(handshake_header.length>>16);
                        destination[2]=(uint8_t)(handshake_header.length>>8);
                        destination[3]=(uint8_t)handshake_header.length;
                    }
                    else
                    {
                        htls_dtls_handshake_header_t transcript_header;
                        memset(&transcript_header,0,sizeof(transcript_header));
                        transcript_header.type=handshake_header.type;
                        transcript_header.length=handshake_header.length;
                        transcript_header.message_seq=handshake_header.message_seq;
                        transcript_header.fragment_offset=0;
                        transcript_header.fragment_length=handshake_header.length;
                        size_t built_length=0;
                        if(!htls_dtls_handshake_header_build(destination,HTLS_DTLS_HANDSHAKE_HEADER_LENGTH,&transcript_header,&built_length))
                        {
                            return htls_protocol_fail(context,HTLS_ERROR_INTERNAL);
                        }
                    }
                    context->handshake_length+=transcript_header_length+handshake_header.length;
                    if(context->dtls_read_message_seq==0xFFFF)
                    {
                        context->dtls_read_message_seq=0;
                    }
                    else
                    {
                        context->dtls_read_message_seq++;
                    }
                    dtls_state->flags.reassembly_active=false;
                    dtls_state->reassembly_interval_count=0;
                }
                offset=fragment_end;
            }
            if(offset!=data_length)
            {
                return htls_protocol_fail(context,HTLS_ERROR_DECODE);
            }
            return 0;
        }
        if(context->htls_tls_state==HTLS_STATE_CONNECTED)
        {
            if(context->flags.tls13)
            {
                size_t offset=0;
                while((offset+4)<=data_length)
                {
                    uint8_t handshake_type=data[offset];
                    size_t handshake_length=((size_t)data[offset+1]<<16)|((size_t)data[offset+2]<<8)|data[offset+3];
                    if((offset+4+handshake_length)>data_length)
                    {
                        return htls_protocol_fail(context,HTLS_ERROR_DECODE);
                    }
                    if((handshake_type==HTLS_HANDSHAKE_CERTIFICATE_REQUEST)
                            && (context->htls_tls_role==HTLS_ROLE_CLIENT)
                            && context->htls_tls_config.flags.post_handshake_auth)
                    {
                        if(!htls_tls13_pha_client_handle(context,data+offset,4+handshake_length))
                        {
                            htls_ops_emit_pha(context,false,(uint32_t)((context->htls_tls_error!=HTLS_ERROR_NONE)?context->htls_tls_error:HTLS_ERROR_PROTOCOL));
                            return -1;
                        }
                    }
                    else if(context->flags.tls13_pha_pending
                            && ((handshake_type==HTLS_HANDSHAKE_CERTIFICATE)
                                || (handshake_type==HTLS_HANDSHAKE_COMPRESSED_CERTIFICATE)
                                || (handshake_type==HTLS_HANDSHAKE_CERTIFICATE_VERIFY)
                                || (handshake_type==HTLS_HANDSHAKE_FINISHED)))
                    {
                        if(!htls_tls13_pha_server_handle(context,data+offset,4+handshake_length))
                        {
                            htls_ops_emit_pha(context,false,(uint32_t)((context->htls_tls_error!=HTLS_ERROR_NONE)?context->htls_tls_error:HTLS_ERROR_PROTOCOL));
                            return -1;
                        }
                    }
                    else if(handshake_type==HTLS_HANDSHAKE_KEY_UPDATE)
                    {
                        if(handshake_length!=1)
                        {
                            return htls_protocol_fail(context,HTLS_ERROR_DECODE);
                        }
                        uint8_t request_update=data[offset+4];
                        if(request_update>1)
                        {
                            return htls_protocol_fail(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        }
                        bool update_secret=true;
                        uint16_t key_update_wire_epoch=0;
                        uint16_t key_update_message_seq=0;
                        if(context->flags.dtls13 && (context->dtls_state!=NULL))
                        {
                            htls_dtls_state_t *state=context->dtls_state;
                            key_update_wire_epoch=state->dtls13_last_read_wire_epoch;
                            bool sequence_valid=state->dtls13_rx_key_update_index<state->dtls13_rx_key_update_count;
                            bool same_record_continuation=sequence_valid && (state->dtls13_rx_key_update_index>0);
                            if(sequence_valid)
                            {
                                key_update_message_seq=state->dtls13_rx_key_update_message_seqs[state->dtls13_rx_key_update_index++];
                            }
                            /* 同一记录内后续KeyUpdate仍使用该记录解密时的generation。 */
                            bool current_generation=same_record_continuation
                                                   || ((key_update_wire_epoch&0x03)==(state->dtls13_read_epoch&0x03));
                            bool stale_sequence=sequence_valid && state->flags.dtls13_key_update_received
                                                && ((int16_t)(key_update_message_seq-state->dtls13_key_update_message_seq)<=0);
                            if(!current_generation || stale_sequence)
                            {
                                /* 旧generation或旧message_seq的KeyUpdate重传：仅回ACK，不重复更新密钥。 */
                                update_secret=false;
                            }
                        }
                        if(update_secret)
                        {
                            if(!htls_tls13_update_traffic_secret(context,false))
                            {
                                return -1;
                            }
                            htls_ops_emit_key_update(context,true,request_update==1);
                            if(context->flags.dtls13 && (context->dtls_state!=NULL))
                            {
                                htls_dtls_state_t *state=context->dtls_state;
                                state->dtls13_read_epoch=(uint16_t)(state->dtls13_read_epoch+1);
                                context->read_sequence=0;
                                state->flags.dtls13_key_update_received=true;
                                state->dtls13_key_update_read_epoch=record_epoch;
                                state->dtls13_key_update_message_seq=key_update_message_seq;
                            }
                        }
                        if((request_update==1) && update_secret)
                        {
                            if(context->flags.dtls13 && (context->dtls_state!=NULL))
                            {
                                /* 先回请求ACK，再发送回复KeyUpdate，避免对端切换读密钥后无法解密。 */
                                context->dtls_state->flags.dtls13_key_update_reply_pending=true;
                            }
                            else
                            {
                                uint8_t reply=0;
                                htls_result_t result=htls_send_post_handshake(context,HTLS_HANDSHAKE_KEY_UPDATE,&reply,1);
                                if(result==HTLS_ERROR)
                                {
                                    return -1;
                                }
                                if(!htls_tls13_update_traffic_secret(context,true))
                                {
                                    return -1;
                                }
                            }
                        }
                    }
                    else if((handshake_type==HTLS_HANDSHAKE_REQUEST_CONNECTION_ID) && (handshake_length==1)
                            && context->flags.dtls13 && (context->dtls_state!=NULL))
                    {
                        htls_dtls_state_t *cid_state=context->dtls_state;
                        uint8_t num_cids=data[offset+4];
                        if((num_cids>0) && (cid_state->dtls13_local_cid_length>0) && (cid_state->dtls13_local_cid_length<=HTLS_DTLS13_CID_MAX))
                        {
                            if(num_cids>4)
                            {
                                num_cids=4;
                            }
                            uint8_t cids[4*(1+HTLS_DTLS13_CID_MAX)];
                            size_t cids_length=0;
                            for(uint8_t i=0; i<num_cids; i++)
                            {
                                uint8_t new_cid[HTLS_DTLS13_CID_MAX];
                                htls_random(context,new_cid,cid_state->dtls13_local_cid_length);
                                if(i==0)
                                {
                                    /* 旧CID保留一段重叠期，接收侧继续接受。 */
                                    memcpy(cid_state->dtls13_old_local_cid,cid_state->dtls13_local_cid,cid_state->dtls13_local_cid_length);
                                    cid_state->dtls13_old_local_cid_length=cid_state->dtls13_local_cid_length;
                                    memcpy(cid_state->dtls13_local_cid,new_cid,cid_state->dtls13_local_cid_length);
                                }
                                cids[cids_length++]=(uint8_t)cid_state->dtls13_local_cid_length;
                                memcpy(cids+cids_length,new_cid,cid_state->dtls13_local_cid_length);
                                cids_length+=cid_state->dtls13_local_cid_length;
                            }
                            uint8_t body[2+sizeof(cids)+1];
                            size_t body_length=0;
                            body[body_length++]=(uint8_t)(cids_length>>8);
                            body[body_length++]=(uint8_t)cids_length;
                            memcpy(body+body_length,cids,cids_length);
                            body_length+=cids_length;
                            body[body_length++]=0; /* cid_immediate */
                            htls_result_t reply_result=htls_send_post_handshake(context,HTLS_HANDSHAKE_NEW_CONNECTION_ID,body,body_length);
                            if(reply_result==HTLS_ERROR)
                            {
                                return -1;
                            }
                        }
                    }
                    else if((handshake_type==HTLS_HANDSHAKE_NEW_CONNECTION_ID) && (handshake_length>=3)
                            && context->flags.dtls13 && (context->dtls_state!=NULL))
                    {
                        htls_dtls_state_t *cid_state=context->dtls_state;
                        htls_reader_t cid_reader;
                        htls_reader_init(&cid_reader,data+offset+4,handshake_length);
                        uint16_t cids_length=htls_reader_u16(&cid_reader);
                        const uint8_t *cids=htls_reader_bytes(&cid_reader,cids_length);
                        uint8_t usage=htls_reader_u8(&cid_reader);
                        if(cid_reader.flags.ok && (cids!=NULL) && ((2+cids_length)<handshake_length))
                        {
                            size_t cid_offset=0;
                            if(cids_length>0)
                            {
                                uint8_t cid_length=cids[cid_offset++];
                                if((cid_length>0) && (cid_length<=HTLS_DTLS13_CID_MAX)
                                        && ((cid_offset+cid_length)<=cids_length))
                                {
                                    if(usage==0)
                                    {
                                        /* 保留旧peer CID，避免轮换瞬间在途记录失配。 */
                                        if(cid_state->dtls13_peer_cid_length>0)
                                        {
                                            memcpy(cid_state->dtls13_spare_cid,cid_state->dtls13_peer_cid,cid_state->dtls13_peer_cid_length);
                                            cid_state->dtls13_spare_cid_length=cid_state->dtls13_peer_cid_length;
                                        }
                                        memcpy(cid_state->dtls13_peer_cid,cids+cid_offset,cid_length);
                                        cid_state->dtls13_peer_cid_length=cid_length;
                                    }
                                    else
                                    {
                                        memcpy(cid_state->dtls13_spare_cid,cids+cid_offset,cid_length);
                                        cid_state->dtls13_spare_cid_length=cid_length;
                                    }
                                }
                            }
                        }
                    }
                    else if((handshake_type==HTLS_HANDSHAKE_NEW_SESSION_TICKET) && (handshake_length>=6)
                            && (context->tls13_state!=NULL) && (context->tls13_state->psk_state!=NULL)
                            && (context->tls13_resumption_secret_length>0)
                            && (context->htls_tls_config.session_cache!=NULL)
                            && (context->htls_tls_config.server_name!=NULL))
                    {
                        if(htls_session_cache_store_tls13_new_session_ticket(context,data+offset+4,handshake_length))
                        {
                            htls_ops_emit_ticket_received(context);
                        }
                    }
                    offset+=4+handshake_length;
                }
                return 0;
            }
            if(!context->flags.dtls && !context->flags.tls13)
            {
                bool potential_renegotiation=false;
                if(context->handshake_length>0)
                {
                    potential_renegotiation=(context->handshake_buffer[0]==HTLS_HANDSHAKE_CLIENT_HELLO);
                }
                else if(data_length>0)
                {
                    potential_renegotiation=(data[0]==HTLS_HANDSHAKE_CLIENT_HELLO);
                }
                if(potential_renegotiation)
                {
                    if((context->handshake_length+data_length)>context->handshake_capacity)
                    {
                        return htls_protocol_fail(context,HTLS_ERROR_DECODE);
                    }
                    memcpy(context->handshake_buffer+context->handshake_length,data,data_length);
                    context->handshake_length+=data_length;
                    if(context->handshake_length>=4)
                    {
                        size_t message_length=((size_t)context->handshake_buffer[1]<<16)
                                              |((size_t)context->handshake_buffer[2]<<8)
                                              |context->handshake_buffer[3];
                        if(context->handshake_length>=(4+message_length))
                        {
                            bool secure=context->flags.reneg_client_supported;
                            bool allowed=!context->htls_tls_config.flags.no_renegotiation
                                         && secure
                                         && htls_renegotiation_suite_supported(context);
                            if(!allowed)
                            {
                                if(!secure)
                                {
                                    /* RFC5746 4.4：未协商安全重协商的客户端不得重协商。 */
                                    htls_set_error(context,HTLS_ERROR_PROTOCOL);
                                    (void)htls_send_alert(context,2,40);
                                    context->htls_tls_state=HTLS_STATE_ERROR;
                                    htls_net_close(&context->htls_tls_net);
                                    return -1;
                                }
                                (void)htls_send_alert(context,1,100);
                                context->handshake_length=0;
                                return 0;
                            }
                            if(!htls_renegotiation_server_accept(context))
                            {
                                return htls_protocol_fail(context,HTLS_ERROR_INTERNAL);
                            }
                        }
                    }
                    return 0;
                }
            }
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
                            && (context->htls_tls_config.session_cache!=NULL)
                            && (context->htls_tls_config.server_name!=NULL))
                    {
                        (void)htls_session_cache_update_ticket(context->htls_tls_config.session_cache,context->htls_tls_config.server_name,ticket_data+6,ticket_length);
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
        if(context->htls_tls_state!=HTLS_STATE_CONNECTED)
        {
            return htls_protocol_fail(context,HTLS_ERROR_PROTOCOL);
        }
        context->application_offset=0;
        context->application_length=data_length;
        return 0;
    }

    return 0;
}

static bool htls_dtls13_ack_add(htls_context_t *context,uint64_t epoch,uint64_t sequence)
{
    htls_dtls_state_t *state=(context!=NULL)?context->dtls_state:NULL;
    if((state==NULL) || (state->dtls13_ack_count>=HTLS_DTLS_FLIGHT_MAX_RECORDS))
    {
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return false;
    }
    state->dtls13_ack_epochs[state->dtls13_ack_count]=epoch;
    state->dtls13_ack_sequences[state->dtls13_ack_count]=sequence;
    state->dtls13_ack_count++;
    return true;
}

static htls_result_t htls_dtls13_send_ack(htls_context_t *context)
{
    htls_dtls_state_t *state=(context!=NULL)?context->dtls_state:NULL;
    if((state==NULL) || (state->dtls13_ack_count==0))
    {
        return HTLS_OK;
    }
    uint8_t body[2+HTLS_DTLS_FLIGHT_MAX_RECORDS*16];
    size_t offset=0;
    size_t bytes=state->dtls13_ack_count*16;
    body[offset++]=(uint8_t)(bytes>>8);
    body[offset++]=(uint8_t)bytes;
    for(size_t i=0; i<state->dtls13_ack_count; i++)
    {
        uint64_t epoch=state->dtls13_ack_epochs[i];
        uint64_t sequence=state->dtls13_ack_sequences[i];
        for(size_t j=0; j<8; j++)
        {
            body[offset++]=(uint8_t)(epoch>>((7-j)*8));
        }
        for(size_t j=0; j<8; j++)
        {
            body[offset++]=(uint8_t)(sequence>>((7-j)*8));
        }
    }
    state->dtls13_ack_count=0;
    if(!htls_record_append(context,HTLS_DTLS13_CONTENT_ACK,body,offset))
    {
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return HTLS_ERROR;
    }
    return htls_flush(context);
}

static void htls_dtls13_process_ack(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_dtls_state_t *state=(context!=NULL)?context->dtls_state:NULL;
    if((state==NULL) || (body==NULL) || (body_length<2))
    {
        return;
    }
    size_t list_length=((size_t)body[0]<<8)|body[1];
    if((list_length%16)!=0 || ((2+list_length)>body_length))
    {
        return;
    }
    if(list_length==0)
    {
        /* RFC 9147：空ACK不确认任何记录，不得完成flight或取消重传。 */
        return;
    }
    size_t count=list_length/16;
    bool all_flight_acked=(state->dtls13_flight_record_count>0);
    bool send_key_update_reply=false;
    for(size_t i=0; i<count; i++)
    {
        const uint8_t *entry=body+2+i*16;
        uint64_t epoch=0;
        uint64_t sequence=0;
        for(size_t j=0; j<8; j++)
        {
            epoch=(epoch<<8)|entry[j];
            sequence=(sequence<<8)|entry[8+j];
        }
        bool matched=false;
        for(size_t j=0; j<state->dtls13_flight_record_count; j++)
        {
            if((state->dtls13_flight_epochs[j]==epoch) && (state->dtls13_flight_sequences[j]==sequence))
            {
                state->dtls13_flight_sequences[j]=UINT64_MAX;
                matched=true;
            }
        }
        (void)matched;
        bool key_update_acked=false;
        if(state->flags.dtls13_key_update_pending && (state->dtls13_key_update_epoch==epoch))
        {
            for(size_t j=0; j<state->dtls13_key_update_sequence_count; j++)
            {
                if(state->dtls13_key_update_sequences[j]==sequence)
                {
                    key_update_acked=true;
                    break;
                }
            }
        }
        if(key_update_acked)
        {
            state->flags.dtls13_key_update_ack_received=true;
        }
    }
    /*
     * 同一flight中较早的记录仍使用旧写密钥；只有它们也确认后才能推进。
     */
    if(state->flags.dtls13_key_update_ack_received && state->flags.dtls13_key_update_pending)
    {
        bool blocked=false;
        for(size_t j=0; j<state->dtls13_flight_record_count; j++)
        {
            if((state->dtls13_flight_epochs[j]==state->dtls13_key_update_epoch)
                    && (state->dtls13_flight_sequences[j]!=UINT64_MAX)
                    && (state->dtls13_flight_sequences[j]<state->dtls13_key_update_sequence))
            {
                blocked=true;
                break;
            }
        }
        if(!blocked)
        {
            if(htls_tls13_update_traffic_secret(context,true))
            {
                state->flags.dtls13_key_update_pending=false;
                state->flags.dtls13_key_update_ack_received=false;
                state->dtls13_write_epoch=(uint16_t)(state->dtls13_write_epoch+1);
                /* RFC 9147：新epoch记录序号从0开始。 */
                context->write_sequence=0;
                state->dtls13_key_update_epoch=0;
                state->dtls13_key_update_sequence=0;
                state->dtls13_key_update_sequence_count=0;
                if(state->flags.dtls13_key_update_reply_pending)
                {
                    send_key_update_reply=true;
                }
            }
            else
            {
                /* 密钥更新失败时保留pending，不得静默地按成功处理。 */
                htls_set_error(context,HTLS_ERROR_INTERNAL);
            }
        }
    }
    for(size_t j=0; j<state->dtls13_flight_record_count; j++)
    {
        if(state->dtls13_flight_sequences[j]!=UINT64_MAX)
        {
            all_flight_acked=false;
        }
    }
    if(all_flight_acked)
    {
        htls_dtls_flight_reset(context);
    }
    if(send_key_update_reply)
    {
        /* 当前KeyUpdate的ACK已处理完毕，再回复对端的request_update。 */
        htls_dtls13_try_send_key_update_reply(context);
    }
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_dtls13_ack_record(htls_context_t *context,uint64_t epoch,uint64_t sequence)
{
    if((context==NULL) || !context->flags.dtls13)
    {
        return false;
    }
    uint8_t body[18];
    body[0]=0;
    body[1]=16;
    for(size_t i=0; i<8; i++)
    {
        body[2+i]=(uint8_t)(epoch>>((7-i)*8));
        body[10+i]=(uint8_t)(sequence>>((7-i)*8));
    }
    htls_dtls13_process_ack(context,body,sizeof(body));
    return true;
}
#endif

static bool htls_dtls13_prepare_inner_content(htls_context_t *context,uint8_t inner_type,const uint8_t **content,size_t *content_length)
{
    if((context==NULL) || (content==NULL) || (content_length==NULL))
    {
        return false;
    }
    if((inner_type==HTLS_CONTENT_HANDSHAKE) && (context->htls_tls_state==HTLS_STATE_CONNECTED))
    {
        htls_dtls_state_t *state=context->dtls_state;
        if(state!=NULL)
        {
            state->dtls13_rx_key_update_count=0;
            state->dtls13_rx_key_update_index=0;
        }
        size_t offset=0;
        size_t converted=0;
        while((offset+HTLS_DTLS_HANDSHAKE_HEADER_LENGTH)<=*content_length)
        {
            htls_dtls_handshake_header_t hs;
            if(!htls_dtls_handshake_header_parse(*content+offset,*content_length-offset,&hs)
                    || (hs.fragment_offset!=0) || (hs.fragment_length!=hs.length)
                    || ((HTLS_DTLS_HANDSHAKE_HEADER_LENGTH+hs.length)>(*content_length-offset)))
            {
                break;
            }
            if((converted+4+hs.length)>context->handshake_capacity)
            {
                return false;
            }
            if((hs.type==HTLS_HANDSHAKE_KEY_UPDATE) && (state!=NULL))
            {
                if(state->dtls13_rx_key_update_count>=HTLS_DTLS13_KEY_UPDATES_PER_RECORD)
                {
                    return false;
                }
                state->dtls13_rx_key_update_message_seqs[state->dtls13_rx_key_update_count++]=hs.message_seq;
            }
            uint8_t *destination=context->handshake_buffer+converted;
            destination[0]=hs.type;
            destination[1]=(uint8_t)(hs.length>>16);
            destination[2]=(uint8_t)(hs.length>>8);
            destination[3]=(uint8_t)hs.length;
            if(hs.length>0)
            {
                memcpy(destination+4,*content+offset+HTLS_DTLS_HANDSHAKE_HEADER_LENGTH,hs.length);
            }
            offset+=HTLS_DTLS_HANDSHAKE_HEADER_LENGTH+hs.length;
            converted+=4+hs.length;
        }
        if(converted>0)
        {
            *content=context->handshake_buffer;
            *content_length=converted;
        }
    }
    else if(inner_type==HTLS_CONTENT_APPLICATION_DATA)
    {
        if(*content_length<=context->handshake_capacity)
        {
            memcpy(context->handshake_buffer,*content,*content_length);
            *content=context->handshake_buffer;
        }
    }
    return true;
}

static int htls_pump(htls_context_t *context)
{
    if(context->flags.quic)
    {
        return HTLS_WANT_READ;
    }
    if(context->flags.dtls && context->flags.dtls13)
    {
        htls_dtls_state_t *state=context->dtls_state;
        if(state==NULL)
        {
            return htls_protocol_fail(context,HTLS_ERROR_INTERNAL);
        }
        if(context->rx_length>=1)
        {
            uint8_t first=context->rx_buffer[0];
            if((first==HTLS_CONTENT_CHANGE_CIPHER_SPEC) || (first==HTLS_CONTENT_ALERT)
                    || (first==HTLS_CONTENT_HANDSHAKE) || (first==HTLS_DTLS13_CONTENT_ACK))
            {
                if(context->rx_length>=HTLS_DTLS_RECORD_HEADER_LENGTH)
                {
                    htls_dtls_record_header_t header;
                    if(!htls_dtls_record_header_parse(context->rx_buffer,context->rx_length,&header))
                    {
                        /* RFC 9147 §11：畸形DTLS记录静默丢弃。 */
                        context->rx_length=0;
                        return 0;
                    }
                    size_t total=HTLS_DTLS_RECORD_HEADER_LENGTH+header.length;
                    if(context->rx_length>=total)
                    {
                        int result=0;
                        if(header.type==HTLS_CONTENT_CHANGE_CIPHER_SPEC)
                        {
                            /* DTLS1.3不使用CCS，忽略。 */
                            result=0;
                        }
                        else if(header.type==HTLS_DTLS13_CONTENT_ACK)
                        {
                            htls_dtls13_process_ack(context,context->rx_buffer+HTLS_DTLS_RECORD_HEADER_LENGTH,header.length);
                        }
                        else if((header.type==HTLS_CONTENT_HANDSHAKE) && (context->htls_tls_state==HTLS_STATE_CONNECTED))
                        {
                            /* 握手完成后的旧epoch明文握手记录：丢弃。 */
                            result=0;
                        }
                        else
                        {
                            result=htls_process_record(context,header.type,header.version,header.epoch,context->rx_buffer+HTLS_DTLS_RECORD_HEADER_LENGTH,header.length);
                            if((result<0) && ((context->htls_tls_error==HTLS_ERROR_DECRYPT) || (context->htls_tls_error==HTLS_ERROR_NONE)))
                            {
                                /* RFC 9147 §11：无法解密的旧epoch记录静默丢弃。 */
                                context->htls_tls_error=HTLS_ERROR_NONE;
                                result=0;
                            }
                            bool skip_ack=context->flags.dtls13_skip_ack;
                            context->flags.dtls13_skip_ack=false;
                            if((result==0) && !skip_ack && (header.type==HTLS_CONTENT_HANDSHAKE))
                            {
                                if(!htls_dtls13_ack_add(context,0,header.sequence))
                                {
                                    return HTLS_ERROR;
                                }
                                htls_result_t ack_result=htls_dtls13_send_ack(context);
                                if(ack_result==HTLS_ERROR)
                                {
                                    return HTLS_ERROR;
                                }
                            }
                        }
                        size_t consumed=total;
                        if(context->rx_length>consumed)
                        {
                            memmove(context->rx_buffer,context->rx_buffer+consumed,context->rx_length-consumed);
                        }
                        context->rx_length-=consumed;
                        return result;
                    }
                }
            }
            else if((first&0xE0)==0x20)
            {
                size_t minimum_header=1;
                size_t cid_max_length=state->dtls13_local_cid_length;
                if(state->dtls13_old_local_cid_length>cid_max_length)
                {
                    cid_max_length=state->dtls13_old_local_cid_length;
                }
                if((first&0x10)!=0)
                {
                    minimum_header+=cid_max_length;
                }
                minimum_header+=((first&0x08)!=0)?2:1;
                if((first&0x04)!=0)
                {
                    minimum_header+=2;
                }
                if(context->rx_length<minimum_header)
                {
                    /* 不足完整unified header：静默丢弃，不返回致命错误。 */
                    context->rx_length=0;
                    return 0;
                }
                htls_dtls13_record_header_t header;
                if(!htls_dtls13_record_header_parse(context->rx_buffer,context->rx_length,
                                                    state->dtls13_local_cid,state->dtls13_local_cid_length,
                                                    &header)
                        && ((state->dtls13_old_local_cid_length==0)
                            || !htls_dtls13_record_header_parse(context->rx_buffer,context->rx_length,
                                                               state->dtls13_old_local_cid,state->dtls13_old_local_cid_length,
                                                               &header)))
                {
                    /* RFC 9147 §11：畸形DTLS记录静默丢弃。 */
                    context->rx_length=0;
                    return 0;
                }
                size_t total=header.header_length+header.length;
                if(context->rx_length>=total)
                {
                    uint8_t inner_type=0;
                    const uint8_t *content=NULL;
                    size_t content_length=0;
                    uint64_t record_epoch=0;
                    uint64_t record_sequence=0;
                    int result=0;
                    if(!htls_dtls13_record_unprotect(context,context->rx_buffer,total,&header,
                                                     &inner_type,&content,&content_length,
                                                     &record_epoch,&record_sequence))
                    {
                        /* DTLS1.3对非法/无法解密记录静默丢弃。 */
                        context->htls_tls_error=HTLS_ERROR_NONE;
                        result=0;
                    }
                    else if((inner_type==HTLS_CONTENT_APPLICATION_DATA) && (record_epoch==1))
                    {
                        /* RFC 9147：0-RTT记录逐记录抗重放。 */
                        if(!htls_dtls_replay_check(context,1,record_sequence))
                        {
                            result=0;
                        }
                        else
                        {
                            if((context->htls_tls_role==HTLS_ROLE_SERVER) && context->flags.tls13_early_data_offered
                                    && (context->tls13_max_early_data>0) && !context->flags.tls13_early_data_ended
                                    && (context->tls13_state!=NULL) && (context->tls13_state->early_data_buffer!=NULL))
                            {
                                if(context->flags.tls13_early_data_accepted)
                                {
                                    size_t base=context->tls13_state->early_data_length;
                                    size_t remaining=context->tls13_state->early_data_capacity-base;
                                    size_t copy_length=(content_length<remaining)?content_length:remaining;
                                    if(copy_length>0)
                                    {
                                        memcpy(context->tls13_state->early_data_buffer+base,content,copy_length);
                                        context->tls13_state->early_data_length+=copy_length;
                                    }
                                }
                            }
                            result=0;
                        }
                    }
                    else if(inner_type==HTLS_DTLS13_CONTENT_ACK)
                    {
                        htls_dtls13_process_ack(context,content,content_length);
                    }
                    else
                    {
                        state->dtls13_last_read_wire_epoch=(uint16_t)header.epoch;
                        bool replay_drop=false;
                        bool old_epoch=state->flags.dtls13_old_read_valid
                                       && ((uint16_t)record_epoch==state->dtls13_old_read_epoch);
                        if((record_epoch>=3) && (inner_type!=HTLS_DTLS13_CONTENT_ACK))
                        {
                            /* DTLS1.3后握手消息（KeyUpdate/NST等）同样纳入抗重放；旧epoch使用独立窗口。 */
                            replay_drop=old_epoch
                                        ?!htls_dtls13_old_replay_check(context,record_sequence,true)
                                        :!htls_dtls_replay_check(context,(uint16_t)record_epoch,record_sequence);
                        }
                        if(replay_drop)
                        {
                            result=0;
                        }
                        else
                        {
                        if(!htls_dtls13_prepare_inner_content(context,inner_type,&content,&content_length))
                        {
                            return htls_protocol_fail(context,HTLS_ERROR_HANDSHAKE_TOO_LARGE);
                        }
                        bool skip_ack=context->flags.dtls13_skip_ack;
                        context->flags.dtls13_skip_ack=false;
                        context->flags.dtls_inner=true;
                        result=htls_process_record(context,inner_type,HTLS_VERSION_TLS12,(uint16_t)record_epoch,content,content_length);
                        if((result<0) && ((context->htls_tls_error==HTLS_ERROR_DECRYPT) || (context->htls_tls_error==HTLS_ERROR_NONE)))
                        {
                            /* 已认证但内容处理失败/解密的DTLS1.3记录静默丢弃。 */
                            context->htls_tls_error=HTLS_ERROR_NONE;
                            result=0;
                        }
                        if((result==0) && !skip_ack && (inner_type==HTLS_CONTENT_HANDSHAKE))
                        {
                            if(!htls_dtls13_ack_add(context,record_epoch,record_sequence))
                            {
                                return HTLS_ERROR;
                            }
                            htls_result_t ack_result=htls_dtls13_send_ack(context);
                            if(ack_result==HTLS_ERROR)
                            {
                                return HTLS_ERROR;
                            }
                            /* 请求ACK已写出，再发送延迟的回复KeyUpdate。 */
                            htls_dtls13_try_send_key_update_reply(context);
                        }
                        }
                    }
                    size_t consumed=total;
                    if(context->rx_length>consumed)
                    {
                        memmove(context->rx_buffer,context->rx_buffer+consumed,context->rx_length-consumed);
                    }
                    context->rx_length-=consumed;
                    return result;
                }
            }
            else
            {
                return htls_protocol_fail(context,HTLS_ERROR_DECODE);
            }
        }
    }
    else if(context->flags.dtls)
    {
        if(context->rx_length>=HTLS_DTLS_RECORD_HEADER_LENGTH)
        {
            htls_dtls_record_header_t header;
            if(!htls_dtls_record_header_parse(context->rx_buffer,context->rx_length,&header))
            {
                /* RFC 9147 §11：畸形DTLS记录静默丢弃。 */
                context->rx_length=0;
                return 0;
            }
            if(header.length > (context->rx_capacity-HTLS_DTLS_RECORD_HEADER_LENGTH))
            {
                context->rx_length=0;
                return 0;
            }
            size_t total=HTLS_DTLS_RECORD_HEADER_LENGTH+header.length;
            if(context->rx_length>=total)
            {
                if(context->flags.read_encrypted
                        && (header.type!=HTLS_CONTENT_CHANGE_CIPHER_SPEC)
                        && (header.epoch!=context->dtls_read_epoch))
                {
                    /* 非当前epoch记录（含伪造的未来epoch）：认证前丢弃，不推进读epoch/序号。 */
                    size_t consumed=total;
                    if(context->rx_length > consumed)
                    {
                        memmove(context->rx_buffer,context->rx_buffer+consumed,context->rx_length-consumed);
                    }
                    context->rx_length-=consumed;
                    return 0;
                }
                bool replay_checked=context->flags.read_encrypted
                                    && (header.type!=HTLS_CONTENT_CHANGE_CIPHER_SPEC);
                if(replay_checked
                        && !htls_dtls_replay_check_ex(context,header.epoch,header.sequence,false))
                {
                    /* 重放记录：解密前只检查，不推进窗口。 */
                    size_t consumed=total;
                    if(context->rx_length > consumed)
                    {
                        memmove(context->rx_buffer,context->rx_buffer+consumed,context->rx_length-consumed);
                    }
                    context->rx_length-=consumed;
                    return 0;
                }
                if(context->flags.read_encrypted
                        && (header.type!=HTLS_CONTENT_CHANGE_CIPHER_SPEC))
                {
                    /* 仅当前epoch记录可用于解密；读epoch只由CCS处理推进。 */
                    context->dtls_read_sequence=header.sequence;
                }
                int result=htls_process_record(context,header.type,header.version,header.epoch,context->rx_buffer+HTLS_DTLS_RECORD_HEADER_LENGTH,header.length);
                if(replay_checked && (result==0))
                {
                    /* 解密/认证成功后才推进抗重放窗口。 */
                    (void)htls_dtls_replay_check_ex(context,header.epoch,header.sequence,true);
                }
                if((result<0) && ((context->htls_tls_error==HTLS_ERROR_DECRYPT) || (context->htls_tls_error==HTLS_ERROR_NONE)))
                {
                    bool handshake_decrypt_failure=(context->htls_tls_error==HTLS_ERROR_DECRYPT)
                                                   && (context->htls_tls_state!=HTLS_STATE_CONNECTED)
                                                   && (header.type==HTLS_CONTENT_HANDSHAKE);
                    if(!handshake_decrypt_failure)
                    {
                        /* RFC 9147 §11：无法解密的DTLS记录静默丢弃，不关闭连接。 */
                        context->htls_tls_error=HTLS_ERROR_NONE;
                        result=0;
                    }
                }
                size_t consumed=total;
                if(context->rx_length > consumed)
                {
                    memmove(context->rx_buffer,context->rx_buffer+consumed,context->rx_length-consumed);
                }
                context->rx_length-=consumed;
                return result;
            }
        }
    }
    else if(context->rx_length >= 5)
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
            if(!htls_record_version_valid(context,version))
            {
                return htls_protocol_fail(context,HTLS_ERROR_PROTOCOL_VERSION);
            }
            int result=htls_process_record(context,type,version,0,context->rx_buffer+5,record_length);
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
    int read_length=htls_net_read(&context->htls_tls_net,context->rx_buffer+context->rx_length,space);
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

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_dtls13_empty_ack(htls_context_t *context)
{
    htls_dtls_state_t *state=(context!=NULL)?context->dtls_state:NULL;
    if((state==NULL) || !context->flags.dtls13)
    {
        return false;
    }
    state->flags.flight_active=true;
    state->flight_count=1;
    state->dtls13_flight_record_count=1;
    state->dtls13_flight_epochs[0]=3;
    state->dtls13_flight_sequences[0]=7;
    uint8_t body[2]={0,0};
    htls_dtls13_process_ack(context,body,sizeof(body));
    bool ok=state->flags.flight_active
            && (state->dtls13_flight_record_count==1)
            && (state->dtls13_flight_sequences[0]==7);
    state->flags.flight_active=false;
    state->flight_count=0;
    state->dtls13_flight_record_count=0;
    return ok;
}

void htls_internal_test_dtls13_sequences(htls_context_t *context,uint64_t *read_epoch,uint64_t *read_sequence,uint64_t *write_epoch,uint64_t *write_sequence)
{
    if((context==NULL) || (context->dtls_state==NULL))
    {
        return;
    }
    if(read_epoch!=NULL) *read_epoch=context->dtls_state->dtls13_read_epoch;
    if(read_sequence!=NULL) *read_sequence=context->read_sequence;
    if(write_epoch!=NULL) *write_epoch=context->dtls_state->dtls13_write_epoch;
    if(write_sequence!=NULL) *write_sequence=context->write_sequence;
}

bool htls_internal_test_dtls13_old_local_cid(htls_context_t *context,const uint8_t **cid,size_t *length)
{
    if((context==NULL) || (context->dtls_state==NULL) || (cid==NULL) || (length==NULL))
    {
        return false;
    }
    *cid=context->dtls_state->dtls13_old_local_cid;
    *length=context->dtls_state->dtls13_old_local_cid_length;
    return true;
}

bool htls_internal_test_send_key_update(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    if((context==NULL) || ((body==NULL) && (body_length>0))
            || !context->flags.tls13 || (context->htls_tls_state!=HTLS_STATE_CONNECTED))
    {
        return false;
    }
    return htls_send_post_handshake(context,HTLS_HANDSHAKE_KEY_UPDATE,body,body_length)!=HTLS_ERROR;
}

bool htls_internal_test_dtls13_replay_key_update(htls_context_t *context,bool force)
{
    htls_dtls_state_t *state=(context!=NULL)?context->dtls_state:NULL;
    if((state==NULL) || !context->flags.dtls13
            || (context->htls_tls_state!=HTLS_STATE_CONNECTED)
            || state->flags.dtls13_key_update_pending
            || (state->dtls13_write_epoch==0))
    {
        return false;
    }
    uint16_t generation=(uint16_t)(state->dtls13_write_epoch-1);
    uint16_t message_seq=(uint16_t)((context->dtls_write_message_seq>0)
                                    ?(context->dtls_write_message_seq-1):0);
    uint8_t fragment[HTLS_DTLS_HANDSHAKE_HEADER_LENGTH+1];
    htls_dtls_handshake_header_t handshake_header;
    memset(&handshake_header,0,sizeof(handshake_header));
    handshake_header.type=HTLS_HANDSHAKE_KEY_UPDATE;
    handshake_header.length=1;
    handshake_header.message_seq=message_seq;
    handshake_header.fragment_offset=0;
    handshake_header.fragment_length=1;
    size_t header_length=0;
    if(!htls_dtls_handshake_header_build(fragment,sizeof(fragment),&handshake_header,&header_length)
            || (header_length!=HTLS_DTLS_HANDSHAKE_HEADER_LENGTH))
    {
        return false;
    }
    fragment[header_length]=0;
    state->flight_length=0;
    state->flight_count=0;
    state->flight_offsets[0]=0;
    state->flags.flight_overflow=false;
    state->flags.flight_active=false;
    uint16_t saved_epoch=state->dtls13_write_epoch;
    state->dtls13_write_epoch=generation;
    htls_dtls_flight_capture_record(context,HTLS_CONTENT_HANDSHAKE,generation,true,fragment,header_length+1);
    state->dtls13_write_epoch=saved_epoch;
    if(!state->flags.flight_active || (state->flight_count==0))
    {
        return false;
    }
    state->flight_sent_time=htls_dtls_now_ms();
    return htls_dtls_replay_flight_internal(context,force);
}

bool htls_internal_test_dtls13_post_handshake_bounds(htls_context_t *context,const uint8_t *content,size_t content_length)
{
    if((context==NULL) || (content==NULL))
    {
        return false;
    }
    htls_state_t saved=context->htls_tls_state;
    context->htls_tls_state=HTLS_STATE_CONNECTED;
    const uint8_t *prepared=content;
    size_t prepared_length=content_length;
    (void)htls_dtls13_prepare_inner_content(context,HTLS_CONTENT_HANDSHAKE,&prepared,&prepared_length);
    context->htls_tls_state=saved;
    return (prepared==content) && (prepared_length==content_length);
}

bool htls_internal_test_tls13_process_post_handshake(htls_context_t *context,const uint8_t *content,size_t content_length)
{
    if((context==NULL) || !context->flags.tls13 || context->flags.dtls
            || (context->htls_tls_state!=HTLS_STATE_CONNECTED)
            || (content==NULL) || (content_length==0))
    {
        return false;
    }
    int result=htls_process_record(context,HTLS_CONTENT_HANDSHAKE,HTLS_VERSION_TLS12,0,content,content_length);
    return result==0;
}

bool htls_internal_test_dtls13_process_post_handshake(htls_context_t *context,const uint8_t *content,size_t content_length)
{
    htls_dtls_state_t *state=(context!=NULL)?context->dtls_state:NULL;
    if((state==NULL) || !context->flags.dtls13
            || (context->htls_tls_state!=HTLS_STATE_CONNECTED)
            || (content==NULL) || (content_length==0))
    {
        return false;
    }
    state->dtls13_last_read_wire_epoch=state->dtls13_read_epoch;
    const uint8_t *prepared=content;
    size_t prepared_length=content_length;
    if(!htls_dtls13_prepare_inner_content(context,HTLS_CONTENT_HANDSHAKE,&prepared,&prepared_length)
            || (prepared==content))
    {
        return false;
    }
    context->flags.dtls_inner=true;
    int result=htls_process_record(context,HTLS_CONTENT_HANDSHAKE,HTLS_VERSION_TLS12,
                                   (uint16_t)state->dtls13_read_epoch,prepared,prepared_length);
    context->flags.dtls_inner=false;
    return result==0;
}

bool htls_internal_test_dtls_replay_check(htls_context_t *context,uint16_t epoch,uint64_t sequence)
{
    return htls_dtls_replay_check(context,epoch,sequence);
}

bool htls_internal_test_dtls13_out_of_order_message(htls_context_t *context,uint32_t message_seq)
{
    if((context==NULL) || !context->flags.dtls13 || (context->dtls_state==NULL))
    {
        return false;
    }
    uint8_t fragment[HTLS_DTLS_HANDSHAKE_HEADER_LENGTH];
    memset(fragment,0,sizeof(fragment));
    fragment[0]=HTLS_HANDSHAKE_CLIENT_HELLO;
    fragment[4]=(uint8_t)(message_seq>>8);
    fragment[5]=(uint8_t)message_seq;
    context->dtls_read_message_seq=1;
    context->flags.dtls13_skip_ack=false;
    context->flags.dtls_inner=true;
    int result=htls_process_record(context,HTLS_CONTENT_HANDSHAKE,HTLS_VERSION_TLS12,2,fragment,sizeof(fragment));
    bool ok=(result==0) && context->flags.dtls13_skip_ack;
    context->flags.dtls13_skip_ack=false;
    return ok;
}
#endif

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_record_version_valid(htls_context_t *context,uint16_t version)
{
    return htls_record_version_valid(context,version);
}

bool htls_internal_test_last_alert(const htls_context_t *context,uint8_t *level,uint8_t *description)
{
    if((context==NULL) || !context->last_alert_valid)
    {
        return false;
    }
    if(level!=NULL)
    {
        *level=context->last_alert_level;
    }
    if(description!=NULL)
    {
        *description=context->last_alert_description;
    }
    return true;
}

bool htls_internal_test_cbc_bad_record(htls_context_t *context,size_t nonce)
{
    if((context==NULL) || (context->suite_info==NULL)
            || (context->suite_info->htls_tls_protection!=HTLS_PROTECTION_CBC)
            || context->flags.dtls || context->flags.encrypt_then_mac
            || !context->flags.read_encrypted || (context->negotiated_version<=HTLS_VERSION_TLS10))
    {
        return false;
    }
    uint8_t payload[16+320];
    memset(payload,(int)(0x30+(nonce&0x3f)),sizeof(payload));
    const uint8_t *fragment=NULL;
    size_t fragment_length=0;
    bool accepted=htls_record_unprotect(context,HTLS_CONTENT_APPLICATION_DATA,HTLS_VERSION_TLS12,
                                        payload,sizeof(payload),&fragment,&fragment_length);
    return !accepted;
}

uint8_t htls_internal_test_record_cipher(const htls_context_t *context)
{
    if((context==NULL) || (context->suite_info==NULL))
    {
        return HTLS_TEST_RECORD_CIPHER_NONE;
    }
    switch(context->suite_info->htls_tls_protection)
    {
    case HTLS_PROTECTION_CBC:
        if(context->htls_tls_protection.cbc.is_aria)
        {
            return HTLS_TEST_RECORD_CIPHER_ARIA;
        }
        if(context->htls_tls_protection.cbc.is_camellia)
        {
            return HTLS_TEST_RECORD_CIPHER_CAMELLIA;
        }
        if(context->htls_tls_protection.cbc.is_seed)
        {
            return HTLS_TEST_RECORD_CIPHER_SEED;
        }
        if(context->htls_tls_protection.cbc.is_idea)
        {
            return HTLS_TEST_RECORD_CIPHER_IDEA;
        }
        if(context->htls_tls_protection.cbc.is_des3)
        {
            return HTLS_TEST_RECORD_CIPHER_3DES;
        }
        if(context->htls_tls_protection.cbc.is_sm4)
        {
            return HTLS_TEST_RECORD_CIPHER_SM4;
        }
        return HTLS_TEST_RECORD_CIPHER_AES;
    case HTLS_PROTECTION_GCM:
        if(context->htls_tls_protection.gcm.write_is_camellia)
        {
            return HTLS_TEST_RECORD_CIPHER_CAMELLIA;
        }
        return context->htls_tls_protection.gcm.write_is_aria
               ?HTLS_TEST_RECORD_CIPHER_ARIA :HTLS_TEST_RECORD_CIPHER_AES;
    case HTLS_PROTECTION_CCM:
        return HTLS_TEST_RECORD_CIPHER_CCM;
    case HTLS_PROTECTION_CHACHA20_POLY1305:
        return HTLS_TEST_RECORD_CIPHER_CHACHA20_POLY1305;
    case HTLS_PROTECTION_SM4_GCM:
    case HTLS_PROTECTION_SM4_CCM:
        return HTLS_TEST_RECORD_CIPHER_SM4;
    case HTLS_PROTECTION_RC4:
        return HTLS_TEST_RECORD_CIPHER_RC4;
    case HTLS_PROTECTION_NULL:
        return HTLS_TEST_RECORD_CIPHER_NULL;
    default:
        break;
    }
    return HTLS_TEST_RECORD_CIPHER_NONE;
}
#endif
