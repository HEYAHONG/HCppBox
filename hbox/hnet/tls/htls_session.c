/***************************************************************
 * Name:      htls_session.c
 * Purpose:   实现htls会话缓存
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls.c包含,不单独编译。 */
#include "htls_internal.h"

htls_session_cache_t *htls_session_cache_create(size_t capacity)
{
    if(capacity==0)
    {
        capacity=8;
    }
    htls_session_cache_t *cache=(htls_session_cache_t *)hmalloc(sizeof(htls_session_cache_t));
    if(cache==NULL)
    {
        return NULL;
    }
    memset(cache,0,sizeof(*cache));
    cache->entries=(htls_session_entry_t *)hmalloc(capacity*sizeof(htls_session_entry_t));
    if(cache->entries==NULL)
    {
        hfree(cache);
        return NULL;
    }
    memset(cache->entries,0,capacity*sizeof(htls_session_entry_t));
    cache->capacity=capacity;
    return cache;
}

void htls_session_cache_clear(htls_session_cache_t *cache)
{
    if(cache==NULL)
    {
        return;
    }
    htls_secure_zero(cache->entries,cache->capacity*sizeof(htls_session_entry_t));
    cache->count=0;
}

void htls_session_cache_free(htls_session_cache_t *cache)
{
    if(cache==NULL)
    {
        return;
    }
    if(cache->entries!=NULL)
    {
        htls_secure_zero(cache->entries,cache->capacity*sizeof(htls_session_entry_t));
        hfree(cache->entries);
    }
    htls_secure_zero(cache,sizeof(*cache));
    hfree(cache);
}

size_t htls_session_cache_count(const htls_session_cache_t *cache)
{
    if(cache==NULL)
    {
        return 0;
    }
    return cache->count;
}

static htls_session_entry_t *htls_session_cache_find_empty(htls_session_cache_t *cache)
{
    for(size_t i=0; i<cache->capacity; i++)
    {
        if(!cache->entries[i].valid)
        {
            return &cache->entries[i];
        }
    }
    htls_session_entry_t *oldest=&cache->entries[0];
    for(size_t i=1; i<cache->capacity; i++)
    {
        if(cache->entries[i].timestamp<oldest->timestamp)
        {
            oldest=&cache->entries[i];
        }
    }
    return oldest;
}

static htls_session_entry_t *htls_session_cache_find_by_id(htls_session_cache_t *cache,const uint8_t *id,size_t id_length)
{
    if((cache==NULL) || (id==NULL) || (id_length==0) || (id_length>32))
    {
        return NULL;
    }
    for(size_t i=0; i<cache->capacity; i++)
    {
        if(cache->entries[i].valid
                && (cache->entries[i].id_length==id_length)
                && (memcmp(cache->entries[i].id,id,id_length)==0))
        {
            return &cache->entries[i];
        }
    }
    return NULL;
}

static htls_session_entry_t *htls_session_cache_find_by_host(htls_session_cache_t *cache,const char *host)
{
    if((cache==NULL) || (host==NULL) || (host[0]=='\0'))
    {
        return NULL;
    }
    for(size_t i=0; i<cache->capacity; i++)
    {
        if(cache->entries[i].valid && (strcmp(cache->entries[i].host,host)==0))
        {
            return &cache->entries[i];
        }
    }
    return NULL;
}

static void htls_session_cache_remove_by_id(htls_session_cache_t *cache,const uint8_t *id,size_t id_length)
{
    htls_session_entry_t *entry=htls_session_cache_find_by_id(cache,id,id_length);
    if(entry!=NULL)
    {
        htls_secure_zero(entry,sizeof(*entry));
        if(cache->count>0) cache->count--;
    }
}

static void htls_session_cache_remove_by_host(htls_session_cache_t *cache,const char *host)
{
    htls_session_entry_t *entry=htls_session_cache_find_by_host(cache,host);
    if(entry!=NULL)
    {
        htls_secure_zero(entry,sizeof(*entry));
        if(cache->count>0) cache->count--;
    }
}

static bool htls_session_cache_put(htls_session_cache_t *cache,const htls_session_entry_t *session)
{
    if((cache==NULL) || (session==NULL) || (session->id_length==0) || (session->id_length>32))
    {
        return false;
    }
    htls_session_entry_t *entry=htls_session_cache_find_by_id(cache,session->id,session->id_length);
    if(entry==NULL)
    {
        if(session->host[0]!='\0')
        {
            entry=htls_session_cache_find_by_host(cache,session->host);
        }
    }
    if(entry==NULL)
    {
        entry=htls_session_cache_find_empty(cache);
        if(entry==NULL)
        {
            return false;
        }
        if(!entry->valid)
        {
            cache->count++;
        }
    }
    if(entry!=NULL)
    {
        htls_secure_zero(entry,sizeof(*entry));
    }
    *entry=*session;
    entry->valid=true;
    hgettimeofday_timeval_t now;
    memset(&now,0,sizeof(now));
    if(hgettimeofday(&now,NULL)==0)
    {
        entry->timestamp=(int64_t)now.tv_sec;
    }
    else
    {
        entry->timestamp=0;
    }
    return true;
}

static void htls_ticket_put16(uint8_t *data,uint16_t value)
{
    data[0]=(uint8_t)(value>>8);
    data[1]=(uint8_t)value;
}

static uint16_t htls_ticket_get16(const uint8_t *data)
{
    return (uint16_t)(((uint16_t)data[0]<<8)|data[1]);
}

static void htls_ticket_put64(uint8_t *data,int64_t value)
{
    uint64_t v=(uint64_t)value;
    for(size_t i=0; i<8; i++)
    {
        data[7-i]=(uint8_t)(v>>(i*8));
    }
}

static int64_t htls_ticket_get64(const uint8_t *data)
{
    uint64_t value=0;
    for(size_t i=0; i<8; i++)
    {
        value=(value<<8)|data[i];
    }
    return (int64_t)value;
}

static bool htls_ticket_encrypt(htls_context_t *context,const htls_session_entry_t *entry,uint8_t *ticket,size_t *ticket_length)
{
    if((context->config.session_ticket_key==NULL)
            || ((context->config.session_ticket_key_length!=16)
                && (context->config.session_ticket_key_length!=24)
                && (context->config.session_ticket_key_length!=32))
            || (entry->id_length>32))
    {
        return false;
    }
    uint8_t plain[128];
    size_t plain_length=0;
    plain[plain_length++]=1;
    plain[plain_length++]=entry->prf_hash;
    plain[plain_length++]=entry->use_extended_master_secret?1:0;
    htls_ticket_put16(&plain[plain_length],entry->cipher_suite);
    plain_length+=2;
    plain[plain_length++]=(uint8_t)entry->id_length;
    memcpy(&plain[plain_length],entry->id,entry->id_length);
    plain_length+=entry->id_length;
    memcpy(&plain[plain_length],entry->master_secret,sizeof(entry->master_secret));
    plain_length+=sizeof(entry->master_secret);
    htls_ticket_put64(&plain[plain_length],entry->timestamp);
    plain_length+=8;

    haes_gcm_context_t gcm;
    if(haes_gcm_set_key(&gcm,context->config.session_ticket_key,(int)(context->config.session_ticket_key_length*8))!=0)
    {
        htls_secure_zero(plain,sizeof(plain));
        return false;
    }
    uint8_t nonce[12];
    htls_random(context,nonce,sizeof(nonce));
    memcpy(ticket,nonce,sizeof(nonce));
    if(!haes_gcm_encrypt(&gcm,nonce,sizeof(nonce),NULL,0,plain,plain_length,ticket+sizeof(nonce),ticket+sizeof(nonce)+plain_length))
    {
        htls_secure_zero(plain,sizeof(plain));
        return false;
    }
    *ticket_length=sizeof(nonce)+plain_length+16;
    htls_secure_zero(plain,sizeof(plain));
    return true;
}

static bool htls_ticket_decrypt(htls_context_t *context,const uint8_t *ticket,size_t ticket_length,htls_session_entry_t *entry)
{
    if((context->config.session_ticket_key==NULL)
            || ((context->config.session_ticket_key_length!=16)
                && (context->config.session_ticket_key_length!=24)
                && (context->config.session_ticket_key_length!=32))
            || (ticket==NULL) || (ticket_length<(12+16+1)))
    {
        return false;
    }
    size_t cipher_length=ticket_length-12-16;
    if(cipher_length>128)
    {
        return false;
    }
    haes_gcm_context_t gcm;
    if(haes_gcm_set_key(&gcm,context->config.session_ticket_key,(int)(context->config.session_ticket_key_length*8))!=0)
    {
        return false;
    }
    uint8_t plain[128];
    if(!haes_gcm_decrypt(&gcm,ticket,12,NULL,0,ticket+12,cipher_length,ticket+12+cipher_length,plain))
    {
        return false;
    }
    bool ok=false;
    size_t offset=0;
    if((cipher_length>=1+1+1+2+1+48+8) && (plain[offset++]==1))
    {
        memset(entry,0,sizeof(*entry));
        entry->prf_hash=plain[offset++];
        entry->use_extended_master_secret=(plain[offset++]!=0);
        entry->cipher_suite=htls_ticket_get16(&plain[offset]);
        offset+=2;
        size_t id_length=plain[offset++];
        if((id_length<=32) && ((offset+id_length+48+8)==cipher_length))
        {
            memcpy(entry->id,&plain[offset],id_length);
            entry->id_length=id_length;
            offset+=id_length;
            memcpy(entry->master_secret,&plain[offset],48);
            offset+=48;
            entry->timestamp=htls_ticket_get64(&plain[offset]);
            int64_t now=htls_time_now();
            if((entry->timestamp<=now+300) && ((now-entry->timestamp)<=86400))
            {
                entry->valid=true;
                ok=true;
            }
        }
    }
    htls_secure_zero(plain,sizeof(plain));
    return ok;
}
