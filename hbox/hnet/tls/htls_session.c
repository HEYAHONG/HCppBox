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
    cache->timeout=86400;
    return cache;
}

static void htls_session_cache_lock(htls_session_cache_t *cache)
{
    if((cache!=NULL) && (cache->lock_callback!=NULL))
    {
        cache->lock_callback(cache->lock_usr);
    }
}

static void htls_session_cache_unlock(htls_session_cache_t *cache)
{
    if((cache!=NULL) && (cache->unlock_callback!=NULL))
    {
        cache->unlock_callback(cache->lock_usr);
    }
}

void htls_session_cache_set_lock(htls_session_cache_t *cache,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr)
{
    if(cache==NULL)
    {
        return;
    }
    cache->lock_callback=lock_callback;
    cache->unlock_callback=unlock_callback;
    cache->lock_usr=usr;
}

void htls_session_cache_set_timeout(htls_session_cache_t *cache,uint32_t timeout)
{
    if(cache==NULL)
    {
        return;
    }
    htls_session_cache_lock(cache);
    cache->timeout=timeout;
    htls_session_cache_unlock(cache);
}

void htls_session_cache_clear(htls_session_cache_t *cache)
{
    if(cache==NULL)
    {
        return;
    }
    htls_session_cache_lock(cache);
    htls_secure_zero(cache->entries,cache->capacity*sizeof(htls_session_entry_t));
    cache->count=0;
    htls_session_cache_unlock(cache);
}

void htls_session_cache_free(htls_session_cache_t *cache)
{
    if(cache==NULL)
    {
        return;
    }
    htls_session_cache_lock(cache);
    if(cache->entries!=NULL)
    {
        htls_secure_zero(cache->entries,cache->capacity*sizeof(htls_session_entry_t));
        hfree(cache->entries);
        cache->entries=NULL;
    }
    htls_session_cache_unlock(cache);
    htls_secure_zero(cache,sizeof(*cache));
    hfree(cache);
}

size_t htls_session_cache_count(const htls_session_cache_t *cache)
{
    if(cache==NULL)
    {
        return 0;
    }
    htls_session_cache_t *mutable_cache=(htls_session_cache_t *)cache;
    htls_session_cache_lock(mutable_cache);
    size_t count=cache->count;
    htls_session_cache_unlock(mutable_cache);
    return count;
}

static htls_session_entry_t *htls_session_cache_find_empty_unlocked(htls_session_cache_t *cache)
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

static bool htls_session_cache_entry_expired(htls_session_cache_t *cache,htls_session_entry_t *entry)
{
    if((cache==NULL) || (entry==NULL) || !entry->valid || (cache->timeout==0))
    {
        return false;
    }
    int64_t now=htls_time_now();
    if((entry->timestamp<0) || (entry->timestamp>now))
    {
        return false;
    }
    return (uint64_t)(now-entry->timestamp) > cache->timeout;
}

static bool htls_session_cache_expire_entry(htls_session_cache_t *cache,size_t index)
{
    if((cache==NULL) || (index>=cache->capacity) || !cache->entries[index].valid)
    {
        return false;
    }
    htls_secure_zero(&cache->entries[index],sizeof(cache->entries[index]));
    if(cache->count>0) cache->count--;
    return true;
}

static htls_session_entry_t *htls_session_cache_find_by_id_unlocked(htls_session_cache_t *cache,const uint8_t *id,size_t id_length)
{
    if((cache==NULL) || (id==NULL) || (id_length==0) || (id_length>32))
    {
        return NULL;
    }
    for(size_t i=0; i<cache->capacity; i++)
    {
        if(cache->entries[i].valid && htls_session_cache_entry_expired(cache,&cache->entries[i]))
        {
            (void)htls_session_cache_expire_entry(cache,i);
            continue;
        }
        if(cache->entries[i].valid
                && (cache->entries[i].id_length==id_length)
                && (memcmp(cache->entries[i].id,id,id_length)==0))
        {
            return &cache->entries[i];
        }
    }
    return NULL;
}

static htls_session_entry_t *htls_session_cache_find_by_host_unlocked(htls_session_cache_t *cache,const char *host)
{
    if((cache==NULL) || (host==NULL) || (host[0]=='\0'))
    {
        return NULL;
    }
    for(size_t i=0; i<cache->capacity; i++)
    {
        if(cache->entries[i].valid && htls_session_cache_entry_expired(cache,&cache->entries[i]))
        {
            (void)htls_session_cache_expire_entry(cache,i);
            continue;
        }
        if(cache->entries[i].valid && (strcmp(cache->entries[i].host,host)==0))
        {
            return &cache->entries[i];
        }
    }
    return NULL;
}

bool htls_session_cache_remove_by_id(htls_session_cache_t *cache,const uint8_t *id,size_t id_length)
{
    if((cache==NULL) || (id==NULL) || (id_length==0) || (id_length>32))
    {
        return false;
    }
    htls_session_cache_lock(cache);
    htls_session_entry_t *entry=htls_session_cache_find_by_id_unlocked(cache,id,id_length);
    bool removed=(entry!=NULL);
    if(removed)
    {
        htls_secure_zero(entry,sizeof(*entry));
        if(cache->count>0) cache->count--;
    }
    htls_session_cache_unlock(cache);
    return removed;
}

bool htls_session_cache_remove_by_host(htls_session_cache_t *cache,const char *host)
{
    if((cache==NULL) || (host==NULL) || (host[0]=='\0'))
    {
        return false;
    }
    htls_session_cache_lock(cache);
    htls_session_entry_t *entry=htls_session_cache_find_by_host_unlocked(cache,host);
    bool removed=(entry!=NULL);
    if(removed)
    {
        htls_secure_zero(entry,sizeof(*entry));
        if(cache->count>0) cache->count--;
    }
    htls_session_cache_unlock(cache);
    return removed;
}

static bool htls_session_cache_get_by_id(htls_session_cache_t *cache,const uint8_t *id,size_t id_length,htls_session_entry_t *entry)
{
    htls_session_cache_lock(cache);
    htls_session_entry_t *found=htls_session_cache_find_by_id_unlocked(cache,id,id_length);
    bool ok=(found!=NULL);
    if(ok && (entry!=NULL))
    {
        *entry=*found;
    }
    htls_session_cache_unlock(cache);
    return ok;
}

static bool htls_session_cache_get_by_host(htls_session_cache_t *cache,const char *host,htls_session_entry_t *entry)
{
    htls_session_cache_lock(cache);
    htls_session_entry_t *found=htls_session_cache_find_by_host_unlocked(cache,host);
    bool ok=(found!=NULL);
    if(ok && (entry!=NULL))
    {
        *entry=*found;
    }
    htls_session_cache_unlock(cache);
    return ok;
}

static bool htls_session_cache_update_ticket(htls_session_cache_t *cache,const char *host,const uint8_t *ticket,size_t ticket_length)
{
    if((cache==NULL) || (host==NULL) || (ticket==NULL) || (ticket_length==0))
    {
        return false;
    }
    htls_session_cache_lock(cache);
    htls_session_entry_t *entry=htls_session_cache_find_by_host_unlocked(cache,host);
    bool ok=false;
    if((entry!=NULL) && (ticket_length<=sizeof(entry->ticket)))
    {
        memcpy(entry->ticket,ticket,ticket_length);
        entry->ticket_length=ticket_length;
        entry->has_ticket=true;
        ok=true;
    }
    htls_session_cache_unlock(cache);
    return ok;
}

static void htls_session_cache_remove_by_id_unlocked(htls_session_cache_t *cache,const uint8_t *id,size_t id_length)
{
    htls_session_entry_t *entry=htls_session_cache_find_by_id_unlocked(cache,id,id_length);
    if(entry!=NULL)
    {
        htls_secure_zero(entry,sizeof(*entry));
        if(cache->count>0) cache->count--;
    }
}

static void htls_session_cache_remove_by_host_unlocked(htls_session_cache_t *cache,const char *host)
{
    htls_session_entry_t *entry=htls_session_cache_find_by_host_unlocked(cache,host);
    if(entry!=NULL)
    {
        htls_secure_zero(entry,sizeof(*entry));
        if(cache->count>0) cache->count--;
    }
}

static bool htls_session_cache_put_unlocked(htls_session_cache_t *cache,const htls_session_entry_t *session)
{
    if((cache==NULL) || (session==NULL) || (session->id_length==0) || (session->id_length>32))
    {
        return false;
    }
    htls_session_entry_t *entry=htls_session_cache_find_by_id_unlocked(cache,session->id,session->id_length);
    if(entry==NULL)
    {
        if(session->host[0]!='\0')
        {
            entry=htls_session_cache_find_by_host_unlocked(cache,session->host);
        }
    }
    if(entry==NULL)
    {
        entry=htls_session_cache_find_empty_unlocked(cache);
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

static bool htls_session_cache_put(htls_session_cache_t *cache,const htls_session_entry_t *session)
{
    htls_session_cache_lock(cache);
    bool ok=htls_session_cache_put_unlocked(cache,session);
    htls_session_cache_unlock(cache);
    return ok;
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

static bool htls_session_revocation_valid(const htls_context_t *context,const htls_session_entry_t *entry)
{
    if((context==NULL) || (entry==NULL))
    {
        return false;
    }
    if(!htls_revocation_policy_active(&context->config))
    {
        return true;
    }
    if(!entry->revocation_checked)
    {
        return false;
    }
    uint32_t max_age=context->config.revocation_max_age;
    if(max_age==0)
    {
        max_age=86400;
    }
    int64_t now=htls_time_now();
    if((entry->revocation_check_time<0) || (entry->revocation_check_time>now))
    {
        return false;
    }
    return (now-entry->revocation_check_time)<=(int64_t)max_age;
}

static void htls_session_entry_set_revocation(const htls_context_t *context,htls_session_entry_t *entry)
{
    if((context==NULL) || (entry==NULL))
    {
        return;
    }
    if(htls_revocation_policy_active(&context->config))
    {
        entry->revocation_checked=true;
        entry->revocation_check_time=htls_time_now();
    }
    else
    {
        entry->revocation_checked=false;
        entry->revocation_check_time=0;
    }
}

static void htls_session_cache_invalidate_context(htls_context_t *context)
{
    if((context==NULL) || (context->config.session_cache==NULL))
    {
        return;
    }
    if(context->error==HTLS_ERROR_IO)
    {
        /* 网络错误不清理会话缓存,避免瞬时故障导致会话丢失。 */
        return;
    }
    if(context->role==HTLS_ROLE_CLIENT)
    {
        if(context->resume_requested && (context->config.server_name!=NULL))
        {
            (void)htls_session_cache_remove_by_host(context->config.session_cache,context->config.server_name);
        }
    }
    else if(context->role==HTLS_ROLE_SERVER)
    {
        if(context->resuming && (context->session_id_length>0))
        {
            (void)htls_session_cache_remove_by_id(context->config.session_cache,context->session_id,context->session_id_length);
        }
    }
}

static size_t htls_session_ticket_key_count(const htls_config_t *config)
{
    if((config!=NULL) && (config->session_ticket_keys!=NULL) && (config->session_ticket_key_count>0))
    {
        return config->session_ticket_key_count;
    }
    if((config!=NULL) && (config->session_ticket_key!=NULL) && (config->session_ticket_key_length>0))
    {
        return 1;
    }
    return 0;
}

static const uint8_t *htls_session_ticket_key_at(const htls_config_t *config,size_t index)
{
    if((config==NULL) || (index>=htls_session_ticket_key_count(config)))
    {
        return NULL;
    }
    if((config->session_ticket_keys!=NULL) && (config->session_ticket_key_count>0))
    {
        return config->session_ticket_keys+index*config->session_ticket_key_length;
    }
    return config->session_ticket_key;
}

static bool htls_session_ticket_enabled(const htls_config_t *config)
{
    return htls_session_ticket_key_count(config)>0;
}

static bool htls_ticket_encrypt(htls_context_t *context,const htls_session_entry_t *entry,uint8_t *ticket,size_t *ticket_length)
{
    const uint8_t *ticket_key=htls_session_ticket_key_at(&context->config,0);
    size_t ticket_key_length=context->config.session_ticket_key_length;
    if((ticket_key==NULL)
            || ((ticket_key_length!=16)
                && (ticket_key_length!=24)
                && (ticket_key_length!=32))
            || (entry->id_length>32))
    {
        return false;
    }
    uint8_t plain[128];
    size_t plain_length=0;
    plain[plain_length++]=2;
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
    plain[plain_length++]=entry->revocation_checked?1:0;
    htls_ticket_put64(&plain[plain_length],entry->revocation_check_time);
    plain_length+=8;

    haes_gcm_context_t gcm;
    if(haes_gcm_set_key(&gcm,ticket_key,(int)(ticket_key_length*8))!=0)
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

static bool htls_ticket_decrypt_with_key(htls_context_t *context,const uint8_t *ticket_key,size_t ticket_key_length,const uint8_t *ticket,size_t ticket_length,htls_session_entry_t *entry)
{
    if((ticket_key==NULL)
            || ((ticket_key_length!=16)
                && (ticket_key_length!=24)
                && (ticket_key_length!=32))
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
    if(haes_gcm_set_key(&gcm,ticket_key,(int)(ticket_key_length*8))!=0)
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
    if((cipher_length>=1+1+1+2+1+48+8) && ((plain[offset]==1) || (plain[offset]==2)))
    {
        uint8_t version=plain[offset++];
        memset(entry,0,sizeof(*entry));
        entry->prf_hash=plain[offset++];
        entry->use_extended_master_secret=(plain[offset++]!=0);
        entry->cipher_suite=htls_ticket_get16(&plain[offset]);
        offset+=2;
        size_t id_length=plain[offset++];
        size_t trailing=8+((version>=2)?9:0);
        if((id_length<=32) && ((offset+id_length+48+trailing)==cipher_length))
        {
            memcpy(entry->id,&plain[offset],id_length);
            entry->id_length=id_length;
            offset+=id_length;
            memcpy(entry->master_secret,&plain[offset],48);
            offset+=48;
            entry->timestamp=htls_ticket_get64(&plain[offset]);
            offset+=8;
            if(version>=2)
            {
                entry->revocation_checked=(plain[offset++]!=0);
                entry->revocation_check_time=htls_ticket_get64(&plain[offset]);
            }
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

static bool htls_ticket_decrypt(htls_context_t *context,const uint8_t *ticket,size_t ticket_length,htls_session_entry_t *entry)
{
    size_t key_count=htls_session_ticket_key_count(&context->config);
    for(size_t i=0; i<key_count; i++)
    {
        const uint8_t *ticket_key=htls_session_ticket_key_at(&context->config,i);
        if(htls_ticket_decrypt_with_key(context,ticket_key,context->config.session_ticket_key_length,ticket,ticket_length,entry))
        {
            return true;
        }
    }
    return false;
}
