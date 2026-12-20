/*
 * hbox 单元测试
 * HSM软件参考后端：令牌/PIN/锁定解锁/会话超时/多会话并发/审计/秘密零化。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

#include "hbox.h"

#define CHECK(cond) \
    do \
    { \
        if(!(cond)) \
        { \
            fprintf(stderr,"hhsm_soft_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
            return false; \
        } \
    } while(0)

struct CallbackStats
{
    std::recursive_mutex mutex;
    std::atomic<long> locks{0};
    std::atomic<long> unlocks{0};
    std::atomic<long> nested_locks{0};
    std::atomic<long> callbacks_under_lock{0};
    std::atomic<long> allocs{0};
    std::atomic<long> frees{0};
    std::atomic<long> audits{0};
    std::atomic<long> nonzero_frees{0};
    std::atomic<uint64_t> now_ms{0};
};

static thread_local int hhsm_soft_test_lock_depth=0;

static void soft_lock_callback(void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    if(hhsm_soft_test_lock_depth!=0)
    {
        stats->nested_locks.fetch_add(1,std::memory_order_relaxed);
    }
    stats->mutex.lock();
    hhsm_soft_test_lock_depth++;
    stats->locks.fetch_add(1,std::memory_order_relaxed);
}

static void soft_unlock_callback(void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    if(hhsm_soft_test_lock_depth!=1)
    {
        stats->nested_locks.fetch_add(1,std::memory_order_relaxed);
    }
    if(hhsm_soft_test_lock_depth>0)
    {
        hhsm_soft_test_lock_depth--;
    }
    stats->unlocks.fetch_add(1,std::memory_order_relaxed);
    stats->mutex.unlock();
}

static void soft_check_not_locked(CallbackStats *stats)
{
    if(hhsm_soft_test_lock_depth!=0)
    {
        stats->callbacks_under_lock.fetch_add(1,std::memory_order_relaxed);
    }
}

struct TrackedAllocation
{
    void *ptr;
    size_t size;
};

struct TrackAlloc
{
    CallbackStats *stats;
    std::mutex mutex;
    std::vector<TrackedAllocation> live;
};

static void *soft_alloc_callback(size_t size,void *usr)
{
    TrackAlloc *allocator=(TrackAlloc *)usr;
    soft_check_not_locked(allocator->stats);
    allocator->stats->allocs.fetch_add(1,std::memory_order_relaxed);
    size_t bytes=(size==0U)?1U:size;
    void *ptr=malloc(bytes);
    if(ptr!=NULL)
    {
        std::lock_guard<std::mutex> guard(allocator->mutex);
        allocator->live.push_back({ptr,bytes});
    }
    return ptr;
}

static void soft_free_callback(void *ptr,void *usr)
{
    TrackAlloc *allocator=(TrackAlloc *)usr;
    soft_check_not_locked(allocator->stats);
    if(ptr!=NULL)
    {
        std::lock_guard<std::mutex> guard(allocator->mutex);
        for(size_t i=0;i<allocator->live.size();i++)
        {
            if(allocator->live[i].ptr==ptr)
            {
                const volatile uint8_t *bytes=(const volatile uint8_t *)ptr;
                for(size_t j=0;j<allocator->live[i].size;j++)
                {
                    if(bytes[j]!=0U)
                    {
                        allocator->stats->nonzero_frees.fetch_add(1,std::memory_order_relaxed);
                        break;
                    }
                }
                allocator->live.erase(allocator->live.begin()+(long)i);
                break;
            }
        }
    }
    allocator->stats->frees.fetch_add(1,std::memory_order_relaxed);
    free(ptr);
}

static uint64_t soft_time_callback(void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    soft_check_not_locked(stats);
    return stats->now_ms.load(std::memory_order_relaxed);
}

static void soft_sleep_callback(uint64_t ms,void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    soft_check_not_locked(stats);
    stats->now_ms.fetch_add(ms,std::memory_order_relaxed);
}

static bool soft_scan_live_for(TrackAlloc *allocator,const uint8_t *pattern,size_t pattern_length)
{
    std::lock_guard<std::mutex> guard(allocator->mutex);
    for(size_t i=0;i<allocator->live.size();i++)
    {
        const uint8_t *data=(const uint8_t *)allocator->live[i].ptr;
        size_t size=allocator->live[i].size;
        if(size<pattern_length)
        {
            continue;
        }
        for(size_t offset=0;offset+pattern_length<=size;offset++)
        {
            if(memcmp(data+offset,pattern,pattern_length)==0)
            {
                return true;
            }
        }
    }
    return false;
}

struct AuditState
{
    CallbackStats *stats;
    std::mutex mutex;
    std::vector<hhsm_audit_event_t> events;
};

static void soft_audit_callback(void *usr,const hhsm_audit_event_t *event)
{
    AuditState *audit=(AuditState *)usr;
    soft_check_not_locked(audit->stats);
    audit->stats->audits.fetch_add(1,std::memory_order_relaxed);
    std::lock_guard<std::mutex> guard(audit->mutex);
    audit->events.push_back(*event);
}

static bool soft_audit_has(AuditState *audit,uint32_t event_type,hhsm_error_t result)
{
    std::lock_guard<std::mutex> guard(audit->mutex);
    for(size_t i=0;i<audit->events.size();i++)
    {
        if((audit->events[i].event==event_type) && (audit->events[i].result==result))
        {
            return true;
        }
    }
    return false;
}

struct SoftEnv
{
    CallbackStats stats;
    TrackAlloc allocator;
    AuditState audit;
    hhsm_runtime_config_t runtime_config;
    hhsm_context_t *context;
    hhsm_provider_t *provider;
};

static bool soft_env_init(SoftEnv *env,const hhsm_soft_config_t *soft_config)
{
    memset(&env->runtime_config,0,sizeof(env->runtime_config));
    env->allocator.stats=&env->stats;
    env->audit.stats=&env->stats;
    env->context=NULL;
    env->provider=NULL;
    hhsm_runtime_config_init(&env->runtime_config);
    env->runtime_config.lock_usr=&env->stats;
    env->runtime_config.lock=soft_lock_callback;
    env->runtime_config.unlock=soft_unlock_callback;
    env->runtime_config.time_usr=&env->stats;
    env->runtime_config.time_ms=soft_time_callback;
    env->runtime_config.sleep_ms=soft_sleep_callback;
    env->runtime_config.mem_usr=&env->allocator;
    env->runtime_config.alloc=soft_alloc_callback;
    env->runtime_config.free=soft_free_callback;
    env->runtime_config.audit_usr=&env->audit;
    env->runtime_config.audit=soft_audit_callback;
    if(hhsm_context_create(&env->runtime_config,&env->context)!=HHSM_OK)
    {
        return false;
    }
    hhsm_error_t err=hhsm_soft_provider_create(env->context,soft_config,&env->provider);
    return err==HHSM_OK;
}

static bool soft_env_destroy(SoftEnv *env,bool expect_all_closed)
{
    if((env->provider!=NULL) && (env->context!=NULL))
    {
        if(hhsm_context_unregister_provider(env->context,env->provider)!=HHSM_OK)
        {
            hhsm_context_destroy(env->context);
            env->context=NULL;
            env->provider=NULL;
        }
        else
        {
            env->provider=NULL;
        }
    }
    if(env->context!=NULL)
    {
        hhsm_context_destroy(env->context);
        env->context=NULL;
    }
    bool ok=true;
    ok=ok && (env->stats.locks.load()==env->stats.unlocks.load());
    ok=ok && (env->stats.nested_locks.load()==0);
    ok=ok && (env->stats.callbacks_under_lock.load()==0);
    ok=ok && (env->stats.allocs.load()==env->stats.frees.load());
    ok=ok && (env->stats.nonzero_frees.load()==0);
    (void)expect_all_closed;
    return ok;
}

static bool soft_open_session(hhsm_provider_t *provider,hhsm_slot_id_t slot,uint32_t flags,hhsm_session_t **session)
{
    hhsm_session_open_params_t params;
    hhsm_session_open_params_init(&params);
    params.slot_id=slot;
    params.flags=flags;
    return hhsm_session_open(provider,&params,session)==HHSM_OK;
}

static bool test_soft_token_pin_roles()
{
    hhsm_soft_config_t config;
    hhsm_soft_config_init(&config);
    CHECK(config.struct_size==(uint32_t)sizeof(config));
    CHECK(config.slot_count==1U);
    config.slot_count=2U;
    config.max_sessions=4U;
    config.pin_min_length=4U;
    config.pin_max_length=16U;
    config.pin_max_tries=3U;
    config.pin_lockout_ms=1000U;
    config.pin_failure_delay_ms=0U;
    config.session_timeout_ms=100000U;

    SoftEnv env;
    CHECK(soft_env_init(&env,&config));
    hhsm_provider_t *provider=env.provider;

    hhsm_provider_info_t provider_info;
    CHECK(hhsm_provider_get_info(provider,&provider_info)==HHSM_OK);
    CHECK((provider_info.capabilities&HHSM_CAP_TOKEN_INIT)!=0U);
    CHECK((provider_info.capabilities&HHSM_CAP_PIN_LOCKOUT)!=0U);
    CHECK((provider_info.capabilities&HHSM_CAP_ASYNC)==0U);
    CHECK((provider_info.capabilities&HHSM_CAP_OBJECT_STORE)!=0U);
    CHECK(provider_info.slot_count==2U);
    bool mechanism_supported=true;
    CHECK(hhsm_provider_has_mechanism(provider,HHSM_MECH_AES_GCM,&mechanism_supported)==HHSM_OK);
    CHECK(!mechanism_supported);

    size_t slot_count=0U;
    CHECK(hhsm_provider_get_slot_list(provider,NULL,&slot_count)==HHSM_OK);
    CHECK(slot_count==2U);
    hhsm_slot_id_t slots[2]={0U,0U};
    slot_count=2U;
    CHECK(hhsm_provider_get_slot_list(provider,slots,&slot_count)==HHSM_OK);
    CHECK((slot_count==2U) && (slots[0]==0U) && (slots[1]==1U));

    hhsm_slot_info_t slot_info;
    hhsm_token_info_t token_info;
    CHECK(hhsm_slot_get_info(provider,0U,&slot_info)==HHSM_OK);
    CHECK((slot_info.flags&HHSM_SLOT_FLAG_TOKEN_PRESENT)==0U);
    CHECK(hhsm_slot_get_info(provider,2U,&slot_info)==HHSM_ERR_SLOT_NOT_FOUND);
    CHECK(hhsm_token_get_info(provider,0U,&token_info)==HHSM_ERR_TOKEN_NOT_INITIALIZED);

    hhsm_session_open_params_t open_params;
    hhsm_session_open_params_init(&open_params);
    open_params.slot_id=0U;
    hhsm_session_t *session=NULL;
    CHECK(hhsm_session_open(provider,&open_params,&session)==HHSM_ERR_TOKEN_NOT_INITIALIZED);

    const uint8_t pin_short[]={'1','2'};
    const uint8_t pin_long[]={'1','2','3','4','5','6','7','8','9','0','1','2','3','4','5','6','7'};
    const uint8_t so_pin[]={'1','2','3','4'};
    char long_label[HHSM_LABEL_MAX+8];
    memset(long_label,'L',sizeof(long_label)-1);
    long_label[sizeof(long_label)-1]='\0';
    CHECK(hhsm_token_init(provider,0U,NULL,0U,"Tok0")==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_token_init(provider,9U,so_pin,sizeof(so_pin),"Tok0")==HHSM_ERR_SLOT_NOT_FOUND);
    CHECK(hhsm_token_init(provider,0U,pin_short,sizeof(pin_short),"Tok0")==HHSM_ERR_PIN_TOO_SHORT);
    CHECK(hhsm_token_init(provider,0U,pin_long,sizeof(pin_long),"Tok0")==HHSM_ERR_PIN_TOO_LONG);
    CHECK(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),long_label)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"Tok0")==HHSM_OK);
    CHECK(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"Tok0")==HHSM_ERR_TOKEN_ALREADY_INITIALIZED);
    CHECK(hhsm_slot_get_info(provider,0U,&slot_info)==HHSM_OK);
    CHECK((slot_info.flags&HHSM_SLOT_FLAG_TOKEN_PRESENT)!=0U);
    CHECK(hhsm_slot_get_info(provider,1U,&slot_info)==HHSM_OK);
    CHECK((slot_info.flags&HHSM_SLOT_FLAG_TOKEN_PRESENT)==0U);
    CHECK(hhsm_token_get_info(provider,0U,&token_info)==HHSM_OK);
    CHECK((token_info.flags&HHSM_TOKEN_FLAG_INITIALIZED)!=0U);
    CHECK((token_info.flags&HHSM_TOKEN_FLAG_USER_PIN_INITIALIZED)==0U);
    CHECK((token_info.flags&HHSM_TOKEN_FLAG_USER_PIN_LOCKED)==0U);
    CHECK(token_info.token_id==1U);
    CHECK(strcmp(token_info.label,"Tok0")==0);
    CHECK((token_info.min_pin_length==4U) && (token_info.max_pin_length==16U) && (token_info.pin_max_tries==3U));
    CHECK(token_info.user_pin_retries_left==0U);
    CHECK(token_info.so_pin_retries_left==3U);

    CHECK(soft_open_session(provider,0U,HHSM_SESSION_FLAG_READ_WRITE,&session));
    const uint8_t wrong_pin[]={'9','9','9','9'};
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,so_pin,sizeof(so_pin))==HHSM_ERR_PIN_NOT_INITIALIZED);
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,wrong_pin,sizeof(wrong_pin))==HHSM_ERR_PIN_NOT_INITIALIZED);
    CHECK(hhsm_session_login(session,HHSM_ROLE_SO,wrong_pin,sizeof(wrong_pin))==HHSM_ERR_PIN_INCORRECT);
    CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,so_pin,sizeof(so_pin))==HHSM_ERR_ALREADY_LOGGED_IN);
    CHECK(hhsm_session_check_permission(session,HHSM_PERM_USER_PIN_SET)==HHSM_OK);
    CHECK(hhsm_session_check_permission(session,HHSM_PERM_USER_PIN_CHANGE)==HHSM_ERR_ACCESS_DENIED);

    const uint8_t user_pin_short[]={'u','1'};
    const uint8_t user_pin1[]={'u','s','e','r','1'};
    CHECK(hhsm_user_pin_set(session,user_pin_short,sizeof(user_pin_short))==HHSM_ERR_PIN_TOO_SHORT);
    CHECK(hhsm_user_pin_set(session,user_pin1,sizeof(user_pin1))==HHSM_OK);
    CHECK(hhsm_token_get_info(provider,0U,&token_info)==HHSM_OK);
    CHECK((token_info.flags&HHSM_TOKEN_FLAG_USER_PIN_INITIALIZED)!=0U);
    CHECK(token_info.user_pin_retries_left==3U);
    CHECK(hhsm_session_logout(session)==HHSM_OK);
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,user_pin1,sizeof(user_pin1))==HHSM_OK);
    CHECK(hhsm_session_check_permission(session,HHSM_PERM_USER_PIN_CHANGE)==HHSM_OK);
    CHECK(hhsm_session_check_permission(session,HHSM_PERM_USER_PIN_SET)==HHSM_ERR_ACCESS_DENIED);
    CHECK(hhsm_token_uninit(session)==HHSM_ERR_ACCESS_DENIED);
    const uint8_t user_pin_new[]={'n','e','w','u','s','e','r'};
    CHECK(hhsm_user_pin_change(session,so_pin,sizeof(so_pin),user_pin_new,sizeof(user_pin_new))==HHSM_ERR_PIN_INCORRECT);
    CHECK(hhsm_user_pin_change(session,user_pin1,sizeof(user_pin1),user_pin_short,sizeof(user_pin_short))==HHSM_ERR_PIN_TOO_SHORT);
    CHECK(hhsm_user_pin_change(session,user_pin1,sizeof(user_pin1),user_pin_new,sizeof(user_pin_new))==HHSM_OK);
    CHECK(hhsm_session_logout(session)==HHSM_OK);
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,user_pin1,sizeof(user_pin1))==HHSM_ERR_PIN_INCORRECT);
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,user_pin_new,sizeof(user_pin_new))==HHSM_OK);
    CHECK(hhsm_session_logout(session)==HHSM_OK);

    const uint8_t so_pin2[]={'s','o','p','i','n','2'};
    CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_so_pin_change(session,so_pin,sizeof(so_pin),pin_short,sizeof(pin_short))==HHSM_ERR_PIN_TOO_SHORT);
    CHECK(hhsm_so_pin_change(session,wrong_pin,sizeof(wrong_pin),so_pin2,sizeof(so_pin2))==HHSM_ERR_PIN_INCORRECT);
    CHECK(hhsm_so_pin_change(session,so_pin,sizeof(so_pin),so_pin2,sizeof(so_pin2))==HHSM_OK);
    CHECK(hhsm_session_logout(session)==HHSM_OK);
    CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_ERR_PIN_INCORRECT);
    CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin2,sizeof(so_pin2))==HHSM_OK);
    CHECK(hhsm_session_close(session)==HHSM_OK);

    /* 只读会话权限拒绝路径。 */
    hhsm_session_t *ro_session=NULL;
    CHECK(soft_open_session(provider,0U,0U,&ro_session));
    CHECK(hhsm_session_login(ro_session,HHSM_ROLE_SO,so_pin2,sizeof(so_pin2))==HHSM_OK);
    CHECK(hhsm_session_check_permission(ro_session,HHSM_PERM_TOKEN_UNINIT)==HHSM_ERR_READ_ONLY);
    CHECK(hhsm_token_uninit(ro_session)==HHSM_ERR_READ_ONLY);
    CHECK(hhsm_session_close(ro_session)==HHSM_OK);

    /* 多令牌隔离。 */
    const uint8_t slot1_so_pin[]={'5','6','7','8'};
    const uint8_t slot1_user_pin[]={'u','1','2','3','4'};
    CHECK(hhsm_token_init(provider,1U,slot1_so_pin,sizeof(slot1_so_pin),"Tok1")==HHSM_OK);
    hhsm_session_t *slot1_session=NULL;
    CHECK(soft_open_session(provider,1U,HHSM_SESSION_FLAG_READ_WRITE,&slot1_session));
    CHECK(hhsm_session_login(slot1_session,HHSM_ROLE_SO,so_pin2,sizeof(so_pin2))==HHSM_ERR_PIN_INCORRECT);
    CHECK(hhsm_session_login(slot1_session,HHSM_ROLE_SO,slot1_so_pin,sizeof(slot1_so_pin))==HHSM_OK);
    CHECK(hhsm_user_pin_set(slot1_session,slot1_user_pin,sizeof(slot1_user_pin))==HHSM_OK);
    CHECK(hhsm_session_logout(slot1_session)==HHSM_OK);
    CHECK(hhsm_session_login(slot1_session,HHSM_ROLE_USER,user_pin_new,sizeof(user_pin_new))==HHSM_ERR_PIN_INCORRECT);
    CHECK(hhsm_session_login(slot1_session,HHSM_ROLE_USER,slot1_user_pin,sizeof(slot1_user_pin))==HHSM_OK);
    hhsm_session_info_t session_info;
    CHECK(hhsm_session_get_info(slot1_session,&session_info)==HHSM_OK);
    CHECK((session_info.slot_id==1U) && (session_info.token_id==2U));
    CHECK(hhsm_session_logout(slot1_session)==HHSM_OK);
    CHECK(hhsm_session_close(slot1_session)==HHSM_OK);

    hhsm_session_t *slot0_session=NULL;
    CHECK(soft_open_session(provider,0U,HHSM_SESSION_FLAG_READ_WRITE,&slot0_session));
    CHECK(hhsm_session_login(slot0_session,HHSM_ROLE_USER,user_pin_new,sizeof(user_pin_new))==HHSM_OK);
    CHECK(hhsm_session_close(slot0_session)==HHSM_OK);

    CHECK(soft_audit_has(&env.audit,HHSM_AUDIT_EVENT_TOKEN_INIT,HHSM_OK));
    CHECK(soft_audit_has(&env.audit,HHSM_AUDIT_EVENT_ACCESS_DENIED,HHSM_ERR_READ_ONLY));
    CHECK(soft_env_destroy(&env,true));
    return true;
}

static bool test_soft_lockout_delay_unblock()
{
    hhsm_soft_config_t config;
    hhsm_soft_config_init(&config);
    config.slot_count=1U;
    config.max_sessions=4U;
    config.pin_min_length=4U;
    config.pin_max_length=16U;
    config.pin_max_tries=3U;
    config.pin_lockout_ms=1000U;
    config.pin_failure_delay_ms=100U;
    config.session_timeout_ms=300000U;

    SoftEnv env;
    CHECK(soft_env_init(&env,&config));
    hhsm_provider_t *provider=env.provider;
    env.stats.now_ms.store(0U);

    const uint8_t so_pin[]={'1','2','3','4'};
    const uint8_t user_pin[]={'u','s','e','r'};
    const uint8_t wrong_pin[]={'x','x','x','x'};
    CHECK(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"LockTok")==HHSM_OK);
    hhsm_session_t *so_session=NULL;
    CHECK(soft_open_session(provider,0U,HHSM_SESSION_FLAG_READ_WRITE,&so_session));
    CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_user_pin_set(so_session,user_pin,sizeof(user_pin))==HHSM_OK);

    hhsm_session_t *user_session=NULL;
    CHECK(soft_open_session(provider,0U,HHSM_SESSION_FLAG_READ_WRITE,&user_session));
    CHECK(hhsm_session_login(user_session,HHSM_ROLE_USER,wrong_pin,sizeof(wrong_pin))==HHSM_ERR_PIN_INCORRECT);
    env.stats.now_ms.store(50U);
    CHECK(hhsm_session_login(user_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_ERR_PIN_DELAY);
    env.stats.now_ms.store(100U);
    CHECK(hhsm_session_login(user_session,HHSM_ROLE_USER,wrong_pin,sizeof(wrong_pin))==HHSM_ERR_PIN_INCORRECT);
    env.stats.now_ms.store(299U);
    CHECK(hhsm_session_login(user_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_ERR_PIN_DELAY);
    env.stats.now_ms.store(300U);
    CHECK(hhsm_session_login(user_session,HHSM_ROLE_USER,wrong_pin,sizeof(wrong_pin))==HHSM_ERR_PIN_LOCKED);
    hhsm_token_info_t token_info;
    CHECK(hhsm_token_get_info(provider,0U,&token_info)==HHSM_OK);
    CHECK((token_info.flags&HHSM_TOKEN_FLAG_USER_PIN_LOCKED)!=0U);
    CHECK(token_info.user_pin_retries_left==0U);
    CHECK(token_info.so_pin_retries_left==3U);
    CHECK(hhsm_session_login(user_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_ERR_PIN_LOCKED);
    env.stats.now_ms.store(1299U);
    CHECK(hhsm_session_login(user_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_ERR_PIN_LOCKED);
    env.stats.now_ms.store(1300U);
    CHECK(hhsm_session_login(user_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    CHECK(hhsm_token_get_info(provider,0U,&token_info)==HHSM_OK);
    CHECK((token_info.flags&HHSM_TOKEN_FLAG_USER_PIN_LOCKED)==0U);
    CHECK(token_info.user_pin_retries_left==3U);
    CHECK(hhsm_session_logout(user_session)==HHSM_OK);

    /* 再次锁定后由SO解除锁定。 */
    env.stats.now_ms.store(1300U);
    CHECK(hhsm_session_login(user_session,HHSM_ROLE_USER,wrong_pin,sizeof(wrong_pin))==HHSM_ERR_PIN_INCORRECT);
    env.stats.now_ms.store(1400U);
    CHECK(hhsm_session_login(user_session,HHSM_ROLE_USER,wrong_pin,sizeof(wrong_pin))==HHSM_ERR_PIN_INCORRECT);
    env.stats.now_ms.store(1600U);
    CHECK(hhsm_session_login(user_session,HHSM_ROLE_USER,wrong_pin,sizeof(wrong_pin))==HHSM_ERR_PIN_LOCKED);
    CHECK(hhsm_token_get_info(provider,0U,&token_info)==HHSM_OK);
    CHECK((token_info.flags&HHSM_TOKEN_FLAG_USER_PIN_LOCKED)!=0U);
    env.stats.now_ms.store(1700U);
    CHECK(hhsm_user_pin_unblock(so_session)==HHSM_OK);
    CHECK(hhsm_token_get_info(provider,0U,&token_info)==HHSM_OK);
    CHECK((token_info.flags&HHSM_TOKEN_FLAG_USER_PIN_LOCKED)==0U);
    CHECK(token_info.user_pin_retries_left==3U);
    CHECK(hhsm_session_login(user_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    CHECK(hhsm_session_logout(user_session)==HHSM_OK);
    CHECK(hhsm_session_close(user_session)==HHSM_OK);

    /* SO PIN同样有失败计数/锁定，时间到期后可恢复。 */
    CHECK(hhsm_session_logout(so_session)==HHSM_OK);
    env.stats.now_ms.store(2000U);
    CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,wrong_pin,sizeof(wrong_pin))==HHSM_ERR_PIN_INCORRECT);
    env.stats.now_ms.store(2100U);
    CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,wrong_pin,sizeof(wrong_pin))==HHSM_ERR_PIN_INCORRECT);
    env.stats.now_ms.store(2300U);
    CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,wrong_pin,sizeof(wrong_pin))==HHSM_ERR_PIN_LOCKED);
    CHECK(hhsm_token_get_info(provider,0U,&token_info)==HHSM_OK);
    CHECK((token_info.flags&HHSM_TOKEN_FLAG_SO_PIN_LOCKED)!=0U);
    CHECK(token_info.so_pin_retries_left==0U);
    CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_ERR_PIN_LOCKED);
    env.stats.now_ms.store(3299U);
    CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_ERR_PIN_LOCKED);
    env.stats.now_ms.store(3300U);
    CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_session_close(so_session)==HHSM_OK);

    CHECK(soft_audit_has(&env.audit,HHSM_AUDIT_EVENT_AUTH_FAILURE,HHSM_ERR_PIN_LOCKED));
    CHECK(soft_audit_has(&env.audit,HHSM_AUDIT_EVENT_USER_PIN_UNBLOCK,HHSM_OK));
    CHECK(soft_env_destroy(&env,true));
    return true;
}

static bool test_soft_session_timeout_and_reset()
{
    hhsm_soft_config_t config;
    hhsm_soft_config_init(&config);
    config.slot_count=2U;
    config.max_sessions=2U;
    config.pin_min_length=4U;
    config.pin_max_length=16U;
    config.pin_max_tries=5U;
    config.pin_failure_delay_ms=0U;
    config.session_timeout_ms=1000U;

    SoftEnv env;
    CHECK(soft_env_init(&env,&config));
    hhsm_provider_t *provider=env.provider;
    env.stats.now_ms.store(0U);

    const uint8_t so_pin[]={'1','2','3','4'};
    CHECK(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"Slot0")==HHSM_OK);
    CHECK(hhsm_token_init(provider,1U,so_pin,sizeof(so_pin),"Slot1")==HHSM_OK);

    hhsm_session_t *s1=NULL;
    hhsm_session_t *s2=NULL;
    hhsm_session_t *s3=NULL;
    CHECK(soft_open_session(provider,0U,HHSM_SESSION_FLAG_READ_WRITE,&s1));
    CHECK(soft_open_session(provider,0U,HHSM_SESSION_FLAG_READ_WRITE,&s2));
    hhsm_session_open_params_t params;
    hhsm_session_open_params_init(&params);
    params.slot_id=0U;
    params.flags=HHSM_SESSION_FLAG_READ_WRITE;
    CHECK(hhsm_session_open(provider,&params,&s3)==HHSM_ERR_SESSION_LIMIT);
    CHECK(s3==NULL);
    CHECK(hhsm_session_close(s2)==HHSM_OK);
    CHECK(soft_open_session(provider,1U,HHSM_SESSION_FLAG_READ_WRITE,&s3));

    CHECK(hhsm_session_login(s1,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    env.stats.now_ms.store(500U);
    hhsm_session_info_t info;
    CHECK(hhsm_session_get_info(s1,&info)==HHSM_OK);
    CHECK((info.state==HHSM_SESSION_STATE_LOGGED_IN) && (info.role==HHSM_ROLE_SO));
    env.stats.now_ms.store(1400U);
    CHECK(hhsm_session_get_info(s1,&info)==HHSM_OK);
    CHECK(info.state==HHSM_SESSION_STATE_LOGGED_IN);
    env.stats.now_ms.store(2400U);
    CHECK(hhsm_session_get_info(s1,&info)==HHSM_OK);
    CHECK((info.state==HHSM_SESSION_STATE_EXPIRED) && (info.role==HHSM_ROLE_PUBLIC));
    CHECK(hhsm_session_check_permission(s1,HHSM_PERM_TOKEN_UNINIT)==HHSM_ERR_SESSION_EXPIRED);
    CHECK(hhsm_session_login(s1,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_ERR_SESSION_EXPIRED);
    CHECK(hhsm_session_logout(s1)==HHSM_ERR_SESSION_EXPIRED);
    CHECK(hhsm_session_close(s1)==HHSM_OK);
    CHECK(soft_audit_has(&env.audit,HHSM_AUDIT_EVENT_SESSION_EXPIRED,HHSM_ERR_SESSION_EXPIRED));

    /* 另一会话与令牌重置/失效。 */
    CHECK(hhsm_session_close(s3)==HHSM_OK);
    CHECK(soft_open_session(provider,1U,HHSM_SESSION_FLAG_READ_WRITE,&s3));
    CHECK(hhsm_session_login(s3,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    hhsm_session_t *s4=NULL;
    CHECK(soft_open_session(provider,1U,HHSM_SESSION_FLAG_READ_WRITE,&s4));
    CHECK(hhsm_token_factory_reset(s3)==HHSM_OK);
    hhsm_token_info_t token_info;
    CHECK(hhsm_token_get_info(provider,1U,&token_info)==HHSM_ERR_TOKEN_NOT_INITIALIZED);
    hhsm_slot_info_t slot_info;
    CHECK(hhsm_slot_get_info(provider,1U,&slot_info)==HHSM_OK);
    CHECK((slot_info.flags&HHSM_SLOT_FLAG_TOKEN_PRESENT)==0U);
    CHECK(hhsm_session_get_info(s4,&info)==HHSM_ERR_SESSION_CLOSED);
    CHECK(hhsm_session_login(s4,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_ERR_SESSION_CLOSED);
    CHECK(hhsm_session_close(s3)==HHSM_OK);

    const uint8_t new_so_pin[]={'a','b','c','d'};
    CHECK(hhsm_token_init(provider,1U,new_so_pin,sizeof(new_so_pin),"Slot1b")==HHSM_OK);
    hhsm_session_t *s5=NULL;
    CHECK(soft_open_session(provider,1U,HHSM_SESSION_FLAG_READ_WRITE,&s5));
    CHECK(hhsm_session_login(s5,HHSM_ROLE_SO,new_so_pin,sizeof(new_so_pin))==HHSM_OK);
    /* 旧会话句柄保留未关闭状态，令牌重建/会话槽复用后也必须因会话ID不匹配而失效。 */
    CHECK(hhsm_session_login(s4,HHSM_ROLE_SO,new_so_pin,sizeof(new_so_pin))==HHSM_ERR_SESSION_CLOSED);
    CHECK(hhsm_session_get_info(s4,&info)==HHSM_ERR_SESSION_CLOSED);
    CHECK(hhsm_session_close(s4)==HHSM_OK);
    CHECK(hhsm_session_get_info(s5,&info)==HHSM_OK);
    CHECK((info.state==HHSM_SESSION_STATE_LOGGED_IN) && (info.role==HHSM_ROLE_SO));
    CHECK(hhsm_user_pin_set(s5,new_so_pin,sizeof(new_so_pin))==HHSM_OK);
    CHECK(hhsm_session_logout(s5)==HHSM_OK);
    CHECK(hhsm_session_login(s5,HHSM_ROLE_SO,new_so_pin,sizeof(new_so_pin))==HHSM_OK);
    /* 工厂重置后用户PIN未初始化。 */
    CHECK(hhsm_token_factory_reset(s5)==HHSM_OK);
    CHECK(hhsm_token_init(provider,1U,new_so_pin,sizeof(new_so_pin),"Slot1c")==HHSM_OK);
    CHECK(hhsm_session_close(s5)==HHSM_OK);
    hhsm_session_t *s6=NULL;
    CHECK(soft_open_session(provider,1U,HHSM_SESSION_FLAG_READ_WRITE,&s6));
    CHECK(hhsm_session_login(s6,HHSM_ROLE_USER,new_so_pin,sizeof(new_so_pin))==HHSM_ERR_PIN_NOT_INITIALIZED);
    CHECK(hhsm_session_login(s6,HHSM_ROLE_SO,new_so_pin,sizeof(new_so_pin))==HHSM_OK);
    CHECK(hhsm_session_logout(s6)==HHSM_OK);
    CHECK(hhsm_session_close(s6)==HHSM_OK);

    /* 令牌注销。 */
    hhsm_session_t *s7=NULL;
    CHECK(soft_open_session(provider,0U,HHSM_SESSION_FLAG_READ_WRITE,&s7));
    CHECK(hhsm_session_login(s7,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_token_uninit(s7)==HHSM_OK);
    CHECK(hhsm_token_get_info(provider,0U,&token_info)==HHSM_ERR_TOKEN_NOT_INITIALIZED);
    CHECK(hhsm_session_close(s7)==HHSM_OK);
    CHECK(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"Slot0b")==HHSM_OK);

    CHECK(soft_audit_has(&env.audit,HHSM_AUDIT_EVENT_TOKEN_FACTORY_RESET,HHSM_OK));
    CHECK(soft_audit_has(&env.audit,HHSM_AUDIT_EVENT_TOKEN_UNINIT,HHSM_OK));
    CHECK(soft_env_destroy(&env,true));
    return true;
}

static bool test_soft_factory_reset_audit_zeroization()
{
    hhsm_soft_config_t config;
    hhsm_soft_config_init(&config);
    config.slot_count=1U;
    config.max_sessions=4U;
    config.pin_min_length=4U;
    config.pin_max_length=32U;
    config.pin_max_tries=3U;
    config.pin_failure_delay_ms=0U;
    config.session_timeout_ms=100000U;

    SoftEnv env;
    CHECK(soft_env_init(&env,&config));
    hhsm_provider_t *provider=env.provider;
    const uint8_t so_pin[]={'S','o','S','e','c','r','e','t','1'};
    const uint8_t user_pin[]={'U','s','e','r','S','e','c','r','e','t','2'};
    const uint8_t wrong_pin[]={'0','0','0','0'};
    CHECK(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"ResetTokLabel")==HHSM_OK);
    hhsm_session_t *so_session=NULL;
    CHECK(soft_open_session(provider,0U,HHSM_SESSION_FLAG_READ_WRITE,&so_session));
    CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_user_pin_set(so_session,user_pin,sizeof(user_pin))==HHSM_OK);
    /* 明文PIN不得出现在HSM任何堆分配中。 */
    CHECK(!soft_scan_live_for(&env.allocator,so_pin,sizeof(so_pin)));
    CHECK(!soft_scan_live_for(&env.allocator,user_pin,sizeof(user_pin)));

    hhsm_session_t *ro_session=NULL;
    CHECK(soft_open_session(provider,0U,0U,&ro_session));
    CHECK(hhsm_session_login(ro_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_token_factory_reset(ro_session)==HHSM_ERR_READ_ONLY);
    CHECK(soft_audit_has(&env.audit,HHSM_AUDIT_EVENT_ACCESS_DENIED,HHSM_ERR_READ_ONLY));
    CHECK(hhsm_session_close(ro_session)==HHSM_OK);

    hhsm_session_t *user_session=NULL;
    CHECK(soft_open_session(provider,0U,HHSM_SESSION_FLAG_READ_WRITE,&user_session));
    CHECK(hhsm_session_login(user_session,HHSM_ROLE_USER,wrong_pin,sizeof(wrong_pin))==HHSM_ERR_PIN_INCORRECT);
    CHECK(soft_audit_has(&env.audit,HHSM_AUDIT_EVENT_AUTH_FAILURE,HHSM_ERR_PIN_INCORRECT));
    CHECK(hhsm_session_close(user_session)==HHSM_OK);

    CHECK(hhsm_token_factory_reset(so_session)==HHSM_OK);
    CHECK(soft_audit_has(&env.audit,HHSM_AUDIT_EVENT_TOKEN_FACTORY_RESET,HHSM_OK));
    hhsm_token_info_t token_info;
    CHECK(hhsm_token_get_info(provider,0U,&token_info)==HHSM_ERR_TOKEN_NOT_INITIALIZED);
    CHECK(!soft_scan_live_for(&env.allocator,(const uint8_t *)"ResetTokLabel",14U));
    CHECK(hhsm_session_close(so_session)==HHSM_OK);

    const uint8_t new_so_pin[]={'N','e','w','S','o','P','i','n','3'};
    CHECK(hhsm_token_init(provider,0U,new_so_pin,sizeof(new_so_pin),"ResetTokLabel2")==HHSM_OK);
    hhsm_session_t *new_session=NULL;
    CHECK(soft_open_session(provider,0U,HHSM_SESSION_FLAG_READ_WRITE,&new_session));
    CHECK(hhsm_session_login(new_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_ERR_PIN_INCORRECT);
    CHECK(hhsm_session_login(new_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_ERR_PIN_NOT_INITIALIZED);
    CHECK(hhsm_session_login(new_session,HHSM_ROLE_SO,new_so_pin,sizeof(new_so_pin))==HHSM_OK);
    CHECK(hhsm_session_close(new_session)==HHSM_OK);

    CHECK(soft_audit_has(&env.audit,HHSM_AUDIT_EVENT_TOKEN_INIT,HHSM_OK));
    CHECK(soft_audit_has(&env.audit,HHSM_AUDIT_EVENT_SESSION_OPEN,HHSM_OK));
    CHECK(soft_audit_has(&env.audit,HHSM_AUDIT_EVENT_SESSION_LOGIN,HHSM_OK));
    CHECK(soft_audit_has(&env.audit,HHSM_AUDIT_EVENT_USER_PIN_SET,HHSM_OK));
    CHECK(soft_env_destroy(&env,true));
    return true;
}

static bool test_soft_concurrency()
{
    hhsm_soft_config_t config;
    hhsm_soft_config_init(&config);
    config.slot_count=2U;
    config.max_sessions=8U;
    config.pin_min_length=4U;
    config.pin_max_length=16U;
    config.pin_max_tries=50U;
    config.pin_lockout_ms=1000U;
    config.pin_failure_delay_ms=0U;
    config.session_timeout_ms=100000U;

    SoftEnv env;
    CHECK(soft_env_init(&env,&config));
    hhsm_provider_t *provider=env.provider;
    const uint8_t so_pin[]={'1','2','3','4'};
    const uint8_t user_pin[]={'u','s','e','r'};
    for(hhsm_slot_id_t slot=0U;slot<2U;slot++)
    {
        CHECK(hhsm_token_init(provider,slot,so_pin,sizeof(so_pin),"ConcurrentTok")==HHSM_OK);
        hhsm_session_t *session=NULL;
        CHECK(soft_open_session(provider,slot,HHSM_SESSION_FLAG_READ_WRITE,&session));
        CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
        CHECK(hhsm_user_pin_set(session,user_pin,sizeof(user_pin))==HHSM_OK);
        CHECK(hhsm_session_close(session)==HHSM_OK);
    }

    const int thread_count=8;
    const int iterations=3;
    std::atomic<int> failures{0};
    std::vector<std::thread> threads;
    for(int t=0;t<thread_count;t++)
    {
        threads.emplace_back([provider,user_pin,&failures,t,iterations]()
        {
            hhsm_slot_id_t slot=(hhsm_slot_id_t)(t%2);
            for(int i=0;i<iterations;i++)
            {
                hhsm_session_t *session=NULL;
                if(!soft_open_session(provider,slot,HHSM_SESSION_FLAG_READ_WRITE,&session))
                {
                    failures.fetch_add(1);
                    continue;
                }
                if(hhsm_session_login(session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))!=HHSM_OK)
                {
                    failures.fetch_add(1);
                    hhsm_session_close(session);
                    continue;
                }
                if(hhsm_session_check_permission(session,HHSM_PERM_OBJECT_WRITE)!=HHSM_OK)
                {
                    failures.fetch_add(1);
                }
                hhsm_session_info_t info;
                if((hhsm_session_get_info(session,&info)!=HHSM_OK)
                        || (info.slot_id!=slot)
                        || (info.state!=HHSM_SESSION_STATE_LOGGED_IN))
                {
                    failures.fetch_add(1);
                }
                if(hhsm_session_logout(session)!=HHSM_OK)
                {
                    failures.fetch_add(1);
                }
                if(hhsm_session_close(session)!=HHSM_OK)
                {
                    failures.fetch_add(1);
                }
            }
        });
    }
    for(size_t i=0;i<threads.size();i++)
    {
        threads[i].join();
    }
    CHECK(failures.load()==0);
    CHECK(env.stats.locks.load()==env.stats.unlocks.load());
    CHECK(env.stats.nested_locks.load()==0);
    CHECK(env.stats.callbacks_under_lock.load()==0);
    CHECK(env.stats.audits.load()>0);
    for(hhsm_slot_id_t slot=0U;slot<2U;slot++)
    {
        hhsm_token_info_t token_info;
        CHECK(hhsm_token_get_info(provider,slot,&token_info)==HHSM_OK);
        CHECK((token_info.flags&HHSM_TOKEN_FLAG_USER_PIN_LOCKED)==0U);
        CHECK(token_info.user_pin_retries_left==50U);
    }
    CHECK(soft_env_destroy(&env,true));
    return true;
}

static bool test_soft_default_callbacks()
{
    hhsm_context_t *context=NULL;
    if(hhsm_context_create(NULL,&context)!=HHSM_OK)
    {
        return false;
    }
    hhsm_soft_config_t config;
    hhsm_soft_config_init(&config);
    hhsm_provider_t *provider=NULL;
    if(hhsm_soft_provider_create(context,&config,&provider)!=HHSM_OK)
    {
        hhsm_context_destroy(context);
        return false;
    }
    const uint8_t pin[]={'1','2','3','4'};
    bool ok=true;
    ok=ok && (hhsm_token_init(provider,0U,pin,sizeof(pin),"DefaultTok")==HHSM_OK);
    hhsm_session_t *session=NULL;
    ok=ok && soft_open_session(provider,0U,HHSM_SESSION_FLAG_READ_WRITE,&session);
    if(session!=NULL)
    {
        ok=ok && (hhsm_session_login(session,HHSM_ROLE_SO,pin,sizeof(pin))==HHSM_OK);
        ok=ok && (hhsm_session_check_permission(session,HHSM_PERM_TOKEN_UNINIT)==HHSM_OK);
        ok=ok && (hhsm_session_close(session)==HHSM_OK);
    }
    ok=ok && (hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    hhsm_context_destroy(context);
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(test_soft_token_pin_roles()&&ok);
    ok=(test_soft_lockout_delay_unblock()&&ok);
    ok=(test_soft_session_timeout_and_reset()&&ok);
    ok=(test_soft_factory_reset_audit_zeroization()&&ok);
    ok=(test_soft_concurrency()&&ok);
    ok=(test_soft_default_callbacks()&&ok);
    printf("hhsm_soft_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
