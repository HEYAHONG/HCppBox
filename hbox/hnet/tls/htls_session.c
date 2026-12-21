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

static bool htls_session_cache_save_persistent_internal(htls_session_cache_t *cache,bool explicit_call);
static bool htls_session_cache_export_internal(htls_session_cache_t *cache,const htls_persist_config_t *persist,
        bool store_flag,uint8_t **blob,size_t *blob_length);
static bool htls_session_cache_import_internal(htls_session_cache_t *cache,const htls_persist_config_t *persist,
        const uint8_t *blob,size_t blob_length,bool *skipped_expired);
static bool htls_ticket_key_ring_save_internal(htls_ticket_key_ring_t *ring);
static bool htls_replay_cache_export_internal(const htls_persist_config_t *persist,bool store_flag,
        uint8_t **blob,size_t *blob_length);
static bool htls_replay_cache_import_internal(const htls_persist_config_t *persist,
        const uint8_t *blob,size_t blob_length,bool *skipped_expired);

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
    cache->htls_tls_entries=(htls_session_entry_t *)hmalloc(capacity*sizeof(htls_session_entry_t));
    if(cache->htls_tls_entries==NULL)
    {
        hfree(cache);
        return NULL;
    }
    memset(cache->htls_tls_entries,0,capacity*sizeof(htls_session_entry_t));
    cache->htls_tls_capacity=capacity;
    cache->htls_tls_timeout=86400;
    cache->htls_tls_next_sequence=1;
    return cache;
}

static int htls_session_cache_lock(htls_session_cache_t *cache)
{
    if(cache==NULL)
    {
        return 0;
    }
    return htls_lock_acquire(cache->lock_callback,cache->unlock_callback,cache->lock_usr);
}

static void htls_session_cache_unlock(htls_session_cache_t *cache,int lock_token)
{
    if((cache==NULL) || (lock_token==0))
    {
        return;
    }
    htls_lock_release(lock_token,cache->unlock_callback,cache->lock_usr);
}

void htls_session_cache_set_lock(htls_session_cache_t *cache,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr)
{
    if(cache==NULL)
    {
        return;
    }
    htls_unlock_callback_t old_unlock=cache->unlock_callback;
    void *old_usr=cache->lock_usr;
    int lock_token=htls_lock_acquire(cache->lock_callback,cache->unlock_callback,cache->lock_usr);
    cache->lock_callback=lock_callback;
    cache->unlock_callback=unlock_callback;
    cache->lock_usr=usr;
    htls_lock_release(lock_token,old_unlock,old_usr);
}

void htls_session_cache_set_timeout(htls_session_cache_t *cache,uint32_t timeout)
{
    if(cache==NULL)
    {
        return;
    }
    int lock_token=htls_session_cache_lock(cache);
    cache->htls_tls_timeout=timeout;
    htls_session_cache_unlock(cache,lock_token);
}

void htls_session_cache_clear(htls_session_cache_t *cache)
{
    if(cache==NULL)
    {
        return;
    }
    int lock_token=htls_session_cache_lock(cache);
    htls_secure_zero(cache->htls_tls_entries,cache->htls_tls_capacity*sizeof(htls_session_entry_t));
    cache->htls_tls_count=0;
    cache->htls_tls_next_sequence=1;
    htls_session_cache_unlock(cache,lock_token);
    (void)htls_session_cache_save_persistent_internal(cache,true);
}

void htls_session_cache_free(htls_session_cache_t *cache)
{
    if(cache==NULL)
    {
        return;
    }
    htls_unlock_callback_t unlock_callback=cache->unlock_callback;
    void *lock_usr=cache->lock_usr;
    int lock_token=htls_lock_acquire(cache->lock_callback,cache->unlock_callback,cache->lock_usr);
    if(cache->htls_tls_entries!=NULL)
    {
        htls_secure_zero(cache->htls_tls_entries,cache->htls_tls_capacity*sizeof(htls_session_entry_t));
        hfree(cache->htls_tls_entries);
        cache->htls_tls_entries=NULL;
    }
    htls_secure_zero(cache,sizeof(*cache));
    htls_lock_release(lock_token,unlock_callback,lock_usr);
    hfree(cache);
}

size_t htls_session_cache_count(const htls_session_cache_t *cache)
{
    if(cache==NULL)
    {
        return 0;
    }
    htls_session_cache_t *mutable_cache=(htls_session_cache_t *)cache;
    int lock_token=htls_session_cache_lock(mutable_cache);
    size_t count=cache->htls_tls_count;
    htls_session_cache_unlock(mutable_cache,lock_token);
    return count;
}

static bool htls_session_cache_entry_is_ticket(const htls_session_entry_t *entry)
{
    return (entry!=NULL) && entry->flags.valid && entry->flags.tls13 && entry->flags.has_ticket;
}

static bool htls_session_cache_entry_older(const htls_session_entry_t *left,const htls_session_entry_t *right)
{
    if(left->htls_tls_sequence!=right->htls_tls_sequence)
    {
        return left->htls_tls_sequence<right->htls_tls_sequence;
    }
    return left->htls_tls_timestamp<right->htls_tls_timestamp;
}

static bool htls_session_cache_entry_better(const htls_session_entry_t *left,const htls_session_entry_t *right)
{
    bool left_ticket=htls_session_cache_entry_is_ticket(left);
    bool right_ticket=htls_session_cache_entry_is_ticket(right);
    if(left_ticket!=right_ticket)
    {
        return left_ticket;
    }
    return htls_session_cache_entry_older(right,left);
}

static htls_session_entry_t *htls_session_cache_find_empty_unlocked(htls_session_cache_t *cache)
{
    for(size_t i=0; i<cache->htls_tls_capacity; i++)
    {
        if(!cache->htls_tls_entries[i].flags.valid)
        {
            return &cache->htls_tls_entries[i];
        }
    }
    htls_session_entry_t *oldest=&cache->htls_tls_entries[0];
    for(size_t i=1; i<cache->htls_tls_capacity; i++)
    {
        if(htls_session_cache_entry_older(&cache->htls_tls_entries[i],oldest))
        {
            oldest=&cache->htls_tls_entries[i];
        }
    }
    return oldest;
}

static bool htls_session_cache_entry_expired(htls_session_cache_t *cache,htls_session_entry_t *entry)
{
    if((cache==NULL) || (entry==NULL) || !entry->flags.valid)
    {
        return false;
    }
    int64_t now=htls_time_now();
    if((entry->htls_tls_timestamp<0) || (entry->htls_tls_timestamp>now))
    {
        return false;
    }
    uint64_t age=(uint64_t)(now-entry->htls_tls_timestamp);
    if((cache->htls_tls_timeout!=0) && (age>cache->htls_tls_timeout))
    {
        return true;
    }
    if(entry->flags.tls13 && entry->flags.has_ticket)
    {
        uint32_t lifetime=entry->ticket_lifetime;
        if(lifetime==0)
        {
            return true;
        }
        if(lifetime>HTLS_TLS13_TICKET_MAX_LIFETIME)
        {
            lifetime=HTLS_TLS13_TICKET_MAX_LIFETIME;
        }
        if(age>lifetime)
        {
            return true;
        }
    }
    return false;
}

static bool htls_session_cache_expire_entry(htls_session_cache_t *cache,size_t index)
{
    if((cache==NULL) || (index>=cache->htls_tls_capacity) || !cache->htls_tls_entries[index].flags.valid)
    {
        return false;
    }
    htls_secure_zero(&cache->htls_tls_entries[index],sizeof(cache->htls_tls_entries[index]));
    if(cache->htls_tls_count>0) cache->htls_tls_count--;
    return true;
}

static htls_session_entry_t *htls_session_cache_find_by_id_unlocked(htls_session_cache_t *cache,const uint8_t *id,size_t id_length)
{
    if((cache==NULL) || (id==NULL) || (id_length==0) || (id_length>32))
    {
        return NULL;
    }
    for(size_t i=0; i<cache->htls_tls_capacity; i++)
    {
        if(cache->htls_tls_entries[i].flags.valid && htls_session_cache_entry_expired(cache,&cache->htls_tls_entries[i]))
        {
            (void)htls_session_cache_expire_entry(cache,i);
            continue;
        }
        if(cache->htls_tls_entries[i].flags.valid
                && (cache->htls_tls_entries[i].id_length==id_length)
                && (memcmp(cache->htls_tls_entries[i].id,id,id_length)==0))
        {
            return &cache->htls_tls_entries[i];
        }
    }
    return NULL;
}

static htls_session_entry_t *htls_session_cache_find_by_host_filtered_unlocked(htls_session_cache_t *cache,const char *host,int mode)
{
    if((cache==NULL) || (host==NULL) || (host[0]=='\0'))
    {
        return NULL;
    }
    htls_session_entry_t *best=NULL;
    for(size_t i=0; i<cache->htls_tls_capacity; i++)
    {
        if(cache->htls_tls_entries[i].flags.valid && htls_session_cache_entry_expired(cache,&cache->htls_tls_entries[i]))
        {
            (void)htls_session_cache_expire_entry(cache,i);
            continue;
        }
        if(!cache->htls_tls_entries[i].flags.valid || (strcmp(cache->htls_tls_entries[i].htls_tls_host,host)!=0))
        {
            continue;
        }
        if((mode==2) && cache->htls_tls_entries[i].flags.tls13)
        {
            /* 仅TLS1.2/1.1能力时跳过TLS1.3票据条目。 */
            continue;
        }
        if((best==NULL) || htls_session_cache_entry_better(&cache->htls_tls_entries[i],best))
        {
            best=&cache->htls_tls_entries[i];
        }
    }
    return best;
}

static htls_session_entry_t *htls_session_cache_find_by_host_unlocked(htls_session_cache_t *cache,const char *host)
{
    return htls_session_cache_find_by_host_filtered_unlocked(cache,host,0);
}

bool htls_session_cache_remove_by_id(htls_session_cache_t *cache,const uint8_t *id,size_t id_length)
{
    if((cache==NULL) || (id==NULL) || (id_length==0) || (id_length>32))
    {
        return false;
    }
    int lock_token=htls_session_cache_lock(cache);
    htls_session_entry_t *entry=htls_session_cache_find_by_id_unlocked(cache,id,id_length);
    bool removed=(entry!=NULL);
    if(removed)
    {
        htls_secure_zero(entry,sizeof(*entry));
        if(cache->htls_tls_count>0) cache->htls_tls_count--;
    }
    htls_session_cache_unlock(cache,lock_token);
    if(removed)
    {
        (void)htls_session_cache_save_persistent_internal(cache,false);
    }
    return removed;
}

bool htls_session_cache_remove_by_host(htls_session_cache_t *cache,const char *host)
{
    if((cache==NULL) || (host==NULL) || (host[0]=='\0'))
    {
        return false;
    }
    int lock_token=htls_session_cache_lock(cache);
    bool removed=false;
    for(size_t i=0; i<cache->htls_tls_capacity; i++)
    {
        if(cache->htls_tls_entries[i].flags.valid
                && (strcmp(cache->htls_tls_entries[i].htls_tls_host,host)==0))
        {
            htls_secure_zero(&cache->htls_tls_entries[i],sizeof(cache->htls_tls_entries[i]));
            if(cache->htls_tls_count>0) cache->htls_tls_count--;
            removed=true;
        }
    }
    htls_session_cache_unlock(cache,lock_token);
    if(removed)
    {
        (void)htls_session_cache_save_persistent_internal(cache,false);
    }
    return removed;
}

static bool htls_session_cache_get_by_id(htls_session_cache_t *cache,const uint8_t *id,size_t id_length,htls_session_entry_t *entry)
{
    if(cache==NULL)
    {
        return false;
    }
    int lock_token=htls_session_cache_lock(cache);
    size_t count_before=cache->htls_tls_count;
    htls_session_entry_t *found=htls_session_cache_find_by_id_unlocked(cache,id,id_length);
    bool ok=(found!=NULL);
    if(ok && (entry!=NULL))
    {
        *entry=*found;
    }
    bool expired=(cache->htls_tls_count<count_before);
    htls_session_cache_unlock(cache,lock_token);
    if(expired)
    {
        (void)htls_session_cache_save_persistent_internal(cache,false);
    }
    return ok;
}

static bool htls_session_cache_get_by_host(htls_session_cache_t *cache,const char *host,bool tls13_capable,htls_session_entry_t *entry)
{
    if(cache==NULL)
    {
        return false;
    }
    int lock_token=htls_session_cache_lock(cache);
    size_t count_before=cache->htls_tls_count;
    htls_session_entry_t *found=htls_session_cache_find_by_host_filtered_unlocked(cache,host,tls13_capable?1:2);
    bool ok=(found!=NULL);
    if(ok && (entry!=NULL))
    {
        *entry=*found;
    }
    bool expired=(cache->htls_tls_count<count_before);
    htls_session_cache_unlock(cache,lock_token);
    if(expired)
    {
        (void)htls_session_cache_save_persistent_internal(cache,false);
    }
    return ok;
}

static bool htls_session_cache_update_ticket(htls_session_cache_t *cache,const char *host,const uint8_t *ticket,size_t ticket_length)
{
    if((cache==NULL) || (host==NULL) || (ticket==NULL) || (ticket_length==0))
    {
        return false;
    }
    int lock_token=htls_session_cache_lock(cache);
    htls_session_entry_t *entry=htls_session_cache_find_by_host_unlocked(cache,host);
    bool ok=false;
    if((entry!=NULL) && (ticket_length<=sizeof(entry->htls_tls_ticket)))
    {
        memcpy(entry->htls_tls_ticket,ticket,ticket_length);
        entry->ticket_length=ticket_length;
        entry->flags.has_ticket=true;
        ok=true;
    }
    htls_session_cache_unlock(cache,lock_token);
    if(ok)
    {
        (void)htls_session_cache_save_persistent_internal(cache,false);
    }
    return ok;
}

static bool htls_session_cache_put_unlocked(htls_session_cache_t *cache,const htls_session_entry_t *session,bool preserve_metadata)
{
    if((cache==NULL) || (session==NULL) || (session->id_length==0) || (session->id_length>32))
    {
        return false;
    }
    bool ticket_entry=session->flags.tls13 && session->flags.has_ticket;
    htls_session_entry_t *entry=htls_session_cache_find_by_id_unlocked(cache,session->id,session->id_length);
    if((entry==NULL) && ticket_entry && (session->htls_tls_host[0]!='\0'))
    {
        /* 同一host的相同ticket视为重复投递，更新原条目而不是新增。 */
        for(size_t i=0; i<cache->htls_tls_capacity; i++)
        {
            htls_session_entry_t *candidate=&cache->htls_tls_entries[i];
            if(!htls_session_cache_entry_is_ticket(candidate))
            {
                continue;
            }
            if(strcmp(candidate->htls_tls_host,session->htls_tls_host)!=0)
            {
                continue;
            }
            if((candidate->ticket_length==session->ticket_length)
                    && (candidate->ticket_length>0)
                    && (memcmp(candidate->htls_tls_ticket,session->htls_tls_ticket,session->ticket_length)==0))
            {
                entry=candidate;
                break;
            }
        }
    }
    if((entry==NULL) && !ticket_entry && (session->htls_tls_host[0]!='\0'))
    {
        entry=htls_session_cache_find_by_host_unlocked(cache,session->htls_tls_host);
    }
    bool slot_counted=false;
    if((entry==NULL) && ticket_entry && (session->htls_tls_host[0]!='\0'))
    {
        size_t ticket_count=0;
        htls_session_entry_t *oldest_ticket=NULL;
        for(size_t i=0; i<cache->htls_tls_capacity; i++)
        {
            htls_session_entry_t *candidate=&cache->htls_tls_entries[i];
            if(!htls_session_cache_entry_is_ticket(candidate))
            {
                continue;
            }
            if(strcmp(candidate->htls_tls_host,session->htls_tls_host)!=0)
            {
                continue;
            }
            ticket_count++;
            if((oldest_ticket==NULL) || htls_session_cache_entry_older(candidate,oldest_ticket))
            {
                oldest_ticket=candidate;
            }
        }
        if((ticket_count>=HTLS_SESSION_CACHE_TICKETS_PER_HOST) && (oldest_ticket!=NULL))
        {
            entry=oldest_ticket;
        }
    }
    if(entry!=NULL)
    {
        slot_counted=entry->flags.valid;
    }
    if(entry==NULL)
    {
        entry=htls_session_cache_find_empty_unlocked(cache);
        if(entry==NULL)
        {
            return false;
        }
        slot_counted=entry->flags.valid;
    }
    if(entry!=NULL)
    {
        htls_secure_zero(entry,sizeof(*entry));
    }
    *entry=*session;
    entry->flags.valid=true;
    if(!preserve_metadata)
    {
        hgettimeofday_timeval_t now;
        memset(&now,0,sizeof(now));
        if(hgettimeofday(&now,NULL)==0)
        {
            entry->htls_tls_timestamp=(int64_t)now.tv_sec;
        }
        else
        {
            entry->htls_tls_timestamp=0;
        }
    }
    if(cache->htls_tls_next_sequence==0)
    {
        cache->htls_tls_next_sequence=1;
    }
    if(!preserve_metadata)
    {
        entry->htls_tls_sequence=cache->htls_tls_next_sequence++;
    }
    else if(entry->htls_tls_sequence==0)
    {
        entry->htls_tls_sequence=cache->htls_tls_next_sequence++;
    }
    else if(entry->htls_tls_sequence>=cache->htls_tls_next_sequence)
    {
        cache->htls_tls_next_sequence=entry->htls_tls_sequence+1;
        if(cache->htls_tls_next_sequence==0)
        {
            cache->htls_tls_next_sequence=1;
        }
    }
    if(!slot_counted)
    {
        cache->htls_tls_count++;
    }
    return true;
}

static bool htls_session_cache_put(htls_session_cache_t *cache,const htls_session_entry_t *session)
{
    int lock_token=htls_session_cache_lock(cache);
    bool ok=htls_session_cache_put_unlocked(cache,session,false);
    htls_session_cache_unlock(cache,lock_token);
    if(ok)
    {
        (void)htls_session_cache_save_persistent_internal(cache,false);
    }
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

static void htls_ticket_put32(uint8_t *data,uint32_t value)
{
    data[0]=(uint8_t)(value>>24);
    data[1]=(uint8_t)(value>>16);
    data[2]=(uint8_t)(value>>8);
    data[3]=(uint8_t)value;
}

static uint32_t htls_ticket_get32(const uint8_t *data)
{
    return ((uint32_t)data[0]<<24)|((uint32_t)data[1]<<16)|((uint32_t)data[2]<<8)|data[3];
}

static bool htls_session_revocation_valid(const htls_context_t *context,const htls_session_entry_t *entry)
{
    if((context==NULL) || (entry==NULL))
    {
        return false;
    }
    if(!htls_revocation_policy_active(&context->htls_tls_config))
    {
        return true;
    }
    if(!entry->flags.revocation_checked)
    {
        return false;
    }
    uint32_t max_age=context->htls_tls_config.revocation_max_age;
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
    if(htls_revocation_policy_active(&context->htls_tls_config))
    {
        entry->flags.revocation_checked=true;
        entry->revocation_check_time=htls_time_now();
    }
    else
    {
        entry->flags.revocation_checked=false;
        entry->revocation_check_time=0;
    }
}

static void htls_session_entry_set_binding(const htls_context_t *context,htls_session_entry_t *entry)
{
    if((context==NULL) || (entry==NULL))
    {
        return;
    }
    size_t alpn_length=strlen(context->alpn_protocol);
    if(alpn_length>sizeof(entry->alpn))
    {
        alpn_length=sizeof(entry->alpn);
    }
    entry->alpn_length=alpn_length;
    if(alpn_length>0)
    {
        memcpy(entry->alpn,context->alpn_protocol,alpn_length);
    }
    size_t sni_length=0;
    if(context->flags.server_name_set)
    {
        sni_length=strlen(context->server_name);
    }
    else if((context->htls_tls_role==HTLS_ROLE_CLIENT) && (context->htls_tls_config.server_name!=NULL))
    {
        /* 客户端不设置server_name_set，绑定使用配置的SNI。 */
        sni_length=strlen(context->htls_tls_config.server_name);
    }
    if(sni_length>sizeof(entry->sni))
    {
        sni_length=sizeof(entry->sni);
    }
    entry->sni_length=sni_length;
    if(sni_length>0)
    {
        if(context->flags.server_name_set)
        {
            memcpy(entry->sni,context->server_name,sni_length);
        }
        else
        {
            memcpy(entry->sni,context->htls_tls_config.server_name,sni_length);
        }
    }
}

static bool htls_session_entry_binding_matches(const htls_context_t *context,const htls_session_entry_t *entry)
{
    if((context==NULL) || (entry==NULL))
    {
        return false;
    }
    size_t alpn_length=strlen(context->alpn_protocol);
    size_t sni_length=context->flags.server_name_set?strlen(context->server_name):0;
    if((entry->alpn_length!=alpn_length) || (entry->sni_length!=sni_length))
    {
        return false;
    }
    if((alpn_length>0) && (memcmp(entry->alpn,context->alpn_protocol,alpn_length)!=0))
    {
        return false;
    }
    if((sni_length>0) && (memcmp(entry->sni,context->server_name,sni_length)!=0))
    {
        return false;
    }
    return true;
}

static bool htls_session_entry_binding_matches_client(const htls_context_t *context,const htls_session_entry_t *entry)
{
    if((context==NULL) || (entry==NULL))
    {
        return false;
    }
    const char *server_name=context->htls_tls_config.server_name;
    size_t sni_length=(server_name!=NULL)?strlen(server_name):0;
    if(entry->sni_length!=sni_length)
    {
        return false;
    }
    if((sni_length>0) && (memcmp(entry->sni,server_name,sni_length)!=0))
    {
        return false;
    }
    if(entry->alpn_length==0)
    {
        return true;
    }
    if((context->htls_tls_config.alpn_protocols==NULL)
            || (context->htls_tls_config.alpn_protocol_count==0))
    {
        return false;
    }
    for(size_t i=0; i<context->htls_tls_config.alpn_protocol_count; i++)
    {
        const char *protocol=context->htls_tls_config.alpn_protocols[i];
        if(protocol==NULL)
        {
            continue;
        }
        size_t protocol_length=strlen(protocol);
        if((protocol_length==entry->alpn_length)
                && (memcmp(protocol,entry->alpn,protocol_length)==0))
        {
            return true;
        }
    }
    return false;
}

static bool htls_session_entry_tls13_ticket_valid_at(const htls_session_entry_t *entry,int64_t now)
{
    if((entry==NULL) || !entry->flags.tls13 || !entry->flags.has_ticket || (entry->ticket_length==0))
    {
        return false;
    }
    uint32_t lifetime=entry->ticket_lifetime;
    if(lifetime==0)
    {
        return false;
    }
    if(lifetime>HTLS_TLS13_TICKET_MAX_LIFETIME)
    {
        lifetime=HTLS_TLS13_TICKET_MAX_LIFETIME;
    }
    if((entry->htls_tls_timestamp>0) && (now>=entry->htls_tls_timestamp)
            && ((uint64_t)(now-entry->htls_tls_timestamp)>(uint64_t)lifetime))
    {
        return false;
    }
    return true;
}

/* TLS与QUIC共用的TLS1.3 NewSessionTicket解析与缓存写入。 */
static bool htls_session_cache_store_tls13_new_session_ticket(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    if((context==NULL) || (context->tls13_state==NULL) || (context->tls13_state->psk_state==NULL)
            || (context->tls13_resumption_secret_length==0)
            || (context->htls_tls_config.session_cache==NULL)
            || (context->htls_tls_config.server_name==NULL)
            || (body==NULL) || (body_length<6))
    {
        return false;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint32_t ticket_lifetime=htls_reader_u32(&reader);
    uint32_t ticket_age_add=htls_reader_u32(&reader);
    uint8_t nonce_length=htls_reader_u8(&reader);
    const uint8_t *nonce=htls_reader_bytes(&reader,nonce_length);
    uint16_t ticket_length=htls_reader_u16(&reader);
    const uint8_t *ticket=htls_reader_bytes(&reader,ticket_length);
    uint16_t extensions_length=htls_reader_u16(&reader);
    const uint8_t *extensions=htls_reader_bytes(&reader,extensions_length);
    if(!reader.flags.ok || (nonce==NULL) || (ticket==NULL) || (extensions==NULL)
            || (nonce_length>sizeof(((htls_session_entry_t *)0)->ticket_nonce))
            || (ticket_length==0)
            || (ticket_length>sizeof(((htls_session_entry_t *)0)->htls_tls_ticket))
            || (ticket_lifetime==0))
    {
        return false;
    }
    if(ticket_lifetime>HTLS_TLS13_TICKET_MAX_LIFETIME)
    {
        ticket_lifetime=HTLS_TLS13_TICKET_MAX_LIFETIME;
    }
    htls_session_entry_t entry;
    memset(&entry,0,sizeof(entry));
    entry.flags.valid=true;
    entry.flags.tls13=true;
    (void)htls_copy_host(entry.htls_tls_host,sizeof(entry.htls_tls_host),
                         context->htls_tls_config.server_name);
    entry.id_length=32;
    htls_random(context,entry.id,entry.id_length);
    entry.cipher_suite=context->cipher_suite;
    entry.prf_hash=context->prf_hash;
    memcpy(entry.resumption_secret,context->tls13_resumption_secret,context->tls13_resumption_secret_length);
    memcpy(entry.ticket_nonce,nonce,nonce_length);
    entry.ticket_nonce_length=nonce_length;
    entry.ticket_age_add=ticket_age_add;
    entry.ticket_lifetime=ticket_lifetime;
    memcpy(entry.htls_tls_ticket,ticket,ticket_length);
    entry.ticket_length=ticket_length;
    entry.flags.has_ticket=true;
    htls_reader_t nst_ext_reader;
    htls_reader_init(&nst_ext_reader,extensions,extensions_length);
    while(nst_ext_reader.htls_tls_offset+4<=nst_ext_reader.htls_tls_length)
    {
        uint16_t nst_ext_type=htls_reader_u16(&nst_ext_reader);
        uint16_t nst_ext_length=htls_reader_u16(&nst_ext_reader);
        const uint8_t *nst_ext_data=htls_reader_bytes(&nst_ext_reader,nst_ext_length);
        if(!nst_ext_reader.flags.ok || (nst_ext_data==NULL))
        {
            break;
        }
        if((nst_ext_type==HTLS_EXTENSION_EARLY_DATA) && (nst_ext_length==4))
        {
            entry.max_early_data=((uint32_t)nst_ext_data[0]<<24)|((uint32_t)nst_ext_data[1]<<16)|((uint32_t)nst_ext_data[2]<<8)|nst_ext_data[3];
        }
    }
    entry.htls_tls_timestamp=htls_time_now();
    htls_session_entry_set_binding(context,&entry);
    htls_session_entry_set_revocation(context,&entry);
    bool stored=htls_session_cache_put(context->htls_tls_config.session_cache,&entry);
    return stored;
}

static void htls_session_cache_invalidate_context(htls_context_t *context)
{
    if((context==NULL) || (context->htls_tls_config.session_cache==NULL))
    {
        return;
    }
    if(context->htls_tls_error==HTLS_ERROR_IO)
    {
        /* 网络错误不清理会话缓存,避免瞬时故障导致会话丢失。 */
        return;
    }
    if(context->htls_tls_role==HTLS_ROLE_CLIENT)
    {
        if(context->flags.resume_requested && (context->htls_tls_config.server_name!=NULL))
        {
            (void)htls_session_cache_remove_by_host(context->htls_tls_config.session_cache,context->htls_tls_config.server_name);
        }
    }
    else if(context->htls_tls_role==HTLS_ROLE_SERVER)
    {
        if(context->flags.resuming && (context->session_id_length>0))
        {
            (void)htls_session_cache_remove_by_id(context->htls_tls_config.session_cache,context->session_id,context->session_id_length);
        }
    }
}

static size_t htls_session_ticket_key_count(const htls_tls_config_t *config)
{
    if((config!=NULL) && (config->ticket_key_ring!=NULL))
    {
        return htls_ticket_key_ring_key_count(config->ticket_key_ring);
    }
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

static bool htls_session_ticket_key_copy(const htls_tls_config_t *config,size_t index,uint8_t *key,size_t *key_length)
{
    if((config==NULL) || (key==NULL) || (key_length==NULL))
    {
        return false;
    }
    if(config->ticket_key_ring!=NULL)
    {
        return htls_ticket_key_ring_copy_key(config->ticket_key_ring,index,key,key_length);
    }
    size_t count=htls_session_ticket_key_count(config);
    if((index>=count) || (config->session_ticket_key_length==0)
            || (config->session_ticket_key_length>sizeof(((htls_ticket_key_ring_t *)0)->keys[0])))
    {
        return false;
    }
    const uint8_t *source=NULL;
    if((config->session_ticket_keys!=NULL) && (config->session_ticket_key_count>0))
    {
        source=config->session_ticket_keys+index*config->session_ticket_key_length;
    }
    else
    {
        source=config->session_ticket_key;
    }
    if(source==NULL)
    {
        return false;
    }
    memcpy(key,source,config->session_ticket_key_length);
    *key_length=config->session_ticket_key_length;
    return true;
}

static bool htls_session_ticket_enabled(const htls_tls_config_t *config)
{
    return htls_session_ticket_key_count(config)>0;
}

/* 票据版本：4为TLS1.3，5为TLS1.2；旧版票据不含ALPN/SNI绑定，拒绝恢复。 */
#define HTLS_TICKET_VERSION_TLS13   4
#define HTLS_TICKET_VERSION_TLS12   5
#define HTLS_TICKET_FLAG_REVOCATION 0x01
#define HTLS_TICKET_FLAG_ALPN       0x02
#define HTLS_TICKET_FLAG_SNI        0x04
#define HTLS_TICKET_FLAG_EMS        0x08

static bool htls_ticket_encrypt(htls_context_t *context,const htls_session_entry_t *entry,uint8_t *ticket,size_t *ticket_length)
{
    uint8_t ticket_key[32];
    size_t ticket_key_length=0;
    if((ticket==NULL) || (ticket_length==NULL)
            || !htls_session_ticket_key_copy(&context->htls_tls_config,0,ticket_key,&ticket_key_length)
            || ((ticket_key_length!=16)
                && (ticket_key_length!=24)
                && (ticket_key_length!=32))
            || (entry->id_length>32))
    {
        htls_secure_zero(ticket_key,sizeof(ticket_key));
        return false;
    }
    bool result=false;
    uint8_t plain[HTLS_MAX_SESSION_TICKET];
    size_t plain_length=0;
    size_t alpn_length=strlen(context->alpn_protocol);
    size_t sni_length=context->flags.server_name_set?strlen(context->server_name):0;
    if((alpn_length>255) || (sni_length>255))
    {
        goto done;
    }
    uint8_t flags=(entry->flags.revocation_checked?HTLS_TICKET_FLAG_REVOCATION:0);
    if(alpn_length>0)
    {
        flags|=HTLS_TICKET_FLAG_ALPN;
    }
    if(sni_length>0)
    {
        flags|=HTLS_TICKET_FLAG_SNI;
    }
    if(entry->flags.tls13)
    {
        plain[plain_length++]=HTLS_TICKET_VERSION_TLS13;
        plain[plain_length++]=flags;
        plain[plain_length++]=entry->prf_hash;
        htls_ticket_put16(&plain[plain_length],entry->cipher_suite);
        plain_length+=2;
        plain[plain_length++]=(uint8_t)entry->id_length;
        memcpy(&plain[plain_length],entry->id,entry->id_length);
        plain_length+=entry->id_length;
        memcpy(&plain[plain_length],entry->resumption_secret,sizeof(entry->resumption_secret));
        plain_length+=sizeof(entry->resumption_secret);
        htls_ticket_put64(&plain[plain_length],entry->htls_tls_timestamp);
        plain_length+=8;
        htls_ticket_put64(&plain[plain_length],entry->revocation_check_time);
        plain_length+=8;
        plain[plain_length++]=(uint8_t)entry->ticket_nonce_length;
        memcpy(&plain[plain_length],entry->ticket_nonce,entry->ticket_nonce_length);
        plain_length+=entry->ticket_nonce_length;
        htls_ticket_put32(&plain[plain_length],entry->ticket_age_add);
        plain_length+=4;
        htls_ticket_put32(&plain[plain_length],entry->ticket_lifetime);
        plain_length+=4;
        htls_ticket_put32(&plain[plain_length],entry->max_early_data);
        plain_length+=4;
    }
    else
    {
        if(entry->flags.use_extended_master_secret)
        {
            flags|=HTLS_TICKET_FLAG_EMS;
        }
        plain[plain_length++]=HTLS_TICKET_VERSION_TLS12;
        plain[plain_length++]=flags;
        plain[plain_length++]=entry->prf_hash;
        htls_ticket_put16(&plain[plain_length],entry->cipher_suite);
        plain_length+=2;
        plain[plain_length++]=(uint8_t)entry->id_length;
        memcpy(&plain[plain_length],entry->id,entry->id_length);
        plain_length+=entry->id_length;
        memcpy(&plain[plain_length],entry->master_secret,sizeof(entry->master_secret));
        plain_length+=sizeof(entry->master_secret);
        htls_ticket_put64(&plain[plain_length],entry->htls_tls_timestamp);
        plain_length+=8;
        htls_ticket_put64(&plain[plain_length],entry->revocation_check_time);
        plain_length+=8;
    }
    plain[plain_length++]=(uint8_t)alpn_length;
    memcpy(&plain[plain_length],context->alpn_protocol,alpn_length);
    plain_length+=alpn_length;
    plain[plain_length++]=(uint8_t)sni_length;
    if(sni_length>0)
    {
        memcpy(&plain[plain_length],context->server_name,sni_length);
        plain_length+=sni_length;
    }
    if((12+plain_length+16)>HTLS_MAX_SESSION_TICKET)
    {
        goto done;
    }

    haes_gcm_context_t gcm;
    if(haes_gcm_set_key(&gcm,ticket_key,(int)(ticket_key_length*8))!=0)
    {
        goto done;
    }
    uint8_t nonce[12];
    htls_random(context,nonce,sizeof(nonce));
    memcpy(ticket,nonce,sizeof(nonce));
    if(!haes_gcm_encrypt(&gcm,nonce,sizeof(nonce),NULL,0,plain,plain_length,ticket+sizeof(nonce),ticket+sizeof(nonce)+plain_length))
    {
        goto done;
    }
    *ticket_length=sizeof(nonce)+plain_length+16;
    result=true;
done:
    htls_secure_zero(plain,sizeof(plain));
    htls_secure_zero(ticket_key,sizeof(ticket_key));
    return result;
}

static bool htls_ticket_decrypt_with_key(htls_context_t *context,const uint8_t *ticket_key,size_t ticket_key_length,const uint8_t *ticket,size_t ticket_length,htls_session_entry_t *entry)
{
    (void)context;
    if((ticket_key==NULL)
            || ((ticket_key_length!=16)
                && (ticket_key_length!=24)
                && (ticket_key_length!=32))
            || (ticket==NULL) || (ticket_length<(12+16+1)))
    {
        return false;
    }
    size_t cipher_length=ticket_length-12-16;
    if(cipher_length>HTLS_MAX_SESSION_TICKET)
    {
        return false;
    }
    haes_gcm_context_t gcm;
    if(haes_gcm_set_key(&gcm,ticket_key,(int)(ticket_key_length*8))!=0)
    {
        return false;
    }
    uint8_t plain[HTLS_MAX_SESSION_TICKET];
    if(!haes_gcm_decrypt(&gcm,ticket,12,NULL,0,ticket+12,cipher_length,ticket+12+cipher_length,plain))
    {
        return false;
    }
    bool ok=false;
    size_t offset=0;
    if(cipher_length>=1)
    {
        uint8_t format=plain[offset++];
        if(format==HTLS_TICKET_VERSION_TLS13)
        {
            if(cipher_length<(1+1+1+2+1))
            {
                goto done;
            }
            uint8_t flags=plain[offset++];
            memset(entry,0,sizeof(*entry));
            entry->prf_hash=plain[offset++];
            entry->cipher_suite=htls_ticket_get16(&plain[offset]);
            offset+=2;
            size_t id_length=plain[offset++];
            if((id_length>32) || ((offset+id_length+48+8+8+1)>cipher_length))
            {
                goto done;
            }
            memcpy(entry->id,&plain[offset],id_length);
            entry->id_length=id_length;
            offset+=id_length;
            memcpy(entry->resumption_secret,&plain[offset],48);
            offset+=48;
            entry->htls_tls_timestamp=htls_ticket_get64(&plain[offset]);
            offset+=8;
            entry->flags.revocation_checked=((flags&HTLS_TICKET_FLAG_REVOCATION)!=0);
            entry->revocation_check_time=htls_ticket_get64(&plain[offset]);
            offset+=8;
            size_t nonce_length=plain[offset++];
            if((nonce_length>sizeof(entry->ticket_nonce)) || ((offset+nonce_length+13)>cipher_length))
            {
                goto done;
            }
            memcpy(entry->ticket_nonce,&plain[offset],nonce_length);
            entry->ticket_nonce_length=nonce_length;
            offset+=nonce_length;
            entry->ticket_age_add=htls_ticket_get32(&plain[offset]);
            offset+=4;
            entry->ticket_lifetime=htls_ticket_get32(&plain[offset]);
            offset+=4;
            entry->max_early_data=htls_ticket_get32(&plain[offset]);
            offset+=4;
            size_t alpn_length=plain[offset++];
            if((offset+alpn_length+1)>cipher_length)
            {
                goto done;
            }
            memcpy(entry->alpn,&plain[offset],alpn_length);
            entry->alpn_length=alpn_length;
            offset+=alpn_length;
            size_t sni_length=plain[offset++];
            if((offset+sni_length)!=cipher_length)
            {
                goto done;
            }
            memcpy(entry->sni,&plain[offset],sni_length);
            entry->sni_length=sni_length;
            if(((flags&HTLS_TICKET_FLAG_ALPN)!=0)!=(alpn_length>0)
                    || ((flags&HTLS_TICKET_FLAG_SNI)!=0)!=(sni_length>0))
            {
                goto done;
            }
            entry->flags.tls13=true;
            if(entry->ticket_lifetime==0)
            {
                goto done;
            }
            if(entry->ticket_lifetime>HTLS_TLS13_TICKET_MAX_LIFETIME)
            {
                entry->ticket_lifetime=HTLS_TLS13_TICKET_MAX_LIFETIME;
            }
            int64_t now=htls_time_now();
            uint64_t lifetime=entry->ticket_lifetime;
            if((entry->htls_tls_timestamp<=now+300) && ((now-entry->htls_tls_timestamp)<=(int64_t)lifetime))
            {
                entry->flags.valid=true;
                ok=true;
            }
        }
        else if(format==HTLS_TICKET_VERSION_TLS12)
        {
            if(cipher_length<(1+1+1+2+1))
            {
                goto done;
            }
            uint8_t flags=plain[offset++];
            memset(entry,0,sizeof(*entry));
            entry->prf_hash=plain[offset++];
            entry->flags.use_extended_master_secret=((flags&HTLS_TICKET_FLAG_EMS)!=0);
            entry->cipher_suite=htls_ticket_get16(&plain[offset]);
            offset+=2;
            size_t id_length=plain[offset++];
            if((id_length>32) || ((offset+id_length+48+8+8+1)>cipher_length))
            {
                goto done;
            }
            memcpy(entry->id,&plain[offset],id_length);
            entry->id_length=id_length;
            offset+=id_length;
            memcpy(entry->master_secret,&plain[offset],48);
            offset+=48;
            entry->htls_tls_timestamp=htls_ticket_get64(&plain[offset]);
            offset+=8;
            entry->flags.revocation_checked=((flags&HTLS_TICKET_FLAG_REVOCATION)!=0);
            entry->revocation_check_time=htls_ticket_get64(&plain[offset]);
            offset+=8;
            size_t alpn_length=plain[offset++];
            if((offset+alpn_length+1)>cipher_length)
            {
                goto done;
            }
            memcpy(entry->alpn,&plain[offset],alpn_length);
            entry->alpn_length=alpn_length;
            offset+=alpn_length;
            size_t sni_length=plain[offset++];
            if((offset+sni_length)!=cipher_length)
            {
                goto done;
            }
            memcpy(entry->sni,&plain[offset],sni_length);
            entry->sni_length=sni_length;
            if(((flags&HTLS_TICKET_FLAG_ALPN)!=0)!=(alpn_length>0)
                    || ((flags&HTLS_TICKET_FLAG_SNI)!=0)!=(sni_length>0))
            {
                goto done;
            }
            int64_t now=htls_time_now();
            if((entry->htls_tls_timestamp<=now+300) && ((now-entry->htls_tls_timestamp)<=86400))
            {
                entry->flags.valid=true;
                ok=true;
            }
        }
    }
done:
    htls_secure_zero(plain,sizeof(plain));
    return ok;
}

static bool htls_ticket_decrypt(htls_context_t *context,const uint8_t *ticket,size_t ticket_length,htls_session_entry_t *entry)
{
    size_t key_count=htls_session_ticket_key_count(&context->htls_tls_config);
    for(size_t i=0; i<key_count; i++)
    {
        uint8_t ticket_key[32];
        size_t ticket_key_length=0;
        bool copied=htls_session_ticket_key_copy(&context->htls_tls_config,i,ticket_key,&ticket_key_length);
        if(copied && htls_ticket_decrypt_with_key(context,ticket_key,ticket_key_length,ticket,ticket_length,entry))
        {
            htls_secure_zero(ticket_key,sizeof(ticket_key));
            return true;
        }
        htls_secure_zero(ticket_key,sizeof(ticket_key));
    }
    return false;
}

/* ===== 会话缓存持久化 ===== */
#define HTLS_SESSION_CACHE_PERSIST_MAX_ENTRIES 1024U

static bool htls_session_cache_persist_entry_expired(const htls_session_cache_t *cache,
        const htls_session_entry_t *entry,int64_t now)
{
    if((cache==NULL) || (entry==NULL) || !entry->flags.valid)
    {
        return false;
    }
    if((entry->htls_tls_timestamp<0) || (entry->htls_tls_timestamp>now))
    {
        return false;
    }
    uint64_t age=(uint64_t)(now-entry->htls_tls_timestamp);
    if((cache->htls_tls_timeout!=0) && (age>cache->htls_tls_timeout))
    {
        return true;
    }
    if(entry->flags.tls13 && entry->flags.has_ticket)
    {
        uint32_t lifetime=entry->ticket_lifetime;
        if(lifetime==0)
        {
            return true;
        }
        if(lifetime>HTLS_TLS13_TICKET_MAX_LIFETIME)
        {
            lifetime=HTLS_TLS13_TICKET_MAX_LIFETIME;
        }
        if(age>lifetime)
        {
            return true;
        }
    }
    return false;
}

static bool htls_session_entry_encoded_size(const htls_session_entry_t *entry,size_t *size)
{
    if((entry==NULL) || (size==NULL) || !entry->flags.valid)
    {
        return false;
    }
    if((entry->id_length==0) || (entry->id_length>sizeof(entry->id))
            || (entry->ticket_nonce_length>sizeof(entry->ticket_nonce))
            || (entry->ticket_length>sizeof(entry->htls_tls_ticket))
            || (entry->alpn_length>sizeof(entry->alpn))
            || (entry->sni_length>sizeof(entry->sni)))
    {
        return false;
    }
    size_t host_length=strlen(entry->htls_tls_host);
    if(host_length>=sizeof(entry->htls_tls_host))
    {
        return false;
    }
    size_t value=1+1+2+1+entry->id_length
                 +8+8+8
                 +1+host_length
                 +48+48
                 +4+4+4
                 +1+entry->ticket_nonce_length
                 +2+entry->ticket_length
                 +2+entry->alpn_length
                 +2+entry->sni_length;
    *size=value;
    return true;
}

static void htls_session_entry_encode(htls_writer_t *writer,const htls_session_entry_t *entry)
{
    uint8_t flags=0;
    if(entry->flags.valid) flags|=0x01;
    if(entry->flags.use_extended_master_secret) flags|=0x02;
    if(entry->flags.revocation_checked) flags|=0x04;
    if(entry->flags.has_ticket) flags|=0x08;
    if(entry->flags.tls13) flags|=0x10;
    htls_writer_u8(writer,flags);
    htls_writer_u8(writer,entry->prf_hash);
    htls_writer_u16(writer,entry->cipher_suite);
    htls_writer_u8(writer,(uint8_t)entry->id_length);
    htls_writer_bytes(writer,entry->id,entry->id_length);
    htls_persist_writer_u64(writer,(uint64_t)entry->htls_tls_timestamp);
    htls_persist_writer_u64(writer,(uint64_t)entry->revocation_check_time);
    htls_persist_writer_u64(writer,entry->htls_tls_sequence);
    size_t host_length=strlen(entry->htls_tls_host);
    htls_writer_u8(writer,(uint8_t)host_length);
    htls_writer_bytes(writer,(const uint8_t *)entry->htls_tls_host,host_length);
    htls_writer_bytes(writer,entry->master_secret,sizeof(entry->master_secret));
    htls_writer_bytes(writer,entry->resumption_secret,sizeof(entry->resumption_secret));
    htls_writer_u32(writer,entry->ticket_age_add);
    htls_writer_u32(writer,entry->ticket_lifetime);
    htls_writer_u32(writer,entry->max_early_data);
    htls_writer_u8(writer,(uint8_t)entry->ticket_nonce_length);
    htls_writer_bytes(writer,entry->ticket_nonce,entry->ticket_nonce_length);
    htls_writer_u16(writer,(uint16_t)entry->ticket_length);
    htls_writer_bytes(writer,entry->htls_tls_ticket,entry->ticket_length);
    htls_writer_u16(writer,(uint16_t)entry->alpn_length);
    htls_writer_bytes(writer,entry->alpn,entry->alpn_length);
    htls_writer_u16(writer,(uint16_t)entry->sni_length);
    htls_writer_bytes(writer,entry->sni,entry->sni_length);
}

static bool htls_session_entry_decode(htls_reader_t *reader,htls_session_entry_t *entry)
{
    if((reader==NULL) || (entry==NULL))
    {
        return false;
    }
    memset(entry,0,sizeof(*entry));
    uint8_t flags=htls_reader_u8(reader);
    if((flags==0) || ((flags&0xE0U)!=0) || ((flags&0x01U)==0))
    {
        return false;
    }
    entry->flags.valid=(flags&0x01U)!=0;
    entry->flags.use_extended_master_secret=(flags&0x02U)!=0;
    entry->flags.revocation_checked=(flags&0x04U)!=0;
    entry->flags.has_ticket=(flags&0x08U)!=0;
    entry->flags.tls13=(flags&0x10U)!=0;
    entry->prf_hash=htls_reader_u8(reader);
    entry->cipher_suite=htls_reader_u16(reader);
    size_t id_length=htls_reader_u8(reader);
    if((id_length==0) || (id_length>sizeof(entry->id)))
    {
        return false;
    }
    const uint8_t *id=htls_reader_bytes(reader,id_length);
    if((id==NULL) || !reader->flags.ok)
    {
        return false;
    }
    memcpy(entry->id,id,id_length);
    entry->id_length=id_length;
    entry->htls_tls_timestamp=(int64_t)htls_persist_reader_u64(reader);
    entry->revocation_check_time=(int64_t)htls_persist_reader_u64(reader);
    entry->htls_tls_sequence=htls_persist_reader_u64(reader);
    size_t host_length=htls_reader_u8(reader);
    if(host_length>=sizeof(entry->htls_tls_host))
    {
        return false;
    }
    const uint8_t *host=htls_reader_bytes(reader,host_length);
    if((host==NULL) || !reader->flags.ok)
    {
        return false;
    }
    for(size_t i=0; i<host_length; i++)
    {
        if(host[i]=='\0')
        {
            return false;
        }
    }
    memcpy(entry->htls_tls_host,host,host_length);
    entry->htls_tls_host[host_length]='\0';
    const uint8_t *master=htls_reader_bytes(reader,sizeof(entry->master_secret));
    if((master==NULL) || !reader->flags.ok)
    {
        return false;
    }
    memcpy(entry->master_secret,master,sizeof(entry->master_secret));
    const uint8_t *resumption=htls_reader_bytes(reader,sizeof(entry->resumption_secret));
    if((resumption==NULL) || !reader->flags.ok)
    {
        return false;
    }
    memcpy(entry->resumption_secret,resumption,sizeof(entry->resumption_secret));
    entry->ticket_age_add=htls_reader_u32(reader);
    entry->ticket_lifetime=htls_reader_u32(reader);
    entry->max_early_data=htls_reader_u32(reader);
    size_t nonce_length=htls_reader_u8(reader);
    if(nonce_length>sizeof(entry->ticket_nonce))
    {
        return false;
    }
    const uint8_t *nonce=htls_reader_bytes(reader,nonce_length);
    if((nonce==NULL) || !reader->flags.ok)
    {
        return false;
    }
    memcpy(entry->ticket_nonce,nonce,nonce_length);
    entry->ticket_nonce_length=nonce_length;
    size_t ticket_length=htls_reader_u16(reader);
    if(ticket_length>sizeof(entry->htls_tls_ticket))
    {
        return false;
    }
    const uint8_t *ticket=htls_reader_bytes(reader,ticket_length);
    if((ticket==NULL) || !reader->flags.ok)
    {
        return false;
    }
    memcpy(entry->htls_tls_ticket,ticket,ticket_length);
    entry->ticket_length=ticket_length;
    size_t alpn_length=htls_reader_u16(reader);
    if(alpn_length>sizeof(entry->alpn))
    {
        return false;
    }
    const uint8_t *alpn=htls_reader_bytes(reader,alpn_length);
    if((alpn==NULL) || !reader->flags.ok)
    {
        return false;
    }
    memcpy(entry->alpn,alpn,alpn_length);
    entry->alpn_length=alpn_length;
    size_t sni_length=htls_reader_u16(reader);
    if(sni_length>sizeof(entry->sni))
    {
        return false;
    }
    const uint8_t *sni=htls_reader_bytes(reader,sni_length);
    if((sni==NULL) || !reader->flags.ok)
    {
        return false;
    }
    memcpy(entry->sni,sni,sni_length);
    entry->sni_length=sni_length;
    if(!reader->flags.ok)
    {
        return false;
    }
    if(entry->flags.has_ticket && (entry->ticket_length==0))
    {
        return false;
    }
    if(entry->flags.tls13)
    {
        if(htls_hash_length(entry->prf_hash)==0)
        {
            return false;
        }
        if(entry->flags.has_ticket)
        {
            if((entry->ticket_lifetime==0)
                    || (entry->ticket_lifetime>HTLS_TLS13_TICKET_MAX_LIFETIME))
            {
                return false;
            }
        }
    }
    return true;
}

static bool htls_session_cache_snapshot(htls_session_cache_t *cache,htls_session_entry_t **entries,
        size_t *count,bool *removed_expired)
{
    if(entries!=NULL)
    {
        *entries=NULL;
    }
    if(count!=NULL)
    {
        *count=0;
    }
    if(removed_expired!=NULL)
    {
        *removed_expired=false;
    }
    if((cache==NULL) || (entries==NULL) || (count==NULL))
    {
        return false;
    }
    int lock_token=htls_session_cache_lock(cache);
    int64_t now=htls_time_now();
    bool removed=false;
    for(size_t i=0; i<cache->htls_tls_capacity; i++)
    {
        htls_session_entry_t *entry=&cache->htls_tls_entries[i];
        if(entry->flags.valid && htls_session_cache_persist_entry_expired(cache,entry,now))
        {
            htls_secure_zero(entry,sizeof(*entry));
            if(cache->htls_tls_count>0)
            {
                cache->htls_tls_count--;
            }
            removed=true;
        }
    }
    size_t valid_count=cache->htls_tls_count;
    htls_session_entry_t *copy=NULL;
    if(valid_count>0)
    {
        if(valid_count>HTLS_SESSION_CACHE_PERSIST_MAX_ENTRIES)
        {
            htls_session_cache_unlock(cache,lock_token);
            return false;
        }
        copy=(htls_session_entry_t *)hmalloc(valid_count*sizeof(htls_session_entry_t));
        if(copy==NULL)
        {
            htls_session_cache_unlock(cache,lock_token);
            return false;
        }
        memset(copy,0,valid_count*sizeof(htls_session_entry_t));
        size_t offset=0;
        for(size_t i=0; (i<cache->htls_tls_capacity) && (offset<valid_count); i++)
        {
            if(cache->htls_tls_entries[i].flags.valid)
            {
                copy[offset++]=cache->htls_tls_entries[i];
            }
        }
        if(offset!=valid_count)
        {
            htls_secure_zero(copy,valid_count*sizeof(htls_session_entry_t));
            hfree(copy);
            copy=NULL;
            valid_count=0;
            htls_session_cache_unlock(cache,lock_token);
            return false;
        }
    }
    htls_session_cache_unlock(cache,lock_token);
    *entries=copy;
    *count=valid_count;
    if(removed_expired!=NULL)
    {
        *removed_expired=removed;
    }
    return true;
}

static bool htls_session_cache_export_internal(htls_session_cache_t *cache,const htls_persist_config_t *persist,
        bool store_flag,uint8_t **blob,size_t *blob_length)
{
    if(blob!=NULL)
    {
        *blob=NULL;
    }
    if(blob_length!=NULL)
    {
        *blob_length=0;
    }
    if((cache==NULL) || (persist==NULL) || (!store_flag && ((blob==NULL) || (blob_length==NULL))))
    {
        return false;
    }
    if(store_flag)
    {
        if(!htls_persist_config_storage_valid(persist))
        {
            return false;
        }
    }
    else if(persist->protect==NULL)
    {
        return false;
    }
    int lock_token=htls_session_cache_lock(cache);
    if(cache->persist_saving)
    {
        htls_session_cache_unlock(cache,lock_token);
        return false;
    }
    cache->persist_saving=true;
    uint64_t next_generation=cache->persist_generation+1;
    if(next_generation==0)
    {
        next_generation=1;
    }
    htls_session_cache_unlock(cache,lock_token);

    bool ok=false;
    htls_session_entry_t *entries=NULL;
    size_t entry_count=0;
    uint8_t *body=NULL;
    size_t body_length=0;
    uint8_t *total_blob=NULL;
    size_t total_length=0;
    if(!htls_session_cache_snapshot(cache,&entries,&entry_count,NULL))
    {
        goto done;
    }
    if(store_flag && (entry_count==0))
    {
        ok=htls_persist_remove_blob(persist,HTLS_PERSIST_KIND_SESSION_CACHE);
        goto done;
    }
    body_length=4;
    for(size_t i=0; i<entry_count; i++)
    {
        size_t entry_size=0;
        if(!htls_session_entry_encoded_size(&entries[i],&entry_size)
                || (body_length>(HTLS_PERSIST_MAX_BLOB_SIZE-entry_size-12)))
        {
            goto done;
        }
        body_length+=entry_size;
    }
    body=(uint8_t *)hmalloc(body_length);
    if(body==NULL)
    {
        goto done;
    }
    htls_writer_t writer;
    htls_writer_init(&writer,body,body_length);
    htls_writer_u32(&writer,(uint32_t)entry_count);
    for(size_t i=0; i<entry_count; i++)
    {
        htls_session_entry_encode(&writer,&entries[i]);
    }
    if(!writer.flags.ok || (writer.htls_tls_length!=body_length))
    {
        goto done;
    }
    if(!htls_persist_encode_blob(persist,HTLS_PERSIST_KIND_SESSION_CACHE,next_generation,
            body,body_length,&total_blob,&total_length))
    {
        goto done;
    }
    if(store_flag)
    {
        ok=htls_persist_store_blob(persist,HTLS_PERSIST_KIND_SESSION_CACHE,total_blob,total_length);
    }
    else
    {
        *blob=total_blob;
        *blob_length=total_length;
        total_blob=NULL;
        total_length=0;
        ok=true;
    }
done:
    if(total_blob!=NULL)
    {
        htls_persist_free(total_blob,total_length);
    }
    if(body!=NULL)
    {
        htls_persist_free(body,body_length);
    }
    if(entries!=NULL)
    {
        htls_secure_zero(entries,entry_count*sizeof(htls_session_entry_t));
        hfree(entries);
    }
    lock_token=htls_session_cache_lock(cache);
    if(ok && (next_generation>cache->persist_generation))
    {
        cache->persist_generation=next_generation;
    }
    if(ok && store_flag)
    {
        cache->persist_save_failed=false;
        cache->persist_loaded=true;
    }
    else if(store_flag)
    {
        cache->persist_save_failed=true;
    }
    cache->persist_saving=false;
    htls_session_cache_unlock(cache,lock_token);
    return ok;
}

static bool htls_session_cache_import_internal(htls_session_cache_t *cache,const htls_persist_config_t *persist,
        const uint8_t *blob,size_t blob_length,bool *skipped_expired)
{
    if(skipped_expired!=NULL)
    {
        *skipped_expired=false;
    }
    if((cache==NULL) || (persist==NULL) || (blob==NULL) || (blob_length==0))
    {
        return false;
    }
    uint64_t generation=0;
    uint8_t *plain=NULL;
    size_t plain_length=0;
    if(!htls_persist_decode_blob(persist,HTLS_PERSIST_KIND_SESSION_CACHE,blob,blob_length,
                                 &generation,&plain,&plain_length))
    {
        return false;
    }
    bool ok=false;
    htls_session_entry_t *decoded=NULL;
    uint32_t entry_count=0;
    if(plain_length<12+4)
    {
        goto done;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,plain+12,plain_length-12);
    entry_count=htls_reader_u32(&reader);
    if(!reader.flags.ok || (entry_count>HTLS_SESSION_CACHE_PERSIST_MAX_ENTRIES))
    {
        goto done;
    }
    if(entry_count>0)
    {
        decoded=(htls_session_entry_t *)hmalloc((size_t)entry_count*sizeof(htls_session_entry_t));
        if(decoded==NULL)
        {
            goto done;
        }
        memset(decoded,0,(size_t)entry_count*sizeof(htls_session_entry_t));
    }
    int64_t now=htls_time_now();
    bool skipped=false;
    for(uint32_t i=0; i<entry_count; i++)
    {
        htls_session_entry_t entry;
        if(!htls_session_entry_decode(&reader,&entry))
        {
            htls_secure_zero(&entry,sizeof(entry));
            goto done;
        }
        if((entry.htls_tls_timestamp<0) || (entry.htls_tls_timestamp>(now+300)))
        {
            htls_secure_zero(&entry,sizeof(entry));
            goto done;
        }
        if(htls_session_cache_persist_entry_expired(cache,&entry,now))
        {
            htls_secure_zero(&entry,sizeof(entry));
            skipped=true;
            continue;
        }
        memcpy(&decoded[i],&entry,sizeof(entry));
        htls_secure_zero(&entry,sizeof(entry));
    }
    if(!reader.flags.ok || (reader.htls_tls_offset!=reader.htls_tls_length))
    {
        goto done;
    }
    uint64_t current_generation=0;
    int lock_token=htls_session_cache_lock(cache);
    current_generation=cache->persist_generation;
    htls_session_cache_unlock(cache,lock_token);
    if(!htls_persist_generation_accept(persist,HTLS_PERSIST_KIND_SESSION_CACHE,generation,&current_generation))
    {
        goto done;
    }
    lock_token=htls_session_cache_lock(cache);
    if(generation<cache->persist_generation)
    {
        htls_session_cache_unlock(cache,lock_token);
        goto done;
    }
    if(generation>cache->persist_generation)
    {
        cache->persist_generation=generation;
    }
    for(uint32_t i=0; i<entry_count; i++)
    {
        if(!decoded[i].flags.valid)
        {
            continue;
        }
        if(htls_session_cache_persist_entry_expired(cache,&decoded[i],now))
        {
            skipped=true;
            continue;
        }
        (void)htls_session_cache_put_unlocked(cache,&decoded[i],true);
    }
    cache->persist_loaded=true;
    cache->persist_save_failed=false;
    htls_session_cache_unlock(cache,lock_token);
    if(skipped_expired!=NULL)
    {
        *skipped_expired=skipped;
    }
    ok=true;
done:
    if(decoded!=NULL)
    {
        htls_secure_zero(decoded,(size_t)entry_count*sizeof(htls_session_entry_t));
        hfree(decoded);
    }
    if(plain!=NULL)
    {
        htls_persist_free(plain,plain_length);
    }
    return ok;
}

static bool htls_session_cache_save_persistent_internal(htls_session_cache_t *cache,bool explicit_call)
{
    if((cache==NULL) || !htls_persist_config_any(&cache->persist))
    {
        return false;
    }
    int lock_token=htls_session_cache_lock(cache);
    bool configured=htls_persist_config_any(&cache->persist);
    bool failed=cache->persist_save_failed;
    htls_persist_config_t persist=cache->persist;
    htls_session_cache_unlock(cache,lock_token);
    if(!configured)
    {
        return false;
    }
    if(!explicit_call && failed)
    {
        return false;
    }
    if(!htls_persist_config_storage_valid(&persist))
    {
        lock_token=htls_session_cache_lock(cache);
        cache->persist_save_failed=true;
        htls_session_cache_unlock(cache,lock_token);
        return false;
    }
    return htls_session_cache_export_internal(cache,&persist,true,NULL,NULL);
}

void htls_session_cache_set_persistence(htls_session_cache_t *cache,const htls_persist_config_t *persist)
{
    if(cache==NULL)
    {
        return;
    }
    int lock_token=htls_session_cache_lock(cache);
    if(persist==NULL)
    {
        memset(&cache->persist,0,sizeof(cache->persist));
    }
    else
    {
        cache->persist=*persist;
        if(persist->initial_generation>cache->persist_generation)
        {
            cache->persist_generation=persist->initial_generation;
        }
    }
    cache->persist_loaded=false;
    cache->persist_save_failed=false;
    cache->persist_saving=false;
    htls_session_cache_unlock(cache,lock_token);
}

bool htls_session_cache_load_persistent(htls_session_cache_t *cache)
{
    if(cache==NULL)
    {
        return false;
    }
    int lock_token=htls_session_cache_lock(cache);
    htls_persist_config_t persist=cache->persist;
    htls_session_cache_unlock(cache,lock_token);
    if(!htls_persist_config_storage_valid(&persist))
    {
        return false;
    }
    uint8_t *blob=NULL;
    size_t blob_length=0;
    bool not_found=false;
    if(!htls_persist_load_blob(&persist,HTLS_PERSIST_KIND_SESSION_CACHE,&blob,&blob_length,&not_found))
    {
        return false;
    }
    if(not_found)
    {
        lock_token=htls_session_cache_lock(cache);
        cache->persist_loaded=true;
        htls_session_cache_unlock(cache,lock_token);
        return true;
    }
    bool skipped=false;
    bool ok=htls_session_cache_import_internal(cache,&persist,blob,blob_length,&skipped);
    htls_persist_free(blob,blob_length);
    if(!ok)
    {
        return false;
    }
    lock_token=htls_session_cache_lock(cache);
    cache->persist_loaded=true;
    htls_session_cache_unlock(cache,lock_token);
    if(skipped)
    {
        (void)htls_session_cache_save_persistent_internal(cache,false);
    }
    return true;
}

bool htls_session_cache_save_persistent(htls_session_cache_t *cache)
{
    return htls_session_cache_save_persistent_internal(cache,true);
}

bool htls_session_cache_persistence_failed(const htls_session_cache_t *cache)
{
    if(cache==NULL)
    {
        return false;
    }
    htls_session_cache_t *mutable_cache=(htls_session_cache_t *)cache;
    int lock_token=htls_session_cache_lock(mutable_cache);
    bool failed=cache->persist_save_failed;
    htls_session_cache_unlock(mutable_cache,lock_token);
    return failed;
}

bool htls_session_cache_export(htls_session_cache_t *cache,const htls_persist_config_t *persist,
        uint8_t **data,size_t *length)
{
    return htls_session_cache_export_internal(cache,persist,false,data,length);
}

bool htls_session_cache_import(htls_session_cache_t *cache,const htls_persist_config_t *persist,
        const uint8_t *data,size_t length)
{
    return htls_session_cache_import_internal(cache,persist,data,length,NULL);
}

/* ===== 服务端会话票据密钥环 ===== */
static int htls_ticket_key_ring_lock(htls_ticket_key_ring_t *ring)
{
    if(ring==NULL)
    {
        return 0;
    }
    return htls_lock_acquire(ring->lock_callback,ring->unlock_callback,ring->lock_usr);
}

static void htls_ticket_key_ring_unlock(htls_ticket_key_ring_t *ring,int lock_token)
{
    if((ring==NULL) || (lock_token==0))
    {
        return;
    }
    htls_lock_release(lock_token,ring->unlock_callback,ring->lock_usr);
}

static bool htls_ticket_key_length_valid(size_t key_length)
{
    return (key_length==16) || (key_length==24) || (key_length==32);
}

htls_ticket_key_ring_t *htls_ticket_key_ring_create(size_t key_length,size_t capacity)
{
    if(!htls_ticket_key_length_valid(key_length))
    {
        return NULL;
    }
    if(capacity==0)
    {
        capacity=4;
    }
    if(capacity>HTLS_TICKET_KEY_RING_MAX_KEYS)
    {
        return NULL;
    }
    htls_ticket_key_ring_t *ring=(htls_ticket_key_ring_t *)hmalloc(sizeof(htls_ticket_key_ring_t));
    if(ring==NULL)
    {
        return NULL;
    }
    memset(ring,0,sizeof(*ring));
    ring->capacity=capacity;
    ring->key_length=key_length;
    return ring;
}

void htls_ticket_key_ring_free(htls_ticket_key_ring_t *ring)
{
    if(ring==NULL)
    {
        return;
    }
    htls_lock_callback_t lock_callback=ring->lock_callback;
    htls_unlock_callback_t unlock_callback=ring->unlock_callback;
    void *lock_usr=ring->lock_usr;
    int lock_token=htls_lock_acquire(lock_callback,unlock_callback,lock_usr);
    htls_secure_zero(ring->keys,sizeof(ring->keys));
    htls_secure_zero(ring,sizeof(*ring));
    htls_lock_release(lock_token,unlock_callback,lock_usr);
    hfree(ring);
}

void htls_ticket_key_ring_set_lock(htls_ticket_key_ring_t *ring,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr)
{
    if(ring==NULL)
    {
        return;
    }
    htls_unlock_callback_t old_unlock=ring->unlock_callback;
    void *old_usr=ring->lock_usr;
    int lock_token=htls_lock_acquire(ring->lock_callback,ring->unlock_callback,ring->lock_usr);
    ring->lock_callback=lock_callback;
    ring->unlock_callback=unlock_callback;
    ring->lock_usr=usr;
    htls_lock_release(lock_token,old_unlock,old_usr);
}

void htls_ticket_key_ring_set_persistence(htls_ticket_key_ring_t *ring,const htls_persist_config_t *persist)
{
    if(ring==NULL)
    {
        return;
    }
    int lock_token=htls_ticket_key_ring_lock(ring);
    if(persist==NULL)
    {
        memset(&ring->persist,0,sizeof(ring->persist));
    }
    else
    {
        ring->persist=*persist;
        if(persist->initial_generation>ring->persist_generation)
        {
            ring->persist_generation=persist->initial_generation;
        }
    }
    ring->persist_loaded=false;
    ring->persist_save_failed=false;
    ring->persist_unavailable=false;
    ring->persist_load_failed=false;
    ring->persist_saving=false;
    htls_ticket_key_ring_unlock(ring,lock_token);
}

size_t htls_ticket_key_ring_key_count(const htls_ticket_key_ring_t *ring)
{
    if(ring==NULL)
    {
        return 0;
    }
    htls_ticket_key_ring_t *mutable_ring=(htls_ticket_key_ring_t *)ring;
    int lock_token=htls_ticket_key_ring_lock(mutable_ring);
    size_t count=0;
    if(!ring->persist_unavailable && !ring->persist_load_failed)
    {
        count=ring->key_count;
    }
    htls_ticket_key_ring_unlock(mutable_ring,lock_token);
    return count;
}

size_t htls_ticket_key_ring_key_length(const htls_ticket_key_ring_t *ring)
{
    if(ring==NULL)
    {
        return 0;
    }
    htls_ticket_key_ring_t *mutable_ring=(htls_ticket_key_ring_t *)ring;
    int lock_token=htls_ticket_key_ring_lock(mutable_ring);
    size_t length=ring->key_length;
    htls_ticket_key_ring_unlock(mutable_ring,lock_token);
    return length;
}

size_t htls_ticket_key_ring_count(const htls_ticket_key_ring_t *ring)
{
    if(ring==NULL)
    {
        return 0;
    }
    htls_ticket_key_ring_t *mutable_ring=(htls_ticket_key_ring_t *)ring;
    int lock_token=htls_ticket_key_ring_lock(mutable_ring);
    size_t count=0;
    if(!ring->persist_unavailable && !ring->persist_load_failed)
    {
        count=ring->key_count;
    }
    htls_ticket_key_ring_unlock(mutable_ring,lock_token);
    return count;
}

bool htls_ticket_key_ring_copy_key(const htls_ticket_key_ring_t *ring,size_t index,uint8_t *key,size_t *key_length)
{
    if((ring==NULL) || (key==NULL) || (key_length==NULL))
    {
        return false;
    }
    htls_ticket_key_ring_t *mutable_ring=(htls_ticket_key_ring_t *)ring;
    int lock_token=htls_ticket_key_ring_lock(mutable_ring);
    bool ok=false;
    if(!ring->persist_unavailable && !ring->persist_load_failed
            && (index<ring->key_count) && htls_ticket_key_length_valid(ring->key_length))
    {
        memcpy(key,ring->keys[index],ring->key_length);
        *key_length=ring->key_length;
        ok=true;
    }
    htls_ticket_key_ring_unlock(mutable_ring,lock_token);
    return ok;
}

bool htls_ticket_key_ring_set_keys(htls_ticket_key_ring_t *ring,const uint8_t *keys,size_t key_length,size_t key_count)
{
    if((ring==NULL) || (key_length!=ring->key_length) || (key_count>ring->capacity))
    {
        return false;
    }
    if((key_count>0) && (keys==NULL))
    {
        return false;
    }
    int lock_token=htls_ticket_key_ring_lock(ring);
    htls_secure_zero(ring->keys,sizeof(ring->keys));
    if(key_count>0)
    {
        memcpy(ring->keys,keys,key_count*key_length);
    }
    ring->key_count=key_count;
    ring->persist_load_failed=false;
    ring->persist_unavailable=false;
    ring->persist_save_failed=false;
    htls_ticket_key_ring_unlock(ring,lock_token);
    return true;
}

static bool htls_ticket_key_ring_export_internal(htls_ticket_key_ring_t *ring,const htls_persist_config_t *persist,
        bool store_flag,uint8_t **blob,size_t *blob_length)
{
    if(blob!=NULL)
    {
        *blob=NULL;
    }
    if(blob_length!=NULL)
    {
        *blob_length=0;
    }
    if((ring==NULL) || (persist==NULL) || (!store_flag && ((blob==NULL) || (blob_length==NULL))))
    {
        return false;
    }
    if(store_flag)
    {
        if(!htls_persist_config_storage_valid(persist))
        {
            return false;
        }
    }
    else if(persist->protect==NULL)
    {
        return false;
    }
    int lock_token=htls_ticket_key_ring_lock(ring);
    if(ring->persist_saving)
    {
        htls_ticket_key_ring_unlock(ring,lock_token);
        return false;
    }
    ring->persist_saving=true;
    uint8_t keys_copy[HTLS_TICKET_KEY_RING_MAX_KEYS][32];
    memset(keys_copy,0,sizeof(keys_copy));
    size_t key_count=ring->key_count;
    size_t key_length=ring->key_length;
    uint64_t next_generation=ring->persist_generation+1;
    if(next_generation==0)
    {
        next_generation=1;
    }
    if((key_count>0) && (key_count<=HTLS_TICKET_KEY_RING_MAX_KEYS) && htls_ticket_key_length_valid(key_length))
    {
        memcpy(keys_copy,ring->keys,key_count*key_length);
    }
    else
    {
        key_count=0;
    }
    htls_ticket_key_ring_unlock(ring,lock_token);

    bool ok=false;
    uint8_t *body=NULL;
    size_t body_length=0;
    uint8_t *total_blob=NULL;
    size_t total_length=0;
    if(store_flag && (key_count==0))
    {
        ok=htls_persist_remove_blob(persist,HTLS_PERSIST_KIND_TICKET_KEYS);
        goto done;
    }
    if((key_count==0) || !htls_ticket_key_length_valid(key_length))
    {
        goto done;
    }
    body_length=4+key_count*key_length;
    body=(uint8_t *)hmalloc(body_length);
    if(body==NULL)
    {
        goto done;
    }
    htls_writer_t writer;
    htls_writer_init(&writer,body,body_length);
    htls_writer_u16(&writer,(uint16_t)key_length);
    htls_writer_u16(&writer,(uint16_t)key_count);
    for(size_t i=0; i<key_count; i++)
    {
        htls_writer_bytes(&writer,keys_copy[i],key_length);
    }
    if(!writer.flags.ok || (writer.htls_tls_length!=body_length))
    {
        goto done;
    }
    if(!htls_persist_encode_blob(persist,HTLS_PERSIST_KIND_TICKET_KEYS,next_generation,
            body,body_length,&total_blob,&total_length))
    {
        goto done;
    }
    if(store_flag)
    {
        ok=htls_persist_store_blob(persist,HTLS_PERSIST_KIND_TICKET_KEYS,total_blob,total_length);
    }
    else
    {
        *blob=total_blob;
        *blob_length=total_length;
        total_blob=NULL;
        total_length=0;
        ok=true;
    }
done:
    if(total_blob!=NULL)
    {
        htls_persist_free(total_blob,total_length);
    }
    if(body!=NULL)
    {
        htls_persist_free(body,body_length);
    }
    htls_secure_zero(keys_copy,sizeof(keys_copy));
    lock_token=htls_ticket_key_ring_lock(ring);
    if(ok && (next_generation>ring->persist_generation))
    {
        ring->persist_generation=next_generation;
    }
    if(ok && store_flag)
    {
        ring->persist_save_failed=false;
        ring->persist_loaded=true;
    }
    else if(store_flag)
    {
        ring->persist_save_failed=true;
    }
    ring->persist_saving=false;
    htls_ticket_key_ring_unlock(ring,lock_token);
    return ok;
}

bool htls_ticket_key_ring_export(htls_ticket_key_ring_t *ring,const htls_persist_config_t *persist,
        uint8_t **data,size_t *length)
{
    return htls_ticket_key_ring_export_internal(ring,persist,false,data,length);
}

bool htls_ticket_key_ring_import(htls_ticket_key_ring_t *ring,const htls_persist_config_t *persist,
        const uint8_t *data,size_t length)
{
    if((ring==NULL) || (persist==NULL) || (data==NULL) || (length==0))
    {
        return false;
    }
    uint64_t generation=0;
    uint8_t *plain=NULL;
    size_t plain_length=0;
    if(!htls_persist_decode_blob(persist,HTLS_PERSIST_KIND_TICKET_KEYS,data,length,&generation,&plain,&plain_length))
    {
        return false;
    }
    bool ok=false;
    uint8_t keys_buffer[HTLS_TICKET_KEY_RING_MAX_KEYS][32];
    memset(keys_buffer,0,sizeof(keys_buffer));
    size_t key_length=0;
    size_t key_count=0;
    if(plain_length>=12+4)
    {
        htls_reader_t reader;
        htls_reader_init(&reader,plain+12,plain_length-12);
        key_length=htls_reader_u16(&reader);
        key_count=htls_reader_u16(&reader);
        if(!reader.flags.ok || !htls_ticket_key_length_valid(key_length)
                || (key_count==0) || (key_count>HTLS_TICKET_KEY_RING_MAX_KEYS))
        {
            goto done;
        }
        if((key_count*key_length)>HTLS_TICKET_KEY_RING_MAX_KEYS*sizeof(keys_buffer[0]))
        {
            goto done;
        }
        for(size_t i=0; i<key_count; i++)
        {
            const uint8_t *key=htls_reader_bytes(&reader,key_length);
            if((key==NULL) || !reader.flags.ok)
            {
                goto done;
            }
            memcpy(keys_buffer[i],key,key_length);
        }
        if(!reader.flags.ok || (reader.htls_tls_offset!=reader.htls_tls_length))
        {
            goto done;
        }
        if((key_length!=ring->key_length) || (key_count>ring->capacity))
        {
            goto done;
        }
        uint64_t current_generation=0;
        int lock_token=htls_ticket_key_ring_lock(ring);
        current_generation=ring->persist_generation;
        htls_ticket_key_ring_unlock(ring,lock_token);
        if(!htls_persist_generation_accept(persist,HTLS_PERSIST_KIND_TICKET_KEYS,generation,&current_generation))
        {
            goto done;
        }
        lock_token=htls_ticket_key_ring_lock(ring);
        if(generation<ring->persist_generation)
        {
            htls_ticket_key_ring_unlock(ring,lock_token);
            goto done;
        }
        htls_secure_zero(ring->keys,sizeof(ring->keys));
        memcpy(ring->keys,keys_buffer,key_count*key_length);
        ring->key_count=key_count;
        if(generation>ring->persist_generation)
        {
            ring->persist_generation=generation;
        }
        ring->persist_loaded=true;
        ring->persist_load_failed=false;
        ring->persist_unavailable=false;
        ring->persist_save_failed=false;
        htls_ticket_key_ring_unlock(ring,lock_token);
        ok=true;
    }
done:
    htls_secure_zero(keys_buffer,sizeof(keys_buffer));
    if(plain!=NULL)
    {
        htls_persist_free(plain,plain_length);
    }
    return ok;
}

bool htls_ticket_key_ring_load_persistent(htls_ticket_key_ring_t *ring)
{
    if(ring==NULL)
    {
        return false;
    }
    int lock_token=htls_ticket_key_ring_lock(ring);
    htls_persist_config_t persist=ring->persist;
    htls_ticket_key_ring_unlock(ring,lock_token);
    if(!htls_persist_config_storage_valid(&persist))
    {
        lock_token=htls_ticket_key_ring_lock(ring);
        ring->persist_loaded=true;
        ring->persist_load_failed=true;
        htls_ticket_key_ring_unlock(ring,lock_token);
        return false;
    }
    uint8_t *blob=NULL;
    size_t blob_length=0;
    bool not_found=false;
    if(!htls_persist_load_blob(&persist,HTLS_PERSIST_KIND_TICKET_KEYS,&blob,&blob_length,&not_found))
    {
        lock_token=htls_ticket_key_ring_lock(ring);
        ring->persist_loaded=true;
        ring->persist_load_failed=true;
        htls_ticket_key_ring_unlock(ring,lock_token);
        return false;
    }
    if(not_found)
    {
        lock_token=htls_ticket_key_ring_lock(ring);
        ring->persist_loaded=true;
        ring->persist_load_failed=false;
        htls_ticket_key_ring_unlock(ring,lock_token);
        return true;
    }
    bool ok=htls_ticket_key_ring_import(ring,&persist,blob,blob_length);
    htls_persist_free(blob,blob_length);
    if(!ok)
    {
        lock_token=htls_ticket_key_ring_lock(ring);
        ring->persist_loaded=true;
        ring->persist_load_failed=true;
        htls_ticket_key_ring_unlock(ring,lock_token);
    }
    return ok;
}

static bool htls_ticket_key_ring_save_internal(htls_ticket_key_ring_t *ring)
{
    if(ring==NULL)
    {
        return false;
    }
    int lock_token=htls_ticket_key_ring_lock(ring);
    bool configured=htls_persist_config_any(&ring->persist);
    htls_persist_config_t persist=ring->persist;
    htls_ticket_key_ring_unlock(ring,lock_token);
    if(!configured || !htls_persist_config_storage_valid(&persist))
    {
        if(configured)
        {
            lock_token=htls_ticket_key_ring_lock(ring);
            ring->persist_save_failed=true;
            htls_ticket_key_ring_unlock(ring,lock_token);
        }
        return false;
    }
    return htls_ticket_key_ring_export_internal(ring,&persist,true,NULL,NULL);
}

bool htls_ticket_key_ring_save_persistent(htls_ticket_key_ring_t *ring)
{
    return htls_ticket_key_ring_save_internal(ring);
}

bool htls_ticket_key_ring_prepare_server(const htls_ticket_key_ring_t *ring)
{
    if(ring==NULL)
    {
        return false;
    }
    if(!htls_persist_config_any(&ring->persist))
    {
        return true;
    }
    htls_ticket_key_ring_t *mutable_ring=(htls_ticket_key_ring_t *)ring;
    int lock_token=htls_ticket_key_ring_lock(mutable_ring);
    bool configured=htls_persist_config_any(&ring->persist);
    bool loaded=ring->persist_loaded;
    htls_ticket_key_ring_unlock(mutable_ring,lock_token);
    if(configured && !loaded)
    {
        if(!htls_ticket_key_ring_load_persistent(mutable_ring))
        {
            return false;
        }
    }
    lock_token=htls_ticket_key_ring_lock(mutable_ring);
    bool ok=!ring->persist_unavailable && !ring->persist_load_failed;
    htls_ticket_key_ring_unlock(mutable_ring,lock_token);
    return ok;
}

bool htls_ticket_key_ring_rotate(htls_ticket_key_ring_t *ring,const uint8_t *new_key,size_t key_length)
{
    if((ring==NULL) || (new_key==NULL) || (key_length!=ring->key_length) || !htls_ticket_key_length_valid(key_length))
    {
        return false;
    }
    int lock_token=htls_ticket_key_ring_lock(ring);
    uint8_t old_keys[HTLS_TICKET_KEY_RING_MAX_KEYS][32];
    memset(old_keys,0,sizeof(old_keys));
    memcpy(old_keys,ring->keys,sizeof(old_keys));
    size_t old_count=ring->key_count;
    bool old_load_failed=ring->persist_load_failed;
    bool old_unavailable=ring->persist_unavailable;
    bool old_save_failed=ring->persist_save_failed;
    size_t new_count=old_count;
    if(new_count<ring->capacity)
    {
        new_count++;
    }
    if(new_count==0)
    {
        new_count=1;
    }
    for(size_t i=new_count; i>1; i--)
    {
        memcpy(ring->keys[i-1],ring->keys[i-2],ring->key_length);
    }
    memcpy(ring->keys[0],new_key,ring->key_length);
    if(new_count<HTLS_TICKET_KEY_RING_MAX_KEYS)
    {
        memset(ring->keys[new_count],0,ring->key_length);
    }
    ring->key_count=new_count;
    ring->persist_load_failed=false;
    ring->persist_unavailable=false;
    htls_persist_config_t persist=ring->persist;
    htls_ticket_key_ring_unlock(ring,lock_token);

    if(htls_persist_config_any(&persist))
    {
        if(!htls_persist_config_storage_valid(&persist) || !htls_ticket_key_ring_save_internal(ring))
        {
            lock_token=htls_ticket_key_ring_lock(ring);
            memcpy(ring->keys,old_keys,sizeof(old_keys));
            ring->key_count=old_count;
            ring->persist_load_failed=old_load_failed;
            ring->persist_unavailable=old_unavailable;
            ring->persist_save_failed=old_save_failed;
            htls_ticket_key_ring_unlock(ring,lock_token);
            htls_secure_zero(old_keys,sizeof(old_keys));
            return false;
        }
    }
    htls_secure_zero(old_keys,sizeof(old_keys));
    return true;
}

/* RFC8446 0-RTT内置重放缓存（进程级共享，按需分配）。 */
#ifndef HTLS_EARLY_DATA_REPLAY_CACHE_DEFAULT_WINDOW_MS
#define HTLS_EARLY_DATA_REPLAY_CACHE_DEFAULT_WINDOW_MS 600000U
#endif
#ifndef HTLS_EARLY_DATA_REPLAY_CACHE_DEFAULT_CAPACITY
#define HTLS_EARLY_DATA_REPLAY_CACHE_DEFAULT_CAPACITY 256U
#endif
#ifndef HTLS_EARLY_DATA_REPLAY_CACHE_MAX_CAPACITY
#define HTLS_EARLY_DATA_REPLAY_CACHE_MAX_CAPACITY     4096U
#endif
#define HTLS_REPLAY_CACHE_NONCE_MAX                    16U

typedef struct
{
    uint8_t nonce[HTLS_REPLAY_CACHE_NONCE_MAX];
    uint8_t nonce_length;
    bool used;
    uint64_t timestamp_ms;
}   htls_replay_cache_entry_t;

static htls_replay_cache_entry_t *htls_replay_entries=NULL;
static size_t htls_replay_capacity=0;
static size_t htls_replay_next=0;
static uint64_t htls_replay_window_ms=HTLS_EARLY_DATA_REPLAY_CACHE_DEFAULT_WINDOW_MS;
static uint32_t htls_replay_requested_window_ms=HTLS_EARLY_DATA_REPLAY_CACHE_DEFAULT_WINDOW_MS;
static uint32_t htls_replay_requested_capacity=HTLS_EARLY_DATA_REPLAY_CACHE_DEFAULT_CAPACITY;
static int htls_replay_refcount=0;
static uint64_t htls_replay_persist_generation=0;
static bool htls_replay_persist_loaded=false;
static bool htls_replay_persist_load_failed=false;
static hatomic_flag_t htls_replay_persist_lock=HATOMIC_FLAG_INIT;
static bool htls_replay_persist_saving=false;
/*
 * 重放缓存的进程级互斥。C11原子可用时hatomic_flag基于atomic_flag；
 * 否则回退到hdefaults_mutex_lock(NULL)保护内部bool（见hatomic_flag.c），
 * 因此无C11原子的平台必须提供可用的hdefaults互斥（HDEFAULTS_MUTEX_LOCK
 * 或对应OS实现），否则应改用外部early_data_replay_check回调。
 */
static hatomic_flag_t htls_replay_lock=HATOMIC_FLAG_INIT;
#if HTLS_ENABLE_INTERNAL_TEST_API
static int64_t htls_replay_time_offset_ms=0;
#endif

static void htls_replay_lock_acquire(void)
{
    while(hatomic_flag_test_and_set(&htls_replay_lock))
    {
        hthrd_yield();
    }
}

static void htls_replay_lock_release(void)
{
    hatomic_flag_clear(&htls_replay_lock);
}

static void htls_replay_persist_lock_acquire(void)
{
    while(hatomic_flag_test_and_set(&htls_replay_persist_lock))
    {
        hthrd_yield();
    }
}

static void htls_replay_persist_lock_release(void)
{
    hatomic_flag_clear(&htls_replay_persist_lock);
}

static uint64_t htls_replay_now_ms(void)
{
    int64_t now=htls_time_now();
    uint64_t value=(now<0)?0:((uint64_t)now*1000ULL);
#if HTLS_ENABLE_INTERNAL_TEST_API
    if(htls_replay_time_offset_ms>0)
    {
        value+=(uint64_t)htls_replay_time_offset_ms;
    }
    else if(htls_replay_time_offset_ms<0)
    {
        uint64_t delta=(uint64_t)(-htls_replay_time_offset_ms);
        value=(value>delta)?(value-delta):0;
    }
#endif
    return value;
}

void htls_replay_cache_configure(uint32_t window_ms,uint32_t capacity)
{
    htls_replay_lock_acquire();
    if(window_ms>0)
    {
        htls_replay_requested_window_ms=window_ms;
    }
    if(capacity>0)
    {
        htls_replay_requested_capacity=(capacity>HTLS_EARLY_DATA_REPLAY_CACHE_MAX_CAPACITY)
                                        ?HTLS_EARLY_DATA_REPLAY_CACHE_MAX_CAPACITY
                                        :capacity;
    }
    htls_replay_lock_release();
}

bool htls_replay_cache_acquire(void)
{
    htls_replay_lock_acquire();
    if(htls_replay_refcount>0)
    {
        htls_replay_refcount++;
        htls_replay_window_ms=htls_replay_requested_window_ms;
        htls_replay_lock_release();
        return true;
    }
    size_t capacity=htls_replay_requested_capacity;
    if(capacity==0)
    {
        capacity=HTLS_EARLY_DATA_REPLAY_CACHE_DEFAULT_CAPACITY;
    }
    if(capacity>HTLS_EARLY_DATA_REPLAY_CACHE_MAX_CAPACITY)
    {
        capacity=HTLS_EARLY_DATA_REPLAY_CACHE_MAX_CAPACITY;
    }
    htls_replay_entries=(htls_replay_cache_entry_t *)hmalloc(capacity*sizeof(htls_replay_cache_entry_t));
    if(htls_replay_entries==NULL)
    {
        htls_replay_lock_release();
        return false;
    }
    memset(htls_replay_entries,0,capacity*sizeof(htls_replay_cache_entry_t));
    htls_replay_capacity=capacity;
    htls_replay_next=0;
    htls_replay_window_ms=htls_replay_requested_window_ms;
    htls_replay_refcount=1;
    htls_replay_persist_loaded=false;
    htls_replay_persist_load_failed=false;
    htls_replay_lock_release();
    return true;
}

void htls_replay_cache_release(void)
{
    htls_replay_lock_acquire();
    if(htls_replay_refcount<=0)
    {
        htls_replay_lock_release();
        return;
    }
    htls_replay_refcount--;
    if(htls_replay_refcount==0)
    {
        if(htls_replay_entries!=NULL)
        {
            htls_secure_zero(htls_replay_entries,htls_replay_capacity*sizeof(htls_replay_cache_entry_t));
            hfree(htls_replay_entries);
            htls_replay_entries=NULL;
        }
        htls_replay_capacity=0;
        htls_replay_next=0;
        htls_replay_persist_loaded=false;
        htls_replay_persist_load_failed=false;
    }
    htls_replay_lock_release();
}

void htls_replay_cache_reset(void)
{
    htls_replay_persist_lock_acquire();
    htls_replay_lock_acquire();
    if(htls_replay_entries!=NULL)
    {
        htls_secure_zero(htls_replay_entries,htls_replay_capacity*sizeof(htls_replay_cache_entry_t));
        hfree(htls_replay_entries);
        htls_replay_entries=NULL;
    }
    htls_replay_capacity=0;
    htls_replay_next=0;
    htls_replay_refcount=0;
    htls_replay_persist_generation=0;
    htls_replay_persist_loaded=false;
    htls_replay_persist_load_failed=false;
    htls_replay_persist_saving=false;
#if HTLS_ENABLE_INTERNAL_TEST_API
    htls_replay_time_offset_ms=0;
#endif
    htls_replay_lock_release();
    htls_replay_persist_lock_release();
}

bool htls_replay_cache_check(const uint8_t *ticket_nonce,size_t ticket_nonce_length)
{
    htls_replay_lock_acquire();
    if((htls_replay_entries==NULL) || (htls_replay_capacity==0)
            || (ticket_nonce==NULL) || (ticket_nonce_length==0)
            || (ticket_nonce_length>HTLS_REPLAY_CACHE_NONCE_MAX))
    {
        /* 无缓存或无法索引：失败关闭，避免重放绕过。 */
        htls_replay_lock_release();
        return false;
    }
    uint64_t now=htls_replay_now_ms();
    for(size_t i=0; i<htls_replay_capacity; i++)
    {
        htls_replay_cache_entry_t *entry=&htls_replay_entries[i];
        if(!entry->used)
        {
            continue;
        }
        if((entry->nonce_length==ticket_nonce_length)
                && (memcmp(entry->nonce,ticket_nonce,ticket_nonce_length)==0))
        {
            if(now<entry->timestamp_ms)
            {
                /* 时钟回退：按重放处理，失败关闭。 */
                htls_replay_lock_release();
                return false;
            }
            if((now-entry->timestamp_ms)<=htls_replay_window_ms)
            {
                htls_replay_lock_release();
                return false;
            }
            /* 超过时间窗：允许重新使用并回收该条目。 */
            entry->used=false;
            htls_secure_zero(entry,sizeof(*entry));
        }
    }
    /* 环形淘汰：容量满时覆盖最旧插入项。 */
    htls_replay_cache_entry_t *entry=&htls_replay_entries[htls_replay_next];
    htls_secure_zero(entry,sizeof(*entry));
    memcpy(entry->nonce,ticket_nonce,ticket_nonce_length);
    entry->nonce_length=(uint8_t)ticket_nonce_length;
    entry->timestamp_ms=now;
    entry->used=true;
    htls_replay_next=(htls_replay_next+1)%htls_replay_capacity;
    htls_replay_lock_release();
    return true;
}

static bool htls_replay_cache_export_internal(const htls_persist_config_t *persist,bool store_flag,
        uint8_t **blob,size_t *blob_length)
{
    if(blob!=NULL)
    {
        *blob=NULL;
    }
    if(blob_length!=NULL)
    {
        *blob_length=0;
    }
    if((persist==NULL) || (!store_flag && ((blob==NULL) || (blob_length==NULL))))
    {
        return false;
    }
    if(store_flag)
    {
        if(!htls_persist_config_storage_valid(persist))
        {
            return false;
        }
    }
    else if(persist->protect==NULL)
    {
        return false;
    }
    htls_replay_persist_lock_acquire();
    htls_replay_lock_acquire();
    if((htls_replay_entries==NULL) || (htls_replay_capacity==0) || htls_replay_persist_saving)
    {
        htls_replay_lock_release();
        htls_replay_persist_lock_release();
        return false;
    }
    htls_replay_persist_saving=true;
    size_t capacity=htls_replay_capacity;
    uint64_t next_generation=htls_replay_persist_generation+1;
    if(next_generation==0)
    {
        next_generation=1;
    }
    htls_replay_lock_release();

    htls_replay_cache_entry_t *copy=NULL;
    size_t entry_count=0;
    uint8_t *body=NULL;
    size_t body_length=0;
    uint8_t *total_blob=NULL;
    size_t total_length=0;
    bool ok=false;
    if(capacity>0)
    {
        copy=(htls_replay_cache_entry_t *)hmalloc(capacity*sizeof(htls_replay_cache_entry_t));
        if(copy==NULL)
        {
            goto done;
        }
        memset(copy,0,capacity*sizeof(htls_replay_cache_entry_t));
    }
    htls_replay_lock_acquire();
    if((htls_replay_entries==NULL) || (htls_replay_capacity!=capacity))
    {
        htls_replay_lock_release();
        goto done;
    }
    uint64_t now=htls_replay_now_ms();
    for(size_t i=0; i<capacity; i++)
    {
        htls_replay_cache_entry_t *entry=&htls_replay_entries[i];
        if(!entry->used)
        {
            continue;
        }
        if((entry->timestamp_ms<=now) && ((now-entry->timestamp_ms)>htls_replay_window_ms))
        {
            htls_secure_zero(entry,sizeof(*entry));
            continue;
        }
        copy[entry_count++]=*entry;
    }
    htls_replay_lock_release();

    if(store_flag && (entry_count==0))
    {
        ok=htls_persist_remove_blob(persist,HTLS_PERSIST_KIND_REPLAY_CACHE);
        goto done;
    }
    body_length=4;
    for(size_t i=0; i<entry_count; i++)
    {
        body_length+=1+copy[i].nonce_length+8;
    }
    if(body_length>(HTLS_PERSIST_MAX_BLOB_SIZE-12))
    {
        goto done;
    }
    body=(uint8_t *)hmalloc(body_length);
    if(body==NULL)
    {
        goto done;
    }
    htls_writer_t writer;
    htls_writer_init(&writer,body,body_length);
    htls_writer_u32(&writer,(uint32_t)entry_count);
    for(size_t i=0; i<entry_count; i++)
    {
        htls_writer_u8(&writer,copy[i].nonce_length);
        htls_writer_bytes(&writer,copy[i].nonce,copy[i].nonce_length);
        htls_persist_writer_u64(&writer,copy[i].timestamp_ms);
    }
    if(!writer.flags.ok || (writer.htls_tls_length!=body_length))
    {
        goto done;
    }
    if(!htls_persist_encode_blob(persist,HTLS_PERSIST_KIND_REPLAY_CACHE,next_generation,
            body,body_length,&total_blob,&total_length))
    {
        goto done;
    }
    if(store_flag)
    {
        ok=htls_persist_store_blob(persist,HTLS_PERSIST_KIND_REPLAY_CACHE,total_blob,total_length);
    }
    else
    {
        *blob=total_blob;
        *blob_length=total_length;
        total_blob=NULL;
        total_length=0;
        ok=true;
    }
done:
    if(ok)
    {
        htls_replay_lock_acquire();
        if(next_generation>htls_replay_persist_generation)
        {
            htls_replay_persist_generation=next_generation;
        }
        if(store_flag)
        {
            htls_replay_persist_loaded=true;
        }
        htls_replay_lock_release();
    }
    if(total_blob!=NULL)
    {
        htls_persist_free(total_blob,total_length);
    }
    if(body!=NULL)
    {
        htls_persist_free(body,body_length);
    }
    if(copy!=NULL)
    {
        htls_secure_zero(copy,capacity*sizeof(htls_replay_cache_entry_t));
        hfree(copy);
    }
    htls_replay_lock_acquire();
    htls_replay_persist_saving=false;
    htls_replay_lock_release();
    htls_replay_persist_lock_release();
    return ok;
}

static bool htls_replay_cache_import_internal(const htls_persist_config_t *persist,
        const uint8_t *blob,size_t blob_length,bool *skipped_expired)
{
    if(skipped_expired!=NULL)
    {
        *skipped_expired=false;
    }
    if((persist==NULL) || (blob==NULL) || (blob_length==0))
    {
        return false;
    }
    uint64_t generation=0;
    uint8_t *plain=NULL;
    size_t plain_length=0;
    if(!htls_persist_decode_blob(persist,HTLS_PERSIST_KIND_REPLAY_CACHE,blob,blob_length,
                                 &generation,&plain,&plain_length))
    {
        return false;
    }
    bool ok=false;
    htls_replay_cache_entry_t *decoded=NULL;
    uint32_t entry_count=0;
    if(plain_length<12+4)
    {
        goto done;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,plain+12,plain_length-12);
    entry_count=htls_reader_u32(&reader);
    if(!reader.flags.ok || (entry_count>HTLS_EARLY_DATA_REPLAY_CACHE_MAX_CAPACITY))
    {
        goto done;
    }
    if(entry_count>0)
    {
        decoded=(htls_replay_cache_entry_t *)hmalloc((size_t)entry_count*sizeof(htls_replay_cache_entry_t));
        if(decoded==NULL)
        {
            goto done;
        }
        memset(decoded,0,(size_t)entry_count*sizeof(htls_replay_cache_entry_t));
    }
    for(uint32_t i=0; i<entry_count; i++)
    {
        size_t nonce_length=htls_reader_u8(&reader);
        if((nonce_length==0) || (nonce_length>HTLS_REPLAY_CACHE_NONCE_MAX))
        {
            goto done;
        }
        const uint8_t *nonce=htls_reader_bytes(&reader,nonce_length);
        if((nonce==NULL) || !reader.flags.ok)
        {
            goto done;
        }
        memcpy(decoded[i].nonce,nonce,nonce_length);
        decoded[i].nonce_length=(uint8_t)nonce_length;
        decoded[i].timestamp_ms=htls_persist_reader_u64(&reader);
        if(!reader.flags.ok || (decoded[i].timestamp_ms==0))
        {
            goto done;
        }
        decoded[i].used=true;
    }
    if(!reader.flags.ok || (reader.htls_tls_offset!=reader.htls_tls_length))
    {
        goto done;
    }
    htls_replay_persist_lock_acquire();
    htls_replay_lock_acquire();
    if((htls_replay_entries==NULL) || (htls_replay_capacity==0))
    {
        htls_replay_lock_release();
        htls_replay_persist_lock_release();
        goto done;
    }
    uint64_t now=htls_replay_now_ms();
    uint64_t window=htls_replay_window_ms;
    size_t capacity=htls_replay_capacity;
    uint64_t current_generation=htls_replay_persist_generation;
    htls_replay_lock_release();
    bool skipped=false;
    size_t filtered_count=0;
    for(uint32_t i=0; i<entry_count; i++)
    {
        if(!decoded[i].used)
        {
            continue;
        }
        if((decoded[i].timestamp_ms<=now) && ((now-decoded[i].timestamp_ms)>window))
        {
            skipped=true;
            htls_secure_zero(&decoded[i],sizeof(decoded[i]));
            continue;
        }
        if(filtered_count!=i)
        {
            decoded[filtered_count]=decoded[i];
            htls_secure_zero(&decoded[i],sizeof(decoded[i]));
        }
        filtered_count++;
    }
    if(!htls_persist_generation_accept(persist,HTLS_PERSIST_KIND_REPLAY_CACHE,generation,&current_generation))
    {
        htls_replay_persist_lock_release();
        goto done;
    }
    htls_replay_lock_acquire();
    if((htls_replay_entries==NULL) || (htls_replay_capacity!=capacity)
            || (generation<htls_replay_persist_generation))
    {
        htls_replay_lock_release();
        htls_replay_persist_lock_release();
        goto done;
    }
    /* 清理过期条目并统计已占用槽位。 */
    size_t used_count=0;
    for(size_t i=0; i<capacity; i++)
    {
        htls_replay_cache_entry_t *entry=&htls_replay_entries[i];
        if(!entry->used)
        {
            continue;
        }
        if((entry->timestamp_ms<=now) && ((now-entry->timestamp_ms)>window))
        {
            htls_secure_zero(entry,sizeof(*entry));
            continue;
        }
        used_count++;
    }
    size_t new_unique=0;
    for(size_t i=0; i<filtered_count; i++)
    {
        bool found=false;
        for(size_t j=0; j<capacity; j++)
        {
            htls_replay_cache_entry_t *entry=&htls_replay_entries[j];
            if(entry->used && (entry->nonce_length==decoded[i].nonce_length)
                    && (memcmp(entry->nonce,decoded[i].nonce,entry->nonce_length)==0))
            {
                found=true;
                break;
            }
        }
        if(!found)
        {
            new_unique++;
        }
    }
    if((used_count+new_unique)>capacity)
    {
        htls_replay_lock_release();
        htls_replay_persist_lock_release();
        goto done;
    }
    for(size_t i=0; i<filtered_count; i++)
    {
        bool merged=false;
        for(size_t j=0; j<capacity; j++)
        {
            htls_replay_cache_entry_t *entry=&htls_replay_entries[j];
            if(entry->used && (entry->nonce_length==decoded[i].nonce_length)
                    && (memcmp(entry->nonce,decoded[i].nonce,entry->nonce_length)==0))
            {
                if(decoded[i].timestamp_ms>entry->timestamp_ms)
                {
                    entry->timestamp_ms=decoded[i].timestamp_ms;
                }
                merged=true;
                break;
            }
        }
        if(merged)
        {
            continue;
        }
        size_t slot=capacity;
        for(size_t j=0; j<capacity; j++)
        {
            if(!htls_replay_entries[j].used)
            {
                slot=j;
                break;
            }
        }
        if(slot>=capacity)
        {
            htls_replay_lock_release();
            htls_replay_persist_lock_release();
            goto done;
        }
        htls_replay_cache_entry_t *entry=&htls_replay_entries[slot];
        htls_secure_zero(entry,sizeof(*entry));
        memcpy(entry->nonce,decoded[i].nonce,decoded[i].nonce_length);
        entry->nonce_length=decoded[i].nonce_length;
        entry->timestamp_ms=decoded[i].timestamp_ms;
        entry->used=true;
    }
    if(generation>htls_replay_persist_generation)
    {
        htls_replay_persist_generation=generation;
    }
    htls_replay_persist_loaded=true;
    htls_replay_persist_load_failed=false;
    htls_replay_lock_release();
    htls_replay_persist_lock_release();
    if(skipped_expired!=NULL)
    {
        *skipped_expired=skipped;
    }
    ok=true;
done:
    if(decoded!=NULL)
    {
        htls_secure_zero(decoded,(size_t)entry_count*sizeof(htls_replay_cache_entry_t));
        hfree(decoded);
    }
    if(plain!=NULL)
    {
        htls_persist_free(plain,plain_length);
    }
    return ok;
}

bool htls_replay_cache_export(const htls_persist_config_t *persist,uint8_t **data,size_t *length)
{
    return htls_replay_cache_export_internal(persist,false,data,length);
}

bool htls_replay_cache_import(const htls_persist_config_t *persist,const uint8_t *data,size_t length)
{
    bool skipped=false;
    return htls_replay_cache_import_internal(persist,data,length,&skipped);
}

bool htls_replay_cache_save_persistent(const htls_persist_config_t *persist)
{
    return htls_replay_cache_export_internal(persist,true,NULL,NULL);
}

bool htls_replay_cache_load_persistent(const htls_persist_config_t *persist)
{
    if(!htls_persist_config_storage_valid(persist))
    {
        htls_replay_lock_acquire();
        htls_replay_persist_loaded=true;
        htls_replay_persist_load_failed=true;
        htls_replay_lock_release();
        return false;
    }
    uint8_t *blob=NULL;
    size_t blob_length=0;
    bool not_found=false;
    if(!htls_persist_load_blob(persist,HTLS_PERSIST_KIND_REPLAY_CACHE,&blob,&blob_length,&not_found))
    {
        htls_replay_lock_acquire();
        htls_replay_persist_loaded=true;
        htls_replay_persist_load_failed=true;
        htls_replay_lock_release();
        return false;
    }
    if(not_found)
    {
        htls_replay_lock_acquire();
        htls_replay_persist_loaded=true;
        htls_replay_persist_load_failed=false;
        htls_replay_lock_release();
        return true;
    }
    bool skipped=false;
    bool ok=htls_replay_cache_import_internal(persist,blob,blob_length,&skipped);
    htls_persist_free(blob,blob_length);
    if(!ok)
    {
        htls_replay_lock_acquire();
        htls_replay_persist_loaded=true;
        htls_replay_persist_load_failed=true;
        htls_replay_lock_release();
        return false;
    }
    if(skipped)
    {
        (void)htls_replay_cache_export_internal(persist,true,NULL,NULL);
    }
    return true;
}

bool htls_replay_cache_load_auto(const htls_persist_config_t *persist)
{
    if(!htls_persist_config_any(persist))
    {
        return true;
    }
    htls_replay_lock_acquire();
    bool loaded=htls_replay_persist_loaded;
    htls_replay_lock_release();
    if(loaded)
    {
        return true;
    }
    return htls_replay_cache_load_persistent(persist);
}

bool htls_replay_cache_check_persistent(const htls_persist_config_t *persist,
        const uint8_t *ticket_nonce,size_t ticket_nonce_length)
{
    if(!htls_persist_config_storage_valid(persist) || (persist->replay_consume==NULL))
    {
        return false;
    }
    htls_replay_lock_acquire();
    if(htls_replay_persist_load_failed)
    {
        htls_replay_lock_release();
        return false;
    }
    if((htls_replay_entries==NULL) || (htls_replay_capacity==0)
            || (ticket_nonce==NULL) || (ticket_nonce_length==0)
            || (ticket_nonce_length>HTLS_REPLAY_CACHE_NONCE_MAX))
    {
        htls_replay_lock_release();
        return false;
    }
    uint64_t now=htls_replay_now_ms();
    uint64_t window=htls_replay_window_ms;
    for(size_t i=0; i<htls_replay_capacity; i++)
    {
        htls_replay_cache_entry_t *entry=&htls_replay_entries[i];
        if(!entry->used)
        {
            continue;
        }
        if((entry->nonce_length==ticket_nonce_length)
                && (memcmp(entry->nonce,ticket_nonce,ticket_nonce_length)==0))
        {
            if((now<entry->timestamp_ms) || ((now-entry->timestamp_ms)<=window))
            {
                htls_replay_lock_release();
                return false;
            }
            htls_secure_zero(entry,sizeof(*entry));
            continue;
        }
        if((entry->timestamp_ms<=now) && ((now-entry->timestamp_ms)>window))
        {
            htls_secure_zero(entry,sizeof(*entry));
        }
    }
    htls_replay_lock_release();

    if(!persist->replay_consume(persist->usr,ticket_nonce,ticket_nonce_length,now,window))
    {
        return false;
    }

    htls_replay_lock_acquire();
    if((htls_replay_entries==NULL) || (htls_replay_capacity==0))
    {
        htls_replay_lock_release();
        return false;
    }
    for(size_t i=0; i<htls_replay_capacity; i++)
    {
        htls_replay_cache_entry_t *entry=&htls_replay_entries[i];
        if(entry->used && (entry->nonce_length==ticket_nonce_length)
                && (memcmp(entry->nonce,ticket_nonce,ticket_nonce_length)==0))
        {
            if((now<entry->timestamp_ms) || ((now-entry->timestamp_ms)<=window))
            {
                htls_replay_lock_release();
                return false;
            }
            htls_secure_zero(entry,sizeof(*entry));
        }
    }
    htls_replay_cache_entry_t *entry=&htls_replay_entries[htls_replay_next];
    htls_secure_zero(entry,sizeof(*entry));
    memcpy(entry->nonce,ticket_nonce,ticket_nonce_length);
    entry->nonce_length=(uint8_t)ticket_nonce_length;
    entry->timestamp_ms=now;
    entry->used=true;
    htls_replay_next=(htls_replay_next+1)%htls_replay_capacity;
    htls_replay_lock_release();

    if(!htls_replay_cache_export_internal(persist,true,NULL,NULL))
    {
        return false;
    }
    return true;
}

bool htls_early_data_replay_check(htls_context_t *context,const uint8_t *ticket_nonce,size_t ticket_nonce_length)
{
    if(context==NULL)
    {
        return false;
    }
    if(context->htls_tls_config.early_data_replay_check!=NULL)
    {
        /* 外部回调优先，完全替换内置缓存。 */
        return context->htls_tls_config.early_data_replay_check(context,ticket_nonce,ticket_nonce_length,
                context->htls_tls_config.early_data_replay_usr);
    }
    if(context->htls_tls_config.flags.early_data_replay_cache)
    {
        if(htls_persist_config_any(&context->htls_tls_config.early_data_replay_persist))
        {
            return htls_replay_cache_check_persistent(&context->htls_tls_config.early_data_replay_persist,
                    ticket_nonce,ticket_nonce_length);
        }
        return htls_replay_cache_check(ticket_nonce,ticket_nonce_length);
    }
    return false;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_session_cache_put(htls_session_cache_t *cache,const htls_session_entry_t *entry)
{
    return htls_session_cache_put(cache,entry);
}

bool htls_internal_test_ticket_decrypt(htls_context_t *context,const uint8_t *ticket,size_t ticket_length,htls_session_entry_t *entry)
{
    if(context==NULL)
    {
        return false;
    }
    return htls_ticket_decrypt(context,ticket,ticket_length,entry);
}

bool htls_internal_test_store_tls13_new_session_ticket(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    return htls_session_cache_store_tls13_new_session_ticket(context,body,body_length);
}

void htls_internal_test_advance_replay_cache_time(uint64_t milliseconds)
{
    htls_replay_lock_acquire();
    htls_replay_time_offset_ms+=(int64_t)milliseconds;
    htls_replay_lock_release();
}

void htls_internal_test_reset_replay_cache(void)
{
    htls_replay_cache_reset();
}
#endif
