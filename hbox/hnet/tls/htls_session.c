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
    return removed;
}

static bool htls_session_cache_get_by_id(htls_session_cache_t *cache,const uint8_t *id,size_t id_length,htls_session_entry_t *entry)
{
    int lock_token=htls_session_cache_lock(cache);
    htls_session_entry_t *found=htls_session_cache_find_by_id_unlocked(cache,id,id_length);
    bool ok=(found!=NULL);
    if(ok && (entry!=NULL))
    {
        *entry=*found;
    }
    htls_session_cache_unlock(cache,lock_token);
    return ok;
}

static bool htls_session_cache_get_by_host(htls_session_cache_t *cache,const char *host,bool tls13_capable,htls_session_entry_t *entry)
{
    int lock_token=htls_session_cache_lock(cache);
    htls_session_entry_t *found=htls_session_cache_find_by_host_filtered_unlocked(cache,host,tls13_capable?1:2);
    bool ok=(found!=NULL);
    if(ok && (entry!=NULL))
    {
        *entry=*found;
    }
    htls_session_cache_unlock(cache,lock_token);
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
    return ok;
}

static bool htls_session_cache_put_unlocked(htls_session_cache_t *cache,const htls_session_entry_t *session)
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
    if(cache->htls_tls_next_sequence==0)
    {
        cache->htls_tls_next_sequence=1;
    }
    entry->htls_tls_sequence=cache->htls_tls_next_sequence++;
    if(!slot_counted)
    {
        cache->htls_tls_count++;
    }
    return true;
}

static bool htls_session_cache_put(htls_session_cache_t *cache,const htls_session_entry_t *session)
{
    int lock_token=htls_session_cache_lock(cache);
    bool ok=htls_session_cache_put_unlocked(cache,session);
    htls_session_cache_unlock(cache,lock_token);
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
    return htls_session_cache_put(context->htls_tls_config.session_cache,&entry);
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

static const uint8_t *htls_session_ticket_key_at(const htls_tls_config_t *config,size_t index)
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
    const uint8_t *ticket_key=htls_session_ticket_key_at(&context->htls_tls_config,0);
    size_t ticket_key_length=context->htls_tls_config.session_ticket_key_length;
    if((ticket_key==NULL)
            || ((ticket_key_length!=16)
                && (ticket_key_length!=24)
                && (ticket_key_length!=32))
            || (entry->id_length>32))
    {
        return false;
    }
    size_t alpn_length=strlen(context->alpn_protocol);
    size_t sni_length=context->flags.server_name_set?strlen(context->server_name):0;
    if((alpn_length>255) || (sni_length>255))
    {
        return false;
    }
    uint8_t plain[HTLS_MAX_SESSION_TICKET];
    size_t plain_length=0;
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
        htls_secure_zero(plain,sizeof(plain));
        return false;
    }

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
        const uint8_t *ticket_key=htls_session_ticket_key_at(&context->htls_tls_config,i);
        if(htls_ticket_decrypt_with_key(context,ticket_key,context->htls_tls_config.session_ticket_key_length,ticket,ticket_length,entry))
        {
            return true;
        }
    }
    return false;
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
    }
    htls_replay_lock_release();
}

void htls_replay_cache_reset(void)
{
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
#if HTLS_ENABLE_INTERNAL_TEST_API
    htls_replay_time_offset_ms=0;
#endif
    htls_replay_lock_release();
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
