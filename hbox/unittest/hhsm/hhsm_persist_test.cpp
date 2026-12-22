/*
 * hbox 单元测试
 * HSM加密持久化、密钥包装策略联动、备份恢复/迁移/防回滚、原子状态更新。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <mutex>
#include <vector>

#include "hbox.h"

#define CHECK(cond) \
    do \
    { \
        if(!(cond)) \
        { \
            fprintf(stderr,"hhsm_persist_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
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
    std::atomic<long> nonzero_frees{0};
    std::atomic<uint64_t> now_ms{0};
};

static thread_local int persist_test_lock_depth=0;

static void persist_lock_callback(void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    if(persist_test_lock_depth!=0)
    {
        stats->nested_locks.fetch_add(1,std::memory_order_relaxed);
    }
    stats->mutex.lock();
    persist_test_lock_depth++;
    stats->locks.fetch_add(1,std::memory_order_relaxed);
}

static void persist_unlock_callback(void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    if(persist_test_lock_depth!=1)
    {
        stats->nested_locks.fetch_add(1,std::memory_order_relaxed);
    }
    if(persist_test_lock_depth>0)
    {
        persist_test_lock_depth--;
    }
    stats->unlocks.fetch_add(1,std::memory_order_relaxed);
    stats->mutex.unlock();
}

static void persist_check_not_locked(CallbackStats *stats)
{
    if(persist_test_lock_depth!=0)
    {
        stats->callbacks_under_lock.fetch_add(1,std::memory_order_relaxed);
    }
}

struct TrackAlloc
{
    CallbackStats *stats;
    std::mutex mutex;
    std::vector<std::pair<void *,size_t>> live;
};

static void *persist_alloc_callback(size_t size,void *usr)
{
    TrackAlloc *allocator=(TrackAlloc *)usr;
    persist_check_not_locked(allocator->stats);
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

static void persist_free_callback(void *ptr,void *usr)
{
    TrackAlloc *allocator=(TrackAlloc *)usr;
    persist_check_not_locked(allocator->stats);
    if(ptr!=NULL)
    {
        std::lock_guard<std::mutex> guard(allocator->mutex);
        for(size_t i=0;i<allocator->live.size();i++)
        {
            if(allocator->live[i].first==ptr)
            {
                const volatile uint8_t *bytes=(const volatile uint8_t *)ptr;
                for(size_t j=0;j<allocator->live[i].second;j++)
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

static uint64_t persist_time_callback(void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    persist_check_not_locked(stats);
    return stats->now_ms.load(std::memory_order_relaxed);
}

static void persist_sleep_callback(uint64_t ms,void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    persist_check_not_locked(stats);
    stats->now_ms.fetch_add(ms,std::memory_order_relaxed);
}

struct FaultStore
{
    hhsm_store_ops_t base_ops;
    void *base_usr;
    CallbackStats *stats;
    std::atomic<int> fail_store{0};
    std::atomic<int> fail_load{0};
    std::atomic<int> store_calls{0};
    std::atomic<int> load_calls{0};
    std::atomic<int> save_after_write{0};
};

static hhsm_error_t fault_store_load(void *usr,const char *key,uint8_t *data,size_t *length,uint64_t *generation)
{
    FaultStore *store=(FaultStore *)usr;
    persist_check_not_locked(store->stats);
    store->load_calls.fetch_add(1,std::memory_order_relaxed);
    if(store->fail_load.load(std::memory_order_relaxed)!=0)
    {
        return HHSM_ERR_STORAGE;
    }
    return store->base_ops.load(store->base_usr,key,data,length,generation);
}

static hhsm_error_t fault_store_store(void *usr,const char *key,const uint8_t *data,size_t length,
                                      uint64_t expected_generation,uint64_t new_generation)
{
    FaultStore *store=(FaultStore *)usr;
    persist_check_not_locked(store->stats);
    store->store_calls.fetch_add(1,std::memory_order_relaxed);
    if(store->fail_store.load(std::memory_order_relaxed)!=0)
    {
        return HHSM_ERR_STORAGE;
    }
    hhsm_error_t err=store->base_ops.store(store->base_usr,key,data,length,expected_generation,new_generation);
    if((err==HHSM_OK) && (store->save_after_write.load(std::memory_order_relaxed)!=0))
    {
        return HHSM_ERR_STORAGE;
    }
    return err;
}

static hhsm_error_t fault_store_remove(void *usr,const char *key,uint64_t expected_generation)
{
    FaultStore *store=(FaultStore *)usr;
    persist_check_not_locked(store->stats);
    return store->base_ops.remove(store->base_usr,key,expected_generation);
}

/* 由于hhsm_memory_store_create的ops/usr分离，使用显式初始化函数。 */
static bool fault_store_create(FaultStore *store,CallbackStats *stats,
                               uint32_t max_entries,uint32_t max_value_bytes)
{
    store->base_ops=hhsm_store_ops_t();
    store->base_usr=NULL;
    store->stats=stats;
    store->fail_store.store(0);
    store->fail_load.store(0);
    store->store_calls.store(0);
    store->load_calls.store(0);
    store->save_after_write.store(0);
    hhsm_memory_store_config_t memory_config;
    hhsm_memory_store_config_init(&memory_config);
    memory_config.max_entries=max_entries;
    memory_config.max_value_bytes=max_value_bytes;
    hhsm_store_ops_t base_ops;
    void *base_usr=NULL;
    if(hhsm_memory_store_create(&memory_config,&base_ops,&base_usr)!=HHSM_OK)
    {
        return false;
    }
    store->base_ops=base_ops;
    store->base_usr=base_usr;
    return true;
}

static void fault_store_destroy(FaultStore *store)
{
    if(store->base_usr!=NULL)
    {
        hhsm_memory_store_destroy(store->base_usr);
        store->base_usr=NULL;
    }
}

static hhsm_store_ops_t fault_store_ops(FaultStore *store)
{
    hhsm_store_ops_t ops;
    hhsm_store_ops_init(&ops);
    ops.load=fault_store_load;
    ops.store=fault_store_store;
    ops.remove=fault_store_remove;
    return ops;
}

struct Env
{
    CallbackStats stats;
    TrackAlloc allocator;
    hhsm_runtime_config_t runtime_config;
    hhsm_context_t *context;
    hhsm_provider_t *provider;
};

static hhsm_error_t env_create_provider(Env *env,const hhsm_soft_config_t *soft_config,hhsm_provider_t **out_provider)
{
    if(out_provider!=NULL)
    {
        *out_provider=NULL;
    }
    memset(&env->runtime_config,0,sizeof(env->runtime_config));
    env->allocator.stats=&env->stats;
    env->context=NULL;
    env->provider=NULL;
    hhsm_runtime_config_init(&env->runtime_config);
    env->runtime_config.lock_usr=&env->stats;
    env->runtime_config.lock=persist_lock_callback;
    env->runtime_config.unlock=persist_unlock_callback;
    env->runtime_config.time_usr=&env->stats;
    env->runtime_config.time_ms=persist_time_callback;
    env->runtime_config.sleep_ms=persist_sleep_callback;
    env->runtime_config.mem_usr=&env->allocator;
    env->runtime_config.alloc=persist_alloc_callback;
    env->runtime_config.free=persist_free_callback;
    hhsm_error_t err=hhsm_context_create(&env->runtime_config,&env->context);
    if(err!=HHSM_OK)
    {
        return err;
    }
    err=hhsm_soft_provider_create(env->context,soft_config,&env->provider);
    if(err!=HHSM_OK)
    {
        hhsm_context_destroy(env->context);
        env->context=NULL;
        return err;
    }
    if(out_provider!=NULL)
    {
        *out_provider=env->provider;
    }
    return HHSM_OK;
}

static bool env_destroy(Env *env)
{
    bool ok=true;
    if((env->provider!=NULL) && (env->context!=NULL))
    {
        hhsm_error_t err=hhsm_context_unregister_provider(env->context,env->provider);
        ok=ok && (err==HHSM_OK);
        env->provider=NULL;
    }
    if(env->context!=NULL)
    {
        hhsm_context_destroy(env->context);
        env->context=NULL;
    }
    ok=ok && (env->stats.locks.load()==env->stats.unlocks.load());
    ok=ok && (env->stats.nested_locks.load()==0);
    ok=ok && (env->stats.callbacks_under_lock.load()==0);
    ok=ok && (env->stats.allocs.load()==env->stats.frees.load());
    ok=ok && (env->stats.nonzero_frees.load()==0);
    return ok;
}

static void build_persist_config(hhsm_soft_config_t *config,FaultStore *store,const char *passphrase,
                                 const char *key_name,uint32_t slots)
{
    hhsm_soft_config_init(config);
    config->slot_count=slots;
    config->max_sessions=8U;
    config->pin_min_length=4U;
    config->pin_max_length=32U;
    config->pin_max_tries=5U;
    config->pin_failure_delay_ms=0U;
    config->session_timeout_ms=100000U;
    memset(config->persistence_passphrase,0,sizeof(config->persistence_passphrase));
    size_t pass_length=strlen(passphrase);
    memcpy(config->persistence_passphrase,passphrase,pass_length);
    config->persistence_passphrase_length=(uint32_t)pass_length;
    config->persistence_kdf_iterations=1000U;
    config->store_ops=fault_store_ops(store);
    config->store_usr=store;
    memset(config->persistence_key,0,sizeof(config->persistence_key));
    size_t key_length=strlen(key_name);
    memcpy(config->persistence_key,key_name,key_length);
}

static bool open_rw_session(hhsm_provider_t *provider,hhsm_slot_id_t slot,hhsm_session_t **session)
{
    hhsm_session_open_params_t params;
    hhsm_session_open_params_init(&params);
    params.slot_id=slot;
    params.flags=HHSM_SESSION_FLAG_READ_WRITE;
    return hhsm_session_open(provider,&params,session)==HHSM_OK;
}

static void set_label(char *label,size_t capacity,const char *text)
{
    memset(label,0,capacity);
    if(text!=NULL)
    {
        size_t length=strlen(text);
        if(length>=capacity)
        {
            length=capacity-1U;
        }
        memcpy(label,text,length);
    }
}

static bool contains_bytes(const uint8_t *haystack,size_t haystack_length,
                           const uint8_t *needle,size_t needle_length)
{
    if((needle_length==0U) || (haystack_length<needle_length))
    {
        return false;
    }
    for(size_t i=0;i+needle_length<=haystack_length;i++)
    {
        if(memcmp(haystack+i,needle,needle_length)==0)
        {
            return true;
        }
    }
    return false;
}

static bool get_store_blob(FaultStore *store,const char *key,std::vector<uint8_t> *out_blob,uint64_t *out_generation)
{
    size_t length=0U;
    uint64_t generation=0U;
    if(store->base_ops.load(store->base_usr,key,NULL,&length,&generation)!=HHSM_OK)
    {
        return false;
    }
    if(length==0U)
    {
        return false;
    }
    std::vector<uint8_t> blob(length,0U);
    size_t read_length=length;
    if(store->base_ops.load(store->base_usr,key,blob.data(),&read_length,&generation)!=HHSM_OK)
    {
        return false;
    }
    blob.resize(read_length);
    *out_blob=blob;
    if(out_generation!=NULL)
    {
        *out_generation=generation;
    }
    return true;
}

static bool seed_store_blob(FaultStore *store,const char *key,const std::vector<uint8_t> &blob,uint64_t generation)
{
    return store->base_ops.store(store->base_usr,key,blob.data(),blob.size(),0U,generation)==HHSM_OK;
}

static bool test_persistence_roundtrip_and_failures()
{
    CallbackStats stats;
    FaultStore store;
    CHECK(fault_store_create(&store,&stats,16U,HHSM_MEMORY_STORE_MAX_VALUE_BYTES));

    hhsm_soft_config_t config;
    build_persist_config(&config,&store,"persist-passphrase-1","persist-key",2U);
    Env env1;
    CHECK(env_create_provider(&env1,&config,NULL)==HHSM_OK);
    hhsm_provider_t *provider=env1.provider;

    const uint8_t so_pin[]={'S','O','P','I','N','1'};
    const uint8_t user_pin[]={'U','S','E','R','P','I','N','1'};
    CHECK(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"PersistTok")==HHSM_OK);
    std::vector<uint8_t> blob_after_init;
    uint64_t store_generation=0U;
    CHECK(get_store_blob(&store,"persist-key.slot0",&blob_after_init,&store_generation));
    CHECK(store_generation>=1U);

    hhsm_session_t *session=NULL;
    CHECK(open_rw_session(provider,0U,&session));
    CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_user_pin_set(session,user_pin,sizeof(user_pin))==HHSM_OK);
    CHECK(hhsm_session_logout(session)==HHSM_OK);
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);

    const uint8_t data_secret[20]={'S','E','C','R','E','T','-','D','A','T','A','-','P','E','R','S','I','S','T','1'};
    hhsm_object_template_t data_tmpl;
    hhsm_object_template_init(&data_tmpl);
    data_tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    set_label(data_tmpl.label,sizeof(data_tmpl.label),"PersistData");
    data_tmpl.material=data_secret;
    data_tmpl.material_length=sizeof(data_secret);
    hhsm_object_t *data_object=NULL;
    CHECK(hhsm_object_create(session,&data_tmpl,&data_object)==HHSM_OK);
    hhsm_object_attributes_t data_attrs;
    CHECK(hhsm_object_get_attributes(data_object,&data_attrs)==HHSM_OK);
    hhsm_object_id_t data_id=data_attrs.object_id;

    const uint8_t private_secret[32]={
        0x91,0x82,0x73,0x64,0x55,0x46,0x37,0x28,0x19,0x0A,0xFB,0xEC,0xDD,0xCE,0xBF,0xA0,
        0x01,0x12,0x23,0x34,0x45,0x56,0x67,0x78,0x89,0x9A,0xAB,0xBC,0xCD,0xDE,0xEF,0xF0
    };
    hhsm_object_template_t private_tmpl;
    hhsm_object_template_init(&private_tmpl);
    private_tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    private_tmpl.algorithm=HHSM_MECH_ECDSA;
    private_tmpl.usage=HHSM_OBJECT_USAGE_SIGN;
    private_tmpl.allowed_mechanisms[0]=HHSM_MECH_ECDSA;
    private_tmpl.allowed_mechanism_count=1U;
    private_tmpl.flags=HHSM_OBJECT_FLAG_EXTRACTABLE;
    set_label(private_tmpl.label,sizeof(private_tmpl.label),"PersistPriv");
    private_tmpl.material=private_secret;
    private_tmpl.material_length=sizeof(private_secret);
    hhsm_object_t *private_object=NULL;
    CHECK(hhsm_object_import(session,&private_tmpl,&private_object)==HHSM_OK);
    hhsm_object_attributes_t private_attrs;
    CHECK(hhsm_object_get_attributes(private_object,&private_attrs)==HHSM_OK);
    hhsm_object_id_t private_id=private_attrs.object_id;

    const uint8_t wrap_secret[32]={
        0xC0,0xC1,0xC2,0xC3,0xC4,0xC5,0xC6,0xC7,0xC8,0xC9,0xCA,0xCB,0xCC,0xCD,0xCE,0xCF,
        0xD0,0xD1,0xD2,0xD3,0xD4,0xD5,0xD6,0xD7,0xD8,0xD9,0xDA,0xDB,0xDC,0xDD,0xDE,0xDF
    };
    hhsm_object_template_t wrap_tmpl;
    hhsm_object_template_init(&wrap_tmpl);
    wrap_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    wrap_tmpl.algorithm=HHSM_MECH_AES_GCM;
    wrap_tmpl.usage=HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP;
    wrap_tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_KEY_WRAP;
    wrap_tmpl.allowed_mechanism_count=1U;
    set_label(wrap_tmpl.label,sizeof(wrap_tmpl.label),"PersistWrap");
    wrap_tmpl.material=wrap_secret;
    wrap_tmpl.material_length=sizeof(wrap_secret);
    hhsm_object_t *wrap_object=NULL;
    CHECK(hhsm_object_import(session,&wrap_tmpl,&wrap_object)==HHSM_OK);

    hhsm_atomic_state_t *atomic_state=NULL;
    CHECK(hhsm_atomic_state_open(data_object,&atomic_state)==HHSM_OK);
    const uint8_t state_v1[]={'s','t','a','t','e','-','v','1'};
    uint64_t new_generation=0U;
    CHECK(hhsm_atomic_state_compare_and_swap(atomic_state,0U,state_v1,sizeof(state_v1),&new_generation)==HHSM_OK);
    CHECK(new_generation==1U);
    CHECK(hhsm_atomic_state_close(atomic_state)==HHSM_OK);

    std::vector<uint8_t> persisted_blob;
    uint64_t persisted_generation=0U;
    CHECK(get_store_blob(&store,"persist-key.slot0",&persisted_blob,&persisted_generation));
    CHECK(persisted_generation>store_generation);
    CHECK(!contains_bytes(persisted_blob.data(),persisted_blob.size(),private_secret,sizeof(private_secret)));
    CHECK(!contains_bytes(persisted_blob.data(),persisted_blob.size(),wrap_secret,sizeof(wrap_secret)));
    CHECK(!contains_bytes(persisted_blob.data(),persisted_blob.size(),data_secret,sizeof(data_secret)));
    CHECK(!contains_bytes(persisted_blob.data(),persisted_blob.size(),
                          (const uint8_t *)"PersistData",strlen("PersistData")));

    CHECK(hhsm_object_close(data_object)==HHSM_OK);
    CHECK(hhsm_object_close(private_object)==HHSM_OK);
    CHECK(hhsm_object_close(wrap_object)==HHSM_OK);
    CHECK(hhsm_session_close(session)==HHSM_OK);
    CHECK(env_destroy(&env1));

    /* 使用相同口令与存储重新创建provider应加载令牌与对象。 */
    Env env2;
    CHECK(env_create_provider(&env2,&config,NULL)==HHSM_OK);
    provider=env2.provider;
    hhsm_token_info_t token_info;
    CHECK(hhsm_token_get_info(provider,0U,&token_info)==HHSM_OK);
    CHECK(strcmp(token_info.label,"PersistTok")==0);
    CHECK(hhsm_token_get_info(provider,1U,&token_info)==HHSM_ERR_TOKEN_NOT_INITIALIZED);
    CHECK(open_rw_session(provider,0U,&session));
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    hhsm_object_t *reloaded_data=NULL;
    hhsm_object_t *reloaded_private=NULL;
    hhsm_object_t *reloaded_wrap=NULL;
    CHECK(hhsm_object_open(session,data_id,&reloaded_data)==HHSM_OK);
    CHECK(hhsm_object_open(session,private_id,&reloaded_private)==HHSM_OK);
    hhsm_object_find_params_t find_filter;
    hhsm_object_find_params_init(&find_filter);
    find_filter.match_flags=HHSM_OBJECT_FIND_MATCH_LABEL;
    set_label(find_filter.label,sizeof(find_filter.label),"PersistWrap");
    hhsm_object_id_t found_ids[4];
    size_t found_count=4U;
    CHECK(hhsm_object_find(session,&find_filter,found_ids,&found_count)==HHSM_OK);
    CHECK((found_count==1U));
    CHECK(hhsm_object_open(session,found_ids[0],&reloaded_wrap)==HHSM_OK);
    size_t export_length=0U;
    CHECK(hhsm_object_export(reloaded_data,NULL,0U,&export_length)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(export_length==sizeof(data_secret));
    uint8_t exported[64];
    CHECK(hhsm_object_export(reloaded_data,exported,sizeof(exported),&export_length)==HHSM_OK);
    CHECK(memcmp(exported,data_secret,export_length)==0);
    hhsm_object_attributes_t reloaded_attrs;
    CHECK(hhsm_object_get_attributes(reloaded_private,&reloaded_attrs)==HHSM_OK);
    CHECK(reloaded_attrs.material_length==sizeof(private_secret));
    CHECK((reloaded_attrs.flags&HHSM_OBJECT_FLAG_EXTRACTABLE)!=0U);
    CHECK((reloaded_attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
    uint8_t wrapped[1024];
    size_t wrapped_length=0U;
    CHECK(hhsm_object_wrap_key(reloaded_wrap,reloaded_private,wrapped,sizeof(wrapped),&wrapped_length)==HHSM_OK);
    hhsm_object_template_t unwrap_tmpl;
    hhsm_object_template_init(&unwrap_tmpl);
    unwrap_tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    set_label(unwrap_tmpl.label,sizeof(unwrap_tmpl.label),"ReloadUnwrapped");
    hhsm_object_t *unwrapped=NULL;
    CHECK(hhsm_object_unwrap_key(reloaded_wrap,&unwrap_tmpl,wrapped,wrapped_length,&unwrapped)==HHSM_OK);
    CHECK(hhsm_object_close(unwrapped)==HHSM_OK);

    CHECK(hhsm_atomic_state_open(reloaded_data,&atomic_state)==HHSM_OK);
    uint64_t state_generation=0U;
    size_t state_length=0U;
    CHECK(hhsm_atomic_state_read(atomic_state,NULL,&state_length,&state_generation)==HHSM_OK);
    CHECK((state_generation==1U) && (state_length==sizeof(state_v1)));
    uint8_t state_buffer[64];
    state_length=sizeof(state_buffer);
    CHECK(hhsm_atomic_state_read(atomic_state,state_buffer,&state_length,&state_generation)==HHSM_OK);
    CHECK(memcmp(state_buffer,state_v1,sizeof(state_v1))==0);
    const uint8_t state_v2[]={'s','t','a','t','e','-','v','2','!'};
    CHECK(hhsm_atomic_state_compare_and_swap(atomic_state,0U,state_v2,sizeof(state_v2),&new_generation)==HHSM_ERR_CONFLICT);
    CHECK(hhsm_atomic_state_compare_and_swap(atomic_state,1U,state_v2,sizeof(state_v2),&new_generation)==HHSM_OK);
    CHECK(new_generation==2U);
    CHECK(hhsm_atomic_state_close(atomic_state)==HHSM_OK);

    /* 原子状态持久化写失败时内存与存储均失败关闭。 */
    std::vector<uint8_t> before_failure_blob;
    uint64_t before_failure_generation=0U;
    CHECK(get_store_blob(&store,"persist-key.slot0",&before_failure_blob,&before_failure_generation));
    CHECK(hhsm_atomic_state_open(reloaded_data,&atomic_state)==HHSM_OK);
    store.fail_store.store(1,std::memory_order_relaxed);
    const uint8_t state_v3[]={'s','t','a','t','e','-','v','3'};
    CHECK(hhsm_atomic_state_compare_and_swap(atomic_state,2U,state_v3,sizeof(state_v3),&new_generation)==HHSM_ERR_STORAGE);
    state_length=sizeof(state_buffer);
    CHECK(hhsm_atomic_state_read(atomic_state,state_buffer,&state_length,&state_generation)==HHSM_OK);
    CHECK((state_generation==2U) && (state_length==sizeof(state_v2)));
    CHECK(memcmp(state_buffer,state_v2,sizeof(state_v2))==0);
    store.fail_store.store(0,std::memory_order_relaxed);
    CHECK(hhsm_atomic_state_compare_and_swap(atomic_state,2U,state_v3,sizeof(state_v3),&new_generation)==HHSM_OK);
    CHECK(new_generation==3U);
    CHECK(hhsm_atomic_state_close(atomic_state)==HHSM_OK);

    /* 持久化写失败：对象创建回滚，存储内容不变。 */
    std::vector<uint8_t> before_create_blob;
    uint64_t before_create_generation=0U;
    CHECK(get_store_blob(&store,"persist-key.slot0",&before_create_blob,&before_create_generation));
    hhsm_object_template_t fail_tmpl=data_tmpl;
    memset(fail_tmpl.label,0,sizeof(fail_tmpl.label));
    set_label(fail_tmpl.label,sizeof(fail_tmpl.label),"FailCreate");
    store.fail_store.store(1,std::memory_order_relaxed);
    hhsm_object_t *failed_object=NULL;
    CHECK(hhsm_object_create(session,&fail_tmpl,&failed_object)==HHSM_ERR_STORAGE);
    CHECK(failed_object==NULL);
    store.fail_store.store(0,std::memory_order_relaxed);
    size_t count=0U;
    CHECK(hhsm_object_enumerate(session,HHSM_OBJECT_CLASS_DATA,NULL,&count)==HHSM_OK);
    CHECK(count==1U);
    std::vector<uint8_t> after_failed_create_blob;
    uint64_t after_failed_create_generation=0U;
    CHECK(get_store_blob(&store,"persist-key.slot0",&after_failed_create_blob,&after_failed_create_generation));
    CHECK(after_failed_create_generation==before_create_generation);
    CHECK(after_failed_create_blob==before_create_blob);

    /* CAS冲突：外部推进generation后provider写入失败并回滚。 */
    store.fail_store.store(0,std::memory_order_relaxed);
    CHECK(store.base_ops.store(store.base_usr,"persist-key.slot0",
                               after_failed_create_blob.data(),after_failed_create_blob.size(),
                               after_failed_create_generation,after_failed_create_generation+1U)==HHSM_OK);
    hhsm_object_t *conflict_object=NULL;
    CHECK(hhsm_object_create(session,&fail_tmpl,&conflict_object)==HHSM_ERR_CONFLICT);
    CHECK(conflict_object==NULL);
    CHECK(hhsm_object_enumerate(session,HHSM_OBJECT_CLASS_DATA,NULL,&count)==HHSM_OK);
    CHECK(count==1U);

    CHECK(hhsm_object_close(reloaded_data)==HHSM_OK);
    reloaded_data=NULL;
    /* 句柄/状态的引用保护。 */
    hhsm_object_t *state_anchor=NULL;
    CHECK(hhsm_object_open(session,data_id,&state_anchor)==HHSM_OK);
    hhsm_atomic_state_t *state_a=NULL;
    hhsm_atomic_state_t *state_b=NULL;
    CHECK(hhsm_atomic_state_open(state_anchor,&state_a)==HHSM_OK);
    CHECK(hhsm_atomic_state_open(state_anchor,&state_b)==HHSM_OK);
    CHECK(hhsm_object_destroy(state_anchor)==HHSM_ERR_BUSY);
    uint64_t cas_generation=0U;
    size_t cas_length=0U;
    CHECK(hhsm_atomic_state_read(state_a,NULL,&cas_length,&cas_generation)==HHSM_OK);
    const uint8_t state_v4[]={'s','t','a','t','e','-','v','4'};
    /* 此时store处于外部CAS推进后的generation，写入预期冲突并回滚。 */
    CHECK(hhsm_atomic_state_compare_and_swap(state_a,cas_generation,state_v4,sizeof(state_v4),NULL)==HHSM_ERR_CONFLICT);
    CHECK(hhsm_atomic_state_close(state_b)==HHSM_OK);
    CHECK(hhsm_atomic_state_close(state_a)==HHSM_OK);
    /* 存储generation已被外部推进，销毁对象也因CAS冲突失败并回滚。 */
    CHECK(hhsm_object_destroy(state_anchor)==HHSM_ERR_CONFLICT);
    CHECK(hhsm_object_close(state_anchor)==HHSM_OK);

    CHECK(hhsm_object_close(reloaded_private)==HHSM_OK);
    CHECK(hhsm_object_close(reloaded_wrap)==HHSM_OK);
    CHECK(hhsm_session_close(session)==HHSM_OK);
    CHECK(env_destroy(&env2));

    /* 错误口令与损坏/截断/版本不符均失败关闭。 */
    std::vector<uint8_t> good_blob=persisted_blob;
    uint64_t good_generation=persisted_generation;
    {
        CallbackStats stats2;
        FaultStore wrong_store;
        CHECK(fault_store_create(&wrong_store,&stats2,16U,HHSM_MEMORY_STORE_MAX_VALUE_BYTES));
        CHECK(seed_store_blob(&wrong_store,"persist-key.slot0",good_blob,good_generation));
        Env bad_env;
        hhsm_soft_config_t wrong_config;
        build_persist_config(&wrong_config,&wrong_store,"wrong-passphrase","persist-key",2U);
        CHECK(env_create_provider(&bad_env,&wrong_config,NULL)==HHSM_ERR_AUTHENTICATION);
        CHECK(bad_env.context==NULL);
        fault_store_destroy(&wrong_store);
    }

    /* 篡改密文/标签：保持头部generation一致，认证失败。 */
    {
        CallbackStats stats2;
        FaultStore tamper_store;
        CHECK(fault_store_create(&tamper_store,&stats2,16U,HHSM_MEMORY_STORE_MAX_VALUE_BYTES));
        std::vector<uint8_t> tampered=good_blob;
        tampered[tampered.size()-1U]^=0x5AU;
        CHECK(seed_store_blob(&tamper_store,"persist-key.slot0",tampered,good_generation));
        hhsm_soft_config_t tamper_config;
        build_persist_config(&tamper_config,&tamper_store,"persist-passphrase-1","persist-key",2U);
        Env tamper_env;
        CHECK(env_create_provider(&tamper_env,&tamper_config,NULL)==HHSM_ERR_AUTHENTICATION);
        CHECK(tamper_env.context==NULL);
        fault_store_destroy(&tamper_store);
    }
    {
        CallbackStats stats2;
        FaultStore trunc_store;
        CHECK(fault_store_create(&trunc_store,&stats2,16U,HHSM_MEMORY_STORE_MAX_VALUE_BYTES));
        std::vector<uint8_t> truncated=good_blob;
        truncated.resize(truncated.size()-5U);
        CHECK(seed_store_blob(&trunc_store,"persist-key.slot0",truncated,good_generation));
        hhsm_soft_config_t trunc_config;
        build_persist_config(&trunc_config,&trunc_store,"persist-passphrase-1","persist-key",2U);
        Env trunc_env;
        CHECK(env_create_provider(&trunc_env,&trunc_config,NULL)==HHSM_ERR_INTEGRITY);
        CHECK(trunc_env.context==NULL);
        fault_store_destroy(&trunc_store);
    }
    {
        CallbackStats stats2;
        FaultStore version_store;
        CHECK(fault_store_create(&version_store,&stats2,16U,HHSM_MEMORY_STORE_MAX_VALUE_BYTES));
        std::vector<uint8_t> bad_version=good_blob;
        bad_version[8]=2U;
        bad_version[9]=0U;
        bad_version[10]=0U;
        bad_version[11]=0U;
        CHECK(seed_store_blob(&version_store,"persist-key.slot0",bad_version,good_generation));
        hhsm_soft_config_t version_config;
        build_persist_config(&version_config,&version_store,"persist-passphrase-1","persist-key",2U);
        Env version_env;
        CHECK(env_create_provider(&version_env,&version_config,NULL)==HHSM_ERR_VERSION);
        CHECK(version_env.context==NULL);
        fault_store_destroy(&version_store);
    }

    /* 初始化时的持久化失败回滚：令牌保持未初始化。 */
    {
        CallbackStats stats2;
        FaultStore init_store;
        CHECK(fault_store_create(&init_store,&stats2,16U,HHSM_MEMORY_STORE_MAX_VALUE_BYTES));
        hhsm_soft_config_t init_config;
        build_persist_config(&init_config,&init_store,"init-pass","init-key",1U);
        init_store.fail_store.store(1,std::memory_order_relaxed);
        Env init_env;
        CHECK(env_create_provider(&init_env,&init_config,NULL)==HHSM_OK);
        CHECK(hhsm_token_init(init_env.provider,0U,so_pin,sizeof(so_pin),"FailInit")==HHSM_ERR_STORAGE);
        hhsm_token_info_t info;
        CHECK(hhsm_token_get_info(init_env.provider,0U,&info)==HHSM_ERR_TOKEN_NOT_INITIALIZED);
        std::vector<uint8_t> init_blob;
        uint64_t init_gen=0U;
        CHECK(!get_store_blob(&init_store,"init-key.slot0",&init_blob,&init_gen));
        init_store.fail_store.store(0,std::memory_order_relaxed);
        CHECK(hhsm_token_init(init_env.provider,0U,so_pin,sizeof(so_pin),"FailInit")==HHSM_OK);
        CHECK(env_destroy(&init_env));
        fault_store_destroy(&init_store);
    }

    fault_store_destroy(&store);
    return true;
}

static bool all_zero(const uint8_t *data,size_t length)
{
    for(size_t i=0U;i<length;i++)
    {
        if(data[i]!=0U) return false;
    }
    return true;
}

static bool open_so_session(hhsm_provider_t *provider,hhsm_slot_id_t slot,bool rw,
                            const uint8_t *pin,size_t pin_length,hhsm_session_t **out_session)
{
    hhsm_session_open_params_t params;
    hhsm_session_open_params_init(&params);
    params.slot_id=slot;
    params.flags=rw?HHSM_SESSION_FLAG_READ_WRITE:0U;
    if(hhsm_session_open(provider,&params,out_session)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_login(*out_session,HHSM_ROLE_SO,pin,pin_length)!=HHSM_OK)
    {
        (void)hhsm_session_close(*out_session);
        *out_session=NULL;
        return false;
    }
    return true;
}

static bool export_backup(hhsm_session_t *session,hhsm_slot_id_t slot,const uint8_t *passphrase,
                          size_t passphrase_length,std::vector<uint8_t> *out_blob)
{
    hhsm_backup_params_t params;
    hhsm_backup_params_init(&params);
    params.passphrase=passphrase;
    params.passphrase_length=passphrase_length;
    params.kdf_iterations=1000U;
    size_t required=0U;
    hhsm_error_t err=hhsm_session_backup_export(session,slot,&params,NULL,0U,&required);
    if(err!=HHSM_ERR_BUFFER_TOO_SMALL)
    {
        return false;
    }
    if(required==0U)
    {
        return false;
    }
    std::vector<uint8_t> blob(required,0U);
    size_t length=required;
    if(hhsm_session_backup_export(session,slot,&params,blob.data(),blob.size(),&length)!=HHSM_OK)
    {
        return false;
    }
    blob.resize(length);
    *out_blob=blob;
    return true;
}

static hhsm_error_t restore_backup(hhsm_session_t *session,hhsm_slot_id_t slot,const uint8_t *passphrase,
                                   size_t passphrase_length,const std::vector<uint8_t> &blob,uint32_t flags)
{
    hhsm_backup_params_t params;
    hhsm_backup_params_init(&params);
    params.flags=flags;
    params.passphrase=passphrase;
    params.passphrase_length=passphrase_length;
    params.kdf_iterations=1000U;
    return hhsm_session_backup_restore(session,slot,&params,blob.data(),blob.size());
}

static bool test_backup_restore_migration_rollback()
{
    CallbackStats stats;
    FaultStore store;
    CHECK(fault_store_create(&store,&stats,16U,HHSM_MEMORY_STORE_MAX_VALUE_BYTES));
    hhsm_soft_config_t config;
    build_persist_config(&config,&store,"persist-backup-pass","backup-key",2U);
    Env env;
    CHECK(env_create_provider(&env,&config,NULL)==HHSM_OK);
    hhsm_provider_t *provider=env.provider;

    const uint8_t so_pin[]={'B','A','C','K','S','O','1'};
    const uint8_t user_pin[]={'B','A','C','K','U','S','E','R','1'};
    const uint8_t backup_pass[]={'b','a','c','k','u','p','-','p','a','s','s'};
    CHECK(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"BackupTok")==HHSM_OK);
    hhsm_session_t *so_session=NULL;
    CHECK(open_so_session(provider,0U,true,so_pin,sizeof(so_pin),&so_session));
    CHECK(hhsm_user_pin_set(so_session,user_pin,sizeof(user_pin))==HHSM_OK);
    CHECK(hhsm_session_logout(so_session)==HHSM_OK);
    CHECK(hhsm_session_login(so_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);

    const uint8_t data_v1_material[]={'B','A','C','K','U','P','-','V','1'};
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    set_label(tmpl.label,sizeof(tmpl.label),"BackupV1");
    tmpl.material=data_v1_material;
    tmpl.material_length=sizeof(data_v1_material);
    hhsm_object_t *v1_object=NULL;
    CHECK(hhsm_object_create(so_session,&tmpl,&v1_object)==HHSM_OK);
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(v1_object,&attrs)==HHSM_OK);
    hhsm_object_id_t v1_id=attrs.object_id;
    hhsm_atomic_state_t *state=NULL;
    CHECK(hhsm_atomic_state_open(v1_object,&state)==HHSM_OK);
    const uint8_t state_payload[]={'b','a','c','k','u','p','s','t','a','t','e'};
    uint64_t new_generation=0U;
    CHECK(hhsm_atomic_state_compare_and_swap(state,0U,state_payload,sizeof(state_payload),&new_generation)==HHSM_OK);
    CHECK(new_generation==1U);
    CHECK(hhsm_atomic_state_close(state)==HHSM_OK);
    CHECK(hhsm_object_close(v1_object)==HHSM_OK);

    /* NEVER_EXTRACTABLE私钥对象（默认不可导出）仅能通过SO备份通道保护。 */
    const uint8_t private_material[32]={
        0x91,0x82,0x73,0x64,0x55,0x46,0x37,0x28,0x19,0x0A,0xFB,0xEC,0xDD,0xCE,0xBF,0xA0,
        0x01,0x12,0x23,0x34,0x45,0x56,0x67,0x78,0x89,0x9A,0xAB,0xBC,0xCD,0xDE,0xEF,0xF0
    };
    hhsm_object_template_t private_tmpl;
    hhsm_object_template_init(&private_tmpl);
    private_tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    private_tmpl.algorithm=HHSM_MECH_ECDSA;
    private_tmpl.usage=HHSM_OBJECT_USAGE_SIGN;
    private_tmpl.allowed_mechanisms[0]=HHSM_MECH_ECDSA;
    private_tmpl.allowed_mechanism_count=1U;
    set_label(private_tmpl.label,sizeof(private_tmpl.label),"NeverPrivate");
    private_tmpl.material=private_material;
    private_tmpl.material_length=sizeof(private_material);
    hhsm_object_t *private_object=NULL;
    CHECK(hhsm_object_import(so_session,&private_tmpl,&private_object)==HHSM_OK);
    hhsm_object_attributes_t private_attrs;
    CHECK(hhsm_object_get_attributes(private_object,&private_attrs)==HHSM_OK);
    hhsm_object_id_t private_id=private_attrs.object_id;
    CHECK((private_attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
    CHECK((private_attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
    uint8_t plain_export[64];
    size_t plain_export_length=0U;
    CHECK(hhsm_object_export(private_object,plain_export,sizeof(plain_export),&plain_export_length)==HHSM_ERR_POLICY);
    CHECK(plain_export_length==0U && all_zero(plain_export,sizeof(plain_export)));
    CHECK(hhsm_object_close(private_object)==HHSM_OK);
    CHECK(hhsm_session_logout(so_session)==HHSM_OK);
    CHECK(hhsm_session_close(so_session)==HHSM_OK);
    so_session=NULL;

    /* 无会话/PUBLIC/USER/只读SO会话均不得导出或恢复备份。 */
    {
        hhsm_backup_params_t params;
        hhsm_backup_params_init(&params);
        params.passphrase=backup_pass;
        params.passphrase_length=sizeof(backup_pass);
        params.kdf_iterations=1000U;
        uint8_t denied_output[128];
        size_t denied_length=0U;
        memset(denied_output,0xAA,sizeof(denied_output));
        CHECK(hhsm_session_backup_export(NULL,0U,&params,denied_output,sizeof(denied_output),&denied_length)==HHSM_ERR_INVALID_ARGUMENT);
        CHECK(denied_length==0U && all_zero(denied_output,sizeof(denied_output)));

        hhsm_session_open_params_t open_params;
        hhsm_session_open_params_init(&open_params);
        open_params.slot_id=0U;
        open_params.flags=HHSM_SESSION_FLAG_READ_WRITE;
        hhsm_session_t *public_session=NULL;
        CHECK(hhsm_session_open(provider,&open_params,&public_session)==HHSM_OK);
        memset(denied_output,0xAA,sizeof(denied_output));
        denied_length=0U;
        CHECK(hhsm_session_backup_export(public_session,0U,&params,denied_output,sizeof(denied_output),&denied_length)==HHSM_ERR_ACCESS_DENIED);
        CHECK(denied_length==0U && all_zero(denied_output,sizeof(denied_output)));
        CHECK(hhsm_session_backup_restore(public_session,0U,&params,denied_output,64U)==HHSM_ERR_ACCESS_DENIED);
        CHECK(hhsm_session_close(public_session)==HHSM_OK);

        hhsm_session_t *user_session=NULL;
        CHECK(hhsm_session_open(provider,&open_params,&user_session)==HHSM_OK);
        CHECK(hhsm_session_login(user_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
        memset(denied_output,0xAA,sizeof(denied_output));
        denied_length=0U;
        CHECK(hhsm_session_backup_export(user_session,0U,&params,denied_output,sizeof(denied_output),&denied_length)==HHSM_ERR_ACCESS_DENIED);
        CHECK(denied_length==0U && all_zero(denied_output,sizeof(denied_output)));
        CHECK(hhsm_session_backup_restore(user_session,0U,&params,denied_output,64U)==HHSM_ERR_ACCESS_DENIED);
        CHECK(hhsm_session_close(user_session)==HHSM_OK);

        hhsm_session_t *ro_session=NULL;
        CHECK(open_so_session(provider,0U,false,so_pin,sizeof(so_pin),&ro_session));
        memset(denied_output,0xAA,sizeof(denied_output));
        denied_length=0U;
        CHECK(hhsm_session_backup_export(ro_session,0U,&params,denied_output,sizeof(denied_output),&denied_length)==HHSM_ERR_READ_ONLY);
        CHECK(denied_length==0U && all_zero(denied_output,sizeof(denied_output)));
        CHECK(hhsm_session_backup_restore(ro_session,0U,&params,denied_output,64U)==HHSM_ERR_READ_ONLY);
        CHECK(hhsm_session_close(ro_session)==HHSM_OK);

        /* 旧provider级接口默认拒绝且清零输出。 */
        memset(denied_output,0xAA,sizeof(denied_output));
        denied_length=99U;
        CHECK(hhsm_backup_export(provider,0U,&params,denied_output,sizeof(denied_output),&denied_length)==HHSM_ERR_ACCESS_DENIED);
        CHECK(denied_length==0U && all_zero(denied_output,sizeof(denied_output)));
        CHECK(hhsm_backup_restore(provider,0U,&params,denied_output,64U)==HHSM_ERR_ACCESS_DENIED);
    }

    CHECK(open_so_session(provider,0U,true,so_pin,sizeof(so_pin),&so_session));
    std::vector<uint8_t> backup_a;
    CHECK(export_backup(so_session,0U,backup_pass,sizeof(backup_pass),&backup_a));
    CHECK(backup_a.size()>100U);
    CHECK(!contains_bytes(backup_a.data(),backup_a.size(),data_v1_material,sizeof(data_v1_material)));
    CHECK(!contains_bytes(backup_a.data(),backup_a.size(),private_material,sizeof(private_material)));
    CHECK(!contains_bytes(backup_a.data(),backup_a.size(),(const uint8_t *)"BackupV1",strlen("BackupV1")));
    {
        hhsm_backup_params_t legacy_params;
        hhsm_backup_params_init(&legacy_params);
        legacy_params.passphrase=backup_pass;
        legacy_params.passphrase_length=sizeof(backup_pass);
        legacy_params.kdf_iterations=1000U;
        legacy_params.flags=HHSM_BACKUP_FLAG_OVERWRITE;
        CHECK(hhsm_backup_restore(provider,0U,&legacy_params,backup_a.data(),backup_a.size())==HHSM_ERR_ACCESS_DENIED);
    }

    /* 备份参数校验。 */
    {
        hhsm_backup_params_t bad_params;
        hhsm_backup_params_init(&bad_params);
        uint8_t scratch[16];
        memset(scratch,0xAA,sizeof(scratch));
        size_t length=0U;
        CHECK(hhsm_session_backup_export(so_session,0U,&bad_params,scratch,sizeof(scratch),&length)==HHSM_ERR_INVALID_ARGUMENT);
        CHECK(length==0U && all_zero(scratch,sizeof(scratch)));
        bad_params.passphrase=backup_pass;
        bad_params.passphrase_length=sizeof(backup_pass);
        bad_params.flags=0x80000000U;
        CHECK(hhsm_session_backup_export(so_session,0U,&bad_params,scratch,sizeof(scratch),&length)==HHSM_ERR_INVALID_ARGUMENT);
        bad_params.flags=0U;
        bad_params.kdf_iterations=HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX+1U;
        CHECK(hhsm_session_backup_export(so_session,0U,&bad_params,scratch,sizeof(scratch),&length)==HHSM_ERR_INVALID_ARGUMENT);
        /* 导出必须绑定会话所在槽位。 */
        CHECK(hhsm_session_backup_export(so_session,1U,&bad_params,NULL,0U,&length)==HHSM_ERR_INVALID_ARGUMENT);
        bad_params.kdf_iterations=1000U;
        CHECK(hhsm_session_backup_export(so_session,1U,&bad_params,NULL,0U,&length)==HHSM_ERR_ACCESS_DENIED);
    }

    /* 目标槽位1未初始化：错误口令/损坏/截断/版本不符/槽位不匹配均失败关闭。 */
    hhsm_token_info_t token_info;
    const uint8_t wrong_pass[]={'w','r','o','n','g'};
    hhsm_backup_params_t wrong_params;
    hhsm_backup_params_init(&wrong_params);
    wrong_params.passphrase=wrong_pass;
    wrong_params.passphrase_length=sizeof(wrong_pass);
    wrong_params.kdf_iterations=1000U;
    wrong_params.flags=HHSM_BACKUP_FLAG_ALLOW_MIGRATION;
    CHECK(hhsm_session_backup_restore(so_session,1U,&wrong_params,backup_a.data(),backup_a.size())==HHSM_ERR_AUTHENTICATION);
    CHECK(hhsm_token_get_info(provider,1U,&token_info)==HHSM_ERR_TOKEN_NOT_INITIALIZED);

    std::vector<uint8_t> tampered=backup_a;
    tampered.back()^=0x01U;
    CHECK(restore_backup(so_session,1U,backup_pass,sizeof(backup_pass),tampered,HHSM_BACKUP_FLAG_ALLOW_MIGRATION)==HHSM_ERR_AUTHENTICATION);
    std::vector<uint8_t> truncated=backup_a;
    truncated.resize(truncated.size()-10U);
    CHECK(restore_backup(so_session,1U,backup_pass,sizeof(backup_pass),truncated,HHSM_BACKUP_FLAG_ALLOW_MIGRATION)==HHSM_ERR_INTEGRITY);
    std::vector<uint8_t> wrong_version=backup_a;
    wrong_version[8]=2U;
    wrong_version[9]=0U;
    wrong_version[10]=0U;
    wrong_version[11]=0U;
    CHECK(restore_backup(so_session,1U,backup_pass,sizeof(backup_pass),wrong_version,HHSM_BACKUP_FLAG_ALLOW_MIGRATION)==HHSM_ERR_VERSION);
    CHECK(hhsm_token_get_info(provider,1U,&token_info)==HHSM_ERR_TOKEN_NOT_INITIALIZED);

    /* 未允许迁移时槽位不匹配失败关闭。 */
    CHECK(restore_backup(so_session,1U,backup_pass,sizeof(backup_pass),backup_a,0U)==HHSM_ERR_INTEGRITY);
    /* 迁移到未初始化槽位1成功。 */
    CHECK(restore_backup(so_session,1U,backup_pass,sizeof(backup_pass),backup_a,HHSM_BACKUP_FLAG_ALLOW_MIGRATION)==HHSM_OK);
    CHECK(hhsm_token_get_info(provider,1U,&token_info)==HHSM_OK);
    CHECK(strcmp(token_info.label,"BackupTok")==0);
    CHECK(hhsm_session_close(so_session)==HHSM_OK);
    so_session=NULL;

    hhsm_session_t *user_session=NULL;
    CHECK(open_rw_session(provider,1U,&user_session));
    CHECK(hhsm_session_login(user_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    hhsm_object_t *restored_v1=NULL;
    CHECK(hhsm_object_open(user_session,v1_id,&restored_v1)==HHSM_OK);
    size_t export_length=0U;
    CHECK(hhsm_object_export(restored_v1,NULL,0U,&export_length)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(export_length==sizeof(data_v1_material));
    uint8_t exported[64];
    CHECK(hhsm_object_export(restored_v1,exported,sizeof(exported),&export_length)==HHSM_OK);
    CHECK(memcmp(exported,data_v1_material,export_length)==0);
    CHECK(hhsm_atomic_state_open(restored_v1,&state)==HHSM_OK);
    size_t read_length=0U;
    uint64_t state_generation=0U;
    CHECK(hhsm_atomic_state_read(state,NULL,&read_length,&state_generation)==HHSM_OK);
    CHECK((read_length==sizeof(state_payload)) && (state_generation==1U));
    CHECK(hhsm_atomic_state_close(state)==HHSM_OK);
    hhsm_object_t *restored_private=NULL;
    CHECK(hhsm_object_open(user_session,private_id,&restored_private)==HHSM_OK);
    hhsm_object_attributes_t restored_private_attrs;
    CHECK(hhsm_object_get_attributes(restored_private,&restored_private_attrs)==HHSM_OK);
    CHECK((restored_private_attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
    CHECK((restored_private_attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
    hhsm_atomic_state_t *private_state=NULL;
    CHECK(hhsm_atomic_state_open(restored_private,&private_state)==HHSM_ERR_POLICY);
    CHECK(private_state==NULL);
    CHECK(hhsm_object_close(restored_private)==HHSM_OK);
    CHECK(hhsm_object_close(restored_v1)==HHSM_OK);
    CHECK(hhsm_session_close(user_session)==HHSM_OK);

    /* 已初始化令牌无overwrite标志拒绝恢复；非SO会话不能overwrite恢复。 */
    hhsm_session_t *slot1_so=NULL;
    CHECK(open_so_session(provider,1U,true,so_pin,sizeof(so_pin),&slot1_so));
    CHECK(restore_backup(slot1_so,1U,backup_pass,sizeof(backup_pass),backup_a,HHSM_BACKUP_FLAG_ALLOW_MIGRATION)==HHSM_ERR_ALREADY_EXISTS);
    hhsm_session_t *slot1_ro_so=NULL;
    CHECK(open_so_session(provider,1U,false,so_pin,sizeof(so_pin),&slot1_ro_so));
    CHECK(restore_backup(slot1_ro_so,1U,backup_pass,sizeof(backup_pass),backup_a,HHSM_BACKUP_FLAG_ALLOW_MIGRATION|HHSM_BACKUP_FLAG_OVERWRITE)==HHSM_ERR_READ_ONLY);
    CHECK(hhsm_session_close(slot1_ro_so)==HHSM_OK);
    hhsm_session_t *slot1_user=NULL;
    CHECK(open_rw_session(provider,1U,&slot1_user));
    CHECK(hhsm_session_login(slot1_user,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    CHECK(restore_backup(slot1_user,1U,backup_pass,sizeof(backup_pass),backup_a,HHSM_BACKUP_FLAG_ALLOW_MIGRATION|HHSM_BACKUP_FLAG_OVERWRITE)==HHSM_ERR_ACCESS_DENIED);
    CHECK(hhsm_session_close(slot1_user)==HHSM_OK);
    /* 不同槽位的SO会话不得覆盖已初始化槽位。 */
    CHECK(open_so_session(provider,0U,true,so_pin,sizeof(so_pin),&so_session));
    CHECK(restore_backup(so_session,1U,backup_pass,sizeof(backup_pass),backup_a,HHSM_BACKUP_FLAG_ALLOW_MIGRATION|HHSM_BACKUP_FLAG_OVERWRITE)==HHSM_ERR_ACCESS_DENIED);

    /* 进一步修改槽位0并导出备份B。 */
    CHECK(hhsm_session_logout(so_session)==HHSM_OK);
    CHECK(hhsm_session_login(so_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    const uint8_t data_v2_material[]={'B','A','C','K','U','P','-','V','2'};
    tmpl.material=data_v2_material;
    tmpl.material_length=sizeof(data_v2_material);
    set_label(tmpl.label,sizeof(tmpl.label),"BackupV2");
    hhsm_object_t *v2_object=NULL;
    CHECK(hhsm_object_create(so_session,&tmpl,&v2_object)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(v2_object,&attrs)==HHSM_OK);
    hhsm_object_id_t v2_id=attrs.object_id;
    CHECK(hhsm_object_close(v2_object)==HHSM_OK);
    CHECK(hhsm_session_logout(so_session)==HHSM_OK);
    CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    std::vector<uint8_t> backup_b;
    CHECK(export_backup(so_session,0U,backup_pass,sizeof(backup_pass),&backup_b));
    CHECK(hhsm_session_close(so_session)==HHSM_OK);
    so_session=NULL;

    /* 防回滚：槽位1恢复较新备份B后拒绝旧备份A。 */
    CHECK(hhsm_session_close(slot1_so)==HHSM_OK);
    slot1_so=NULL;
    CHECK(open_so_session(provider,1U,true,so_pin,sizeof(so_pin),&slot1_so));
    CHECK(restore_backup(slot1_so,1U,backup_pass,sizeof(backup_pass),backup_b,HHSM_BACKUP_FLAG_ALLOW_MIGRATION|HHSM_BACKUP_FLAG_OVERWRITE)==HHSM_OK);
    CHECK(hhsm_session_close(slot1_so)==HHSM_OK);
    slot1_so=NULL;
    CHECK(open_so_session(provider,1U,true,so_pin,sizeof(so_pin),&slot1_so));
    CHECK(restore_backup(slot1_so,1U,backup_pass,sizeof(backup_pass),backup_a,HHSM_BACKUP_FLAG_ALLOW_MIGRATION|HHSM_BACKUP_FLAG_OVERWRITE)==HHSM_ERR_ROLLBACK);
    CHECK(hhsm_token_get_info(provider,1U,&token_info)==HHSM_OK);
    CHECK(hhsm_session_close(slot1_so)==HHSM_OK);
    slot1_so=NULL;

    /* overwrite标志允许SO会话覆盖已初始化槽位。 */
    CHECK(open_so_session(provider,0U,true,so_pin,sizeof(so_pin),&so_session));
    CHECK(restore_backup(so_session,0U,backup_pass,sizeof(backup_pass),backup_b,HHSM_BACKUP_FLAG_OVERWRITE)==HHSM_OK);
    CHECK(hhsm_session_close(so_session)==HHSM_OK);
    so_session=NULL;
    CHECK(hhsm_token_get_info(provider,0U,&token_info)==HHSM_OK);

    CHECK(env_destroy(&env));

    /* 重启后持久化状态同时包含恢复的两个槽位。 */
    Env reload_env;
    CHECK(env_create_provider(&reload_env,&config,NULL)==HHSM_OK);
    CHECK(hhsm_token_get_info(reload_env.provider,0U,&token_info)==HHSM_OK);
    CHECK(hhsm_token_get_info(reload_env.provider,1U,&token_info)==HHSM_OK);
    hhsm_session_t *reload_session=NULL;
    CHECK(open_rw_session(reload_env.provider,0U,&reload_session));
    CHECK(hhsm_session_login(reload_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    hhsm_object_t *reloaded_v2=NULL;
    CHECK(hhsm_object_open(reload_session,v2_id,&reloaded_v2)==HHSM_OK);
    CHECK(hhsm_object_export(reloaded_v2,exported,sizeof(exported),&export_length)==HHSM_OK);
    CHECK(memcmp(exported,data_v2_material,export_length)==0);
    CHECK(hhsm_object_close(reloaded_v2)==HHSM_OK);
    /* 恢复/覆盖后槽位0应只含B中的对象，不包含早先测试对象。 */
    {
        hhsm_object_find_params_t filter;
        hhsm_object_find_params_init(&filter);
        filter.match_flags=HHSM_OBJECT_FIND_MATCH_LABEL;
        set_label(filter.label,sizeof(filter.label),"BackupV2");
        hhsm_object_id_t ids[4];
        size_t count=4U;
        CHECK(hhsm_object_find(reload_session,&filter,ids,&count)==HHSM_OK);
        CHECK(count==1U);
    }
    CHECK(hhsm_session_close(reload_session)==HHSM_OK);
    CHECK(env_destroy(&reload_env));

    fault_store_destroy(&store);
    return true;
}

static bool test_config_validation_and_abi()
{
    CallbackStats stats;
    FaultStore store;
    CHECK(fault_store_create(&store,&stats,4U,HHSM_MEMORY_STORE_MAX_VALUE_BYTES));

    /* 旧版（无持久化追加字段）struct_size仍可创建纯内存后端。 */
    hhsm_soft_config_t old_config;
    hhsm_soft_config_init(&old_config);
    old_config.slot_count=1U;
    old_config.max_sessions=4U;
    old_config.struct_size=(uint32_t)offsetof(hhsm_soft_config_t,persistence_passphrase);
    Env old_env;
    CHECK(env_create_provider(&old_env,&old_config,NULL)==HHSM_OK);
    const uint8_t pin[]={'1','2','3','4'};
    CHECK(hhsm_token_init(old_env.provider,0U,pin,sizeof(pin),"OldConfig")==HHSM_OK);
    CHECK(env_destroy(&old_env));

    /* 持久化配置非法组合拒绝。 */
    hhsm_soft_config_t config;
    build_persist_config(&config,&store,"pass","key",1U);
    config.persistence_passphrase_length=0U;
    Env bad_env;
    CHECK(env_create_provider(&bad_env,&config,NULL)==HHSM_ERR_INVALID_ARGUMENT);
    build_persist_config(&config,&store,"pass","key",1U);
    config.persistence_passphrase_length=HHSM_SOFT_PERSIST_PASSPHRASE_MAX+1U;
    CHECK(env_create_provider(&bad_env,&config,NULL)==HHSM_ERR_INVALID_ARGUMENT);
    build_persist_config(&config,&store,"pass","key",1U);
    hhsm_store_ops_t missing_load;
    hhsm_store_ops_init(&missing_load);
    missing_load.store=fault_store_store;
    config.store_ops=missing_load;
    CHECK(env_create_provider(&bad_env,&config,NULL)==HHSM_ERR_INVALID_ARGUMENT);
    build_persist_config(&config,&store,"pass","key",1U);
    config.persistence_kdf_iterations=HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX+1U;
    CHECK(env_create_provider(&bad_env,&config,NULL)==HHSM_ERR_INVALID_ARGUMENT);

    /* 内存存储CAS/remove语义。 */
    hhsm_memory_store_config_t memory_config;
    hhsm_memory_store_config_init(&memory_config);
    memory_config.max_entries=2U;
    memory_config.max_value_bytes=128U;
    hhsm_store_ops_t ops;
    void *usr=NULL;
    CHECK(hhsm_memory_store_create(&memory_config,&ops,&usr)==HHSM_OK);
    const uint8_t value1[]={1,2,3,4};
    const uint8_t value2[]={5,6,7,8,9};
    CHECK(ops.store(usr,"k1",value1,sizeof(value1),0U,1U)==HHSM_OK);
    CHECK(ops.store(usr,"k1",value1,sizeof(value1),0U,1U)==HHSM_ERR_CONFLICT);
    CHECK(ops.store(usr,"k1",value2,sizeof(value2),1U,2U)==HHSM_OK);
    size_t length=0U;
    uint64_t generation=0U;
    CHECK(ops.load(usr,"k1",NULL,&length,&generation)==HHSM_OK);
    CHECK((length==sizeof(value2)) && (generation==2U));
    uint8_t small_buffer[2];
    length=sizeof(small_buffer);
    CHECK(ops.load(usr,"k1",small_buffer,&length,&generation)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(length==sizeof(value2));
    uint8_t loaded[16];
    length=sizeof(loaded);
    CHECK(ops.load(usr,"k1",loaded,&length,&generation)==HHSM_OK);
    CHECK((length==sizeof(value2)) && (memcmp(loaded,value2,length)==0));
    CHECK(ops.remove(usr,"k1",1U)==HHSM_ERR_CONFLICT);
    CHECK(ops.remove(usr,"k1",2U)==HHSM_OK);
    CHECK(ops.load(usr,"k1",NULL,&length,&generation)==HHSM_ERR_NOT_FOUND);
    CHECK(ops.remove(usr,"missing",0U)==HHSM_ERR_NOT_FOUND);
    CHECK(ops.store(usr,"k2",value1,sizeof(value1),0U,1U)==HHSM_OK);
    CHECK(ops.store(usr,"k3",value1,sizeof(value1),0U,1U)==HHSM_OK);
    CHECK(ops.store(usr,"k4",value1,sizeof(value1),0U,1U)==HHSM_ERR_NO_MEMORY);
    hhsm_memory_store_destroy(usr);
    fault_store_destroy(&store);
    return true;
}

static bool test_pin_lockout_persistence()
{
    CallbackStats stats;
    FaultStore store;
    CHECK(fault_store_create(&store,&stats,8U,HHSM_MEMORY_STORE_MAX_VALUE_BYTES));
    hhsm_soft_config_t config;
    build_persist_config(&config,&store,"lockout-pass","lockout-key",1U);
    config.pin_max_tries=3U;
    const uint8_t so_pin[]={'L','O','C','K','S','O'};
    const uint8_t user_pin[]={'L','O','C','K','U','S','E','R'};
    const uint8_t wrong_pin[]={'W','R','O','N','G','1'};
    Env env;
    CHECK(env_create_provider(&env,&config,NULL)==HHSM_OK);
    CHECK(hhsm_token_init(env.provider,0U,so_pin,sizeof(so_pin),"LockTok")==HHSM_OK);
    hhsm_session_t *session=NULL;
    CHECK(open_rw_session(env.provider,0U,&session));
    CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_user_pin_set(session,user_pin,sizeof(user_pin))==HHSM_OK);
    CHECK(hhsm_session_logout(session)==HHSM_OK);
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,wrong_pin,sizeof(wrong_pin))==HHSM_ERR_PIN_INCORRECT);
    CHECK(hhsm_session_close(session)==HHSM_OK);
    CHECK(env_destroy(&env));

    /* 失败计数在重启后保留。 */
    Env env2;
    CHECK(env_create_provider(&env2,&config,NULL)==HHSM_OK);
    hhsm_token_info_t info;
    CHECK(hhsm_token_get_info(env2.provider,0U,&info)==HHSM_OK);
    CHECK(info.user_pin_retries_left==2U);
    CHECK(open_rw_session(env2.provider,0U,&session));
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    CHECK(hhsm_token_get_info(env2.provider,0U,&info)==HHSM_OK);
    CHECK(info.user_pin_retries_left==3U);
    CHECK(hhsm_session_close(session)==HHSM_OK);
    CHECK(env_destroy(&env2));

    /* 成功登录重置后的计数同样持久化。 */
    Env env3;
    CHECK(env_create_provider(&env3,&config,NULL)==HHSM_OK);
    CHECK(hhsm_token_get_info(env3.provider,0U,&info)==HHSM_OK);
    CHECK(info.user_pin_retries_left==3U);
    CHECK(env_destroy(&env3));
    fault_store_destroy(&store);
    return true;
}

static bool test_pin_change_failure_lockout_persistence()
{
    const uint8_t so_pin[]={'S','O','P','I','N','1'};
    const uint8_t so_pin_new[]={'S','O','P','I','N','2'};
    const uint8_t user_pin[]={'U','S','E','R','P','I','N','1'};
    const uint8_t user_pin_new[]={'U','S','E','R','P','I','N','2'};
    const uint8_t wrong_pin[]={'W','R','O','N','G','P','I','N'};

    /* SO PIN修改：旧PIN校验失败计数/锁定持久化，重启不能绕过。 */
    {
        CallbackStats stats;
        FaultStore store;
        CHECK(fault_store_create(&store,&stats,8U,HHSM_MEMORY_STORE_MAX_VALUE_BYTES));
        hhsm_soft_config_t config;
        build_persist_config(&config,&store,"so-lock-pass","so-lock-key",1U);
        config.pin_max_tries=3U;
        config.pin_lockout_ms=60000U;
        Env env;
        CHECK(env_create_provider(&env,&config,NULL)==HHSM_OK);
        CHECK(hhsm_token_init(env.provider,0U,so_pin,sizeof(so_pin),"SoLockTok")==HHSM_OK);
        hhsm_session_t *session=NULL;
        CHECK(open_rw_session(env.provider,0U,&session));
        CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
        CHECK(hhsm_so_pin_change(session,wrong_pin,sizeof(wrong_pin),so_pin_new,sizeof(so_pin_new))==HHSM_ERR_PIN_INCORRECT);
        CHECK(hhsm_so_pin_change(session,wrong_pin,sizeof(wrong_pin),so_pin_new,sizeof(so_pin_new))==HHSM_ERR_PIN_INCORRECT);
        CHECK(hhsm_so_pin_change(session,wrong_pin,sizeof(wrong_pin),so_pin_new,sizeof(so_pin_new))==HHSM_ERR_PIN_LOCKED);
        hhsm_token_info_t info;
        CHECK(hhsm_token_get_info(env.provider,0U,&info)==HHSM_OK);
        CHECK((info.flags&HHSM_TOKEN_FLAG_SO_PIN_LOCKED)!=0U && info.so_pin_retries_left==0U);
        CHECK(hhsm_session_close(session)==HHSM_OK);
        CHECK(env_destroy(&env));

        Env env2;
        CHECK(env_create_provider(&env2,&config,NULL)==HHSM_OK);
        CHECK(hhsm_token_get_info(env2.provider,0U,&info)==HHSM_OK);
        CHECK((info.flags&HHSM_TOKEN_FLAG_SO_PIN_LOCKED)!=0U && info.so_pin_retries_left==0U);
        CHECK(open_rw_session(env2.provider,0U,&session));
        CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_ERR_PIN_LOCKED);
        CHECK(hhsm_session_close(session)==HHSM_OK);
        CHECK(env_destroy(&env2));
        fault_store_destroy(&store);
    }

    /* User PIN修改：旧PIN校验失败计数/锁定持久化，重启不能绕过。 */
    {
        CallbackStats stats;
        FaultStore store;
        CHECK(fault_store_create(&store,&stats,8U,HHSM_MEMORY_STORE_MAX_VALUE_BYTES));
        hhsm_soft_config_t config;
        build_persist_config(&config,&store,"user-lock-pass","user-lock-key",1U);
        config.pin_max_tries=3U;
        config.pin_lockout_ms=60000U;
        Env env;
        CHECK(env_create_provider(&env,&config,NULL)==HHSM_OK);
        CHECK(hhsm_token_init(env.provider,0U,so_pin,sizeof(so_pin),"UserLockTok")==HHSM_OK);
        hhsm_session_t *session=NULL;
        CHECK(open_rw_session(env.provider,0U,&session));
        CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
        CHECK(hhsm_user_pin_set(session,user_pin,sizeof(user_pin))==HHSM_OK);
        CHECK(hhsm_session_logout(session)==HHSM_OK);
        CHECK(hhsm_session_login(session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
        CHECK(hhsm_user_pin_change(session,wrong_pin,sizeof(wrong_pin),user_pin_new,sizeof(user_pin_new))==HHSM_ERR_PIN_INCORRECT);
        CHECK(hhsm_user_pin_change(session,wrong_pin,sizeof(wrong_pin),user_pin_new,sizeof(user_pin_new))==HHSM_ERR_PIN_INCORRECT);
        CHECK(hhsm_user_pin_change(session,wrong_pin,sizeof(wrong_pin),user_pin_new,sizeof(user_pin_new))==HHSM_ERR_PIN_LOCKED);
        hhsm_token_info_t info;
        CHECK(hhsm_token_get_info(env.provider,0U,&info)==HHSM_OK);
        CHECK((info.flags&HHSM_TOKEN_FLAG_USER_PIN_LOCKED)!=0U && info.user_pin_retries_left==0U);
        CHECK(hhsm_session_close(session)==HHSM_OK);
        CHECK(env_destroy(&env));

        Env env2;
        CHECK(env_create_provider(&env2,&config,NULL)==HHSM_OK);
        CHECK(hhsm_token_get_info(env2.provider,0U,&info)==HHSM_OK);
        CHECK((info.flags&HHSM_TOKEN_FLAG_USER_PIN_LOCKED)!=0U && info.user_pin_retries_left==0U);
        CHECK(open_rw_session(env2.provider,0U,&session));
        CHECK(hhsm_session_login(session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_ERR_PIN_LOCKED);
        CHECK(hhsm_session_close(session)==HHSM_OK);
        CHECK(env_destroy(&env2));
        fault_store_destroy(&store);
    }

    /* 成功修改SO/User PIN同样持久化。 */
    {
        CallbackStats stats;
        FaultStore store;
        CHECK(fault_store_create(&store,&stats,8U,HHSM_MEMORY_STORE_MAX_VALUE_BYTES));
        hhsm_soft_config_t config;
        build_persist_config(&config,&store,"so-change-pass","so-change-key",1U);
        Env env;
        CHECK(env_create_provider(&env,&config,NULL)==HHSM_OK);
        CHECK(hhsm_token_init(env.provider,0U,so_pin,sizeof(so_pin),"SoChangeTok")==HHSM_OK);
        hhsm_session_t *session=NULL;
        CHECK(open_rw_session(env.provider,0U,&session));
        CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
        CHECK(hhsm_so_pin_change(session,so_pin,sizeof(so_pin),so_pin_new,sizeof(so_pin_new))==HHSM_OK);
        CHECK(hhsm_user_pin_set(session,user_pin,sizeof(user_pin))==HHSM_OK);
        CHECK(hhsm_session_logout(session)==HHSM_OK);
        CHECK(hhsm_session_login(session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
        CHECK(hhsm_user_pin_change(session,user_pin,sizeof(user_pin),user_pin_new,sizeof(user_pin_new))==HHSM_OK);
        CHECK(hhsm_session_close(session)==HHSM_OK);
        CHECK(env_destroy(&env));

        Env env2;
        CHECK(env_create_provider(&env2,&config,NULL)==HHSM_OK);
        CHECK(open_rw_session(env2.provider,0U,&session));
        CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_ERR_PIN_INCORRECT);
        CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin_new,sizeof(so_pin_new))==HHSM_OK);
        CHECK(hhsm_session_logout(session)==HHSM_OK);
        CHECK(hhsm_session_login(session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_ERR_PIN_INCORRECT);
        CHECK(hhsm_session_login(session,HHSM_ROLE_USER,user_pin_new,sizeof(user_pin_new))==HHSM_OK);
        CHECK(hhsm_session_close(session)==HHSM_OK);
        CHECK(env_destroy(&env2));
        fault_store_destroy(&store);
    }
    return true;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(test_persistence_roundtrip_and_failures()&&ok);
    ok=(test_backup_restore_migration_rollback()&&ok);
    ok=(test_pin_lockout_persistence()&&ok);
    ok=(test_pin_change_failure_lockout_persistence()&&ok);
    ok=(test_config_validation_and_abi()&&ok);
    printf("hhsm_persist_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
