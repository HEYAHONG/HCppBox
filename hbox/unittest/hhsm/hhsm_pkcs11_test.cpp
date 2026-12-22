/*
 * hbox 单元测试
 * HSM可选PKCS#11适配层：动态装载、mock模块映射、对象/机制/包装/派生、错误与策略。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <mutex>
#include <new>
#include <utility>
#include <vector>

#include "hbox.h"

#if HHSM_PKCS11_ENABLE
#include "hhsm_pkcs11_mock.h"
#endif

#define CHECK(cond) \
    do \
    { \
        if(!(cond)) \
        { \
            fprintf(stderr,"hhsm_pkcs11_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
            return false; \
        } \
    } while(0)

#if !HHSM_PKCS11_ENABLE


int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=(HHSM_PKCS11_ENABLE==0);
    printf("hhsm_pkcs11_test (disabled build): %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

#else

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
    std::atomic<uint64_t> now_ms{0};
};

static thread_local int hhsm_pkcs11_test_lock_depth=0;

static void pkcs11_lock_callback(void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    if(hhsm_pkcs11_test_lock_depth!=0)
    {
        stats->nested_locks.fetch_add(1,std::memory_order_relaxed);
    }
    stats->mutex.lock();
    hhsm_pkcs11_test_lock_depth++;
    stats->locks.fetch_add(1,std::memory_order_relaxed);
}

static void pkcs11_unlock_callback(void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    if(hhsm_pkcs11_test_lock_depth!=1)
    {
        stats->nested_locks.fetch_add(1,std::memory_order_relaxed);
    }
    if(hhsm_pkcs11_test_lock_depth>0)
    {
        hhsm_pkcs11_test_lock_depth--;
    }
    stats->unlocks.fetch_add(1,std::memory_order_relaxed);
    stats->mutex.unlock();
}

static void pkcs11_check_not_locked(CallbackStats *stats)
{
    if(hhsm_pkcs11_test_lock_depth!=0)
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

static void *pkcs11_alloc_callback(size_t size,void *usr)
{
    TrackAlloc *allocator=(TrackAlloc *)usr;
    pkcs11_check_not_locked(allocator->stats);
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

static void pkcs11_free_callback(void *ptr,void *usr)
{
    TrackAlloc *allocator=(TrackAlloc *)usr;
    pkcs11_check_not_locked(allocator->stats);
    if(ptr!=NULL)
    {
        std::lock_guard<std::mutex> guard(allocator->mutex);
        for(size_t i=0;i<allocator->live.size();i++)
        {
            if(allocator->live[i].first==ptr)
            {
                allocator->live.erase(allocator->live.begin()+(long)i);
                break;
            }
        }
    }
    allocator->stats->frees.fetch_add(1,std::memory_order_relaxed);
    free(ptr);
}

static uint64_t pkcs11_time_callback(void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    pkcs11_check_not_locked(stats);
    return stats->now_ms.load(std::memory_order_relaxed);
}

static void pkcs11_sleep_callback(uint64_t ms,void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    pkcs11_check_not_locked(stats);
    stats->now_ms.fetch_add(ms,std::memory_order_relaxed);
}

struct AuditState
{
    CallbackStats *stats;
    std::mutex mutex;
    std::vector<hhsm_audit_event_t> events;
};

static void pkcs11_audit_callback(void *usr,const hhsm_audit_event_t *event)
{
    AuditState *audit=(AuditState *)usr;
    pkcs11_check_not_locked(audit->stats);
    audit->stats->audits.fetch_add(1,std::memory_order_relaxed);
    std::lock_guard<std::mutex> guard(audit->mutex);
    audit->events.push_back(*event);
}

static bool audit_has(AuditState *audit,uint32_t event_type,hhsm_error_t result)
{
    std::lock_guard<std::mutex> guard(audit->mutex);
    for(size_t i=0;i<audit->events.size();i++)
    {
        if((audit->events[i].event==event_type)&&(audit->events[i].result==result))
        {
            return true;
        }
    }
    return false;
}

struct Env
{
    CallbackStats stats;
    TrackAlloc allocator;
    AuditState audit;
    hhsm_runtime_config_t runtime_config;
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    hhsm_session_t *session;
    Env():context(NULL),provider(NULL),session(NULL)
    {
        hhsm_runtime_config_init(&runtime_config);
        allocator.stats=&stats;
        audit.stats=&stats;
    }
};

static void env_reset(Env *env)
{
    env->~Env();
    new (env) Env();
}

static hhsm_error_t env_init_ex(Env *env,uint32_t mechanism_policy,uint64_t session_timeout_ms,
        uint32_t max_sessions,const hhsm_pkcs11_extension_t *extension,
        const hhsm_pkcs11_mechanism_map_t *mechanism_maps,uint32_t mechanism_map_count)
{
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    runtime.lock_usr=&env->stats;
    runtime.lock=pkcs11_lock_callback;
    runtime.unlock=pkcs11_unlock_callback;
    runtime.time_usr=&env->stats;
    runtime.time_ms=pkcs11_time_callback;
    runtime.sleep_ms=pkcs11_sleep_callback;
    runtime.mem_usr=&env->allocator;
    runtime.alloc=pkcs11_alloc_callback;
    runtime.free=pkcs11_free_callback;
    runtime.audit_usr=&env->audit;
    runtime.audit=pkcs11_audit_callback;
    env->runtime_config=runtime;
    hhsm_error_t err=hhsm_context_create(&runtime,&env->context);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_config_t config;
    hhsm_pkcs11_config_init(&config);
    config.functions=hhsm_pkcs11_mock_function_list();
    config.mechanism_policy=mechanism_policy;
    config.session_timeout_ms=session_timeout_ms;
    config.max_sessions=max_sessions;
    config.extension=extension;
    config.mechanism_maps=mechanism_maps;
    config.mechanism_map_count=mechanism_map_count;
    err=hhsm_pkcs11_provider_create(env->context,&config,&env->provider);
    if(err!=HHSM_OK)
    {
        hhsm_context_destroy(env->context);
        env->context=NULL;
        return err;
    }
    return HHSM_OK;
}

static hhsm_error_t env_init(Env *env,uint32_t mechanism_policy=0U,uint64_t session_timeout_ms=0U,
        uint32_t max_sessions=0U)
{
    return env_init_ex(env,mechanism_policy,session_timeout_ms,max_sessions,NULL,NULL,0U);
}

static hhsm_error_t env_init_functions(Env *env,const CK_FUNCTION_LIST *functions)
{
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    runtime.lock_usr=&env->stats;
    runtime.lock=pkcs11_lock_callback;
    runtime.unlock=pkcs11_unlock_callback;
    runtime.time_usr=&env->stats;
    runtime.time_ms=pkcs11_time_callback;
    runtime.sleep_ms=pkcs11_sleep_callback;
    runtime.mem_usr=&env->allocator;
    runtime.alloc=pkcs11_alloc_callback;
    runtime.free=pkcs11_free_callback;
    runtime.audit_usr=&env->audit;
    runtime.audit=pkcs11_audit_callback;
    env->runtime_config=runtime;
    hhsm_error_t err=hhsm_context_create(&runtime,&env->context);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_config_t config;
    hhsm_pkcs11_config_init(&config);
    config.functions=functions;
    err=hhsm_pkcs11_provider_create(env->context,&config,&env->provider);
    if(err!=HHSM_OK)
    {
        hhsm_context_destroy(env->context);
        env->context=NULL;
        return err;
    }
    return HHSM_OK;
}

static bool env_destroy(Env *env)
{
    bool ok=true;
    if(env->session!=NULL)
    {
        ok=ok&&(hhsm_session_close(env->session)==HHSM_OK);
        env->session=NULL;
    }
    if((env->provider!=NULL)&&(env->context!=NULL))
    {
        ok=ok&&(hhsm_context_unregister_provider(env->context,env->provider)==HHSM_OK);
        env->provider=NULL;
    }
    if(env->context!=NULL)
    {
        hhsm_context_destroy(env->context);
        env->context=NULL;
    }
    ok=ok&&(env->stats.locks.load()==env->stats.unlocks.load());
    ok=ok&&(env->stats.nested_locks.load()==0);
    ok=ok&&(env->stats.callbacks_under_lock.load()==0);
    {
        std::lock_guard<std::mutex> guard(env->allocator.mutex);
        ok=ok&&(env->allocator.live.empty());
    }
    return ok;
}

static bool open_user(Env *env,hhsm_slot_id_t slot_id=0U,const char *pin="1234",bool rw=true)
{
    hhsm_session_open_params_t params;
    hhsm_session_open_params_init(&params);
    params.slot_id=slot_id;
    params.flags=rw?HHSM_SESSION_FLAG_READ_WRITE:0U;
    if(hhsm_session_open(env->provider,&params,&env->session)!=HHSM_OK) return false;
    if(pin!=NULL)
    {
        if(hhsm_session_login(env->session,HHSM_ROLE_USER,(const uint8_t *)pin,strlen(pin))!=HHSM_OK)
        {
            return false;
        }
    }
    return true;
}

static bool close_object(hhsm_object_t *object)
{
    if(object==NULL) return true;
    return hhsm_object_close(object)==HHSM_OK;
}

static bool import_secret(Env *env,hhsm_mechanism_t algorithm,uint32_t usage,
        const hhsm_mechanism_t *allowed,uint32_t allowed_count,const char *label,
        const uint8_t *material,size_t material_length,uint32_t flags,hhsm_object_t **out_object)
{
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    tmpl.flags=flags;
    tmpl.allowed_mechanism_count=allowed_count;
    for(uint32_t i=0;i<allowed_count;i++) tmpl.allowed_mechanisms[i]=allowed[i];
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.material=material;
    tmpl.material_length=material_length;
    return hhsm_object_import(env->session,&tmpl,out_object)==HHSM_OK;
}

static bool generate_object(Env *env,hhsm_object_class_t object_class,hhsm_mechanism_t algorithm,
        uint32_t usage,const hhsm_mechanism_t *allowed,uint32_t allowed_count,const char *label,
        const hhsm_mechanism_params_t *parameters,uint32_t flags,hhsm_object_t **out_object)
{
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=object_class;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    tmpl.flags=flags;
    tmpl.allowed_mechanism_count=allowed_count;
    for(uint32_t i=0;i<allowed_count;i++) tmpl.allowed_mechanisms[i]=allowed[i];
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.parameters=parameters;
    return hhsm_object_generate(env->session,&tmpl,out_object)==HHSM_OK;
}

static hhsm_error_t object_use_simple(hhsm_object_t *object,hhsm_operation_kind_t kind,
        hhsm_mechanism_t mechanism,const hhsm_mechanism_params_t *parameters,
        const uint8_t *input,size_t input_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    if(parameters!=NULL) params=*parameters;
    params.mechanism=mechanism;
    params.kind=kind;
    hhsm_object_operation_request_t request;
    hhsm_object_operation_request_init(&request);
    request.kind=kind;
    request.mechanism=mechanism;
    request.parameters=&params;
    request.input=input;
    request.input_length=input_length;
    request.output=output;
    request.output_capacity=output_capacity;
    request.output_length=output_length;
    return hhsm_object_use(object,&request);
}

static bool test_config_and_dynamic_loading()
{
    hhsm_pkcs11_mock_reset();
    CK_FUNCTION_LIST_PTR fn=hhsm_pkcs11_mock_function_list();
    CHECK(fn!=NULL);
    hhsm_pkcs11_config_t config;
    hhsm_pkcs11_config_init(&config);
    CHECK(config.struct_size==(uint32_t)sizeof(config));
    CHECK(config.flags==HHSM_PKCS11_FLAG_INIT_OS_LOCKING);
    CHECK(config.max_sessions==HHSM_PKCS11_MAX_SESSIONS);
    CHECK(config.session_timeout_ms==HHSM_SOFT_SESSION_TIMEOUT_MS);

    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    hhsm_context_t *context=NULL;
    hhsm_provider_t *provider=NULL;
    CHECK(hhsm_context_create(&runtime,&context)==HHSM_OK);
    CHECK(hhsm_pkcs11_provider_create(NULL,&config,&provider)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_pkcs11_provider_create(context,NULL,&provider)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_pkcs11_provider_create(context,&config,NULL)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_pkcs11_provider_create(context,&config,&provider)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(provider==NULL);
    hhsm_pkcs11_config_t bad=config;
    bad.module_path="/definitely/not/a/pkcs11/module.so";
    CHECK(hhsm_pkcs11_provider_create(context,&bad,&provider)==HHSM_ERR_NOT_FOUND);
    CHECK(provider==NULL);
    bad=config;
    bad.functions=fn;
    bad.module_path="/also/set";
    CHECK(hhsm_pkcs11_provider_create(context,&bad,&provider)==HHSM_ERR_INVALID_ARGUMENT);
    bad=config;
    bad.functions=fn;
    bad.flags=0x80000000U;
    CHECK(hhsm_pkcs11_provider_create(context,&bad,&provider)==HHSM_ERR_INVALID_ARGUMENT);
    bad=config;
    bad.functions=fn;
    bad.mechanism_policy=0x80000000U;
    CHECK(hhsm_pkcs11_provider_create(context,&bad,&provider)==HHSM_ERR_INVALID_ARGUMENT);
    bad=config;
    bad.functions=fn;
    bad.max_sessions=HHSM_PKCS11_MAX_SESSIONS+1U;
    CHECK(hhsm_pkcs11_provider_create(context,&bad,&provider)==HHSM_ERR_INVALID_ARGUMENT);
    bad=config;
    bad.functions=fn;
    bad.struct_size=4U;
    CHECK(hhsm_pkcs11_provider_create(context,&bad,&provider)==HHSM_ERR_INVALID_ARGUMENT);

    /* 版本不兼容与初始化失败关闭。 */
    hhsm_pkcs11_mock_set_version(9U,9U);
    bad=config;
    bad.functions=fn;
    CHECK(hhsm_pkcs11_provider_create(context,&bad,&provider)==HHSM_ERR_VERSION);
    CHECK(provider==NULL);
    hhsm_pkcs11_mock_reset();
    hhsm_pkcs11_mock_set_version(1U,0U);
    CHECK(hhsm_pkcs11_provider_create(context,&bad,&provider)==HHSM_ERR_VERSION);
    hhsm_pkcs11_mock_reset();
    fn=hhsm_pkcs11_mock_function_list();
    hhsm_pkcs11_mock_set_fault(HHSM_PKCS11_MOCK_FAULT_INIT);
    bad=config;
    bad.functions=fn;
    CHECK(hhsm_pkcs11_provider_create(context,&bad,&provider)==HHSM_ERR_PROVIDER_FAILURE);
    hhsm_pkcs11_mock_reset();
    fn=hhsm_pkcs11_mock_function_list();

    /* 通过hdefaults hdl*动态装载mock共享模块。 */
#ifdef HHSM_PKCS11_MOCK_MODULE_PATH
    bad=config;
    bad.module_path=HHSM_PKCS11_MOCK_MODULE_PATH;
    if(bad.module_path!=NULL)
    {
        hhsm_pkcs11_mock_reset();
        CHECK(hhsm_pkcs11_provider_create(context,&bad,&provider)==HHSM_OK);
        CHECK(provider!=NULL);
        hhsm_provider_info_t info;
        CHECK(hhsm_provider_get_info(provider,&info)==HHSM_OK);
        CHECK(info.name[0]!='\0');
        size_t slot_count=0U;
        CHECK(hhsm_provider_get_slot_list(provider,NULL,&slot_count)==HHSM_OK);
        CHECK(slot_count>=1U);
        CHECK(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
        provider=NULL;
        fn=hhsm_pkcs11_mock_function_list();
    }
#endif
#ifdef HHSM_PKCS11_MOCK_NOSYM_PATH
    bad=config;
    bad.module_path=HHSM_PKCS11_MOCK_NOSYM_PATH;
    CHECK(hhsm_pkcs11_provider_create(context,&bad,&provider)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(provider==NULL);
#endif

    /* 直接函数表静态provider。 */
    hhsm_pkcs11_mock_reset();
    fn=hhsm_pkcs11_mock_function_list();
    bad=config;
    bad.functions=fn;
    CHECK(hhsm_pkcs11_provider_create(context,&bad,&provider)==HHSM_OK);
    CHECK(provider!=NULL);
    hhsm_provider_info_t info;
    CHECK(hhsm_provider_get_info(provider,&info)==HHSM_OK);
    CHECK(info.name[0]!='\0');
    CHECK(info.slot_count>=1U);
    CHECK((info.capabilities&HHSM_CAP_OBJECT_STORE)!=0U);
    CHECK((info.capabilities&HHSM_CAP_SYMMETRIC)!=0U);
    CHECK((info.capabilities&HHSM_CAP_ASYMMETRIC)!=0U);
    CHECK((info.capabilities&HHSM_CAP_RANDOM)!=0U);
    CHECK((info.capabilities&HHSM_CAP_ASYNC)==0U);
    CHECK((info.capabilities&HHSM_CAP_STATEFUL_SIGNATURE)==0U);
    CHECK(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    provider=NULL;

    /* 可选令牌/PIN函数缺失时不声明能力并返回NOT_SUPPORTED。 */
    CK_FUNCTION_LIST no_pin_functions=*fn;
    no_pin_functions.C_InitToken=NULL;
    no_pin_functions.C_InitPIN=NULL;
    no_pin_functions.C_SetPIN=NULL;
    hhsm_pkcs11_mock_reset();
    bad=config;
    bad.functions=&no_pin_functions;
    CHECK(hhsm_pkcs11_provider_create(context,&bad,&provider)==HHSM_OK);
    CHECK(hhsm_provider_get_info(provider,&info)==HHSM_OK);
    CHECK((info.capabilities&HHSM_CAP_TOKEN_INIT)==0U);
    CHECK((info.capabilities&HHSM_CAP_SO_PIN)==0U);
    CHECK((info.capabilities&HHSM_CAP_USER_PIN)==0U);
    const uint8_t init_pin[]={'1','2','3','4'};
    CHECK(hhsm_token_init(provider,0U,init_pin,sizeof(init_pin),"NoPin")==HHSM_ERR_NOT_SUPPORTED);
    CHECK(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    provider=NULL;
    hhsm_context_destroy(context);
    CHECK(hhsm_pkcs11_mock_finalize_calls()>=1U);
    return true;
}

static bool test_error_mapping()
{
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_OK)==HHSM_OK);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_HOST_MEMORY)==HHSM_ERR_NO_MEMORY);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_DEVICE_MEMORY)==HHSM_ERR_NO_MEMORY);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_SLOT_ID_INVALID)==HHSM_ERR_SLOT_NOT_FOUND);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_TOKEN_NOT_PRESENT)==HHSM_ERR_TOKEN_NOT_PRESENT);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_DEVICE_REMOVED)==HHSM_ERR_TOKEN_REMOVED);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_TOKEN_WRITE_PROTECTED)==HHSM_ERR_READ_ONLY);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_SESSION_CLOSED)==HHSM_ERR_SESSION_CLOSED);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_SESSION_HANDLE_INVALID)==HHSM_ERR_SESSION_CLOSED);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_SESSION_COUNT)==HHSM_ERR_SESSION_LIMIT);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_SESSION_READ_ONLY)==HHSM_ERR_READ_ONLY);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_PIN_INCORRECT)==HHSM_ERR_PIN_INCORRECT);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_PIN_LOCKED)==HHSM_ERR_PIN_LOCKED);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_USER_PIN_NOT_INITIALIZED)==HHSM_ERR_PIN_NOT_INITIALIZED);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_USER_NOT_LOGGED_IN)==HHSM_ERR_NOT_LOGGED_IN);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_USER_ALREADY_LOGGED_IN)==HHSM_ERR_ALREADY_LOGGED_IN);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_USER_TYPE_INVALID)==HHSM_ERR_ROLE_INVALID);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_OBJECT_HANDLE_INVALID)==HHSM_ERR_INVALID_HANDLE);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_KEY_UNEXTRACTABLE)==HHSM_ERR_POLICY);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_ACTION_PROHIBITED)==HHSM_ERR_POLICY);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_ATTRIBUTE_TYPE_INVALID)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_TEMPLATE_INCOMPLETE)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_DATA_LEN_RANGE)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_ENCRYPTED_DATA_INVALID)==HHSM_ERR_AUTHENTICATION);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_SIGNATURE_INVALID)==HHSM_ERR_AUTHENTICATION);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_WRAPPED_KEY_INVALID)==HHSM_ERR_AUTHENTICATION);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_BUFFER_TOO_SMALL)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_MECHANISM_INVALID)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_FUNCTION_NOT_SUPPORTED)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_OPERATION_ACTIVE)==HHSM_ERR_INVALID_STATE);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_CRYPTOKI_NOT_INITIALIZED)==HHSM_ERR_NOT_INITIALIZED);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_GENERAL_ERROR)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_DEVICE_ERROR)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(hhsm_pkcs11_error_from_ckr(CKR_VENDOR_DEFINED|0x1234U)==HHSM_ERR_PROVIDER_FAILURE);
    return true;
}

static bool test_session_token_pin_and_timeouts()
{
    hhsm_pkcs11_mock_reset();
    Env env;
    env_reset(&env);
    CHECK(env_init(&env)==HHSM_OK);

    hhsm_provider_info_t info;
    CHECK(hhsm_provider_get_info(env.provider,&info)==HHSM_OK);
    CHECK(info.slot_count>=2U);
    size_t slots_required=0U;
    CHECK(hhsm_provider_get_slot_list(env.provider,NULL,&slots_required)==HHSM_OK);
    CHECK(slots_required>=2U);
    hhsm_slot_id_t slot_buffer[4]={0};
    size_t slot_count=1U;
    CHECK(hhsm_provider_get_slot_list(env.provider,slot_buffer,&slot_count)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(slot_count==slots_required);
    CHECK(slots_required<=4U);
    slot_count=4U;
    CHECK(hhsm_provider_get_slot_list(env.provider,slot_buffer,&slot_count)==HHSM_OK);
    CHECK(slot_count==slots_required && slot_buffer[0]==0U && slot_buffer[1]==1U);
    hhsm_slot_info_t slot_info;
    CHECK(hhsm_slot_get_info(env.provider,0U,&slot_info)==HHSM_OK);
    CHECK((slot_info.flags&HHSM_SLOT_FLAG_TOKEN_PRESENT)!=0U);
    CHECK(strstr(slot_info.description,"Mock")!=NULL);
    CHECK(hhsm_slot_get_info(env.provider,999U,&slot_info)==HHSM_ERR_SLOT_NOT_FOUND);

    hhsm_token_info_t token_info;
    CHECK(hhsm_token_get_info(env.provider,0U,&token_info)==HHSM_OK);
    CHECK((token_info.flags&HHSM_TOKEN_FLAG_INITIALIZED)!=0U);
    CHECK((token_info.flags&HHSM_TOKEN_FLAG_USER_PIN_INITIALIZED)!=0U);
    CHECK(strcmp(token_info.label,"MockHSM")==0);
    CHECK(token_info.min_pin_length==4U && token_info.max_pin_length==64U);
    CHECK(token_info.pin_max_tries==3U && token_info.user_pin_retries_left==3U);
    CHECK(hhsm_token_get_info(env.provider,999U,&token_info)==HHSM_ERR_SLOT_NOT_FOUND);

    bool supported=true;
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_AES_GCM,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_SHA256,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_HMAC_SHA256,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_RSA_PSS,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ECDSA,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_EDDSA,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_HKDF,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_RANDOM,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ML_DSA,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ML_KEM,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_SLH_DSA,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_AES_OCB,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_CHACHA20_POLY1305,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_HPKE,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_LMS,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_DES_CBC,&supported)==HHSM_OK && !supported);
    hhsm_mechanism_info_t mech_info;
    CHECK(hhsm_provider_get_mechanism_info(env.provider,HHSM_MECH_AES_GCM,&mech_info)==HHSM_OK);
    CHECK((mech_info.flags&HHSM_MECH_FLAG_AEAD)!=0U);
    CHECK(mech_info.block_size==16U && mech_info.tag_length==16U);
    CHECK(hhsm_provider_get_mechanism_info(env.provider,HHSM_MECH_LMS,&mech_info)==HHSM_ERR_NOT_SUPPORTED);

    /* 会话、登录与PIN管理。 */
    hhsm_session_open_params_t open_params;
    hhsm_session_open_params_init(&open_params);
    open_params.slot_id=0U;
    open_params.flags=HHSM_SESSION_FLAG_READ_WRITE;
    CHECK(hhsm_session_open(env.provider,&open_params,&env.session)==HHSM_OK);
    hhsm_session_info_t session_info;
    CHECK(hhsm_session_get_info(env.session,&session_info)==HHSM_OK);
    CHECK(session_info.state==HHSM_SESSION_STATE_OPEN);
    CHECK(session_info.role==HHSM_ROLE_PUBLIC);
    CHECK((session_info.flags&HHSM_SESSION_FLAG_READ_WRITE)!=0U);
    const uint8_t bad_pin[]={'0','0','0','0'};
    CHECK(hhsm_session_login(env.session,HHSM_ROLE_USER,bad_pin,sizeof(bad_pin))==HHSM_ERR_PIN_INCORRECT);
    const uint8_t user_pin[]={'1','2','3','4'};
    CHECK(hhsm_session_login(env.session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    CHECK(hhsm_session_get_info(env.session,&session_info)==HHSM_OK);
    CHECK(session_info.state==HHSM_SESSION_STATE_LOGGED_IN);
    CHECK(session_info.role==HHSM_ROLE_USER);
    CHECK(hhsm_session_check_permission(env.session,HHSM_PERM_CRYPTO_USE)==HHSM_OK);
    CHECK(audit_has(&env.audit,HHSM_AUDIT_EVENT_SESSION_OPEN,HHSM_OK));
    CHECK(audit_has(&env.audit,HHSM_AUDIT_EVENT_SESSION_LOGIN,HHSM_OK));
    CHECK(audit_has(&env.audit,HHSM_AUDIT_EVENT_AUTH_FAILURE,HHSM_ERR_PIN_INCORRECT));

    /* 第二会话同角色重复登录由会话状态判断成功。 */
    hhsm_session_t *second_session=NULL;
    CHECK(hhsm_session_open(env.provider,&open_params,&second_session)==HHSM_OK);
    CHECK(hhsm_session_login(second_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    CHECK(hhsm_session_get_info(second_session,&session_info)==HHSM_OK);
    CHECK(session_info.state==HHSM_SESSION_STATE_LOGGED_IN);
    CHECK(hhsm_session_logout(second_session)==HHSM_OK);
    CHECK(hhsm_session_get_info(env.session,&session_info)==HHSM_OK);
    CHECK(session_info.state==HHSM_SESSION_STATE_OPEN);
    CHECK(hhsm_session_close(second_session)==HHSM_OK);

    /* SO登录、设置/修改用户PIN。 */
    const uint8_t so_pin[]={'1','2','3','4','5','6'};
    CHECK(hhsm_session_login(env.session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_session_get_info(env.session,&session_info)==HHSM_OK);
    CHECK(session_info.role==HHSM_ROLE_SO);
    CHECK(hhsm_token_uninit(env.session)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(hhsm_token_factory_reset(env.session)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(hhsm_user_pin_unblock(env.session)==HHSM_ERR_NOT_SUPPORTED);
    const uint8_t new_pin[]={'5','6','7','8'};
    CHECK(hhsm_user_pin_set(env.session,new_pin,sizeof(new_pin))==HHSM_OK);
    CHECK(hhsm_session_logout(env.session)==HHSM_OK);
    CHECK(hhsm_session_login(env.session,HHSM_ROLE_USER,new_pin,sizeof(new_pin))==HHSM_OK);
    const uint8_t newer_pin[]={'8','7','6','5'};
    CHECK(hhsm_user_pin_change(env.session,new_pin,sizeof(new_pin),newer_pin,sizeof(newer_pin))==HHSM_OK);
    CHECK(hhsm_session_logout(env.session)==HHSM_OK);
    CHECK(hhsm_session_login(env.session,HHSM_ROLE_USER,new_pin,sizeof(new_pin))==HHSM_ERR_PIN_INCORRECT);
    CHECK(hhsm_session_login(env.session,HHSM_ROLE_USER,newer_pin,sizeof(newer_pin))==HHSM_OK);
    CHECK(hhsm_token_uninit(env.session)==HHSM_ERR_ACCESS_DENIED);
    CHECK(hhsm_token_factory_reset(env.session)==HHSM_ERR_ACCESS_DENIED);
    CHECK(hhsm_user_pin_unblock(env.session)==HHSM_ERR_ACCESS_DENIED);

    /* 未初始化槽位token_init并设置PIN(PKCS#11登录状态按令牌全局，先登出槽位0会话)。 */
    CHECK(hhsm_session_logout(env.session)==HHSM_OK);
    const uint8_t slot1_so_pin[]={'S','O','1','2','3','4'};
    CHECK(hhsm_token_init(env.provider,1U,slot1_so_pin,sizeof(slot1_so_pin),"NewTok")==HHSM_OK);
    hhsm_session_t *slot1_session=NULL;
    hhsm_session_open_params_t slot1_params;
    hhsm_session_open_params_init(&slot1_params);
    slot1_params.slot_id=1U;
    slot1_params.flags=HHSM_SESSION_FLAG_READ_WRITE;
    CHECK(hhsm_session_open(env.provider,&slot1_params,&slot1_session)==HHSM_OK);
    CHECK(hhsm_session_login(slot1_session,HHSM_ROLE_SO,slot1_so_pin,sizeof(slot1_so_pin))==HHSM_OK);
    const uint8_t slot1_user_pin[]={'4','3','2','1'};
    CHECK(hhsm_user_pin_set(slot1_session,slot1_user_pin,sizeof(slot1_user_pin))==HHSM_OK);
    CHECK(hhsm_session_logout(slot1_session)==HHSM_OK);
    CHECK(hhsm_session_login(slot1_session,HHSM_ROLE_USER,slot1_user_pin,sizeof(slot1_user_pin))==HHSM_OK);
    CHECK(hhsm_session_close(slot1_session)==HHSM_OK);
    CHECK(hhsm_token_get_info(env.provider,1U,&token_info)==HHSM_OK);
    CHECK(strcmp(token_info.label,"NewTok")==0);
    CHECK(audit_has(&env.audit,HHSM_AUDIT_EVENT_TOKEN_INIT,HHSM_OK));
    CHECK(audit_has(&env.audit,HHSM_AUDIT_EVENT_USER_PIN_SET,HHSM_OK));
    CHECK(audit_has(&env.audit,HHSM_AUDIT_EVENT_USER_PIN_CHANGE,HHSM_OK));

    /* 令牌移除与会话失效。 */
    hhsm_pkcs11_mock_set_token_present(false);
    CHECK(hhsm_token_get_info(env.provider,0U,&token_info)==HHSM_ERR_TOKEN_NOT_PRESENT);
    CHECK(hhsm_session_get_info(env.session,&session_info)==HHSM_ERR_TOKEN_REMOVED);
    hhsm_pkcs11_mock_set_token_present(true);
    hhsm_pkcs11_mock_invalidate_sessions();
    CHECK(hhsm_session_get_info(env.session,&session_info)==HHSM_ERR_SESSION_CLOSED);
    CHECK(hhsm_session_close(env.session)==HHSM_OK);
    env.session=NULL;

    /* 会话超时。 */
    CHECK(env_destroy(&env));
    hhsm_pkcs11_mock_reset();
    env_reset(&env);
    env.stats.now_ms.store(1000U);
    CHECK(env_init(&env,0U,500U,4U)==HHSM_OK);
    CHECK(open_user(&env));
    env.stats.now_ms.fetch_add(600U);
    CHECK(hhsm_session_get_info(env.session,&session_info)==HHSM_OK);
    CHECK(session_info.state==HHSM_SESSION_STATE_EXPIRED);
    CHECK(hhsm_session_check_permission(env.session,HHSM_PERM_CRYPTO_USE)==HHSM_ERR_SESSION_EXPIRED);
    CHECK(audit_has(&env.audit,HHSM_AUDIT_EVENT_SESSION_EXPIRED,HHSM_ERR_SESSION_EXPIRED));
    CHECK(env_destroy(&env));
    return true;
}

static bool test_objects_lifecycle()
{
    hhsm_pkcs11_mock_reset();
    Env env;
    env_reset(&env);
    CHECK(env_init(&env)==HHSM_OK);
    CHECK(open_user(&env));

    const uint8_t data_material[]="pkcs11 data object";
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(tmpl.label,sizeof(tmpl.label),"DataOne");
    tmpl.id[0]=0x11U; tmpl.id[1]=0x22U; tmpl.id_length=2U;
    tmpl.material=data_material;
    tmpl.material_length=sizeof(data_material);
    hhsm_object_t *data_object=NULL;
    CHECK(hhsm_object_create(env.session,&tmpl,&data_object)==HHSM_OK);
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(data_object,&attrs)==HHSM_OK);
    CHECK(attrs.object_id!=0U);
    CHECK(attrs.object_class==HHSM_OBJECT_CLASS_DATA);
    CHECK(attrs.material_length==sizeof(data_material));
    CHECK(strcmp(attrs.label,"DataOne")==0);
    CHECK(attrs.id_length==2U && attrs.id[0]==0x11U && attrs.id[1]==0x22U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_EXTRACTABLE)!=0U);

    size_t export_length=0U;
    CHECK(hhsm_object_export(data_object,NULL,0U,&export_length)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(export_length==sizeof(data_material));
    uint8_t export_buffer[64];
    size_t small_export=4U;
    CHECK(hhsm_object_export(data_object,export_buffer,small_export,&small_export)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(small_export==sizeof(data_material));
    CHECK(hhsm_object_export(data_object,export_buffer,sizeof(export_buffer),&export_length)==HHSM_OK);
    CHECK(export_length==sizeof(data_material));
    CHECK(memcmp(export_buffer,data_material,export_length)==0);

    /* 查找/打开/引用占用与销毁。 */
    hhsm_object_find_params_t filter;
    hhsm_object_find_params_init(&filter);
    filter.match_flags=HHSM_OBJECT_FIND_MATCH_CLASS|HHSM_OBJECT_FIND_MATCH_LABEL|HHSM_OBJECT_FIND_MATCH_ID;
    filter.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(filter.label,sizeof(filter.label),"DataOne");
    filter.id[0]=0x11U; filter.id[1]=0x22U; filter.id_length=2U;
    hhsm_object_id_t ids[4]={0};
    size_t count=0U;
    CHECK(hhsm_object_find(env.session,&filter,NULL,&count)==HHSM_OK);
    CHECK(count==1U);
    count=4U;
    CHECK(hhsm_object_find(env.session,&filter,ids,&count)==HHSM_OK);
    CHECK(count==1U && ids[0]==attrs.object_id);
    filter.label[0]='X';
    count=4U;
    CHECK(hhsm_object_find(env.session,&filter,ids,&count)==HHSM_OK);
    CHECK(count==0U);
    filter.match_flags=0U;
    filter.object_class=HHSM_OBJECT_CLASS_NONE;
    filter.id_length=0U;
    filter.label[0]='\0';
    hhsm_object_t *opened=NULL;
    CHECK(hhsm_object_open(env.session,attrs.object_id,&opened)==HHSM_OK);
    CHECK(opened!=data_object);
    hhsm_object_t *opened2=NULL;
    CHECK(hhsm_object_open(env.session,attrs.object_id,&opened2)==HHSM_OK);
    CHECK(hhsm_object_destroy(data_object)==HHSM_ERR_BUSY);
    CHECK(hhsm_object_close(opened2)==HHSM_OK);
    CHECK(hhsm_object_close(opened)==HHSM_OK);
    CHECK(hhsm_object_open(env.session,999999U,&opened)==HHSM_ERR_NOT_FOUND);

    /* 属性更新与错误回滚。 */
    hhsm_object_update_params_t update;
    hhsm_object_update_params_init(&update);
    update.update_mask=HHSM_OBJECT_UPDATE_LABEL|HHSM_OBJECT_UPDATE_ID;
    snprintf(update.label,sizeof(update.label),"DataRenamed");
    update.id[0]=0x33U; update.id_length=1U;
    CHECK(hhsm_object_update_attributes(data_object,&update,&attrs)==HHSM_OK);
    CHECK(strcmp(attrs.label,"DataRenamed")==0);
    CHECK(attrs.id_length==1U && attrs.id[0]==0x33U);
    CHECK(attrs.generation==2U);
    uint32_t old_generation=attrs.generation;
    hhsm_pkcs11_mock_set_fault(HHSM_PKCS11_MOCK_FAULT_SET_ATTR);
    update.update_mask=HHSM_OBJECT_UPDATE_LABEL;
    snprintf(update.label,sizeof(update.label),"ShouldFail");
    CHECK(hhsm_object_update_attributes(data_object,&update,&attrs)==HHSM_ERR_PROVIDER_FAILURE);
    hhsm_pkcs11_mock_set_fault(0U);
    CHECK(hhsm_object_get_attributes(data_object,&attrs)==HHSM_OK);
    CHECK(strcmp(attrs.label,"DataRenamed")==0);
    CHECK(attrs.generation==old_generation);
    update.update_mask=0x80000000U;
    CHECK(hhsm_object_update_attributes(data_object,&update,&attrs)==HHSM_ERR_INVALID_ARGUMENT);

    /* 模板校验。 */
    hhsm_object_t *bad_object=NULL;
    hhsm_object_template_t bad=tmpl;
    bad.object_class=HHSM_OBJECT_CLASS_NONE;
    CHECK(hhsm_object_create(env.session,&bad,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(bad_object==NULL);
    bad=tmpl;
    bad.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    bad.algorithm=HHSM_MECH_NONE;
    CHECK(hhsm_object_create(env.session,&bad,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);
    bad=tmpl;
    bad.flags=0x80000000U;
    CHECK(hhsm_object_create(env.session,&bad,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);
    bad=tmpl;
    memset(bad.label,'L',sizeof(bad.label));
    CHECK(hhsm_object_create(env.session,&bad,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);
    bad=tmpl;
    bad.algorithm=(hhsm_mechanism_t)0x7FFFFFFF;
    CHECK(hhsm_object_create(env.session,&bad,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);
    bad=tmpl;
    bad.material=NULL;
    bad.material_length=0U;
    CHECK(hhsm_object_create(env.session,&bad,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);
    hhsm_object_template_t bad_import=tmpl;
    bad_import.material=NULL;
    CHECK(hhsm_object_import(env.session,&bad_import,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);

    /* 密钥对象：导入/生成/更新/复制/轮换/销毁。 */
    const hhsm_mechanism_t gcm_allowed[1]={HHSM_MECH_AES_GCM};
    const uint8_t key_material[16]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
    hhsm_object_t *secret=NULL;
    CHECK(import_secret(&env,HHSM_MECH_AES_GCM,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
            gcm_allowed,1U,"SecretAes",key_material,sizeof(key_material),
            HHSM_OBJECT_FLAG_EXTRACTABLE|HHSM_OBJECT_FLAG_COPYABLE,&secret));
    CHECK(hhsm_object_get_attributes(secret,&attrs)==HHSM_OK);
    hhsm_object_id_t secret_id=attrs.object_id;
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_EXTRACTABLE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)==0U);
    CHECK(attrs.material_length==sizeof(key_material));
    export_length=0U;
    CHECK(hhsm_object_export(secret,NULL,0U,&export_length)==HHSM_ERR_POLICY);
    CHECK(hhsm_object_check_operation(secret,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_GCM)==HHSM_OK);
    CHECK(hhsm_object_check_operation(secret,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_GCM)==HHSM_OK);
    CHECK(hhsm_object_check_operation(secret,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_AES_GCM)==HHSM_ERR_POLICY);
    CHECK(hhsm_object_check_operation(secret,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_CBC)==HHSM_ERR_POLICY);
    update.update_mask=HHSM_OBJECT_UPDATE_LABEL;
    snprintf(update.label,sizeof(update.label),"SecretAes2");
    CHECK(hhsm_object_update_attributes(secret,&update,&attrs)==HHSM_OK);
    CHECK(strcmp(attrs.label,"SecretAes2")==0);

    /* 复制。 */
    hhsm_object_copy_params_t copy_params;
    hhsm_object_copy_params_init(&copy_params);
    copy_params.flags=HHSM_OBJECT_COPY_FLAG_SET_LABEL;
    snprintf(copy_params.label,sizeof(copy_params.label),"SecretCopy");
    hhsm_object_t *copy_object=NULL;
    CHECK(hhsm_object_copy(secret,&copy_params,&copy_object)==HHSM_OK);
    CHECK(copy_object!=NULL);
    hhsm_object_attributes_t copy_attrs;
    CHECK(hhsm_object_get_attributes(copy_object,&copy_attrs)==HHSM_OK);
    CHECK(copy_attrs.object_id!=attrs.object_id);
    CHECK(strcmp(copy_attrs.label,"SecretCopy")==0);
    CHECK(hhsm_object_close(copy_object)==HHSM_OK);

    /* 轮换版本冲突与成功路径。 */
    hhsm_object_rotate_params_t rotate;
    hhsm_object_rotate_params_init(&rotate);
    const uint8_t new_material[16]={15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0};
    rotate.expected_generation=attrs.generation+1U;
    rotate.new_material=new_material; rotate.new_material_length=sizeof(new_material);
    CHECK(hhsm_object_rotate(secret,&rotate,&attrs)==HHSM_ERR_CONFLICT);
    CHECK(hhsm_object_get_attributes(secret,&attrs)==HHSM_OK);
    rotate.expected_generation=attrs.generation;
    uint32_t prior_generation=attrs.generation;
    CHECK(hhsm_object_rotate(secret,&rotate,&attrs)==HHSM_OK);
    CHECK(attrs.generation==prior_generation+1U);
    CHECK(attrs.material_length==sizeof(new_material));

    /* 不可逆安全标志。 */
    update.update_mask=HHSM_OBJECT_UPDATE_FLAGS;
    update.flags=HHSM_OBJECT_FLAG_SENSITIVE|HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE|
                 HHSM_OBJECT_FLAG_MODIFIABLE|HHSM_OBJECT_FLAG_DESTROYABLE;
    CHECK(hhsm_object_update_attributes(secret,&update,&attrs)==HHSM_OK);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_EXTRACTABLE)==0U);
    update.update_mask=HHSM_OBJECT_UPDATE_FLAGS;
    update.flags=HHSM_OBJECT_FLAG_SENSITIVE|HHSM_OBJECT_FLAG_EXTRACTABLE|HHSM_OBJECT_FLAG_MODIFIABLE;
    CHECK(hhsm_object_update_attributes(secret,&update,&attrs)==HHSM_ERR_POLICY);

    /* 生成密钥与不支持对象。 */
    hhsm_object_t *generated=NULL;
    hhsm_mechanism_params_t gen_params;
    hhsm_mechanism_params_init(&gen_params);
    gen_params.mechanism=HHSM_MECH_AES_GCM;
    gen_params.key_bits=256U;
    CHECK(generate_object(&env,HHSM_OBJECT_CLASS_SECRET_KEY,HHSM_MECH_AES_GCM,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,gcm_allowed,1U,"GeneratedAes",
            &gen_params,0U,&generated));
    CHECK(hhsm_object_get_attributes(generated,&attrs)==HHSM_OK);
    CHECK(attrs.material_length==32U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
    hhsm_object_t *bad_generate=NULL;
    hhsm_mechanism_params_t bad_params=gen_params;
    bad_params.key_bits=0xFFFFFFFFU;
    hhsm_object_template_t bad_gen_tmpl;
    hhsm_object_template_init(&bad_gen_tmpl);
    bad_gen_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    bad_gen_tmpl.algorithm=HHSM_MECH_AES_GCM;
    bad_gen_tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT;
    bad_gen_tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_GCM;
    bad_gen_tmpl.allowed_mechanism_count=1U;
    snprintf(bad_gen_tmpl.label,sizeof(bad_gen_tmpl.label),"BadGen");
    bad_gen_tmpl.parameters=&bad_params;
    CHECK(hhsm_object_generate(env.session,&bad_gen_tmpl,&bad_generate)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(bad_generate==NULL);
    hhsm_object_template_t gen_tmpl;
    hhsm_object_template_init(&gen_tmpl);
    gen_tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    gen_tmpl.algorithm=HHSM_MECH_LMS;
    gen_tmpl.usage=HHSM_OBJECT_USAGE_SIGN;
    gen_tmpl.allowed_mechanisms[0]=HHSM_MECH_LMS;
    gen_tmpl.allowed_mechanism_count=1U;
    snprintf(gen_tmpl.label,sizeof(gen_tmpl.label),"LmsUnsupported");
    CHECK(hhsm_object_generate(env.session,&gen_tmpl,&bad_generate)==HHSM_ERR_NOT_SUPPORTED);

    /* 销毁：对象关闭后才能销毁，之后按ID打开为NOT_FOUND。 */
    CHECK(hhsm_object_destroy(secret)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(secret,&attrs)==HHSM_ERR_INVALID_HANDLE);
    CHECK(hhsm_object_open(env.session,secret_id,&opened)==HHSM_ERR_NOT_FOUND);
    CHECK(hhsm_object_close(secret)==HHSM_OK);
    CHECK(hhsm_object_destroy(data_object)==HHSM_OK);
    CHECK(hhsm_object_close(data_object)==HHSM_OK);
    CHECK(hhsm_object_destroy(generated)==HHSM_OK);
    CHECK(hhsm_object_close(generated)==HHSM_OK);
    CHECK(env_destroy(&env));
    return true;
}

static bool run_aead_stream(hhsm_session_t *session,hhsm_object_t *key,hhsm_operation_kind_t kind,
        const hhsm_mechanism_params_t *base_params,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length,
        uint8_t *tag_out,size_t *tag_out_length)
{
    hhsm_mechanism_params_t params=*base_params;
    params.kind=kind;
    params.tag_out=tag_out;
    params.tag_out_capacity=(tag_out!=NULL)?16U:0U;
    params.tag_out_length=tag_out_length;
    hhsm_mechanism_operation_t *op=NULL;
    if(hhsm_mechanism_operation_open(session,key,&params,&op)!=HHSM_OK) return false;
    size_t part1=0U,part2=0U,final_len=0U;
    size_t mid=input_length/2U;
    if(hhsm_mechanism_operation_update(op,input,mid,output,output_capacity,&part1)!=HHSM_OK)
    {
        (void)hhsm_mechanism_operation_abort(op);
        return false;
    }
    if(hhsm_mechanism_operation_update(op,input+mid,input_length-mid,output+part1,output_capacity-part1,&part2)!=HHSM_OK)
    {
        (void)hhsm_mechanism_operation_abort(op);
        return false;
    }
    hhsm_error_t err=hhsm_mechanism_operation_final(op,output+part1+part2,output_capacity-part1-part2,&final_len);
    (void)hhsm_mechanism_operation_abort(op);
    if(err!=HHSM_OK) return false;
    *output_length=part1+part2+final_len;
    return true;
}

static bool test_symmetric_digest_mac_rng()
{
    hhsm_pkcs11_mock_reset();
    Env env;
    env_reset(&env);
    CHECK(env_init(&env)==HHSM_OK);
    CHECK(open_user(&env));

    const uint8_t key_material[32]={
        0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,
        0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x1A,0x1B,0x1C,0x1D,0x1E,0x1F
    };
    const uint8_t nonce[12]={1,2,3,4,5,6,7,8,9,10,11,12};
    const uint8_t aad[]="additional";
    const uint8_t message[]="pkcs11 symmetric message";
    uint8_t plaintext[64];
    memset(plaintext,0x5A,sizeof(plaintext));
    uint8_t ciphertext[128],decrypted[128],tag[16];
    size_t cipher_len=0U,plain_len=0U,tag_len=0U;

    /* AES-GCM one-shot + 分段。 */
    const hhsm_mechanism_t gcm_allowed[1]={HHSM_MECH_AES_GCM};
    hhsm_object_t *gcm_key=NULL;
    CHECK(import_secret(&env,HHSM_MECH_AES_GCM,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
            gcm_allowed,1U,"GcmKey",key_material,32U,0U,&gcm_key));
    hhsm_mechanism_info_t mech_info;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_GCM;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.nonce=nonce; params.nonce_length=sizeof(nonce);
    params.aad=aad; params.aad_length=sizeof(aad)-1U;
    params.tag_out=tag; params.tag_out_capacity=sizeof(tag); params.tag_out_length=&tag_len;
    CHECK(object_use_simple(gcm_key,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_GCM,&params,
            plaintext,sizeof(plaintext),ciphertext,sizeof(ciphertext),&cipher_len)==HHSM_OK);
    CHECK(cipher_len==sizeof(plaintext) && tag_len==16U);
    hhsm_pkcs11_mock_trace_t trace;
    hhsm_pkcs11_mock_get_trace(&trace);
    CHECK(trace.last_mechanism==CKM_AES_GCM);
    CHECK(trace.last_param_length==sizeof(CK_GCM_PARAMS));
    CHECK(trace.gcm_iv_length==sizeof(nonce));
    CHECK(memcmp(trace.gcm_iv,nonce,sizeof(nonce))==0);
    CHECK(trace.gcm_aad_length==sizeof(aad)-1U);
    CHECK(trace.gcm_tag_bits==128U);
    hhsm_mechanism_params_t dec_params;
    hhsm_mechanism_params_init(&dec_params);
    dec_params.kind=HHSM_OPERATION_KIND_DECRYPT;
    dec_params.nonce=nonce; dec_params.nonce_length=sizeof(nonce);
    dec_params.aad=aad; dec_params.aad_length=sizeof(aad)-1U;
    dec_params.tag=tag; dec_params.tag_length=tag_len;
    CHECK(object_use_simple(gcm_key,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_GCM,&dec_params,
            ciphertext,cipher_len,decrypted,sizeof(decrypted),&plain_len)==HHSM_OK);
    CHECK(plain_len==sizeof(plaintext) && memcmp(plaintext,decrypted,sizeof(plaintext))==0);
    uint8_t bad_tag[16];
    memcpy(bad_tag,tag,sizeof(bad_tag)); bad_tag[0]^=1U;
    dec_params.tag=bad_tag;
    memset(decrypted,0xAA,sizeof(decrypted));
    CHECK(object_use_simple(gcm_key,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_GCM,&dec_params,
            ciphertext,cipher_len,decrypted,sizeof(decrypted),&plain_len)==HHSM_ERR_AUTHENTICATION);
    CHECK(plain_len==0U);
    for(size_t i=0;i<sizeof(decrypted);i++) CHECK(decrypted[i]==0U);
    /* 模块以CKR_GENERAL_ERROR报告AEAD认证失败时同样归一化为认证失败。 */
    hhsm_pkcs11_mock_set_fault(HHSM_PKCS11_MOCK_FAULT_DECRYPT_DATA);
    memset(decrypted,0xAA,sizeof(decrypted));
    CHECK(object_use_simple(gcm_key,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_GCM,&dec_params,
            ciphertext,cipher_len,decrypted,sizeof(decrypted),&plain_len)==HHSM_ERR_AUTHENTICATION);
    hhsm_pkcs11_mock_set_fault(0U);
    CHECK(plain_len==0U);
    for(size_t i=0;i<sizeof(decrypted);i++) CHECK(decrypted[i]==0U);

    /* 分段AEAD跨机制操作。 */
    uint8_t stream_tag[16];
    size_t stream_tag_len=0U;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_GCM;
    params.nonce=nonce; params.nonce_length=sizeof(nonce);
    params.aad=aad; params.aad_length=sizeof(aad)-1U;
    CHECK(run_aead_stream(env.session,gcm_key,HHSM_OPERATION_KIND_ENCRYPT,&params,
            plaintext,sizeof(plaintext),ciphertext,sizeof(ciphertext),&cipher_len,
            stream_tag,&stream_tag_len));
    CHECK(cipher_len==sizeof(plaintext) && stream_tag_len==16U);
    hhsm_mechanism_params_init(&dec_params);
    dec_params.mechanism=HHSM_MECH_AES_GCM;
    dec_params.nonce=nonce; dec_params.nonce_length=sizeof(nonce);
    dec_params.aad=aad; dec_params.aad_length=sizeof(aad)-1U;
    dec_params.tag=stream_tag; dec_params.tag_length=stream_tag_len;
    CHECK(run_aead_stream(env.session,gcm_key,HHSM_OPERATION_KIND_DECRYPT,&dec_params,
            ciphertext,cipher_len,decrypted,sizeof(decrypted),&plain_len,NULL,NULL));
    CHECK(plain_len==sizeof(plaintext) && memcmp(plaintext,decrypted,sizeof(plaintext))==0);

    /* AES-CBC/CTR流式。 */
    const hhsm_mechanism_t cbc_allowed[1]={HHSM_MECH_AES_CBC};
    hhsm_object_t *cbc_key=NULL;
    CHECK(import_secret(&env,HHSM_MECH_AES_CBC,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
            cbc_allowed,1U,"CbcKey",key_material,16U,0U,&cbc_key));
    uint8_t iv[16]={0};
    for(size_t i=0;i<sizeof(iv);i++) iv[i]=(uint8_t)(i+1U);
    hhsm_mechanism_operation_t *op=NULL;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_CBC;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.iv=iv; params.iv_length=sizeof(iv);
    CHECK(hhsm_mechanism_operation_open(env.session,cbc_key,&params,&op)==HHSM_OK);
    size_t out1=0U,out2=0U,final_len=0U;
    CHECK(hhsm_mechanism_operation_update(op,plaintext,16U,ciphertext,32U,&out1)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,plaintext+16U,16U,ciphertext+out1,32U-out1,&out2)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,ciphertext+out1+out2,32U-out1-out2,&final_len)==HHSM_OK);
    CHECK((out1+out2+final_len)==32U);
    (void)hhsm_mechanism_operation_abort(op);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_CBC;
    params.kind=HHSM_OPERATION_KIND_DECRYPT;
    params.iv=iv; params.iv_length=sizeof(iv);
    CHECK(hhsm_mechanism_operation_open(env.session,cbc_key,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,ciphertext,32U,decrypted,32U,&out1)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,decrypted+out1,32U-out1,&final_len)==HHSM_OK);
    CHECK((out1+final_len)==32U && memcmp(decrypted,plaintext,32U)==0);
    (void)hhsm_mechanism_operation_abort(op);
    /* 非整块失败。 */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_CBC;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.iv=iv; params.iv_length=sizeof(iv);
    CHECK(hhsm_mechanism_operation_open(env.session,cbc_key,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,plaintext,15U,ciphertext,16U,&out1)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,ciphertext+out1,16U-out1,&final_len)==HHSM_ERR_INVALID_ARGUMENT);
    (void)hhsm_mechanism_operation_abort(op);

    const hhsm_mechanism_t ctr_allowed[1]={HHSM_MECH_AES_CTR};
    hhsm_object_t *ctr_key=NULL;
    CHECK(import_secret(&env,HHSM_MECH_AES_CTR,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
            ctr_allowed,1U,"CtrKey",key_material,16U,0U,&ctr_key));
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.iv=iv; params.iv_length=sizeof(iv);
    CHECK(object_use_simple(ctr_key,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_CTR,&params,
            plaintext,23U,ciphertext,sizeof(ciphertext),&cipher_len)==HHSM_OK);
    CHECK(cipher_len==23U);
    hhsm_pkcs11_mock_get_trace(&trace);
    CHECK(trace.last_mechanism==CKM_AES_CTR);
    CHECK(memcmp(trace.gcm_iv,iv,16U)==0);
    params.kind=HHSM_OPERATION_KIND_DECRYPT;
    CHECK(object_use_simple(ctr_key,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_CTR,&params,
            ciphertext,cipher_len,decrypted,sizeof(decrypted),&plain_len)==HHSM_OK);
    CHECK(plain_len==23U && memcmp(decrypted,plaintext,23U)==0);

    /* AES-CCM。 */
    const hhsm_mechanism_t ccm_allowed[1]={HHSM_MECH_AES_CCM};
    hhsm_object_t *ccm_key=NULL;
    CHECK(import_secret(&env,HHSM_MECH_AES_CCM,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
            ccm_allowed,1U,"CcmKey",key_material,16U,0U,&ccm_key));
    uint8_t ccm_nonce[12]={9,8,7,6,5,4,3,2,1,0,1,2};
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_CCM;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.nonce=ccm_nonce; params.nonce_length=sizeof(ccm_nonce);
    params.aad=aad; params.aad_length=sizeof(aad)-1U;
    params.tag_out=tag; params.tag_out_capacity=sizeof(tag); params.tag_out_length=&tag_len;
    CHECK(object_use_simple(ccm_key,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_CCM,&params,
            plaintext,21U,ciphertext,sizeof(ciphertext),&cipher_len)==HHSM_OK);
    CHECK(cipher_len==21U && tag_len==16U);
    hhsm_pkcs11_mock_get_trace(&trace);
    CHECK(trace.last_mechanism==CKM_AES_CCM);
    CHECK(trace.gcm_tag_bits==128U);
    CHECK(trace.gcm_iv_length==sizeof(ccm_nonce));
    hhsm_mechanism_params_init(&dec_params);
    dec_params.mechanism=HHSM_MECH_AES_CCM;
    dec_params.kind=HHSM_OPERATION_KIND_DECRYPT;
    dec_params.nonce=ccm_nonce; dec_params.nonce_length=sizeof(ccm_nonce);
    dec_params.aad=aad; dec_params.aad_length=sizeof(aad)-1U;
    dec_params.tag=tag; dec_params.tag_length=tag_len;
    CHECK(object_use_simple(ccm_key,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_CCM,&dec_params,
            ciphertext,cipher_len,decrypted,sizeof(decrypted),&plain_len)==HHSM_OK);
    CHECK(plain_len==21U && memcmp(decrypted,plaintext,21U)==0);

    /* AES-CTS（无标签一次性）。 */
    const hhsm_mechanism_t cts_allowed[1]={HHSM_MECH_AES_CTS};
    hhsm_object_t *cts_key=NULL;
    CHECK(import_secret(&env,HHSM_MECH_AES_CTS,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
            cts_allowed,1U,"CtsKey",key_material,16U,0U,&cts_key));
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_CTS;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.iv=iv; params.iv_length=sizeof(iv);
    CHECK(object_use_simple(cts_key,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_CTS,&params,
            plaintext,20U,ciphertext,sizeof(ciphertext),&cipher_len)==HHSM_OK);
    CHECK(cipher_len==20U);
    hhsm_mechanism_params_init(&dec_params);
    dec_params.mechanism=HHSM_MECH_AES_CTS;
    dec_params.kind=HHSM_OPERATION_KIND_DECRYPT;
    dec_params.iv=iv; dec_params.iv_length=sizeof(iv);
    CHECK(object_use_simple(cts_key,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_CTS,&dec_params,
            ciphertext,cipher_len,decrypted,sizeof(decrypted),&plain_len)==HHSM_OK);
    CHECK(plain_len==20U && memcmp(decrypted,plaintext,20U)==0);

    /* AES密钥包装直接机制操作(WRAP/UNWRAP)。 */
    const hhsm_mechanism_t wrap_allowed[2]={HHSM_MECH_AES_KEY_WRAP,HHSM_MECH_AES_KEY_WRAP_PAD};
    hhsm_object_t *wrap_key=NULL;
    CHECK(import_secret(&env,HHSM_MECH_AES_GCM,HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP,
            wrap_allowed,2U,"WrapMechKey",key_material,32U,0U,&wrap_key));
    const uint8_t raw_key_data[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    uint8_t wrapped[64],unwrapped[64];
    size_t wrapped_len=0U,unwrapped_len=0U;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_KEY_WRAP;
    params.kind=HHSM_OPERATION_KIND_WRAP;
    CHECK(object_use_simple(wrap_key,HHSM_OPERATION_KIND_WRAP,HHSM_MECH_AES_KEY_WRAP,&params,
            raw_key_data,sizeof(raw_key_data),wrapped,sizeof(wrapped),&wrapped_len)==HHSM_OK);
    CHECK(wrapped_len==sizeof(raw_key_data)+8U);
    params.kind=HHSM_OPERATION_KIND_UNWRAP;
    CHECK(object_use_simple(wrap_key,HHSM_OPERATION_KIND_UNWRAP,HHSM_MECH_AES_KEY_WRAP,&params,
            wrapped,wrapped_len,unwrapped,sizeof(unwrapped),&unwrapped_len)==HHSM_OK);
    CHECK(unwrapped_len==sizeof(raw_key_data) && memcmp(unwrapped,raw_key_data,unwrapped_len)==0);
    wrapped[wrapped_len-1U]^=1U;
    CHECK(object_use_simple(wrap_key,HHSM_OPERATION_KIND_UNWRAP,HHSM_MECH_AES_KEY_WRAP,&params,
            wrapped,wrapped_len,unwrapped,sizeof(unwrapped),&unwrapped_len)==HHSM_ERR_AUTHENTICATION);
    CHECK(unwrapped_len==0U);

    /* 摘要流式与一次性、策略拒绝。 */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_SHA256;
    params.kind=HHSM_OPERATION_KIND_DIGEST;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,message,3U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,message+3U,sizeof(message)-1U-3U,NULL,0U,NULL)==HHSM_OK);
    uint8_t digest[64];
    size_t digest_len=0U;
    CHECK(hhsm_mechanism_operation_final(op,digest,sizeof(digest),&digest_len)==HHSM_OK);
    CHECK(digest_len==32U);
    CHECK(hhsm_mechanism_operation_update(op,message,1U,NULL,0U,NULL)==HHSM_ERR_INVALID_STATE);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    hhsm_pkcs11_mock_get_trace(&trace);
    CHECK(trace.last_mechanism==CKM_SHA256);
    uint8_t digest2[64];
    size_t digest2_len=0U;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,message,sizeof(message)-1U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,digest2,sizeof(digest2),&digest2_len)==HHSM_OK);
    CHECK(digest2_len==digest_len && memcmp(digest,digest2,digest2_len)==0);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_MD5;
    params.kind=HHSM_OPERATION_KIND_DIGEST;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_ERR_POLICY);

    /* HMAC/CMAC sign/verify与分段。 */
    const hhsm_mechanism_t hmac_allowed[1]={HHSM_MECH_HMAC_SHA256};
    const uint8_t hmac_material[32]={0xAA};
    hhsm_object_t *hmac_key_obj=NULL;
    CHECK(import_secret(&env,HHSM_MECH_HMAC_SHA256,HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_VERIFY,
            hmac_allowed,1U,"HmacKey",hmac_material,32U,0U,&hmac_key_obj));
    uint8_t mac[32];
    size_t mac_len=0U;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_HMAC_SHA256;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    CHECK(object_use_simple(hmac_key_obj,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_HMAC_SHA256,&params,
            message,sizeof(message)-1U,mac,sizeof(mac),&mac_len)==HHSM_OK);
    CHECK(mac_len==32U);
    hhsm_pkcs11_mock_get_trace(&trace);
    CHECK(trace.last_mechanism==CKM_SHA256_HMAC);
    hhsm_mechanism_params_t verify_params;
    hhsm_mechanism_params_init(&verify_params);
    verify_params.mechanism=HHSM_MECH_HMAC_SHA256;
    verify_params.kind=HHSM_OPERATION_KIND_VERIFY;
    verify_params.tag=mac; verify_params.tag_length=mac_len;
    size_t verify_len=0U;
    CHECK(object_use_simple(hmac_key_obj,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_HMAC_SHA256,&verify_params,
            message,sizeof(message)-1U,ciphertext,sizeof(ciphertext),&verify_len)==HHSM_OK);
    CHECK(verify_len==0U);
    uint8_t bad_mac[32];
    memcpy(bad_mac,mac,sizeof(bad_mac)); bad_mac[3]^=1U;
    verify_params.tag=bad_mac;
    CHECK(object_use_simple(hmac_key_obj,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_HMAC_SHA256,&verify_params,
            message,sizeof(message)-1U,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_HMAC_SHA256;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    CHECK(hhsm_mechanism_operation_open(env.session,hmac_key_obj,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,message,5U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,message+5U,sizeof(message)-1U-5U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,mac,sizeof(mac),&mac_len)==HHSM_OK);
    CHECK(mac_len==32U);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    hhsm_mechanism_params_init(&verify_params);
    verify_params.mechanism=HHSM_MECH_HMAC_SHA256;
    verify_params.kind=HHSM_OPERATION_KIND_VERIFY;
    verify_params.tag=mac; verify_params.tag_length=mac_len;
    CHECK(hhsm_mechanism_operation_open(env.session,hmac_key_obj,&verify_params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,message,5U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,message+5U,sizeof(message)-1U-5U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,NULL,0U,&verify_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    /* RNG */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RANDOM;
    params.kind=HHSM_OPERATION_KIND_RANDOM;
    params.output_length=32U;
    uint8_t random_data[32]={0};
    size_t random_len=0U;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,random_data,sizeof(random_data),&random_len)==HHSM_OK);
    CHECK(random_len==32U);
    bool nonzero=false;
    for(size_t i=0;i<32U;i++) if(random_data[i]!=0U) nonzero=true;
    CHECK(nonzero);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);

    /* 禁用机制后拒绝。 */
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_AES_GCM,false);
    bool supported=false;
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_AES_GCM,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_provider_get_mechanism_info(env.provider,HHSM_MECH_AES_GCM,&mech_info)==HHSM_ERR_NOT_SUPPORTED);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_GCM;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.nonce=nonce; params.nonce_length=sizeof(nonce);
    CHECK(object_use_simple(gcm_key,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_GCM,&params,
            plaintext,16U,ciphertext,sizeof(ciphertext),&cipher_len)==HHSM_ERR_NOT_SUPPORTED);
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_AES_GCM,true);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_AES_GCM,&supported)==HHSM_OK && supported);

    CHECK(close_object(gcm_key));
    CHECK(close_object(cbc_key));
    CHECK(close_object(ctr_key));
    CHECK(close_object(ccm_key));
    CHECK(close_object(cts_key));
    CHECK(close_object(wrap_key));
    CHECK(close_object(hmac_key_obj));
    CHECK(env_destroy(&env));
    return true;
}

static bool test_asymmetric_and_derive()
{
    hhsm_pkcs11_mock_reset();
    Env env;
    env_reset(&env);
    CHECK(env_init(&env)==HHSM_OK);
    CHECK(open_user(&env));

    /* RSA 生成/公钥导出/导入/签名验签/加解密。 */
    const hhsm_mechanism_t rsa_allowed[4]={
        HHSM_MECH_RSA_PKCS1_V15,HHSM_MECH_RSA_PSS,HHSM_MECH_RSA_OAEP,HHSM_MECH_RSA_RSASVE
    };
    hhsm_mechanism_params_t gen_params;
    hhsm_mechanism_params_init(&gen_params);
    gen_params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    gen_params.key_bits=1024U;
    gen_params.public_exponent=65537U;
    hhsm_object_t *rsa_priv=NULL;
    CHECK(generate_object(&env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_RSA_PKCS1_V15,
            HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT,rsa_allowed,4U,"RsaPriv",
            &gen_params,0U,&rsa_priv));
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(rsa_priv,&attrs)==HHSM_OK);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
    size_t public_len=0U;
    CHECK(hhsm_object_export_public_key(rsa_priv,NULL,0U,&public_len)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(public_len>0U);
    uint8_t public_blob[1024];
    size_t public_blob_len=0U;
    CHECK(hhsm_object_export_public_key(rsa_priv,public_blob,sizeof(public_blob),&public_blob_len)==HHSM_OK);
    CHECK(public_blob_len==public_len);
    CHECK(memcmp(public_blob,"HHSK",4U)==0);
    /* 私钥对象可通过其公钥导出构造公钥对象。 */
    hhsm_object_template_t pub_tmpl;
    hhsm_object_template_init(&pub_tmpl);
    pub_tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    pub_tmpl.algorithm=HHSM_MECH_RSA_PKCS1_V15;
    pub_tmpl.usage=HHSM_OBJECT_USAGE_VERIFY|HHSM_OBJECT_USAGE_ENCRYPT;
    pub_tmpl.allowed_mechanism_count=4U;
    for(size_t i=0;i<4U;i++) pub_tmpl.allowed_mechanisms[i]=rsa_allowed[i];
    snprintf(pub_tmpl.label,sizeof(pub_tmpl.label),"RsaPub");
    pub_tmpl.material=public_blob;
    pub_tmpl.material_length=public_blob_len;
    hhsm_object_t *rsa_pub=NULL;
    CHECK(hhsm_object_import(env.session,&pub_tmpl,&rsa_pub)==HHSM_OK);
    CHECK(hhsm_object_export_public_key(rsa_pub,public_blob,sizeof(public_blob),&public_blob_len)==HHSM_OK);

    const uint8_t rsa_message[]="RSA pkcs11 message";
    size_t rsa_message_len=sizeof(rsa_message)-1U;
    uint8_t signature[512];
    size_t signature_len=0U;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    params.hash=HHSM_HASH_SHA256;
    CHECK(object_use_simple(rsa_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_RSA_PKCS1_V15,&params,
            rsa_message,rsa_message_len,signature,sizeof(signature),&signature_len)==HHSM_OK);
    CHECK(signature_len==128U);
    hhsm_pkcs11_mock_trace_t trace;
    hhsm_pkcs11_mock_get_trace(&trace);
    CHECK(trace.last_mechanism==CKM_SHA256_RSA_PKCS);
    hhsm_mechanism_params_t verify_params;
    hhsm_mechanism_params_init(&verify_params);
    verify_params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    verify_params.kind=HHSM_OPERATION_KIND_VERIFY;
    verify_params.hash=HHSM_HASH_SHA256;
    verify_params.tag=signature; verify_params.tag_length=signature_len;
    size_t verify_len=0U;
    CHECK(object_use_simple(rsa_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_RSA_PKCS1_V15,&verify_params,
            rsa_message,rsa_message_len,NULL,0U,&verify_len)==HHSM_OK);
    CHECK(verify_len==0U);
    signature[5]^=1U;
    CHECK(object_use_simple(rsa_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_RSA_PKCS1_V15,&verify_params,
            rsa_message,rsa_message_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);
    signature[5]^=1U;
    uint8_t small_sig[8];
    size_t small_sig_len=0U;
    CHECK(object_use_simple(rsa_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_RSA_PKCS1_V15,&params,
            rsa_message,rsa_message_len,small_sig,sizeof(small_sig),&small_sig_len)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(small_sig_len==0U);
    for(size_t i=0;i<sizeof(small_sig);i++) CHECK(small_sig[i]==0U);

    /* PSS显式盐长与参数映射；确定性盐不支持。 */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_PSS;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    params.hash=HHSM_HASH_SHA256;
    params.mgf_hash=HHSM_HASH_SHA256;
    params.flags=HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT;
    params.pss_salt_length=16U;
    CHECK(object_use_simple(rsa_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_RSA_PSS,&params,
            rsa_message,rsa_message_len,signature,sizeof(signature),&signature_len)==HHSM_OK);
    hhsm_pkcs11_mock_get_trace(&trace);
    CHECK(trace.pss_hash==CKM_SHA256 && trace.pss_mgf==CKG_MGF1_SHA256 && trace.pss_salt_length==16U);
    hhsm_mechanism_params_init(&verify_params);
    verify_params.mechanism=HHSM_MECH_RSA_PSS;
    verify_params.kind=HHSM_OPERATION_KIND_VERIFY;
    verify_params.hash=HHSM_HASH_SHA256;
    verify_params.mgf_hash=HHSM_HASH_SHA256;
    verify_params.flags=HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT;
    verify_params.pss_salt_length=16U;
    verify_params.tag=signature; verify_params.tag_length=signature_len;
    CHECK(object_use_simple(rsa_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_RSA_PSS,&verify_params,
            rsa_message,rsa_message_len,NULL,0U,&verify_len)==HHSM_OK);
    verify_params.pss_salt_length=8U;
    CHECK(object_use_simple(rsa_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_RSA_PSS,&verify_params,
            rsa_message,rsa_message_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);
    params.pss_salt=(const uint8_t *)"salt";
    params.pss_salt_length=4U;
    CHECK(object_use_simple(rsa_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_RSA_PSS,&params,
            rsa_message,rsa_message_len,signature,sizeof(signature),&signature_len)==HHSM_ERR_NOT_SUPPORTED);

    /* OAEP与PKCS#1 v1.5加解密。 */
    const uint8_t secret_plain[]="rsa secret";
    size_t secret_len=sizeof(secret_plain)-1U;
    uint8_t cipher[512],plain[512];
    size_t cipher_len=0U,plain_len=0U;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_OAEP;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.hash=HHSM_HASH_SHA256;
    params.label=(const uint8_t *)"oaep-label";
    params.label_length=10U;
    CHECK(object_use_simple(rsa_pub,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_RSA_OAEP,&params,
            secret_plain,secret_len,cipher,sizeof(cipher),&cipher_len)==HHSM_OK);
    CHECK(cipher_len==128U);
    hhsm_pkcs11_mock_get_trace(&trace);
    CHECK(trace.last_mechanism==CKM_RSA_PKCS_OAEP);
    CHECK(trace.oaep_hash==CKM_SHA256 && trace.oaep_mgf==CKG_MGF1_SHA256);
    CHECK(trace.oaep_label_length==10U && memcmp(trace.oaep_label,"oaep-label",10U)==0);
    hhsm_mechanism_params_t dec_params;
    hhsm_mechanism_params_init(&dec_params);
    dec_params.mechanism=HHSM_MECH_RSA_OAEP;
    dec_params.kind=HHSM_OPERATION_KIND_DECRYPT;
    dec_params.hash=HHSM_HASH_SHA256;
    dec_params.label=(const uint8_t *)"oaep-label";
    dec_params.label_length=10U;
    CHECK(object_use_simple(rsa_priv,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_RSA_OAEP,&dec_params,
            cipher,cipher_len,plain,sizeof(plain),&plain_len)==HHSM_OK);
    CHECK(plain_len==secret_len && memcmp(plain,secret_plain,secret_len)==0);
    dec_params.label=(const uint8_t *)"bad-label";
    dec_params.label_length=9U;
    CHECK(object_use_simple(rsa_priv,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_RSA_OAEP,&dec_params,
            cipher,cipher_len,plain,sizeof(plain),&plain_len)==HHSM_ERR_AUTHENTICATION);
    CHECK(plain_len==0U);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    CHECK(object_use_simple(rsa_pub,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_RSA_PKCS1_V15,&params,
            secret_plain,secret_len,cipher,sizeof(cipher),&cipher_len)==HHSM_OK);
    hhsm_mechanism_params_init(&dec_params);
    dec_params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    dec_params.kind=HHSM_OPERATION_KIND_DECRYPT;
    CHECK(object_use_simple(rsa_priv,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_RSA_PKCS1_V15,&dec_params,
            cipher,cipher_len,plain,sizeof(plain),&plain_len)==HHSM_OK);
    CHECK(plain_len==secret_len && memcmp(plain,secret_plain,secret_len)==0);
    cipher[cipher_len-1U]^=1U;
    CHECK(object_use_simple(rsa_priv,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_RSA_PKCS1_V15,&dec_params,
            cipher,cipher_len,plain,sizeof(plain),&plain_len)==HHSM_ERR_AUTHENTICATION);
    CHECK(plain_len==0U);

    /* 公钥不能签名。 */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    params.hash=HHSM_HASH_SHA256;
    CHECK(object_use_simple(rsa_pub,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_RSA_PKCS1_V15,&params,
            rsa_message,rsa_message_len,signature,sizeof(signature),&signature_len)==HHSM_ERR_POLICY);

    /* ECDSA 原始私钥导入、公钥导出/导入、DER/原始签名。 */
    const uint8_t ec_priv_material[32]={
        0x10,0x21,0x32,0x43,0x54,0x65,0x76,0x87,0x98,0xA9,0xBA,0xCB,0xDC,0xED,0xFE,0x0F,
        0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xAA,0xBB,0xCC,0xDD,0xEE,0xFF,0x01
    };
    hhsm_object_template_t ec_tmpl;
    hhsm_object_template_init(&ec_tmpl);
    ec_tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    ec_tmpl.algorithm=HHSM_MECH_ECDSA;
    ec_tmpl.usage=HHSM_OBJECT_USAGE_SIGN;
    ec_tmpl.allowed_mechanism_count=1U;
    ec_tmpl.allowed_mechanisms[0]=HHSM_MECH_ECDSA;
    snprintf(ec_tmpl.label,sizeof(ec_tmpl.label),"EcPriv");
    ec_tmpl.material=ec_priv_material;
    ec_tmpl.material_length=sizeof(ec_priv_material);
    hhsm_object_t *ec_priv=NULL;
    CHECK(hhsm_object_import(env.session,&ec_tmpl,&ec_priv)==HHSM_OK);
    uint8_t ec_pub_blob[256];
    size_t ec_pub_blob_len=0U;
    CHECK(hhsm_object_export_public_key(ec_priv,ec_pub_blob,sizeof(ec_pub_blob),&ec_pub_blob_len)==HHSM_OK);
    CHECK(memcmp(ec_pub_blob,"HHSK",4U)==0);
    hhsm_object_template_t ec_pub_tmpl;
    hhsm_object_template_init(&ec_pub_tmpl);
    ec_pub_tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    ec_pub_tmpl.algorithm=HHSM_MECH_ECDSA;
    ec_pub_tmpl.usage=HHSM_OBJECT_USAGE_VERIFY;
    ec_pub_tmpl.allowed_mechanism_count=1U;
    ec_pub_tmpl.allowed_mechanisms[0]=HHSM_MECH_ECDSA;
    snprintf(ec_pub_tmpl.label,sizeof(ec_pub_tmpl.label),"EcPub");
    ec_pub_tmpl.material=ec_pub_blob;
    ec_pub_tmpl.material_length=ec_pub_blob_len;
    hhsm_object_t *ec_pub=NULL;
    CHECK(hhsm_object_import(env.session,&ec_pub_tmpl,&ec_pub)==HHSM_OK);
    const uint8_t ec_message[]="ECDSA pkcs11 message";
    size_t ec_message_len=sizeof(ec_message)-1U;
    uint8_t ec_sig[256];
    size_t ec_sig_len=0U;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_ECDSA;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    params.hash=HHSM_HASH_SHA256;
    params.curve=HHSM_CURVE_P256;
    CHECK(object_use_simple(ec_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_ECDSA,&params,
            ec_message,ec_message_len,ec_sig,sizeof(ec_sig),&ec_sig_len)==HHSM_OK);
    CHECK(ec_sig_len>0U && ec_sig[0]==0x30U);
    hhsm_pkcs11_mock_get_trace(&trace);
    CHECK(trace.last_mechanism==CKM_ECDSA);
    hhsm_mechanism_params_init(&verify_params);
    verify_params.mechanism=HHSM_MECH_ECDSA;
    verify_params.kind=HHSM_OPERATION_KIND_VERIFY;
    verify_params.hash=HHSM_HASH_SHA256;
    verify_params.curve=HHSM_CURVE_P256;
    verify_params.tag=ec_sig; verify_params.tag_length=ec_sig_len;
    CHECK(object_use_simple(ec_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_ECDSA,&verify_params,
            ec_message,ec_message_len,NULL,0U,&verify_len)==HHSM_OK);
    ec_sig[ec_sig_len-1U]^=1U;
    CHECK(object_use_simple(ec_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_ECDSA,&verify_params,
            ec_message,ec_message_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);
    ec_sig[ec_sig_len-1U]^=1U;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_ECDSA;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    params.hash=HHSM_HASH_SHA256;
    params.curve=HHSM_CURVE_P256;
    params.flags=HHSM_PARAM_FLAG_RAW_SIGNATURE;
    CHECK(object_use_simple(ec_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_ECDSA,&params,
            ec_message,ec_message_len,ec_sig,sizeof(ec_sig),&ec_sig_len)==HHSM_OK);
    CHECK(ec_sig_len==64U);
    hhsm_mechanism_params_init(&verify_params);
    verify_params.mechanism=HHSM_MECH_ECDSA;
    verify_params.kind=HHSM_OPERATION_KIND_VERIFY;
    verify_params.hash=HHSM_HASH_SHA256;
    verify_params.curve=HHSM_CURVE_P256;
    verify_params.flags=HHSM_PARAM_FLAG_RAW_SIGNATURE;
    verify_params.tag=ec_sig; verify_params.tag_length=ec_sig_len;
    CHECK(object_use_simple(ec_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_ECDSA,&verify_params,
            ec_message,ec_message_len,NULL,0U,&verify_len)==HHSM_OK);

    /* EdDSA 导入/导出/签名与ctx参数透传。 */
    uint8_t ed_secret[32];
    for(size_t i=0;i<sizeof(ed_secret);i++) ed_secret[i]=(uint8_t)(0x20U+i);
    hhsm_object_t *ed_priv=NULL;
    hhsm_object_template_t ed_priv_tmpl;
    hhsm_object_template_init(&ed_priv_tmpl);
    ed_priv_tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    ed_priv_tmpl.algorithm=HHSM_MECH_EDDSA;
    ed_priv_tmpl.usage=HHSM_OBJECT_USAGE_SIGN;
    ed_priv_tmpl.allowed_mechanism_count=1U;
    ed_priv_tmpl.allowed_mechanisms[0]=HHSM_MECH_EDDSA;
    snprintf(ed_priv_tmpl.label,sizeof(ed_priv_tmpl.label),"EdPriv");
    ed_priv_tmpl.material=ed_secret;
    ed_priv_tmpl.material_length=sizeof(ed_secret);
    CHECK(hhsm_object_import(env.session,&ed_priv_tmpl,&ed_priv)==HHSM_OK);
    uint8_t ed_pub[64];
    size_t ed_pub_len=0U;
    CHECK(hhsm_object_export_public_key(ed_priv,ed_pub,sizeof(ed_pub),&ed_pub_len)==HHSM_OK);
    CHECK(ed_pub_len==32U);
    hhsm_object_template_t ed_pub_tmpl;
    hhsm_object_template_init(&ed_pub_tmpl);
    ed_pub_tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    ed_pub_tmpl.algorithm=HHSM_MECH_EDDSA;
    ed_pub_tmpl.usage=HHSM_OBJECT_USAGE_VERIFY;
    ed_pub_tmpl.allowed_mechanism_count=1U;
    ed_pub_tmpl.allowed_mechanisms[0]=HHSM_MECH_EDDSA;
    snprintf(ed_pub_tmpl.label,sizeof(ed_pub_tmpl.label),"EdPub");
    ed_pub_tmpl.material=ed_pub;
    ed_pub_tmpl.material_length=ed_pub_len;
    hhsm_object_t *ed_pub_obj=NULL;
    CHECK(hhsm_object_import(env.session,&ed_pub_tmpl,&ed_pub_obj)==HHSM_OK);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_EDDSA;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    params.algorithm=HHSM_EDDSA_ED25519;
    params.variant=HHSM_EDDSA_VARIANT_CTX;
    const uint8_t ed_context[]={'c','t','x'};
    params.context=ed_context; params.context_length=sizeof(ed_context);
    uint8_t ed_sig[128];
    size_t ed_sig_len=0U;
    CHECK(object_use_simple(ed_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_EDDSA,&params,
            ec_message,ec_message_len,ed_sig,sizeof(ed_sig),&ed_sig_len)==HHSM_OK);
    CHECK(ed_sig_len==64U);
    hhsm_pkcs11_mock_get_trace(&trace);
    CHECK(trace.last_mechanism==CKM_EDDSA);
    CHECK(trace.eddsa_context_length==sizeof(ed_context));
    CHECK(memcmp(trace.eddsa_context,ed_context,sizeof(ed_context))==0);
    CHECK(trace.eddsa_ph_flag==CK_FALSE);
    hhsm_mechanism_params_init(&verify_params);
    verify_params.mechanism=HHSM_MECH_EDDSA;
    verify_params.kind=HHSM_OPERATION_KIND_VERIFY;
    verify_params.algorithm=HHSM_EDDSA_ED25519;
    verify_params.variant=HHSM_EDDSA_VARIANT_CTX;
    verify_params.context=ed_context; verify_params.context_length=sizeof(ed_context);
    verify_params.tag=ed_sig; verify_params.tag_length=ed_sig_len;
    CHECK(object_use_simple(ed_pub_obj,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_EDDSA,&verify_params,
            ec_message,ec_message_len,NULL,0U,&verify_len)==HHSM_OK);
    /* 长度不是64的EdDSA签名在导入前必须通过模板校验，直接验证mock的Ed公钥不匹配长度会失败。 */
    uint8_t ed_sig_bad_ctx[64];
    memcpy(ed_sig_bad_ctx,ed_sig,64U);
    verify_params.context=(const uint8_t *)"bad";
    verify_params.context_length=3U;
    verify_params.tag=ed_sig_bad_ctx;
    CHECK(object_use_simple(ed_pub_obj,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_EDDSA,&verify_params,
            ec_message,ec_message_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);

    /* X25519协商双方派生AES密钥并互操作加解密。 */
    const hhsm_mechanism_t x25519_allowed[2]={HHSM_MECH_X25519,HHSM_MECH_AES_GCM};
    hhsm_object_t *xa=NULL,*xb=NULL;
    CHECK(generate_object(&env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_X25519,
            HHSM_OBJECT_USAGE_DERIVE,x25519_allowed,1U,"Xa",NULL,0U,&xa));
    CHECK(generate_object(&env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_X25519,
            HHSM_OBJECT_USAGE_DERIVE,x25519_allowed,1U,"Xb",NULL,0U,&xb));
    uint8_t bpub[64],apub[64];
    size_t bpub_len=0U,apub_len=0U;
    CHECK(hhsm_object_export_public_key(xb,bpub,sizeof(bpub),&bpub_len)==HHSM_OK);
    CHECK(hhsm_object_export_public_key(xa,apub,sizeof(apub),&apub_len)==HHSM_OK);
    CHECK(bpub_len==32U && apub_len==32U);
    hhsm_object_template_t derived_tmpl;
    hhsm_object_template_init(&derived_tmpl);
    derived_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    derived_tmpl.algorithm=HHSM_MECH_AES_GCM;
    derived_tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
    derived_tmpl.allowed_mechanism_count=1U;
    derived_tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_GCM;
    snprintf(derived_tmpl.label,sizeof(derived_tmpl.label),"XShared");
    hhsm_mechanism_params_t derive_params;
    hhsm_mechanism_params_init(&derive_params);
    derive_params.mechanism=HHSM_MECH_X25519;
    derive_params.kind=HHSM_OPERATION_KIND_DERIVE;
    hhsm_object_operation_request_t derive_req;
    hhsm_object_operation_request_init(&derive_req);
    derive_req.kind=HHSM_OPERATION_KIND_DERIVE;
    derive_req.mechanism=HHSM_MECH_X25519;
    derive_req.parameters=&derive_params;
    derive_req.input=bpub; derive_req.input_length=bpub_len;
    hhsm_object_t *shared_a=NULL;
    CHECK(hhsm_object_derive_key(xa,&derive_req,&derived_tmpl,&shared_a)==HHSM_OK);
    derive_req.input=apub; derive_req.input_length=apub_len;
    hhsm_object_t *shared_b=NULL;
    CHECK(hhsm_object_derive_key(xb,&derive_req,&derived_tmpl,&shared_b)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(shared_a,&attrs)==HHSM_OK);
    CHECK(attrs.material_length==32U && attrs.object_class==HHSM_OBJECT_CLASS_SECRET_KEY);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
    const uint8_t derive_nonce[12]={0};
    const uint8_t derive_plain[]="x25519 derived key";
    uint8_t derive_ct[64],derive_pt[64],derive_tag[16];
    size_t derive_ct_len=0U,derive_pt_len=0U,derive_tag_len=0U;
    hhsm_mechanism_params_t sym_params;
    hhsm_mechanism_params_init(&sym_params);
    sym_params.mechanism=HHSM_MECH_AES_GCM;
    sym_params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    sym_params.nonce=derive_nonce; sym_params.nonce_length=sizeof(derive_nonce);
    sym_params.tag_out=derive_tag; sym_params.tag_out_capacity=sizeof(derive_tag);
    sym_params.tag_out_length=&derive_tag_len;
    CHECK(object_use_simple(shared_a,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_GCM,&sym_params,
            derive_plain,sizeof(derive_plain)-1U,derive_ct,sizeof(derive_ct),&derive_ct_len)==HHSM_OK);
    hhsm_mechanism_params_t dec_sym;
    hhsm_mechanism_params_init(&dec_sym);
    dec_sym.mechanism=HHSM_MECH_AES_GCM;
    dec_sym.kind=HHSM_OPERATION_KIND_DECRYPT;
    dec_sym.nonce=derive_nonce; dec_sym.nonce_length=sizeof(derive_nonce);
    dec_sym.tag=derive_tag; dec_sym.tag_length=derive_tag_len;
    CHECK(object_use_simple(shared_b,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_GCM,&dec_sym,
            derive_ct,derive_ct_len,derive_pt,sizeof(derive_pt),&derive_pt_len)==HHSM_OK);
    CHECK(derive_pt_len==sizeof(derive_plain)-1U && memcmp(derive_pt,derive_plain,derive_pt_len)==0);

    /* ECDH P256协商。 */
    const hhsm_mechanism_t ecdh_allowed[2]={HHSM_MECH_ECDH,HHSM_MECH_AES_GCM};
    hhsm_mechanism_params_t ecdh_gen;
    hhsm_mechanism_params_init(&ecdh_gen);
    ecdh_gen.mechanism=HHSM_MECH_ECDH;
    ecdh_gen.curve=HHSM_CURVE_P256;
    hhsm_object_t *ea=NULL,*eb=NULL;
    CHECK(generate_object(&env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ECDH,
            HHSM_OBJECT_USAGE_DERIVE,ecdh_allowed,1U,"EcdhA",&ecdh_gen,0U,&ea));
    CHECK(generate_object(&env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ECDH,
            HHSM_OBJECT_USAGE_DERIVE,ecdh_allowed,1U,"EcdhB",&ecdh_gen,0U,&eb));
    uint8_t epub_a[256],epub_b[256];
    size_t epub_a_len=0U,epub_b_len=0U;
    CHECK(hhsm_object_export_public_key(ea,epub_a,sizeof(epub_a),&epub_a_len)==HHSM_OK);
    CHECK(hhsm_object_export_public_key(eb,epub_b,sizeof(epub_b),&epub_b_len)==HHSM_OK);
    CHECK(memcmp(epub_a,"HHSK",4U)==0 && memcmp(epub_b,"HHSK",4U)==0);
    hhsm_mechanism_params_init(&derive_params);
    derive_params.mechanism=HHSM_MECH_ECDH;
    derive_params.kind=HHSM_OPERATION_KIND_DERIVE;
    derive_params.curve=HHSM_CURVE_P256;
    derive_req.mechanism=HHSM_MECH_ECDH;
    derive_req.parameters=&derive_params;
    derive_req.input=epub_b; derive_req.input_length=epub_b_len;
    hhsm_object_t *eshared_a=NULL;
    CHECK(hhsm_object_derive_key(ea,&derive_req,&derived_tmpl,&eshared_a)==HHSM_OK);
    derive_req.input=epub_a; derive_req.input_length=epub_a_len;
    hhsm_object_t *eshared_b=NULL;
    CHECK(hhsm_object_derive_key(eb,&derive_req,&derived_tmpl,&eshared_b)==HHSM_OK);
    hhsm_mechanism_params_init(&sym_params);
    sym_params.mechanism=HHSM_MECH_AES_GCM;
    sym_params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    sym_params.nonce=derive_nonce; sym_params.nonce_length=sizeof(derive_nonce);
    sym_params.tag_out=derive_tag; sym_params.tag_out_capacity=sizeof(derive_tag);
    sym_params.tag_out_length=&derive_tag_len;
    CHECK(object_use_simple(eshared_a,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_GCM,&sym_params,
            derive_plain,sizeof(derive_plain)-1U,derive_ct,sizeof(derive_ct),&derive_ct_len)==HHSM_OK);
    hhsm_mechanism_params_init(&dec_sym);
    dec_sym.mechanism=HHSM_MECH_AES_GCM;
    dec_sym.kind=HHSM_OPERATION_KIND_DECRYPT;
    dec_sym.nonce=derive_nonce; dec_sym.nonce_length=sizeof(derive_nonce);
    dec_sym.tag=derive_tag; dec_sym.tag_length=derive_tag_len;
    CHECK(object_use_simple(eshared_b,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_GCM,&dec_sym,
            derive_ct,derive_ct_len,derive_pt,sizeof(derive_pt),&derive_pt_len)==HHSM_OK);
    CHECK(derive_pt_len==sizeof(derive_plain)-1U && memcmp(derive_pt,derive_plain,derive_pt_len)==0);

    /* HKDF派生密钥对象与直接KDF输出不支持。 */
    const hhsm_mechanism_t hkdf_allowed[1]={HHSM_MECH_HKDF};
    const uint8_t ikm[32]={0x0b};
    hhsm_object_t *hkdf_base=NULL;
    CHECK(import_secret(&env,HHSM_MECH_HKDF,HHSM_OBJECT_USAGE_DERIVE,hkdf_allowed,1U,"HkdfBase",
            ikm,sizeof(ikm),0U,&hkdf_base));
    const uint8_t salt[]={1,2,3,4};
    const uint8_t info[]={'h','s','m'};
    hhsm_mechanism_params_init(&derive_params);
    derive_params.mechanism=HHSM_MECH_HKDF;
    derive_params.kind=HHSM_OPERATION_KIND_DERIVE;
    derive_params.hash=HHSM_HASH_SHA256;
    derive_params.salt=salt; derive_params.salt_length=sizeof(salt);
    derive_params.info=info; derive_params.info_length=sizeof(info);
    derive_params.output_length=32U;
    derive_req.mechanism=HHSM_MECH_HKDF;
    derive_req.parameters=&derive_params;
    derive_req.input=NULL; derive_req.input_length=0U;
    hhsm_object_t *hkdf_derived=NULL;
    CHECK(hhsm_object_derive_key(hkdf_base,&derive_req,&derived_tmpl,&hkdf_derived)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(hkdf_derived,&attrs)==HHSM_OK);
    CHECK(attrs.material_length==32U && (attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
    hhsm_pkcs11_mock_get_trace(&trace);
    CHECK(trace.last_mechanism==CKM_HKDF_DERIVE);
    CHECK(trace.hkdf_info_length==sizeof(info) && memcmp(trace.hkdf_info,info,sizeof(info))==0);
    hhsm_mechanism_params_t bad_derive=derive_params;
    bad_derive.output_length=0U;
    derive_req.parameters=&bad_derive;
    hhsm_object_t *bad_hkdf=NULL;
    CHECK(hhsm_object_derive_key(hkdf_base,&derive_req,&derived_tmpl,&bad_hkdf)==HHSM_ERR_INVALID_ARGUMENT);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_HKDF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.output_length=32U;
    hhsm_object_operation_request_t direct_req;
    hhsm_object_operation_request_init(&direct_req);
    direct_req.kind=HHSM_OPERATION_KIND_DERIVE;
    direct_req.mechanism=HHSM_MECH_HKDF;
    direct_req.parameters=&params;
    direct_req.output=plain;
    direct_req.output_capacity=sizeof(plain);
    direct_req.output_length=&plain_len;
    CHECK(hhsm_object_use(hkdf_base,&direct_req)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(plain_len==0U);

    /* 清理 */
    CHECK(close_object(rsa_pub));
    CHECK(close_object(rsa_priv));
    CHECK(close_object(ec_pub));
    CHECK(close_object(ec_priv));
    CHECK(close_object(ed_pub_obj));
    CHECK(close_object(ed_priv));
    CHECK(close_object(xa));
    CHECK(close_object(xb));
    CHECK(close_object(shared_a));
    CHECK(close_object(shared_b));
    CHECK(close_object(ea));
    CHECK(close_object(eb));
    CHECK(close_object(eshared_a));
    CHECK(close_object(eshared_b));
    CHECK(close_object(hkdf_base));
    CHECK(close_object(hkdf_derived));
    CHECK(env_destroy(&env));
    return true;
}

static void fill_wrap_target_unwrap_template(hhsm_object_template_t *tmpl,size_t material_length)
{
    hhsm_object_template_init(tmpl);
    tmpl->object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    tmpl->flags=HHSM_OBJECT_FLAG_EXTRACTABLE;
    tmpl->usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
    tmpl->algorithm=HHSM_MECH_AES_GCM;
    tmpl->allowed_mechanism_count=1U;
    tmpl->allowed_mechanisms[0]=HHSM_MECH_AES_GCM;
    tmpl->id[0]=0x11U;
    tmpl->id[1]=0x22U;
    tmpl->id_length=2U;
    snprintf(tmpl->label,sizeof(tmpl->label),"WrapExTarget");
    tmpl->material_length=material_length;
}

static bool test_wrap_unwrap()
{
    hhsm_pkcs11_mock_reset();
    Env env;
    env_reset(&env);
    CHECK(env_init(&env)==HHSM_OK);
    CHECK(open_user(&env));

    const uint8_t kek[32]={
        0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x1A,0x1B,0x1C,0x1D,0x1E,0x1F,
        0x20,0x21,0x22,0x23,0x24,0x25,0x26,0x27,0x28,0x29,0x2A,0x2B,0x2C,0x2D,0x2E,0x2F
    };
    const hhsm_mechanism_t kw_allowed[2]={HHSM_MECH_AES_KEY_WRAP,HHSM_MECH_AES_KEY_WRAP_PAD};
    hhsm_object_t *wrap_key=NULL;
    CHECK(import_secret(&env,HHSM_MECH_AES_GCM,HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP,
            kw_allowed,2U,"WrapExKey",kek,sizeof(kek),0U,&wrap_key));
    const uint8_t target_material[32]={
        0x31,0x32,0x33,0x34,0x35,0x36,0x37,0x38,0x39,0x3A,0x3B,0x3C,0x3D,0x3E,0x3F,0x40,
        0x41,0x42,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4A,0x4B,0x4C,0x4D,0x4E,0x4F,0x50
    };
    const hhsm_mechanism_t target_allowed[1]={HHSM_MECH_AES_GCM};
    hhsm_object_template_t target_tmpl;
    hhsm_object_template_init(&target_tmpl);
    target_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    target_tmpl.flags=HHSM_OBJECT_FLAG_EXTRACTABLE;
    target_tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
    target_tmpl.algorithm=HHSM_MECH_AES_GCM;
    target_tmpl.allowed_mechanism_count=1U;
    target_tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_GCM;
    target_tmpl.id[0]=0x11U;
    target_tmpl.id[1]=0x22U;
    target_tmpl.id_length=2U;
    snprintf(target_tmpl.label,sizeof(target_tmpl.label),"WrapExTarget");
    target_tmpl.material=target_material;
    target_tmpl.material_length=sizeof(target_material);
    hhsm_object_t *target=NULL;
    CHECK(hhsm_object_import(env.session,&target_tmpl,&target)==HHSM_OK);
    hhsm_mechanism_params_t params;
    hhsm_object_attributes_t attrs;
    for(size_t mi=0;mi<2U;mi++)
    {
        hhsm_mechanism_params_init(&params);
        params.mechanism=(mi==0U)?HHSM_MECH_AES_KEY_WRAP:HHSM_MECH_AES_KEY_WRAP_PAD;
        size_t wrapped_len=0U;
        CHECK(hhsm_object_wrap_key_ex(wrap_key,target,&params,NULL,0U,&wrapped_len)==HHSM_ERR_BUFFER_TOO_SMALL);
        CHECK(wrapped_len>64U);
        uint8_t wrapped[2048];
        CHECK(wrapped_len<=sizeof(wrapped));
        CHECK(hhsm_object_wrap_key_ex(wrap_key,target,&params,wrapped,sizeof(wrapped),&wrapped_len)==HHSM_OK);
        CHECK(memcmp(wrapped,"HHP11W01",8U)==0);
        for(size_t i=0;i+sizeof(target_material)<=wrapped_len;i++)
        {
            CHECK(memcmp(wrapped+i,target_material,sizeof(target_material))!=0);
        }
        hhsm_object_template_t unwrap_tmpl;
        fill_wrap_target_unwrap_template(&unwrap_tmpl,sizeof(target_material));
        hhsm_object_t *unwrapped=NULL;
        CHECK(hhsm_object_unwrap_key_ex(wrap_key,&params,&unwrap_tmpl,wrapped,wrapped_len,&unwrapped)==HHSM_OK);
        CHECK(hhsm_object_get_attributes(unwrapped,&attrs)==HHSM_OK);
        CHECK(attrs.object_class==HHSM_OBJECT_CLASS_SECRET_KEY);
        CHECK(attrs.material_length==sizeof(target_material));
        CHECK(strcmp(attrs.label,"WrapExTarget")==0);
        CHECK(attrs.id_length==2U && attrs.id[0]==0x11U && attrs.id[1]==0x22U);
        CHECK(attrs.algorithm==HHSM_MECH_AES_GCM);
        CHECK((attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
        size_t unwrapped_export_len=0U;
        CHECK(hhsm_object_export(unwrapped,NULL,0U,&unwrapped_export_len)==HHSM_ERR_POLICY);
        /* 验证解包密钥可用于加解密。 */
        const uint8_t nonce[12]={0};
        const uint8_t plain[]="unwrapped key works";
        uint8_t ct[64],pt[64],tag[16];
        size_t ct_len=0U,pt_len=0U,tag_len=0U;
        hhsm_mechanism_params_t sym;
        hhsm_mechanism_params_init(&sym);
        sym.mechanism=HHSM_MECH_AES_GCM;
        sym.kind=HHSM_OPERATION_KIND_ENCRYPT;
        sym.nonce=nonce; sym.nonce_length=sizeof(nonce);
        sym.tag_out=tag; sym.tag_out_capacity=sizeof(tag); sym.tag_out_length=&tag_len;
        CHECK(object_use_simple(unwrapped,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_GCM,&sym,
                plain,sizeof(plain)-1U,ct,sizeof(ct),&ct_len)==HHSM_OK);
        hhsm_mechanism_params_t sym_dec;
        hhsm_mechanism_params_init(&sym_dec);
        sym_dec.mechanism=HHSM_MECH_AES_GCM;
        sym_dec.kind=HHSM_OPERATION_KIND_DECRYPT;
        sym_dec.nonce=nonce; sym_dec.nonce_length=sizeof(nonce);
        sym_dec.tag=tag; sym_dec.tag_length=tag_len;
        CHECK(object_use_simple(unwrapped,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_GCM,&sym_dec,
                ct,ct_len,pt,sizeof(pt),&pt_len)==HHSM_OK);
        CHECK(pt_len==sizeof(plain)-1U && memcmp(pt,plain,pt_len)==0);
        /* 篡改与截断。 */
        uint8_t tampered[2048];
        memcpy(tampered,wrapped,wrapped_len);
        tampered[wrapped_len-1U]^=1U;
        hhsm_object_t *bad_unwrapped=NULL;
        CHECK(hhsm_object_unwrap_key_ex(wrap_key,&params,&unwrap_tmpl,tampered,wrapped_len,&bad_unwrapped)==HHSM_ERR_AUTHENTICATION);
        CHECK(bad_unwrapped==NULL);
        /* 模块以CKR_GENERAL_ERROR报告包装完整性失败时同样归一化为认证失败。 */
        hhsm_pkcs11_mock_set_fault(HHSM_PKCS11_MOCK_FAULT_UNWRAP);
        CHECK(hhsm_object_unwrap_key_ex(wrap_key,&params,&unwrap_tmpl,wrapped,wrapped_len,&bad_unwrapped)==HHSM_ERR_AUTHENTICATION);
        hhsm_pkcs11_mock_set_fault(0U);
        CHECK(bad_unwrapped==NULL);
        CHECK(hhsm_object_unwrap_key_ex(wrap_key,&params,&unwrap_tmpl,wrapped,wrapped_len-1U,&bad_unwrapped)==HHSM_ERR_INTEGRITY);
        CHECK(bad_unwrapped==NULL);
        CHECK(hhsm_object_unwrap_key_ex(wrap_key,&params,&unwrap_tmpl,wrapped,10U,&bad_unwrapped)==HHSM_ERR_INTEGRITY);
        /* 逐头字段单字节篡改必须拒绝，不信任未认证信封元数据。 */
        {
            size_t allowed_offset=48U;
            size_t id_offset=allowed_offset+4U;
            size_t label_offset=id_offset+2U;
            const size_t header_offsets[]={12U,16U,20U,24U,28U,32U,36U,40U,44U,
                                           allowed_offset,id_offset,label_offset};
            for(size_t ti=0U;ti<sizeof(header_offsets)/sizeof(header_offsets[0]);ti++)
            {
                std::vector<uint8_t> header_tampered(wrapped,wrapped+wrapped_len);
                header_tampered[header_offsets[ti]]^=0x01U;
                hhsm_object_t *tamper_unwrapped=NULL;
                CHECK(hhsm_object_unwrap_key_ex(wrap_key,&params,&unwrap_tmpl,
                        header_tampered.data(),header_tampered.size(),&tamper_unwrapped)!=HHSM_OK);
                CHECK(tamper_unwrapped==NULL);
            }
            /* 调用方模板扩展用途/机制、缺失完整策略或标签不匹配均拒绝。 */
            hhsm_object_template_t expanded_usage=unwrap_tmpl;
            expanded_usage.usage|=HHSM_OBJECT_USAGE_SIGN;
            hhsm_object_t *expanded_unwrapped=NULL;
            CHECK(hhsm_object_unwrap_key_ex(wrap_key,&params,&expanded_usage,wrapped,wrapped_len,
                    &expanded_unwrapped)==HHSM_ERR_INTEGRITY);
            CHECK(expanded_unwrapped==NULL);
            hhsm_object_template_t expanded_mech=unwrap_tmpl;
            expanded_mech.allowed_mechanism_count=2U;
            expanded_mech.allowed_mechanisms[1]=HHSM_MECH_AES_CBC;
            CHECK(hhsm_object_unwrap_key_ex(wrap_key,&params,&expanded_mech,wrapped,wrapped_len,
                    &expanded_unwrapped)==HHSM_ERR_INTEGRITY);
            CHECK(expanded_unwrapped==NULL);
            hhsm_object_template_t partial_tmpl;
            hhsm_object_template_init(&partial_tmpl);
            partial_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
            snprintf(partial_tmpl.label,sizeof(partial_tmpl.label),"WrapExTarget");
            CHECK(hhsm_object_unwrap_key_ex(wrap_key,&params,&partial_tmpl,wrapped,wrapped_len,
                    &expanded_unwrapped)==HHSM_ERR_INVALID_ARGUMENT);
            CHECK(expanded_unwrapped==NULL);
            hhsm_object_template_t wrong_label=unwrap_tmpl;
            snprintf(wrong_label.label,sizeof(wrong_label.label),"OtherLabel");
            CHECK(hhsm_object_unwrap_key_ex(wrap_key,&params,&wrong_label,wrapped,wrapped_len,
                    &expanded_unwrapped)==HHSM_ERR_INTEGRITY);
            CHECK(expanded_unwrapped==NULL);
        }
        CHECK(hhsm_object_close(unwrapped)==HHSM_OK);
    }
    /* 策略拒绝与不支持机制。 */
    hhsm_object_t *never_target=NULL;
    CHECK(import_secret(&env,HHSM_MECH_AES_GCM,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
            target_allowed,1U,"WrapExNever",target_material,sizeof(target_material),0U,&never_target));
    hhsm_mechanism_params_t wp;
    hhsm_mechanism_params_init(&wp);
    wp.mechanism=HHSM_MECH_AES_KEY_WRAP;
    uint8_t wrapped_buf[1024];
    size_t wrapped_len=0U;
    CHECK(hhsm_object_wrap_key_ex(wrap_key,never_target,&wp,wrapped_buf,sizeof(wrapped_buf),&wrapped_len)==HHSM_ERR_POLICY);
    CHECK(wrapped_len==0U);
    wp.mechanism=HHSM_MECH_AES_GCM;
    CHECK(hhsm_object_wrap_key_ex(wrap_key,target,&wp,wrapped_buf,sizeof(wrapped_buf),&wrapped_len)==HHSM_ERR_NOT_SUPPORTED);
    wp.mechanism=HHSM_MECH_RSA_RSASVE;
    CHECK(hhsm_object_wrap_key_ex(wrap_key,target,&wp,wrapped_buf,sizeof(wrapped_buf),&wrapped_len)==HHSM_ERR_NOT_SUPPORTED);

    /* RSA-OAEP包装/解包。 */
    const hhsm_mechanism_t rsa_allowed[1]={HHSM_MECH_RSA_OAEP};
    hhsm_mechanism_params_t rsa_gen;
    hhsm_mechanism_params_init(&rsa_gen);
    rsa_gen.mechanism=HHSM_MECH_RSA_OAEP;
    rsa_gen.key_bits=1024U;
    hhsm_object_t *rsa_priv=NULL;
    CHECK(generate_object(&env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_RSA_OAEP,
            HHSM_OBJECT_USAGE_UNWRAP|HHSM_OBJECT_USAGE_DECRYPT,rsa_allowed,1U,"RsaWrapPriv",
            &rsa_gen,0U,&rsa_priv));
    uint8_t rsa_pub_blob[1024];
    size_t rsa_pub_len=0U;
    CHECK(hhsm_object_export_public_key(rsa_priv,rsa_pub_blob,sizeof(rsa_pub_blob),&rsa_pub_len)==HHSM_OK);
    hhsm_object_template_t rsa_pub_tmpl;
    hhsm_object_template_init(&rsa_pub_tmpl);
    rsa_pub_tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    rsa_pub_tmpl.algorithm=HHSM_MECH_RSA_OAEP;
    rsa_pub_tmpl.usage=HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_ENCRYPT;
    rsa_pub_tmpl.allowed_mechanism_count=1U;
    rsa_pub_tmpl.allowed_mechanisms[0]=HHSM_MECH_RSA_OAEP;
    snprintf(rsa_pub_tmpl.label,sizeof(rsa_pub_tmpl.label),"RsaWrapPub");
    rsa_pub_tmpl.material=rsa_pub_blob;
    rsa_pub_tmpl.material_length=rsa_pub_len;
    hhsm_object_t *rsa_pub=NULL;
    CHECK(hhsm_object_import(env.session,&rsa_pub_tmpl,&rsa_pub)==HHSM_OK);
    hhsm_mechanism_params_t hybrid;
    hhsm_mechanism_params_init(&hybrid);
    hybrid.mechanism=HHSM_MECH_RSA_OAEP;
    hybrid.hash=HHSM_HASH_SHA256;
    hybrid.label=(const uint8_t *)"wrap-label";
    hybrid.label_length=10U;
    uint8_t hybrid_wrapped[2048];
    wrapped_len=0U;
    CHECK(hhsm_object_wrap_key_ex(rsa_pub,target,&hybrid,NULL,0U,&wrapped_len)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(wrapped_len<=sizeof(hybrid_wrapped));
    CHECK(hhsm_object_wrap_key_ex(rsa_pub,target,&hybrid,hybrid_wrapped,sizeof(hybrid_wrapped),&wrapped_len)==HHSM_OK);
    hhsm_object_template_t hut;
    fill_wrap_target_unwrap_template(&hut,sizeof(target_material));
    hhsm_object_t *hunwrapped=NULL;
    CHECK(hhsm_object_unwrap_key_ex(rsa_priv,&hybrid,&hut,hybrid_wrapped,wrapped_len,&hunwrapped)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(hunwrapped,&attrs)==HHSM_OK);
    CHECK(attrs.material_length==sizeof(target_material));
    CHECK(strcmp(attrs.label,"WrapExTarget")==0);
    hybrid_wrapped[wrapped_len-1U]^=1U;
    hhsm_object_t *hbad=NULL;
    CHECK(hhsm_object_unwrap_key_ex(rsa_priv,&hybrid,&hut,hybrid_wrapped,wrapped_len,&hbad)==HHSM_ERR_AUTHENTICATION);
    CHECK(hbad==NULL);
    /* 旧包装入口默认机制。 */
    wrapped_len=0U;
    CHECK(hhsm_object_wrap_key(wrap_key,target,wrapped_buf,sizeof(wrapped_buf),&wrapped_len)==HHSM_OK);
    hhsm_object_template_t legacy_tmpl;
    fill_wrap_target_unwrap_template(&legacy_tmpl,sizeof(target_material));
    hhsm_object_t *legacy_unwrapped=NULL;
    CHECK(hhsm_object_unwrap_key(wrap_key,&legacy_tmpl,wrapped_buf,wrapped_len,&legacy_unwrapped)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(legacy_unwrapped,&attrs)==HHSM_OK);
    CHECK(attrs.material_length==sizeof(target_material));

    CHECK(hhsm_object_close(legacy_unwrapped)==HHSM_OK);
    CHECK(hhsm_object_close(hunwrapped)==HHSM_OK);
    CHECK(hhsm_object_close(rsa_pub)==HHSM_OK);
    CHECK(hhsm_object_close(rsa_priv)==HHSM_OK);
    CHECK(hhsm_object_close(never_target)==HHSM_OK);
    CHECK(hhsm_object_close(target)==HHSM_OK);
    CHECK(hhsm_object_close(wrap_key)==HHSM_OK);
    CHECK(env_destroy(&env));
    return true;
}

static bool test_faults_fail_closed_and_unsupported()
{
    hhsm_pkcs11_mock_reset();
    Env env;
    env_reset(&env);
    CHECK(env_init(&env)==HHSM_OK);
    CHECK(open_user(&env));

    const hhsm_mechanism_t gcm_allowed[1]={HHSM_MECH_AES_GCM};
    hhsm_object_t *bad=NULL;
    hhsm_pkcs11_mock_set_fault(HHSM_PKCS11_MOCK_FAULT_CREATE_OBJECT);
    CHECK(import_secret(&env,HHSM_MECH_AES_GCM,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
            gcm_allowed,1U,"FaultImport",(const uint8_t *)"0123456789abcdef",16U,0U,&bad)==false);
    hhsm_pkcs11_mock_set_fault(0U);
    CHECK(bad==NULL);
    hhsm_object_t *key=NULL;
    CHECK(import_secret(&env,HHSM_MECH_AES_GCM,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
            gcm_allowed,1U,"FaultKey",(const uint8_t *)"0123456789abcdef",16U,0U,&key));
    const uint8_t nonce[12]={0};
    const uint8_t msg[]="fault message";
    uint8_t out[64];
    size_t out_len=0U;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_GCM;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.nonce=nonce; params.nonce_length=sizeof(nonce);

    hhsm_pkcs11_mock_set_fault(HHSM_PKCS11_MOCK_FAULT_ENCRYPT);
    memset(out,0xAA,sizeof(out));
    CHECK(object_use_simple(key,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_GCM,&params,
            msg,sizeof(msg)-1U,out,sizeof(out),&out_len)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(out_len==0U);
    for(size_t i=0;i<sizeof(out);i++) CHECK(out[i]==0U);
    hhsm_pkcs11_mock_set_fault(HHSM_PKCS11_MOCK_FAULT_SIGN);
    /* 非签名密钥/不支持操作类型在参数校验阶段拒绝。 */
    CHECK(object_use_simple(key,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_AES_GCM,&params,
            msg,sizeof(msg)-1U,out,sizeof(out),&out_len)==HHSM_ERR_INVALID_ARGUMENT);
    hhsm_pkcs11_mock_set_fault(0U);

    /* next_error统一映射与令牌移除。 */
    hhsm_pkcs11_mock_set_next_error(CKR_VENDOR_DEFINED|0x55U);
    CHECK(object_use_simple(key,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_GCM,&params,
            msg,sizeof(msg)-1U,out,sizeof(out),&out_len)==HHSM_ERR_PROVIDER_FAILURE);
    hhsm_pkcs11_mock_set_next_error(CKR_DEVICE_REMOVED);
    CHECK(object_use_simple(key,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_GCM,&params,
            msg,sizeof(msg)-1U,out,sizeof(out),&out_len)==HHSM_ERR_TOKEN_REMOVED);
    hhsm_pkcs11_mock_set_next_error(CKR_OK);

    /* 随机数故障清零输出。 */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RANDOM;
    params.kind=HHSM_OPERATION_KIND_RANDOM;
    params.output_length=32U;
    hhsm_mechanism_operation_t *op=NULL;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_OK);
    hhsm_pkcs11_mock_set_fault(HHSM_PKCS11_MOCK_FAULT_RANDOM);
    memset(out,0x55,sizeof(out));
    CHECK(hhsm_mechanism_operation_final(op,out,32U,&out_len)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(out_len==0U);
    for(size_t i=0;i<32U;i++) CHECK(out[i]==0U);
    hhsm_pkcs11_mock_set_fault(0U);

    /* 未支持能力明确返回NOT_SUPPORTED。 */
    hhsm_stateful_signature_info_t stateful_info;
    memset(&stateful_info,0,sizeof(stateful_info));
    CHECK(hhsm_object_stateful_signature_info(key,&stateful_info)==HHSM_ERR_NOT_SUPPORTED);
    hhsm_atomic_state_t *state=NULL;
    CHECK(hhsm_atomic_state_open(key,&state)==HHSM_ERR_POLICY);
    CHECK(state==NULL);
    hhsm_backup_params_t backup;
    hhsm_backup_params_init(&backup);
    const uint8_t passphrase[]={'p','a','s','s'};
    backup.passphrase=passphrase; backup.passphrase_length=sizeof(passphrase);
    uint8_t backup_out[64];
    size_t backup_len=0U;
    CHECK(hhsm_backup_export(env.provider,0U,&backup,backup_out,sizeof(backup_out),&backup_len)==HHSM_ERR_ACCESS_DENIED);
    CHECK(backup_len==0U);
    CHECK(hhsm_backup_restore(env.provider,0U,&backup,backup_out,sizeof(backup_out))==HHSM_ERR_ACCESS_DENIED);
    CHECK(hhsm_session_backup_export(env.session,0U,&backup,backup_out,sizeof(backup_out),&backup_len)==HHSM_ERR_ACCESS_DENIED);
    CHECK(hhsm_session_backup_restore(env.session,0U,&backup,backup_out,sizeof(backup_out))==HHSM_ERR_ACCESS_DENIED);
    hhsm_operation_request_t async_req;
    hhsm_operation_request_init(&async_req);
    async_req.kind=HHSM_OPERATION_KIND_ENCRYPT;
    hhsm_operation_t *operation=NULL;
    CHECK(hhsm_operation_submit(env.provider,&async_req,&operation)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(operation==NULL);
    hhsm_hpke_params_t hpke;
    hhsm_hpke_params_init(&hpke);
    uint8_t enc[64];
    size_t enc_len=0U;
    hhsm_hpke_context_t *hpke_ctx=NULL;
    CHECK(hhsm_hpke_sender_setup(env.session,key,NULL,&hpke,enc,sizeof(enc),&enc_len,&hpke_ctx)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(hpke_ctx==NULL);

    /* 空指针/非法句柄。 */
    hhsm_object_operation_request_t req;
    hhsm_object_operation_request_init(&req);
    req.kind=HHSM_OPERATION_KIND_ENCRYPT;
    req.mechanism=HHSM_MECH_AES_GCM;
    req.parameters=&params;
    CHECK(hhsm_object_use(NULL,&req)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_object_use(key,NULL)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(close_object(key));

    /* 策略允许弱算法时DES映射可用。 */
    CHECK(env_destroy(&env));
    hhsm_pkcs11_mock_reset();
    env_reset(&env);
    CHECK(env_init(&env,HHSM_MECHANISM_POLICY_ALLOW_WEAK|HHSM_MECHANISM_POLICY_ALLOW_LEGACY)==HHSM_OK);
    CHECK(open_user(&env));
    bool supported=false;
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_DES_CBC,&supported)==HHSM_OK && supported);
    const hhsm_mechanism_t des_allowed[1]={HHSM_MECH_DES_CBC};
    hhsm_object_t *des_key=NULL;
    const uint8_t des_material[8]={1,2,3,4,5,6,7,8};
    CHECK(import_secret(&env,HHSM_MECH_DES_CBC,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
            des_allowed,1U,"DesKey",des_material,sizeof(des_material),0U,&des_key));
    uint8_t des_iv[8]={8,7,6,5,4,3,2,1};
    uint8_t des_plain[8]={1,2,3,4,5,6,7,8};
    uint8_t des_ct[8],des_pt[8];
    size_t des_ct_len=0U,des_pt_len=0U;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_DES_CBC;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.iv=des_iv; params.iv_length=sizeof(des_iv);
    CHECK(object_use_simple(des_key,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_DES_CBC,&params,
            des_plain,sizeof(des_plain),des_ct,sizeof(des_ct),&des_ct_len)==HHSM_OK);
    CHECK(des_ct_len==8U);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_DES_CBC;
    params.kind=HHSM_OPERATION_KIND_DECRYPT;
    params.iv=des_iv; params.iv_length=sizeof(des_iv);
    CHECK(object_use_simple(des_key,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_DES_CBC,&params,
            des_ct,des_ct_len,des_pt,sizeof(des_pt),&des_pt_len)==HHSM_OK);
    CHECK(des_pt_len==8U && memcmp(des_pt,des_plain,8U)==0);
    CHECK(close_object(des_key));
    CHECK(env_destroy(&env));
    return true;
}

struct TestStateSlot
{
    bool in_use;
    uint64_t handle;
    uint64_t generation;
    uint8_t data[256];
    size_t length;
    int refs;
};

struct TestStatefulSlot
{
    bool in_use;
    uint64_t handle;
    uint32_t leaf_index;
    uint32_t max_leaves;
    uint64_t generation;
    bool exhausted;
};

struct TestHpkeSlot
{
    bool in_use;
    bool sender;
    uint8_t key[32];
};

struct TestAsyncSlot
{
    bool in_use;
    bool cancelled;
    bool done;
    bool failed;
    int polls;
    int polls_needed;
};

struct TestExtension
{
    CallbackStats *stats;
    bool fail_token_uninit;
    bool fail_factory_reset;
    bool fail_user_pin_unblock;
    int token_uninit_calls;
    int factory_reset_calls;
    int user_pin_unblock_calls;

    bool fail_async_submit;
    bool fail_async_poll;
    bool fail_async_release;
    bool async_fail_result;
    bool async_cancel_supported;
    int async_polls_needed;
    int async_submit_calls;
    int async_poll_calls;
    int async_cancel_calls;
    int async_release_calls;
    TestAsyncSlot async_ops[4];

    bool fail_state_open;
    bool fail_state_read;
    bool fail_state_cas;
    TestStateSlot states[8];

    bool fail_stateful_sign;
    bool fail_stateful_write;
    bool fail_stateful_info;
    TestStatefulSlot stateful[4];

    bool fail_hpke_setup;
    bool fail_hpke_seal;
    bool fail_hpke_open;
    bool fail_hpke_export;
    int hpke_release_calls;
    TestHpkeSlot hpke[4];

    bool fail_kem_encaps;
    bool fail_kem_decaps;
    bool kem_bad_length;
    int kem_counter;

    bool fail_backup_export;
    bool fail_backup_restore;
    int backup_export_calls;
    int backup_restore_calls;

    bool fail_vendor;
    int vendor_calls;
};

static void test_ext_not_locked(TestExtension *ext)
{
    if((ext!=NULL)&&(ext->stats!=NULL))
    {
        pkcs11_check_not_locked(ext->stats);
    }
}

static void test_ext_reset(TestExtension *ext,CallbackStats *stats)
{
    memset(ext,0,sizeof(*ext));
    ext->stats=stats;
    ext->async_cancel_supported=true;
    ext->async_polls_needed=2;
}

static TestStateSlot *test_ext_state_find(TestExtension *ext,uint64_t handle,bool create)
{
    TestStateSlot *free_slot=NULL;
    for(size_t i=0;i<sizeof(ext->states)/sizeof(ext->states[0]);i++)
    {
        if(ext->states[i].in_use && ext->states[i].handle==handle) return &ext->states[i];
        if((!ext->states[i].in_use) && (free_slot==NULL)) free_slot=&ext->states[i];
    }
    if(!create || (free_slot==NULL)) return NULL;
    memset(free_slot,0,sizeof(*free_slot));
    free_slot->in_use=true;
    free_slot->handle=handle;
    return free_slot;
}

static TestStatefulSlot *test_ext_stateful_find(TestExtension *ext,uint64_t handle,bool create)
{
    TestStatefulSlot *free_slot=NULL;
    for(size_t i=0;i<sizeof(ext->stateful)/sizeof(ext->stateful[0]);i++)
    {
        if(ext->stateful[i].in_use && ext->stateful[i].handle==handle) return &ext->stateful[i];
        if((!ext->stateful[i].in_use) && (free_slot==NULL)) free_slot=&ext->stateful[i];
    }
    if(!create || (free_slot==NULL)) return NULL;
    memset(free_slot,0,sizeof(*free_slot));
    free_slot->in_use=true;
    free_slot->handle=handle;
    free_slot->max_leaves=1024U;
    free_slot->generation=1U;
    return free_slot;
}

static TestHpkeSlot *test_ext_hpke_find(TestExtension *ext,void *context,bool *out_found)
{
    if(out_found!=NULL) *out_found=false;
    for(size_t i=0;i<sizeof(ext->hpke)/sizeof(ext->hpke[0]);i++)
    {
        if((void *)&ext->hpke[i]==context)
        {
            if(out_found!=NULL) *out_found=ext->hpke[i].in_use;
            return &ext->hpke[i];
        }
    }
    return NULL;
}

static TestAsyncSlot *test_ext_async_find(TestExtension *ext,void *operation_usr)
{
    for(size_t i=0;i<sizeof(ext->async_ops)/sizeof(ext->async_ops[0]);i++)
    {
        if((void *)&ext->async_ops[i]==operation_usr) return &ext->async_ops[i];
    }
    return NULL;
}

static hhsm_error_t test_ext_token_uninit(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    (void)session_usr; (void)session_id;
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    ext->token_uninit_calls++;
    return ext->fail_token_uninit?HHSM_ERR_PROVIDER_FAILURE:HHSM_OK;
}

static hhsm_error_t test_ext_factory_reset(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    (void)session_usr; (void)session_id;
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    ext->factory_reset_calls++;
    return ext->fail_factory_reset?HHSM_ERR_PROVIDER_FAILURE:HHSM_OK;
}

static hhsm_error_t test_ext_user_pin_unblock(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    (void)session_usr; (void)session_id;
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    ext->user_pin_unblock_calls++;
    return ext->fail_user_pin_unblock?HHSM_ERR_PROVIDER_FAILURE:HHSM_OK;
}

static hhsm_error_t test_ext_async_submit(void *usr,const hhsm_operation_request_t *request,void **out_op)
{
    (void)request;
    if(out_op==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *out_op=NULL;
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    ext->async_submit_calls++;
    if(ext->fail_async_submit) return HHSM_ERR_PROVIDER_FAILURE;
    for(size_t i=0;i<sizeof(ext->async_ops)/sizeof(ext->async_ops[0]);i++)
    {
        if(!ext->async_ops[i].in_use)
        {
            memset(&ext->async_ops[i],0,sizeof(ext->async_ops[i]));
            ext->async_ops[i].in_use=true;
            ext->async_ops[i].polls_needed=ext->async_polls_needed;
            *out_op=&ext->async_ops[i];
            return HHSM_OK;
        }
    }
    return HHSM_ERR_NO_MEMORY;
}

static hhsm_error_t test_ext_async_poll(void *usr,void *operation_usr,hhsm_operation_status_t *status)
{
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    ext->async_poll_calls++;
    if(ext->fail_async_poll) return HHSM_ERR_PROVIDER_FAILURE;
    TestAsyncSlot *slot=test_ext_async_find(ext,operation_usr);
    if((slot==NULL)||(!slot->in_use)) return HHSM_ERR_INVALID_HANDLE;
    slot->polls++;
    if((!slot->cancelled)&&(!slot->done)&&(slot->polls>=slot->polls_needed))
    {
        slot->done=true;
        slot->failed=ext->async_fail_result;
    }
    memset(status,0,sizeof(*status));
    status->struct_size=(uint32_t)sizeof(*status);
    if(slot->cancelled)
    {
        status->state=HHSM_OPERATION_CANCELLED;
        status->result=HHSM_ERR_OPERATION_CANCELLED;
    }
    else if(slot->done)
    {
        status->state=slot->failed?HHSM_OPERATION_FAILED:HHSM_OPERATION_COMPLETED;
        status->result=slot->failed?HHSM_ERR_INTERNAL:HHSM_OK;
    }
    else
    {
        status->state=HHSM_OPERATION_PENDING;
        status->result=HHSM_OK;
    }
    return HHSM_OK;
}

static hhsm_error_t test_ext_async_cancel(void *usr,void *operation_usr)
{
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    ext->async_cancel_calls++;
    if(!ext->async_cancel_supported) return HHSM_ERR_NOT_SUPPORTED;
    TestAsyncSlot *slot=test_ext_async_find(ext,operation_usr);
    if((slot==NULL)||(!slot->in_use)) return HHSM_ERR_INVALID_HANDLE;
    if(slot->done) return HHSM_ERR_INVALID_STATE;
    slot->cancelled=true;
    return HHSM_OK;
}

static hhsm_error_t test_ext_async_release(void *usr,void *operation_usr)
{
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    ext->async_release_calls++;
    if(ext->fail_async_release) return HHSM_ERR_PROVIDER_FAILURE;
    TestAsyncSlot *slot=test_ext_async_find(ext,operation_usr);
    if((slot==NULL)||(!slot->in_use)) return HHSM_ERR_INVALID_HANDLE;
    memset(slot,0,sizeof(*slot));
    return HHSM_OK;
}

static hhsm_error_t test_ext_state_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle)
{
    (void)session_usr; (void)session_id;
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    if(ext->fail_state_open) return HHSM_ERR_PROVIDER_FAILURE;
    TestStateSlot *slot=test_ext_state_find(ext,object_handle,true);
    if(slot==NULL) return HHSM_ERR_NO_MEMORY;
    slot->refs++;
    return HHSM_OK;
}

static hhsm_error_t test_ext_state_read(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle,uint8_t *data,size_t *length,uint64_t *generation)
{
    (void)session_usr; (void)session_id;
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    if(ext->fail_state_read) return HHSM_ERR_PROVIDER_FAILURE;
    TestStateSlot *slot=test_ext_state_find(ext,object_handle,false);
    size_t current_length=(slot!=NULL)?slot->length:0U;
    uint64_t current_generation=(slot!=NULL)?slot->generation:0U;
    if(generation!=NULL) *generation=current_generation;
    if(data==NULL)
    {
        *length=current_length;
        return HHSM_OK;
    }
    if(*length<current_length)
    {
        *length=current_length;
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    if(current_length>0U) memcpy(data,slot->data,current_length);
    *length=current_length;
    return HHSM_OK;
}

static hhsm_error_t test_ext_state_cas(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle,uint64_t expected_generation,const uint8_t *data,size_t length,
        uint64_t *new_generation)
{
    (void)session_usr; (void)session_id;
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    if(ext->fail_state_cas) return HHSM_ERR_STORAGE;
    TestStateSlot *slot=test_ext_state_find(ext,object_handle,false);
    uint64_t current=(slot!=NULL)?slot->generation:0U;
    if(expected_generation!=current) return HHSM_ERR_CONFLICT;
    if(length>sizeof(slot->data)) return HHSM_ERR_INVALID_ARGUMENT;
    slot=test_ext_state_find(ext,object_handle,true);
    if(slot==NULL) return HHSM_ERR_NO_MEMORY;
    memset(slot->data,0,sizeof(slot->data));
    if(length>0U) memcpy(slot->data,data,length);
    slot->length=length;
    slot->generation=current+1U;
    if(new_generation!=NULL) *new_generation=slot->generation;
    return HHSM_OK;
}

static hhsm_error_t test_ext_state_release(void *usr,uint64_t object_handle)
{
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    TestStateSlot *slot=test_ext_state_find(ext,object_handle,false);
    if((slot!=NULL)&&(slot->refs>0)) slot->refs--;
    return HHSM_OK;
}

static hhsm_error_t test_ext_stateful_sign(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle,const hhsm_object_operation_request_t *request)
{
    (void)session_usr; (void)session_id;
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    if(ext->fail_stateful_sign) return HHSM_ERR_PROVIDER_FAILURE;
    if(ext->fail_stateful_write) return HHSM_ERR_STORAGE;
    if((request==NULL)||(request->output==NULL)||(request->output_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    TestStatefulSlot *slot=test_ext_stateful_find(ext,object_handle,true);
    if(slot==NULL) return HHSM_ERR_NO_MEMORY;
    if(slot->exhausted || (slot->leaf_index>=slot->max_leaves)) return HHSM_ERR_POLICY;
    size_t sig_len=128U;
    if(request->output_capacity<sig_len)
    {
        *request->output_length=sig_len;
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    uint64_t mixer=0x9E3779B97F4A7C15ULL^(uint64_t)slot->leaf_index^((uint64_t)slot->generation<<17U);
    for(size_t i=0;i<sig_len;i++)
    {
        uint8_t value=(uint8_t)(mixer>>((i%8U)*8U));
        if(request->input_length>0U) value^=request->input[i%request->input_length];
        request->output[i]=(uint8_t)(value+(uint8_t)i);
        mixer=mixer*6364136223846793005ULL+1U;
    }
    *request->output_length=sig_len;
    slot->leaf_index++;
    slot->generation++;
    if(slot->leaf_index>=slot->max_leaves) slot->exhausted=true;
    return HHSM_OK;
}

static hhsm_error_t test_ext_stateful_info(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle,hhsm_stateful_signature_info_t *info)
{
    (void)session_usr; (void)session_id;
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    if(ext->fail_stateful_info) return HHSM_ERR_PROVIDER_FAILURE;
    TestStatefulSlot *slot=test_ext_stateful_find(ext,object_handle,true);
    if(slot==NULL) return HHSM_ERR_NO_MEMORY;
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    info->leaf_index=slot->leaf_index;
    info->max_leaves=slot->max_leaves;
    info->state_generation=slot->generation;
    info->exhausted=slot->exhausted;
    info->failed=false;
    return HHSM_OK;
}

static hhsm_error_t test_ext_hpke_sender_setup(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t recipient_handle,uint64_t sender_handle,const hhsm_hpke_params_t *params,
        uint8_t *enc,size_t enc_capacity,size_t *enc_length,void **out_context)
{
    (void)session_usr; (void)session_id;
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    if(enc_length==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *enc_length=0U;
    if(enc_capacity<32U) return HHSM_ERR_BUFFER_TOO_SMALL;
    uint64_t seed=0xD1B54A32D192ED03ULL^recipient_handle^(sender_handle<<7U)^((uint64_t)params->kem_id<<16U);
    for(size_t i=0;i<32U;i++)
    {
        seed=seed*2862933555777941757ULL+3037000493ULL;
        enc[i]=(uint8_t)((seed>>32U)&0xFFU)|1U;
    }
    if(ext->fail_hpke_setup) return HHSM_ERR_PROVIDER_FAILURE;
    TestHpkeSlot *slot=NULL;
    for(size_t i=0;i<sizeof(ext->hpke)/sizeof(ext->hpke[0]);i++)
    {
        if(!ext->hpke[i].in_use) { slot=&ext->hpke[i]; break; }
    }
    if(slot==NULL) return HHSM_ERR_NO_MEMORY;
    memset(slot,0,sizeof(*slot));
    slot->in_use=true;
    slot->sender=true;
    for(size_t i=0;i<32U;i++) slot->key[i]=(uint8_t)(enc[i]^0xA5U^(uint8_t)params->kdf_id);
    *enc_length=32U;
    *out_context=slot;
    return HHSM_OK;
}

static hhsm_error_t test_ext_hpke_receiver_setup(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t recipient_handle,uint64_t sender_handle,const hhsm_hpke_params_t *params,
        const uint8_t *enc,size_t enc_length,void **out_context)
{
    (void)session_usr; (void)session_id; (void)recipient_handle; (void)sender_handle;
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    if((enc==NULL)||(enc_length!=32U)) return HHSM_ERR_INVALID_ARGUMENT;
    if(ext->fail_hpke_setup) return HHSM_ERR_PROVIDER_FAILURE;
    TestHpkeSlot *slot=NULL;
    for(size_t i=0;i<sizeof(ext->hpke)/sizeof(ext->hpke[0]);i++)
    {
        if(!ext->hpke[i].in_use) { slot=&ext->hpke[i]; break; }
    }
    if(slot==NULL) return HHSM_ERR_NO_MEMORY;
    memset(slot,0,sizeof(*slot));
    slot->in_use=true;
    slot->sender=false;
    for(size_t i=0;i<32U;i++) slot->key[i]=(uint8_t)(enc[i]^0xA5U^(uint8_t)params->kdf_id);
    *out_context=slot;
    return HHSM_OK;
}

static uint8_t test_ext_hpke_tag_byte(TestHpkeSlot *slot,const uint8_t *aad,size_t aad_length,
        const uint8_t *data,size_t length,size_t index)
{
    uint8_t value=(uint8_t)(slot->key[index%32U]^slot->key[(index+7U)%32U]^0x5AU^(uint8_t)index);
    for(size_t i=0;i<aad_length;i++) value=(uint8_t)((value*33U)+aad[i]+(uint8_t)i);
    for(size_t i=0;i<length;i++) value=(uint8_t)((value*17U)+data[i]+(uint8_t)(i*3U));
    return value;
}

static hhsm_error_t test_ext_hpke_seal(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *context,const uint8_t *aad,size_t aad_length,const uint8_t *plaintext,size_t plaintext_length,
        uint8_t *ciphertext,size_t ciphertext_capacity,size_t *ciphertext_length)
{
    (void)session_usr; (void)session_id;
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    bool found=false;
    TestHpkeSlot *slot=test_ext_hpke_find(ext,context,&found);
    if((slot==NULL)||(!found)||(!slot->sender)) return HHSM_ERR_INVALID_HANDLE;
    if(ext->fail_hpke_seal) return HHSM_ERR_PROVIDER_FAILURE;
    if(ciphertext_capacity<(plaintext_length+16U)) return HHSM_ERR_BUFFER_TOO_SMALL;
    for(size_t i=0;i<plaintext_length;i++)
    {
        ciphertext[i]=(uint8_t)(plaintext[i]^slot->key[i%32U]^(uint8_t)(i*13U));
    }
    for(size_t i=0;i<16U;i++)
    {
        ciphertext[plaintext_length+i]=test_ext_hpke_tag_byte(slot,aad,aad_length,
                plaintext,plaintext_length,i);
    }
    *ciphertext_length=plaintext_length+16U;
    return HHSM_OK;
}

static hhsm_error_t test_ext_hpke_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *context,const uint8_t *aad,size_t aad_length,const uint8_t *ciphertext,size_t ciphertext_length,
        uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length)
{
    (void)session_usr; (void)session_id;
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    bool found=false;
    TestHpkeSlot *slot=test_ext_hpke_find(ext,context,&found);
    if((slot==NULL)||(!found)||(slot->sender)) return HHSM_ERR_INVALID_HANDLE;
    if(ext->fail_hpke_open) return HHSM_ERR_PROVIDER_FAILURE;
    if(ciphertext_length<16U) return HHSM_ERR_AUTHENTICATION;
    size_t data_length=ciphertext_length-16U;
    if(plaintext_capacity<data_length) return HHSM_ERR_BUFFER_TOO_SMALL;
    for(size_t i=0;i<data_length;i++)
    {
        plaintext[i]=(uint8_t)(ciphertext[i]^slot->key[i%32U]^(uint8_t)(i*13U));
    }
    for(size_t i=0;i<16U;i++)
    {
        uint8_t expected=test_ext_hpke_tag_byte(slot,aad,aad_length,plaintext,data_length,i);
        if(ciphertext[data_length+i]!=expected)
        {
            memset(plaintext,0,data_length);
            return HHSM_ERR_AUTHENTICATION;
        }
    }
    *plaintext_length=data_length;
    return HHSM_OK;
}

static hhsm_error_t test_ext_hpke_export(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *context,const uint8_t *exporter_context,size_t exporter_context_length,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    (void)session_usr; (void)session_id;
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    bool found=false;
    TestHpkeSlot *slot=test_ext_hpke_find(ext,context,&found);
    if((slot==NULL)||(!found)) return HHSM_ERR_INVALID_HANDLE;
    if(ext->fail_hpke_export) return HHSM_ERR_PROVIDER_FAILURE;
    size_t requested=*output_length;
    if((requested==0U)||(output_capacity<requested)) return HHSM_ERR_BUFFER_TOO_SMALL;
    for(size_t i=0;i<requested;i++)
    {
        uint8_t value=(uint8_t)(slot->key[i%32U]^0x3CU^(uint8_t)(i*11U));
        if(exporter_context_length>0U) value^=exporter_context[i%exporter_context_length];
        output[i]=value;
    }
    *output_length=requested;
    return HHSM_OK;
}

static hhsm_error_t test_ext_hpke_release(void *usr,void *context)
{
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    bool found=false;
    TestHpkeSlot *slot=test_ext_hpke_find(ext,context,&found);
    if((slot==NULL)||(!found)) return HHSM_ERR_INVALID_HANDLE;
    ext->hpke_release_calls++;
    memset(slot,0,sizeof(*slot));
    return HHSM_OK;
}

static hhsm_error_t test_ext_kem_encapsulate(void *usr,uint64_t key_handle,
        const hhsm_mechanism_params_t *params,
        uint8_t *ciphertext,size_t ciphertext_capacity,size_t *ciphertext_length,
        uint8_t *shared_secret,size_t shared_capacity,size_t *shared_length)
{
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    if((key_handle==0U)||(params==NULL)||(ciphertext_length==NULL)||(shared_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(ext->fail_kem_encaps)
    {
        if((ciphertext!=NULL)&&(ciphertext_capacity>0U)) memset(ciphertext,0xEE,ciphertext_capacity);
        if((shared_secret!=NULL)&&(shared_capacity>0U)) memset(shared_secret,0xDD,shared_capacity);
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    if((ciphertext==NULL)||(ciphertext_capacity<32U)||
            (shared_secret==NULL)||(shared_capacity<32U))
    {
        *ciphertext_length=32U;
        *shared_length=32U;
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    uint64_t seed=key_handle^((uint64_t)(uint32_t)params->variant<<32U)^(uint64_t)ext->kem_counter;
    ext->kem_counter++;
    if((params->randomizer!=NULL)&&(params->randomizer_length>0U))
    {
        for(size_t i=0;i<params->randomizer_length;i++) seed=(seed*131U)^params->randomizer[i];
    }
    for(size_t i=0;i<32U;i++)
    {
        seed=seed*6364136223846793005ULL+1442695040888963407ULL;
        ciphertext[i]=(uint8_t)((seed>>40U)&0xFFU);
    }
    for(size_t i=0;i<32U;i++) shared_secret[i]=(uint8_t)(ciphertext[i]^0x5AU^(uint8_t)i);
    *ciphertext_length=ext->kem_bad_length?(CK_ULONG)(ciphertext_capacity+1U):32U;
    *shared_length=32U;
    return HHSM_OK;
}

static hhsm_error_t test_ext_kem_decapsulate(void *usr,uint64_t key_handle,
        const hhsm_mechanism_params_t *params,
        const uint8_t *ciphertext,size_t ciphertext_length,
        uint8_t *shared_secret,size_t shared_capacity,size_t *shared_length)
{
    (void)params;
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    if((key_handle==0U)||(ciphertext==NULL)||(ciphertext_length!=32U)||(shared_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(ext->fail_kem_decaps)
    {
        if((shared_secret!=NULL)&&(shared_capacity>0U)) memset(shared_secret,0xCC,shared_capacity);
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    if((shared_secret==NULL)||(shared_capacity<32U))
    {
        *shared_length=32U;
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    for(size_t i=0;i<32U;i++) shared_secret[i]=(uint8_t)(ciphertext[i]^0x5AU^(uint8_t)i);
    *shared_length=32U;
    return HHSM_OK;
}

static hhsm_error_t test_ext_backup_export(void *usr,hhsm_slot_id_t slot_id,
        const hhsm_backup_params_t *params,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    ext->backup_export_calls++;
    (void)slot_id;
    size_t needed=64U;
    if(ext->fail_backup_export)
    {
        if((output!=NULL)&&(output_capacity>0U)) memset(output,0xEE,output_capacity);
        return HHSM_ERR_STORAGE;
    }
    if((output==NULL)||(output_capacity<needed))
    {
        *output_length=needed;
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    output[0]='T'; output[1]='B'; output[2]='K'; output[3]='1';
    for(size_t i=4U;i<needed;i++)
    {
        uint8_t value=(uint8_t)(0x5AU^(uint8_t)(i*29U));
        if((params->passphrase!=NULL)&&(params->passphrase_length>0U))
        {
            value^=(uint8_t)(params->passphrase[(i*7U)%params->passphrase_length]+(uint8_t)i);
        }
        output[i]=value;
    }
    *output_length=needed;
    return HHSM_OK;
}

static hhsm_error_t test_ext_backup_restore(void *usr,hhsm_slot_id_t slot_id,
        const hhsm_backup_params_t *params,const uint8_t *input,size_t input_length)
{
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    (void)slot_id;
    ext->backup_restore_calls++;
    if(ext->fail_backup_restore) return HHSM_ERR_STORAGE;
    if((input==NULL)||(input_length!=64U)||(input[0]!='T')||(input[1]!='B')||(input[2]!='K')||(input[3]!='1'))
    {
        return HHSM_ERR_AUTHENTICATION;
    }
    for(size_t i=4U;i<64U;i++)
    {
        uint8_t value=(uint8_t)(0x5AU^(uint8_t)(i*29U));
        if((params->passphrase!=NULL)&&(params->passphrase_length>0U))
        {
            value^=(uint8_t)(params->passphrase[(i*7U)%params->passphrase_length]+(uint8_t)i);
        }
        if(input[i]!=value) return HHSM_ERR_AUTHENTICATION;
    }
    return HHSM_OK;
}

static hhsm_error_t test_ext_vendor_call(void *usr,uint32_t operation,
        const uint8_t *input,size_t input_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    TestExtension *ext=(TestExtension *)usr;
    test_ext_not_locked(ext);
    ext->vendor_calls++;
    if(ext->fail_vendor)
    {
        if((output!=NULL)&&(output_capacity>0U)) memset(output,0xEE,output_capacity);
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    if(operation!=0x1234U) return HHSM_ERR_NOT_SUPPORTED;
    if(output_capacity<input_length)
    {
        *output_length=input_length;
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    for(size_t i=0;i<input_length;i++) output[i]=input[input_length-1U-i];
    *output_length=input_length;
    return HHSM_OK;
}

static void test_ext_init_callbacks(TestExtension *ext,CallbackStats *stats,hhsm_pkcs11_extension_t *extension)
{
    test_ext_reset(ext,stats);
    hhsm_pkcs11_extension_init(extension);
    extension->usr=ext;
    extension->token_uninit=test_ext_token_uninit;
    extension->token_factory_reset=test_ext_factory_reset;
    extension->user_pin_unblock=test_ext_user_pin_unblock;
    extension->async_submit=test_ext_async_submit;
    extension->async_poll=test_ext_async_poll;
    extension->async_cancel=test_ext_async_cancel;
    extension->async_release=test_ext_async_release;
    extension->state_open=test_ext_state_open;
    extension->state_read=test_ext_state_read;
    extension->state_compare_and_swap=test_ext_state_cas;
    extension->state_release=test_ext_state_release;
    extension->backup_export=test_ext_backup_export;
    extension->backup_restore=test_ext_backup_restore;
    extension->stateful_sign=test_ext_stateful_sign;
    extension->stateful_info=test_ext_stateful_info;
    extension->hpke_sender_setup=test_ext_hpke_sender_setup;
    extension->hpke_receiver_setup=test_ext_hpke_receiver_setup;
    extension->hpke_seal=test_ext_hpke_seal;
    extension->hpke_open=test_ext_hpke_open;
    extension->hpke_export=test_ext_hpke_export;
    extension->hpke_release=test_ext_hpke_release;
    extension->kem_encapsulate=test_ext_kem_encapsulate;
    extension->kem_decapsulate=test_ext_kem_decapsulate;
    extension->vendor_call=test_ext_vendor_call;
}

static bool test_token_admin_extensions_and_recovery()
{
    hhsm_pkcs11_mock_reset();
    Env env;
    env_reset(&env);
    TestExtension ext;
    hhsm_pkcs11_extension_t extension;
    test_ext_init_callbacks(&ext,&env.stats,&extension);
    CHECK(env_init_ex(&env,0U,0U,0U,&extension,NULL,0U)==HHSM_OK);
    hhsm_provider_info_t info;
    CHECK(hhsm_provider_get_info(env.provider,&info)==HHSM_OK);
    CHECK((info.capabilities&HHSM_CAP_TOKEN_INIT)!=0U);
    CHECK((info.capabilities&HHSM_CAP_TOKEN_UNINIT)!=0U);
    CHECK((info.capabilities&HHSM_CAP_FACTORY_RESET)!=0U);
    CHECK((info.capabilities&HHSM_CAP_USER_PIN_UNBLOCK)!=0U);
    CHECK((info.capabilities&HHSM_CAP_SO_PIN)!=0U);
    CHECK((info.capabilities&HHSM_CAP_USER_PIN)!=0U);
    CHECK((info.capabilities&HHSM_CAP_ASYNC)!=0U);
    CHECK((info.capabilities&HHSM_CAP_BACKUP)!=0U);
    CHECK((info.capabilities&HHSM_CAP_STATEFUL_SIGNATURE)==0U);
    CHECK((info.capabilities&HHSM_CAP_HPKE)==0U);

    CHECK(open_user(&env));
    CHECK(hhsm_token_uninit(env.session)==HHSM_ERR_ACCESS_DENIED);
    CHECK(hhsm_token_factory_reset(env.session)==HHSM_ERR_ACCESS_DENIED);
    CHECK(hhsm_user_pin_unblock(env.session)==HHSM_ERR_ACCESS_DENIED);
    CHECK(ext.token_uninit_calls==0 && ext.factory_reset_calls==0 && ext.user_pin_unblock_calls==0);
    CHECK(hhsm_session_logout(env.session)==HHSM_OK);
    const uint8_t so_pin[]={'1','2','3','4','5','6'};
    CHECK(hhsm_session_login(env.session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);

    /* 只读SO会话拒绝启用的令牌注销。 */
    hhsm_session_t *ro_session=NULL;
    hhsm_session_open_params_t ro_params;
    hhsm_session_open_params_init(&ro_params);
    ro_params.slot_id=0U;
    ro_params.flags=0U;
    CHECK(hhsm_session_open(env.provider,&ro_params,&ro_session)==HHSM_OK);
    CHECK(hhsm_token_uninit(ro_session)==HHSM_ERR_READ_ONLY);
    CHECK(hhsm_session_close(ro_session)==HHSM_OK);

    hhsm_object_template_t data_tmpl;
    hhsm_object_template_init(&data_tmpl);
    data_tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(data_tmpl.label,sizeof(data_tmpl.label),"AdminData");
    const uint8_t data_bytes[]="admin-data";
    data_tmpl.material=data_bytes;
    data_tmpl.material_length=sizeof(data_bytes);
    hhsm_object_t *data_object=NULL;
    CHECK(hhsm_object_create(env.session,&data_tmpl,&data_object)==HHSM_OK);
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(data_object,&attrs)==HHSM_OK);

    /* 扩展失败保持会话与对象状态，不破坏本地状态。 */
    ext.fail_token_uninit=true;
    CHECK(hhsm_token_uninit(env.session)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(ext.token_uninit_calls==1);
    hhsm_session_info_t session_info;
    CHECK(hhsm_session_get_info(env.session,&session_info)==HHSM_OK);
    CHECK(session_info.state==HHSM_SESSION_STATE_LOGGED_IN && session_info.role==HHSM_ROLE_SO);
    CHECK(hhsm_object_get_attributes(data_object,&attrs)==HHSM_OK);
    ext.fail_token_uninit=false;
    CHECK(audit_has(&env.audit,HHSM_AUDIT_EVENT_TOKEN_UNINIT,HHSM_ERR_PROVIDER_FAILURE));
    CHECK(hhsm_token_uninit(env.session)==HHSM_OK);
    CHECK(ext.token_uninit_calls==2);
    CHECK(audit_has(&env.audit,HHSM_AUDIT_EVENT_TOKEN_UNINIT,HHSM_OK));
    CHECK(hhsm_session_get_info(env.session,&session_info)==HHSM_ERR_SESSION_CLOSED);
    CHECK(hhsm_object_get_attributes(data_object,&attrs)==HHSM_ERR_SESSION_CLOSED);
    CHECK(hhsm_session_close(env.session)==HHSM_OK);
    env.session=NULL;
    CHECK(hhsm_object_close(data_object)==HHSM_OK);

    /* 工厂重置与用户PIN解锁扩展路径。 */
    hhsm_session_open_params_t rw_params;
    hhsm_session_open_params_init(&rw_params);
    rw_params.slot_id=0U;
    rw_params.flags=HHSM_SESSION_FLAG_READ_WRITE;
    CHECK(hhsm_session_open(env.provider,&rw_params,&env.session)==HHSM_OK);
    CHECK(hhsm_session_login(env.session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    ext.fail_user_pin_unblock=true;
    CHECK(hhsm_user_pin_unblock(env.session)==HHSM_ERR_PROVIDER_FAILURE);
    ext.fail_user_pin_unblock=false;
    CHECK(hhsm_user_pin_unblock(env.session)==HHSM_OK);
    CHECK(ext.user_pin_unblock_calls==2);
    CHECK(hhsm_session_get_info(env.session,&session_info)==HHSM_OK);
    CHECK(session_info.state==HHSM_SESSION_STATE_LOGGED_IN && session_info.role==HHSM_ROLE_SO);
    ext.fail_factory_reset=true;
    CHECK(hhsm_token_factory_reset(env.session)==HHSM_ERR_PROVIDER_FAILURE);
    ext.fail_factory_reset=false;
    CHECK(hhsm_token_factory_reset(env.session)==HHSM_OK);
    CHECK(ext.factory_reset_calls==2);
    CHECK(hhsm_session_get_info(env.session,&session_info)==HHSM_ERR_SESSION_CLOSED);
    CHECK(hhsm_session_close(env.session)==HHSM_OK);
    env.session=NULL;
    CHECK(audit_has(&env.audit,HHSM_AUDIT_EVENT_TOKEN_FACTORY_RESET,HHSM_OK));
    CHECK(audit_has(&env.audit,HHSM_AUDIT_EVENT_USER_PIN_UNBLOCK,HHSM_OK));

    /* 未提供扩展回调时能力不声明并明确返回NOT_SUPPORTED。 */
    CHECK(env_destroy(&env));
    hhsm_pkcs11_mock_reset();
    env_reset(&env);
    CHECK(env_init(&env)==HHSM_OK);
    CHECK(hhsm_provider_get_info(env.provider,&info)==HHSM_OK);
    CHECK((info.capabilities&HHSM_CAP_TOKEN_UNINIT)==0U);
    CHECK((info.capabilities&HHSM_CAP_FACTORY_RESET)==0U);
    CHECK((info.capabilities&HHSM_CAP_USER_PIN_UNBLOCK)==0U);
    CHECK(open_user(&env));
    CHECK(hhsm_token_uninit(env.session)==HHSM_ERR_ACCESS_DENIED);
    CHECK(hhsm_session_logout(env.session)==HHSM_OK);
    CHECK(hhsm_session_login(env.session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_token_uninit(env.session)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(hhsm_token_factory_reset(env.session)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(hhsm_user_pin_unblock(env.session)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(env_destroy(&env));
    return true;
}

static bool export_import_public_test(Env *env,hhsm_object_t *private_object,hhsm_mechanism_t mechanism,
        const hhsm_mechanism_params_t *parameters,hhsm_object_t **out_public)
{
    hhsm_object_attributes_t attrs;
    if(hhsm_object_get_attributes(private_object,&attrs)!=HHSM_OK) return false;
    uint8_t public_blob[2048];
    size_t public_length=0U;
    if(hhsm_object_export_public_key(private_object,public_blob,sizeof(public_blob),&public_length)!=HHSM_OK)
    {
        return false;
    }
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    tmpl.algorithm=mechanism;
    tmpl.usage=HHSM_OBJECT_USAGE_VERIFY|HHSM_OBJECT_USAGE_ENCRYPT;
    tmpl.allowed_mechanism_count=1U;
    tmpl.allowed_mechanisms[0]=mechanism;
    (void)attrs;
    snprintf(tmpl.label,sizeof(tmpl.label),"PublicImported");
    tmpl.material=public_blob;
    tmpl.material_length=public_length;
    tmpl.parameters=parameters;
    return hhsm_object_import(env->session,&tmpl,out_public)==HHSM_OK;
}

static bool test_mechanism_extensions()
{
    hhsm_pkcs11_mock_reset();
    Env env;
    env_reset(&env);
    TestExtension ext;
    hhsm_pkcs11_extension_t extension;
    test_ext_init_callbacks(&ext,&env.stats,&extension);
    hhsm_pkcs11_mechanism_map_t maps[1];
    hhsm_pkcs11_mechanism_map_init(&maps[0]);
    maps[0].mechanism=HHSM_MECH_SNTRUP_KEM;
    maps[0].keygen_mechanism=CKM_ML_KEM_KEY_PAIR_GEN;
    maps[0].operation_mechanism=CKM_ML_KEM;
    maps[0].key_type=CKK_ML_KEM;
    maps[0].parameter_set=CKP_ML_KEM_512;
    CHECK(env_init_ex(&env,0U,0U,0U,&extension,maps,1U)==HHSM_OK);
    CHECK(open_user(&env));

    bool supported=false;
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ML_DSA,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_SLH_DSA,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ML_KEM,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_SNTRUP_KEM,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_FALCON,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_HPKE,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_LMS,&supported)==HHSM_OK && !supported);
    hhsm_provider_info_t provider_info;
    CHECK(hhsm_provider_get_info(env.provider,&provider_info)==HHSM_OK);
    CHECK((provider_info.capabilities&HHSM_CAP_POST_QUANTUM)!=0U);
    CHECK((provider_info.capabilities&HHSM_CAP_KEM)!=0U);

    const hhsm_mechanism_t mldsa_allowed[1]={HHSM_MECH_ML_DSA};
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_ML_DSA;
    params.variant=HHSM_MLDSA_44;
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    tmpl.algorithm=HHSM_MECH_ML_DSA;
    tmpl.usage=HHSM_OBJECT_USAGE_SIGN;
    tmpl.allowed_mechanism_count=1U;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_ML_DSA;
    snprintf(tmpl.label,sizeof(tmpl.label),"MlDsaPriv");
    tmpl.parameters=&params;
    hhsm_object_t *mldsa_priv=NULL;
    CHECK(hhsm_object_generate(env.session,&tmpl,&mldsa_priv)==HHSM_OK);
    hhsm_object_t *mldsa_pub=NULL;
    CHECK(export_import_public_test(&env,mldsa_priv,HHSM_MECH_ML_DSA,&params,&mldsa_pub));
    const uint8_t message[]="pkcs11 ml-dsa message";
    uint8_t signature[8192];
    size_t signature_length=0U;
    hhsm_mechanism_params_t sign_params=params;
    CHECK(object_use_simple(mldsa_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_ML_DSA,&sign_params,
            message,sizeof(message)-1U,signature,sizeof(signature),&signature_length)==HHSM_OK);
    CHECK(signature_length==2420U);
    hhsm_pkcs11_mock_trace_t trace;
    hhsm_pkcs11_mock_get_trace(&trace);
    CHECK(trace.last_mechanism==CKM_ML_DSA);
    hhsm_mechanism_params_t verify_params=params;
    verify_params.tag=signature;
    verify_params.tag_length=signature_length;
    size_t verify_length=0U;
    CHECK(object_use_simple(mldsa_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_ML_DSA,&verify_params,
            message,sizeof(message)-1U,NULL,0U,&verify_length)==HHSM_OK);
    signature[signature_length-1U]^=1U;
    CHECK(object_use_simple(mldsa_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_ML_DSA,&verify_params,
            message,sizeof(message)-1U,NULL,0U,&verify_length)==HHSM_ERR_AUTHENTICATION);
    signature[signature_length-1U]^=1U;

    /* SLH-DSA标准机制映射与签名验签。 */
    params.mechanism=HHSM_MECH_SLH_DSA;
    params.variant=HHSM_SLHDSA_SHA2_128S;
    tmpl.algorithm=HHSM_MECH_SLH_DSA;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_SLH_DSA;
    snprintf(tmpl.label,sizeof(tmpl.label),"SlhDsaPriv");
    hhsm_object_t *slh_priv=NULL;
    CHECK(hhsm_object_generate(env.session,&tmpl,&slh_priv)==HHSM_OK);
    hhsm_object_t *slh_pub=NULL;
    CHECK(export_import_public_test(&env,slh_priv,HHSM_MECH_SLH_DSA,&params,&slh_pub));
    sign_params=params;
    signature_length=0U;
    CHECK(object_use_simple(slh_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_SLH_DSA,&sign_params,
            message,sizeof(message)-1U,signature,sizeof(signature),&signature_length)==HHSM_OK);
    CHECK(signature_length==4096U);
    hhsm_pkcs11_mock_get_trace(&trace);
    CHECK(trace.last_mechanism==CKM_SLH_DSA);
    verify_params=params;
    verify_params.tag=signature;
    verify_params.tag_length=signature_length;
    CHECK(object_use_simple(slh_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_SLH_DSA,&verify_params,
            message,sizeof(message)-1U,NULL,0U,&verify_length)==HHSM_OK);

    /* 配置映射的Falcon厂商机制常量探测与执行。 */
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_FALCON_KEY_PAIR_GEN,false);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_FALCON,&supported)==HHSM_OK && !supported);
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_FALCON_KEY_PAIR_GEN,true);
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_FALCON,true);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_FALCON,&supported)==HHSM_OK && supported);
    params.mechanism=HHSM_MECH_FALCON;
    params.variant=HHSM_FALCON_512;
    tmpl.algorithm=HHSM_MECH_FALCON;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_FALCON;
    snprintf(tmpl.label,sizeof(tmpl.label),"FalconPriv");
    hhsm_object_t *falcon_priv=NULL;
    CHECK(hhsm_object_generate(env.session,&tmpl,&falcon_priv)==HHSM_OK);
    hhsm_object_t *falcon_pub=NULL;
    CHECK(export_import_public_test(&env,falcon_priv,HHSM_MECH_FALCON,&params,&falcon_pub));
    sign_params=params;
    signature_length=0U;
    CHECK(object_use_simple(falcon_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_FALCON,&sign_params,
            message,sizeof(message)-1U,signature,sizeof(signature),&signature_length)==HHSM_OK);
    CHECK(signature_length==666U);
    hhsm_pkcs11_mock_get_trace(&trace);
    CHECK(trace.last_mechanism==CKM_FALCON);
    verify_params=params;
    verify_params.tag=signature;
    verify_params.tag_length=signature_length;
    CHECK(object_use_simple(falcon_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_FALCON,&verify_params,
            message,sizeof(message)-1U,NULL,0U,&verify_length)==HHSM_OK);
    params.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
    sign_params=params;
    CHECK(object_use_simple(falcon_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_FALCON,&sign_params,
            message,sizeof(message)-1U,signature,sizeof(signature),&signature_length)==HHSM_ERR_NOT_SUPPORTED);
    params.flags=0U;

    /* ML-KEM及配置映射KEM封装/解封装、扩展失败清零与长度校验。 */
    params.mechanism=HHSM_MECH_ML_KEM;
    params.variant=HHSM_MLKEM_768;
    tmpl.algorithm=HHSM_MECH_ML_KEM;
    tmpl.allowed_mechanism_count=1U;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_ML_KEM;
    tmpl.usage=HHSM_OBJECT_USAGE_DECRYPT;
    snprintf(tmpl.label,sizeof(tmpl.label),"MlKemPriv");
    hhsm_object_t *mlkem_priv=NULL;
    CHECK(hhsm_object_generate(env.session,&tmpl,&mlkem_priv)==HHSM_OK);
    hhsm_object_t *mlkem_pub=NULL;
    CHECK(export_import_public_test(&env,mlkem_priv,HHSM_MECH_ML_KEM,&params,&mlkem_pub));
    uint8_t ciphertext[64];
    uint8_t shared_secret[64];
    uint8_t recovered_secret[64];
    size_t ciphertext_length=0U;
    size_t shared_length=0U;
    size_t recovered_length=0U;
    hhsm_mechanism_params_t kem_params;
    hhsm_mechanism_params_init(&kem_params);
    kem_params.mechanism=HHSM_MECH_ML_KEM;
    kem_params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    kem_params.variant=HHSM_MLKEM_768;
    kem_params.shared_secret=shared_secret;
    kem_params.shared_secret_capacity=sizeof(shared_secret);
    kem_params.shared_secret_length=&shared_length;
    CHECK(object_use_simple(mlkem_pub,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_ML_KEM,&kem_params,
            NULL,0U,ciphertext,sizeof(ciphertext),&ciphertext_length)==HHSM_OK);
    CHECK(ciphertext_length==32U && shared_length==32U);
    hhsm_mechanism_params_t decaps_params;
    hhsm_mechanism_params_init(&decaps_params);
    decaps_params.mechanism=HHSM_MECH_ML_KEM;
    decaps_params.kind=HHSM_OPERATION_KIND_DECRYPT;
    decaps_params.variant=HHSM_MLKEM_768;
    decaps_params.shared_secret=recovered_secret;
    decaps_params.shared_secret_capacity=sizeof(recovered_secret);
    decaps_params.shared_secret_length=&recovered_length;
    CHECK(object_use_simple(mlkem_priv,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_ML_KEM,&decaps_params,
            ciphertext,ciphertext_length,NULL,0U,&verify_length)==HHSM_OK);
    CHECK(recovered_length==shared_length && memcmp(recovered_secret,shared_secret,shared_length)==0);
    ext.fail_kem_encaps=true;
    memset(ciphertext,0xAA,sizeof(ciphertext));
    memset(shared_secret,0xBB,sizeof(shared_secret));
    shared_length=sizeof(shared_secret);
    CHECK(object_use_simple(mlkem_pub,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_ML_KEM,&kem_params,
            NULL,0U,ciphertext,sizeof(ciphertext),&ciphertext_length)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(ciphertext_length==0U && shared_length==0U);
    for(size_t i=0;i<sizeof(ciphertext);i++) CHECK(ciphertext[i]==0U);
    for(size_t i=0;i<sizeof(shared_secret);i++) CHECK(shared_secret[i]==0U);
    ext.fail_kem_encaps=false;
    ext.kem_bad_length=true;
    CHECK(object_use_simple(mlkem_pub,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_ML_KEM,&kem_params,
            NULL,0U,ciphertext,sizeof(ciphertext),&ciphertext_length)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(ciphertext_length==0U && shared_length==0U);
    ext.kem_bad_length=false;
    kem_params.shared_secret=shared_secret;
    kem_params.shared_secret_capacity=sizeof(shared_secret);
    kem_params.shared_secret_length=&shared_length;
    CHECK(object_use_simple(mlkem_pub,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_ML_KEM,&kem_params,
            NULL,0U,ciphertext,sizeof(ciphertext),&ciphertext_length)==HHSM_OK);
    ext.fail_kem_decaps=true;
    memset(recovered_secret,0xCC,sizeof(recovered_secret));
    recovered_length=sizeof(recovered_secret);
    CHECK(object_use_simple(mlkem_priv,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_ML_KEM,&decaps_params,
            ciphertext,ciphertext_length,NULL,0U,&verify_length)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(recovered_length==0U);
    for(size_t i=0;i<sizeof(recovered_secret);i++) CHECK(recovered_secret[i]==0U);
    ext.fail_kem_decaps=false;

    /* 配置映射的SNTRUP_KEM走映射CKM执行。 */
    params.mechanism=HHSM_MECH_SNTRUP_KEM;
    params.variant=HHSM_SNTRUP_761;
    tmpl.algorithm=HHSM_MECH_SNTRUP_KEM;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_SNTRUP_KEM;
    tmpl.usage=HHSM_OBJECT_USAGE_DECRYPT;
    snprintf(tmpl.label,sizeof(tmpl.label),"SntrupPriv");
    hhsm_object_t *sntrup_priv=NULL;
    CHECK(hhsm_object_generate(env.session,&tmpl,&sntrup_priv)==HHSM_OK);
    hhsm_object_t *sntrup_pub=NULL;
    CHECK(export_import_public_test(&env,sntrup_priv,HHSM_MECH_SNTRUP_KEM,&params,&sntrup_pub));
    hhsm_mechanism_params_init(&kem_params);
    kem_params.mechanism=HHSM_MECH_SNTRUP_KEM;
    kem_params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    kem_params.variant=HHSM_SNTRUP_761;
    kem_params.shared_secret=shared_secret;
    kem_params.shared_secret_capacity=sizeof(shared_secret);
    kem_params.shared_secret_length=&shared_length;
    CHECK(object_use_simple(sntrup_pub,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_SNTRUP_KEM,&kem_params,
            NULL,0U,ciphertext,sizeof(ciphertext),&ciphertext_length)==HHSM_OK);
    CHECK(ciphertext_length==32U && shared_length==32U);

    /* 模块取消声明后立即拒绝，不伪装成功。 */
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_ML_DSA,false);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ML_DSA,&supported)==HHSM_OK && !supported);
    sign_params=params;
    sign_params.mechanism=HHSM_MECH_ML_DSA;
    sign_params.variant=HHSM_MLDSA_44;
    CHECK(object_use_simple(mldsa_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_ML_DSA,&sign_params,
            message,sizeof(message)-1U,signature,sizeof(signature),&signature_length)==HHSM_ERR_NOT_SUPPORTED);
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_ML_DSA,true);

    CHECK(hhsm_object_close(mldsa_pub)==HHSM_OK);
    CHECK(hhsm_object_close(mldsa_priv)==HHSM_OK);
    CHECK(hhsm_object_close(slh_pub)==HHSM_OK);
    CHECK(hhsm_object_close(slh_priv)==HHSM_OK);
    CHECK(hhsm_object_close(falcon_pub)==HHSM_OK);
    CHECK(hhsm_object_close(falcon_priv)==HHSM_OK);
    CHECK(hhsm_object_close(mlkem_pub)==HHSM_OK);
    CHECK(hhsm_object_close(mlkem_priv)==HHSM_OK);
    CHECK(hhsm_object_close(sntrup_pub)==HHSM_OK);
    CHECK(hhsm_object_close(sntrup_priv)==HHSM_OK);
    CHECK(env_destroy(&env));
    return true;
}

static bool test_stateful_state_backup_and_vendor()
{
    hhsm_pkcs11_mock_reset();
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_HSS_KEY_PAIR_GEN,true);
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_HSS,true);
    Env env;
    env_reset(&env);
    TestExtension ext;
    hhsm_pkcs11_extension_t extension;
    test_ext_init_callbacks(&ext,&env.stats,&extension);
    CHECK(env_init_ex(&env,0U,0U,0U,&extension,NULL,0U)==HHSM_OK);
    CHECK(open_user(&env));

    hhsm_provider_info_t info;
    CHECK(hhsm_provider_get_info(env.provider,&info)==HHSM_OK);
    CHECK((info.capabilities&HHSM_CAP_STATEFUL_SIGNATURE)!=0U);
    bool supported=false;
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_HSS,&supported)==HHSM_OK && supported);

    const hhsm_mechanism_t hss_allowed[1]={HHSM_MECH_HSS};
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_HSS;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    params.hss_levels=2U;
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    tmpl.algorithm=HHSM_MECH_HSS;
    tmpl.usage=HHSM_OBJECT_USAGE_SIGN;
    tmpl.allowed_mechanism_count=1U;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_HSS;
    snprintf(tmpl.label,sizeof(tmpl.label),"HssStateful");
    tmpl.parameters=&params;
    hhsm_object_t *hss_key=NULL;
    CHECK(hhsm_object_generate(env.session,&tmpl,&hss_key)==HHSM_OK);

    hhsm_stateful_signature_info_t stateful_info;
    CHECK(hhsm_object_stateful_signature_info(hss_key,&stateful_info)==HHSM_OK);
    CHECK(stateful_info.mechanism==HHSM_MECH_HSS);
    CHECK(stateful_info.leaf_index==0U && stateful_info.max_leaves==1024U);
    CHECK(stateful_info.state_generation==1U && !stateful_info.exhausted);
    hhsm_mechanism_params_t sign_params=params;
    hhsm_object_operation_request_t sign_request;
    hhsm_object_operation_request_init(&sign_request);
    sign_request.kind=HHSM_OPERATION_KIND_SIGN;
    sign_request.mechanism=HHSM_MECH_HSS;
    sign_request.parameters=&sign_params;
    const uint8_t message[]="stateful pkcs11 message";
    uint8_t signature[256];
    size_t signature_length=0U;
    sign_request.input=message;
    sign_request.input_length=sizeof(message)-1U;
    sign_request.output=signature;
    sign_request.output_capacity=sizeof(signature);
    sign_request.output_length=&signature_length;
    CHECK(hhsm_object_stateful_sign(hss_key,&sign_request)==HHSM_OK);
    CHECK(signature_length==128U);
    CHECK(hhsm_object_stateful_signature_info(hss_key,&stateful_info)==HHSM_OK);
    CHECK(stateful_info.leaf_index==1U && stateful_info.state_generation==2U);

    /* 签名与状态写入失败时输出清零且不推进状态。 */
    memset(signature,0xAA,sizeof(signature));
    signature_length=77U;
    ext.fail_stateful_write=true;
    CHECK(hhsm_object_stateful_sign(hss_key,&sign_request)==HHSM_ERR_STORAGE);
    CHECK(signature_length==0U);
    for(size_t i=0;i<sizeof(signature);i++) CHECK(signature[i]==0U);
    ext.fail_stateful_write=false;
    CHECK(hhsm_object_stateful_signature_info(hss_key,&stateful_info)==HHSM_OK);
    CHECK(stateful_info.leaf_index==1U && stateful_info.state_generation==2U);
    memset(signature,0xAA,sizeof(signature));
    signature_length=77U;
    ext.fail_stateful_sign=true;
    CHECK(hhsm_object_stateful_sign(hss_key,&sign_request)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(signature_length==0U);
    for(size_t i=0;i<sizeof(signature);i++) CHECK(signature[i]==0U);
    ext.fail_stateful_sign=false;
    CHECK(hhsm_object_stateful_sign(hss_key,&sign_request)==HHSM_OK);
    CHECK(hhsm_object_stateful_signature_info(hss_key,&stateful_info)==HHSM_OK);
    CHECK(stateful_info.leaf_index==2U && stateful_info.state_generation==3U);
    /* 通用入口对状态化签名路由到原子状态式provider回调。 */
    signature_length=0U;
    CHECK(hhsm_object_use(hss_key,&sign_request)==HHSM_OK);
    CHECK(signature_length==128U);
    CHECK(hhsm_object_stateful_signature_info(hss_key,&stateful_info)==HHSM_OK);
    CHECK(stateful_info.leaf_index==3U && stateful_info.state_generation==4U);

    /* 原子状态扩展。 */
    hhsm_object_template_t data_tmpl;
    hhsm_object_template_init(&data_tmpl);
    data_tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(data_tmpl.label,sizeof(data_tmpl.label),"StateData");
    const uint8_t data_bytes[]="state-data";
    data_tmpl.material=data_bytes;
    data_tmpl.material_length=sizeof(data_bytes);
    hhsm_object_t *data_object=NULL;
    CHECK(hhsm_object_create(env.session,&data_tmpl,&data_object)==HHSM_OK);
    hhsm_atomic_state_t *state=NULL;
    ext.fail_state_open=true;
    CHECK(hhsm_atomic_state_open(data_object,&state)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(state==NULL);
    ext.fail_state_open=false;
    CHECK(hhsm_atomic_state_open(data_object,&state)==HHSM_OK);
    hhsm_atomic_state_info_t state_info;
    CHECK(hhsm_atomic_state_get_info(state,&state_info)==HHSM_OK);
    CHECK(state_info.generation==0U && state_info.length==0U);
    uint8_t state_data[64];
    size_t state_length=sizeof(state_data);
    uint64_t generation=0U;
    CHECK(hhsm_atomic_state_read(state,state_data,&state_length,&generation)==HHSM_OK);
    CHECK(state_length==0U && generation==0U);
    const uint8_t state_v1[]={'v','1'};
    uint64_t new_generation=0U;
    CHECK(hhsm_atomic_state_compare_and_swap(state,0U,state_v1,sizeof(state_v1),&new_generation)==HHSM_OK);
    CHECK(new_generation==1U);
    state_length=sizeof(state_data);
    CHECK(hhsm_atomic_state_read(state,state_data,&state_length,&generation)==HHSM_OK);
    CHECK(state_length==sizeof(state_v1) && generation==1U && memcmp(state_data,state_v1,sizeof(state_v1))==0);
    const uint8_t state_conflict[]={'x'};
    CHECK(hhsm_atomic_state_compare_and_swap(state,0U,state_conflict,sizeof(state_conflict),&new_generation)==HHSM_ERR_CONFLICT);
    ext.fail_state_read=true;
    memset(state_data,0xAA,sizeof(state_data));
    state_length=sizeof(state_data);
    CHECK(hhsm_atomic_state_read(state,state_data,&state_length,&generation)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(state_length==0U && generation==0U);
    for(size_t i=0;i<sizeof(state_data);i++) CHECK(state_data[i]==0U);
    ext.fail_state_read=false;
    ext.fail_state_cas=true;
    CHECK(hhsm_atomic_state_compare_and_swap(state,1U,state_conflict,sizeof(state_conflict),&new_generation)==HHSM_ERR_STORAGE);
    ext.fail_state_cas=false;
    CHECK(hhsm_atomic_state_close(state)==HHSM_OK);
    /* 密钥对象不得通过通用原子状态接口读取或修改状态。 */
    hhsm_atomic_state_t *stateful_state=NULL;
    CHECK(hhsm_atomic_state_open(hss_key,&stateful_state)==HHSM_ERR_POLICY);
    CHECK(stateful_state==NULL);
    CHECK(hhsm_object_stateful_signature_info(hss_key,&stateful_info)==HHSM_OK);
    CHECK(stateful_info.leaf_index==3U && stateful_info.state_generation==4U);

    /* 备份恢复扩展。 */
    hhsm_backup_params_t backup;
    hhsm_backup_params_init(&backup);
    const uint8_t passphrase[]={'p','a','s','s','w','o','r','d'};
    backup.passphrase=passphrase;
    backup.passphrase_length=sizeof(passphrase);
    uint8_t backup_buffer[128];
    size_t backup_length=0U;
    /* 旧provider级接口与非SO会话均拒绝；SO读写会话经扩展回调执行。 */
    memset(backup_buffer,0xAA,sizeof(backup_buffer));
    CHECK(hhsm_backup_export(env.provider,0U,&backup,backup_buffer,sizeof(backup_buffer),&backup_length)==HHSM_ERR_ACCESS_DENIED);
    CHECK(backup_length==0U);
    for(size_t i=0;i<sizeof(backup_buffer);i++) CHECK(backup_buffer[i]==0U);
    CHECK(hhsm_backup_restore(env.provider,0U,&backup,backup_buffer,64U)==HHSM_ERR_ACCESS_DENIED);
    CHECK(hhsm_session_backup_export(env.session,0U,&backup,backup_buffer,sizeof(backup_buffer),&backup_length)==HHSM_ERR_ACCESS_DENIED);
    CHECK(hhsm_session_backup_restore(env.session,0U,&backup,backup_buffer,64U)==HHSM_ERR_ACCESS_DENIED);
    CHECK(ext.backup_export_calls==0 && ext.backup_restore_calls==0);
    const uint8_t so_pin[]={'1','2','3','4','5','6'};
    const uint8_t user_pin[]={'1','2','3','4'};
    CHECK(hhsm_session_logout(env.session)==HHSM_OK);
    CHECK(hhsm_session_login(env.session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_session_backup_export(env.session,0U,&backup,NULL,0U,&backup_length)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(backup_length==64U);
    CHECK(hhsm_session_backup_export(env.session,0U,&backup,backup_buffer,sizeof(backup_buffer),&backup_length)==HHSM_OK);
    CHECK(backup_length==64U);
    for(size_t i=0;i+sizeof(passphrase)<=backup_length;i++)
    {
        CHECK(memcmp(backup_buffer+i,passphrase,sizeof(passphrase))!=0);
    }
    CHECK(hhsm_session_backup_restore(env.session,0U,&backup,backup_buffer,backup_length)==HHSM_OK);
    backup_buffer[10]^=1U;
    CHECK(hhsm_session_backup_restore(env.session,0U,&backup,backup_buffer,backup_length)==HHSM_ERR_AUTHENTICATION);
    backup_buffer[10]^=1U;
    ext.fail_backup_export=true;
    memset(backup_buffer,0xAA,sizeof(backup_buffer));
    backup_length=99U;
    CHECK(hhsm_session_backup_export(env.session,0U,&backup,backup_buffer,sizeof(backup_buffer),&backup_length)==HHSM_ERR_STORAGE);
    CHECK(backup_length==0U);
    for(size_t i=0;i<sizeof(backup_buffer);i++) CHECK(backup_buffer[i]==0U);
    ext.fail_backup_export=false;
    ext.fail_backup_restore=true;
    CHECK(hhsm_session_backup_restore(env.session,0U,&backup,backup_buffer,64U)==HHSM_ERR_STORAGE);
    ext.fail_backup_restore=false;
    CHECK(hhsm_session_logout(env.session)==HHSM_OK);
    CHECK(hhsm_session_login(env.session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    CHECK(ext.backup_export_calls==3 && ext.backup_restore_calls==3);
    CHECK(audit_has(&env.audit,HHSM_AUDIT_EVENT_BACKUP_EXPORT,HHSM_OK));
    CHECK(audit_has(&env.audit,HHSM_AUDIT_EVENT_BACKUP_RESTORE,HHSM_OK));

    /* 厂商扩展操作。 */
    const uint8_t vendor_input[]={'a','b','c','d'};
    uint8_t vendor_output[16];
    size_t vendor_length=0U;
    CHECK(hhsm_provider_vendor_call(env.provider,0x1234U,vendor_input,sizeof(vendor_input),
            vendor_output,sizeof(vendor_output),&vendor_length)==HHSM_OK);
    CHECK(vendor_length==sizeof(vendor_input) && memcmp(vendor_output,"dcba",4U)==0);
    CHECK(hhsm_provider_vendor_call(env.provider,0x1234U,vendor_input,sizeof(vendor_input),
            vendor_output,2U,&vendor_length)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(vendor_length==sizeof(vendor_input));
    CHECK(hhsm_provider_vendor_call(env.provider,0x9999U,vendor_input,sizeof(vendor_input),
            vendor_output,sizeof(vendor_output),&vendor_length)==HHSM_ERR_NOT_SUPPORTED);
    ext.fail_vendor=true;
    memset(vendor_output,0xAA,sizeof(vendor_output));
    vendor_length=7U;
    CHECK(hhsm_provider_vendor_call(env.provider,0x1234U,vendor_input,sizeof(vendor_input),
            vendor_output,sizeof(vendor_output),&vendor_length)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(vendor_length==0U);
    for(size_t i=0;i<sizeof(vendor_output);i++) CHECK(vendor_output[i]==0U);
    ext.fail_vendor=false;
    CHECK(ext.vendor_calls==4);

    /* LMS/XMSS标准机制映射同样可探测与执行有状态签名。 */
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_LMS_KEY_PAIR_GEN,true);
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_LMS,true);
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_XMSS_KEY_PAIR_GEN,true);
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_XMSS,true);
    hhsm_object_t *lms_key=NULL;
    hhsm_object_t *xmss_key=NULL;
    for(uint32_t i=0U;i<2U;i++)
    {
        hhsm_mechanism_t stateful_mech=(i==0U)?HHSM_MECH_LMS:HHSM_MECH_XMSS;
        hhsm_object_template_init(&tmpl);
        tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
        tmpl.algorithm=stateful_mech;
        tmpl.usage=HHSM_OBJECT_USAGE_SIGN;
        tmpl.allowed_mechanism_count=1U;
        tmpl.allowed_mechanisms[0]=stateful_mech;
        snprintf(tmpl.label,sizeof(tmpl.label),"%sStateful",(i==0U)?"Lms":"Xmss");
        hhsm_mechanism_params_t stateful_params;
        hhsm_mechanism_params_init(&stateful_params);
        stateful_params.mechanism=stateful_mech;
        stateful_params.kind=HHSM_OPERATION_KIND_SIGN;
        tmpl.parameters=&stateful_params;
        hhsm_object_t **target=(i==0U)?&lms_key:&xmss_key;
        CHECK(hhsm_object_generate(env.session,&tmpl,target)==HHSM_OK);
        hhsm_mechanism_params_t sign_stateful=stateful_params;
        hhsm_object_operation_request_t req;
        hhsm_object_operation_request_init(&req);
        req.kind=HHSM_OPERATION_KIND_SIGN;
        req.mechanism=stateful_mech;
        req.parameters=&sign_stateful;
        req.input=message;
        req.input_length=sizeof(message)-1U;
        req.output=signature;
        req.output_capacity=sizeof(signature);
        req.output_length=&signature_length;
        signature_length=0U;
        CHECK(hhsm_object_stateful_sign(*target,&req)==HHSM_OK);
        CHECK(signature_length==128U);
        CHECK(hhsm_object_stateful_signature_info(*target,&stateful_info)==HHSM_OK);
        CHECK(stateful_info.mechanism==stateful_mech && stateful_info.leaf_index==1U);
    }

    CHECK(hhsm_object_destroy(data_object)==HHSM_OK);
    CHECK(hhsm_object_close(data_object)==HHSM_OK);
    CHECK(hhsm_object_destroy(hss_key)==HHSM_OK);
    CHECK(hhsm_object_close(hss_key)==HHSM_OK);
    CHECK(hhsm_object_destroy(lms_key)==HHSM_OK);
    CHECK(hhsm_object_close(lms_key)==HHSM_OK);
    CHECK(hhsm_object_destroy(xmss_key)==HHSM_OK);
    CHECK(hhsm_object_close(xmss_key)==HHSM_OK);
    CHECK(env_destroy(&env));
    return true;
}

static CK_RV test_fail_mechanism_info(CK_SLOT_ID slotID,CK_MECHANISM_TYPE type,CK_MECHANISM_INFO_PTR pInfo)
{
    (void)slotID;
    (void)type;
    (void)pInfo;
    return CKR_FUNCTION_FAILED;
}

static bool test_capability_probe()
{
    hhsm_pkcs11_mock_reset();
    CK_FUNCTION_LIST fn=*hhsm_pkcs11_mock_function_list();
    CK_MECHANISM_TYPE only_aes[]={CKM_AES_GCM};
    hhsm_pkcs11_mock_set_mechanism_list(only_aes,1U);
    Env env;
    env_reset(&env);
    CHECK(env_init_functions(&env,&fn)==HHSM_OK);
    hhsm_provider_info_t info;
    CHECK(hhsm_provider_get_info(env.provider,&info)==HHSM_OK);
    CHECK((info.capabilities&HHSM_CAP_SYMMETRIC)!=0U);
    CHECK((info.capabilities&(HHSM_CAP_ASYMMETRIC|HHSM_CAP_KEY_AGREEMENT|
            HHSM_CAP_KEM|HHSM_CAP_HPKE|HHSM_CAP_POST_QUANTUM|HHSM_CAP_STATEFUL_SIGNATURE))==0U);
    bool supported=false;
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_AES_GCM,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_RSA_PKCS1_V15,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ECDH,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_RANDOM,&supported)==HHSM_OK && supported);
    hhsm_token_info_t token_info;
    CHECK(hhsm_token_get_info(env.provider,0U,&token_info)==HHSM_OK);
    CHECK(token_info.capabilities==info.capabilities);
    CHECK(env_destroy(&env));

    hhsm_pkcs11_mock_reset();
    CK_MECHANISM_TYPE asym_agree[]={CKM_RSA_PKCS,CKM_ECDH1_DERIVE};
    hhsm_pkcs11_mock_set_mechanism_list(asym_agree,2U);
    env_reset(&env);
    CHECK(env_init(&env)==HHSM_OK);
    CHECK(hhsm_provider_get_info(env.provider,&info)==HHSM_OK);
    CHECK((info.capabilities&HHSM_CAP_ASYMMETRIC)!=0U);
    CHECK((info.capabilities&HHSM_CAP_KEY_AGREEMENT)!=0U);
    CHECK((info.capabilities&HHSM_CAP_RANDOM)!=0U);
    CHECK((info.capabilities&(HHSM_CAP_SYMMETRIC|HHSM_CAP_KEM|HHSM_CAP_HPKE|
            HHSM_CAP_POST_QUANTUM|HHSM_CAP_STATEFUL_SIGNATURE))==0U);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_RSA_PKCS1_V15,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ECDH,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_AES_GCM,&supported)==HHSM_OK && !supported);
    CHECK(env_destroy(&env));

    hhsm_pkcs11_mock_reset();
    CK_MECHANISM_TYPE only_ecdsa[]={CKM_ECDSA};
    hhsm_pkcs11_mock_set_mechanism_list(only_ecdsa,1U);
    env_reset(&env);
    CHECK(env_init(&env)==HHSM_OK);
    CHECK(hhsm_provider_get_info(env.provider,&info)==HHSM_OK);
    CHECK((info.capabilities&HHSM_CAP_ASYMMETRIC)!=0U);
    CHECK((info.capabilities&(HHSM_CAP_SYMMETRIC|HHSM_CAP_KEY_AGREEMENT))==0U);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ECDSA,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ECDH,&supported)==HHSM_OK && !supported);
    CHECK(env_destroy(&env));

    hhsm_pkcs11_mock_reset();
    CK_FUNCTION_LIST bad_info=*hhsm_pkcs11_mock_function_list();
    bad_info.C_GetMechanismInfo=test_fail_mechanism_info;
    CK_MECHANISM_TYPE only_aes2[]={CKM_AES_GCM};
    hhsm_pkcs11_mock_set_mechanism_list(only_aes2,1U);
    env_reset(&env);
    CHECK(env_init_functions(&env,&bad_info)==HHSM_OK);
    CHECK(hhsm_provider_get_info(env.provider,&info)==HHSM_OK);
    CHECK((info.capabilities&HHSM_CAP_SYMMETRIC)==0U);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_AES_GCM,&supported)==HHSM_OK && !supported);
    CHECK(env_destroy(&env));
    return true;
}

static bool test_hpke_extension()
{
    hhsm_pkcs11_mock_reset();
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_HPKE,true);
    Env env;
    env_reset(&env);
    TestExtension ext;
    hhsm_pkcs11_extension_t extension;
    test_ext_init_callbacks(&ext,&env.stats,&extension);
    hhsm_pkcs11_mechanism_map_t map;
    hhsm_pkcs11_mechanism_map_init(&map);
    map.mechanism=HHSM_MECH_HPKE;
    map.operation_mechanism=CKM_HPKE;
    map.key_type=0U;
    CHECK(env_init_ex(&env,0U,0U,0U,&extension,&map,1U)==HHSM_OK);
    CHECK(open_user(&env));
    bool supported=false;
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_HPKE,&supported)==HHSM_OK && supported);
    hhsm_provider_info_t info;
    CHECK(hhsm_provider_get_info(env.provider,&info)==HHSM_OK);
    CHECK((info.capabilities&HHSM_CAP_HPKE)!=0U);

    hhsm_mechanism_params_t key_params;
    hhsm_mechanism_params_init(&key_params);
    key_params.mechanism=HHSM_MECH_HPKE;
    key_params.curve=HHSM_CURVE_X25519;
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    tmpl.algorithm=HHSM_MECH_X25519;
    tmpl.usage=HHSM_OBJECT_USAGE_DECRYPT|HHSM_OBJECT_USAGE_DERIVE;
    tmpl.allowed_mechanism_count=1U;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_HPKE;
    snprintf(tmpl.label,sizeof(tmpl.label),"HpkeRecipPriv");
    hhsm_object_t *recipient_priv=NULL;
    CHECK(hhsm_object_generate(env.session,&tmpl,&recipient_priv)==HHSM_OK);
    hhsm_object_t *recipient_pub=NULL;
    CHECK(export_import_public_test(&env,recipient_priv,HHSM_MECH_X25519,&key_params,&recipient_pub));
    tmpl.label[0]='H'; snprintf(tmpl.label,sizeof(tmpl.label),"HpkeSenderPriv");
    hhsm_object_t *sender_priv=NULL;
    CHECK(hhsm_object_generate(env.session,&tmpl,&sender_priv)==HHSM_OK);
    hhsm_object_t *sender_pub=NULL;
    CHECK(export_import_public_test(&env,sender_priv,HHSM_MECH_X25519,&key_params,&sender_pub));
    {
        hhsm_object_update_params_t allow_hpke;
        hhsm_object_attributes_t updated_attrs;
        hhsm_object_update_params_init(&allow_hpke);
        allow_hpke.update_mask=HHSM_OBJECT_UPDATE_MECHANISMS;
        allow_hpke.allowed_mechanism_count=1U;
        allow_hpke.allowed_mechanisms[0]=HHSM_MECH_HPKE;
        CHECK(hhsm_object_update_attributes(recipient_pub,&allow_hpke,&updated_attrs)==HHSM_OK);
        CHECK(hhsm_object_update_attributes(sender_pub,&allow_hpke,&updated_attrs)==HHSM_OK);
    }
    hhsm_hpke_params_t hp;
    hhsm_hpke_params_init(&hp);
    hp.mode=HHSM_HPKE_MODE_BASE;
    hp.kem_id=HHSM_HPKE_KEM_X25519;
    hp.kdf_id=HHSM_HPKE_KDF_SHA256;
    hp.aead_id=HHSM_HPKE_AEAD_AES128_GCM;
    uint8_t enc[64];
    size_t enc_length=0U;
    hhsm_hpke_context_t *sender=NULL;
    hhsm_hpke_context_t *receiver=NULL;
    CHECK(hhsm_hpke_sender_setup(env.session,recipient_pub,NULL,&hp,enc,sizeof(enc),&enc_length,&sender)==HHSM_OK);
    CHECK(enc_length==32U && sender!=NULL);
    CHECK(hhsm_hpke_receiver_setup(env.session,recipient_priv,NULL,&hp,enc,enc_length,&receiver)==HHSM_OK);
    CHECK(receiver!=NULL);
    const uint8_t aad[]="hpke-aad";
    const uint8_t plaintext[]="hpke-extension-message";
    uint8_t ciphertext[128];
    uint8_t decrypted[128];
    size_t ciphertext_length=0U;
    size_t decrypted_length=0U;
    CHECK(hhsm_hpke_seal(sender,aad,sizeof(aad)-1U,plaintext,sizeof(plaintext)-1U,
            ciphertext,sizeof(ciphertext),&ciphertext_length)==HHSM_OK);
    CHECK(ciphertext_length==sizeof(plaintext)-1U+16U);
    CHECK(hhsm_hpke_open(receiver,aad,sizeof(aad)-1U,ciphertext,ciphertext_length,
            decrypted,sizeof(decrypted),&decrypted_length)==HHSM_OK);
    CHECK(decrypted_length==sizeof(plaintext)-1U && memcmp(decrypted,plaintext,decrypted_length)==0);
    uint8_t exporter_s[16],exporter_r[16];
    size_t exporter_s_len=sizeof(exporter_s),exporter_r_len=sizeof(exporter_r);
    const uint8_t export_ctx[]="ctx";
    CHECK(hhsm_hpke_export(sender,export_ctx,sizeof(export_ctx),exporter_s,sizeof(exporter_s),&exporter_s_len)==HHSM_OK);
    CHECK(hhsm_hpke_export(receiver,export_ctx,sizeof(export_ctx),exporter_r,sizeof(exporter_r),&exporter_r_len)==HHSM_OK);
    CHECK(exporter_s_len==sizeof(exporter_s) && exporter_r_len==sizeof(exporter_r));
    CHECK(memcmp(exporter_s,exporter_r,sizeof(exporter_s))==0);

    /* 对象用途/机制/对象类策略校验 */
    {
        hhsm_object_template_t wrong_tmpl;
        hhsm_object_template_init(&wrong_tmpl);
        wrong_tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
        wrong_tmpl.algorithm=HHSM_MECH_X25519;
        wrong_tmpl.usage=HHSM_OBJECT_USAGE_DERIVE;
        wrong_tmpl.allowed_mechanism_count=1U;
        wrong_tmpl.allowed_mechanisms[0]=HHSM_MECH_HPKE;
        snprintf(wrong_tmpl.label,sizeof(wrong_tmpl.label),"HpkeWrongUsage");
        hhsm_object_t *wrong_priv=NULL;
        CHECK(hhsm_object_generate(env.session,&wrong_tmpl,&wrong_priv)==HHSM_OK);
        hhsm_object_t *wrong_pub=NULL;
        CHECK(export_import_public_test(&env,wrong_priv,HHSM_MECH_X25519,&key_params,&wrong_pub));
        hhsm_object_attributes_t wrong_attrs;
        CHECK(hhsm_object_get_attributes(wrong_pub,&wrong_attrs)==HHSM_OK);
        hhsm_object_update_params_t wrong_update;
        hhsm_object_update_params_init(&wrong_update);
        wrong_update.update_mask=HHSM_OBJECT_UPDATE_USAGE|HHSM_OBJECT_UPDATE_MECHANISMS;
        wrong_update.usage=HHSM_OBJECT_USAGE_VERIFY;
        wrong_update.allowed_mechanism_count=1U;
        wrong_update.allowed_mechanisms[0]=HHSM_MECH_HPKE;
        CHECK(hhsm_object_update_attributes(wrong_pub,&wrong_update,&wrong_attrs)==HHSM_OK);
        hhsm_hpke_context_t *policy_ctx=NULL;
        memset(enc,0xAA,sizeof(enc));
        enc_length=99U;
        CHECK(hhsm_hpke_sender_setup(env.session,wrong_pub,NULL,&hp,enc,sizeof(enc),&enc_length,&policy_ctx)==HHSM_ERR_POLICY);
        CHECK(policy_ctx==NULL && enc_length==0U);
        for(size_t i=0;i<sizeof(enc);i++) CHECK(enc[i]==0U);
        CHECK(hhsm_hpke_receiver_setup(env.session,wrong_priv,NULL,&hp,enc,sizeof(enc),&policy_ctx)==HHSM_ERR_POLICY);
        CHECK(policy_ctx==NULL);
        /* 对象类不符与机制未允许均拒绝 */
        hhsm_object_template_t data_tmpl;
        hhsm_object_template_init(&data_tmpl);
        data_tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
        snprintf(data_tmpl.label,sizeof(data_tmpl.label),"HpkeData");
        const uint8_t data_bytes[]="data";
        data_tmpl.material=data_bytes;
        data_tmpl.material_length=sizeof(data_bytes);
        hhsm_object_t *data_object=NULL;
        CHECK(hhsm_object_create(env.session,&data_tmpl,&data_object)==HHSM_OK);
        CHECK(hhsm_hpke_sender_setup(env.session,data_object,NULL,&hp,enc,sizeof(enc),&enc_length,&policy_ctx)==HHSM_ERR_POLICY);
        CHECK(policy_ctx==NULL && enc_length==0U);
        CHECK(hhsm_hpke_receiver_setup(env.session,data_object,NULL,&hp,enc,sizeof(enc),&policy_ctx)==HHSM_ERR_POLICY);
        hhsm_object_update_params_t no_hpke;
        hhsm_object_update_params_init(&no_hpke);
        no_hpke.update_mask=HHSM_OBJECT_UPDATE_MECHANISMS;
        no_hpke.allowed_mechanism_count=1U;
        no_hpke.allowed_mechanisms[0]=HHSM_MECH_X25519;
        CHECK(hhsm_object_update_attributes(recipient_pub,&no_hpke,&wrong_attrs)==HHSM_OK);
        CHECK(hhsm_hpke_sender_setup(env.session,recipient_pub,NULL,&hp,enc,sizeof(enc),&enc_length,&policy_ctx)==HHSM_ERR_POLICY);
        CHECK(policy_ctx==NULL && enc_length==0U);
        hhsm_object_update_params_t restore_hpke;
        hhsm_object_update_params_init(&restore_hpke);
        restore_hpke.update_mask=HHSM_OBJECT_UPDATE_MECHANISMS;
        restore_hpke.allowed_mechanism_count=1U;
        restore_hpke.allowed_mechanisms[0]=HHSM_MECH_HPKE;
        CHECK(hhsm_object_update_attributes(recipient_pub,&restore_hpke,&wrong_attrs)==HHSM_OK);
        CHECK(hhsm_object_close(data_object)==HHSM_OK);
        CHECK(hhsm_object_close(wrong_pub)==HHSM_OK);
        CHECK(hhsm_object_close(wrong_priv)==HHSM_OK);
    }
    /* 失败路径清零输出并释放扩展上下文。 */
    ext.fail_hpke_seal=true;
    memset(ciphertext,0xAA,sizeof(ciphertext));
    ciphertext_length=99U;
    CHECK(hhsm_hpke_seal(sender,aad,sizeof(aad)-1U,plaintext,sizeof(plaintext)-1U,
            ciphertext,sizeof(ciphertext),&ciphertext_length)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(ciphertext_length==0U);
    for(size_t i=0;i<sizeof(ciphertext);i++) CHECK(ciphertext[i]==0U);
    ext.fail_hpke_seal=false;
    ext.fail_hpke_open=true;
    memset(decrypted,0xAA,sizeof(decrypted));
    decrypted_length=99U;
    CHECK(hhsm_hpke_open(receiver,aad,sizeof(aad)-1U,ciphertext,0U,decrypted,sizeof(decrypted),&decrypted_length)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_hpke_seal(sender,aad,sizeof(aad)-1U,plaintext,sizeof(plaintext)-1U,
            ciphertext,sizeof(ciphertext),&ciphertext_length)==HHSM_OK);
    CHECK(hhsm_hpke_open(receiver,aad,sizeof(aad)-1U,ciphertext,ciphertext_length,
            decrypted,sizeof(decrypted),&decrypted_length)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(decrypted_length==0U);
    ext.fail_hpke_open=false;
    ext.fail_hpke_setup=true;
    memset(enc,0xAA,sizeof(enc));
    enc_length=77U;
    hhsm_hpke_context_t *failed_ctx=NULL;
    CHECK(hhsm_hpke_sender_setup(env.session,recipient_pub,NULL,&hp,enc,sizeof(enc),&enc_length,&failed_ctx)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(enc_length==0U && failed_ctx==NULL);
    for(size_t i=0;i<sizeof(enc);i++) CHECK(enc[i]==0U);
    ext.fail_hpke_setup=false;
    CHECK(hhsm_hpke_close(sender)==HHSM_OK);
    CHECK(hhsm_hpke_close(receiver)==HHSM_OK);
    CHECK(ext.hpke_release_calls==2);
    /* 映射未声明时不支持；单次object_use HPKE仍明确拒绝。 */
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_HPKE,false);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_HPKE,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_hpke_sender_setup(env.session,recipient_pub,NULL,&hp,enc,sizeof(enc),&enc_length,&failed_ctx)==HHSM_ERR_NOT_SUPPORTED);
    hhsm_pkcs11_mock_set_mechanism_enabled(CKM_HPKE,true);
    hhsm_object_update_params_t update;
    hhsm_object_update_params_init(&update);
    update.update_mask=HHSM_OBJECT_UPDATE_MECHANISMS;
    update.allowed_mechanism_count=1U;
    update.allowed_mechanisms[0]=HHSM_MECH_HPKE;
    hhsm_object_attributes_t pub_attrs;
    CHECK(hhsm_object_update_attributes(recipient_pub,&update,&pub_attrs)==HHSM_OK);
    hhsm_mechanism_params_t op_params;
    hhsm_mechanism_params_init(&op_params);
    op_params.mechanism=HHSM_MECH_HPKE;
    op_params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    uint8_t op_out[64];
    size_t op_out_len=0U;
    CHECK(object_use_simple(recipient_pub,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_HPKE,&op_params,
            NULL,0U,op_out,sizeof(op_out),&op_out_len)==HHSM_ERR_NOT_SUPPORTED);
    hhsm_atomic_state_t *key_state=NULL;
    CHECK(hhsm_atomic_state_open(recipient_priv,&key_state)==HHSM_ERR_POLICY);
    CHECK(key_state==NULL);
    CHECK(hhsm_atomic_state_open(recipient_pub,&key_state)==HHSM_ERR_POLICY);
    CHECK(key_state==NULL);
    CHECK(hhsm_object_close(recipient_pub)==HHSM_OK);
    CHECK(hhsm_object_close(recipient_priv)==HHSM_OK);
    CHECK(hhsm_object_close(sender_pub)==HHSM_OK);
    CHECK(hhsm_object_close(sender_priv)==HHSM_OK);
    CHECK(env_destroy(&env));
    return true;
}

static bool test_async_extension_and_config_compat()
{
    hhsm_pkcs11_mock_reset();
    Env env;
    env_reset(&env);
    TestExtension ext;
    hhsm_pkcs11_extension_t extension;
    test_ext_init_callbacks(&ext,&env.stats,&extension);
    CHECK(env_init_ex(&env,0U,0U,0U,&extension,NULL,0U)==HHSM_OK);
    hhsm_provider_info_t info;
    CHECK(hhsm_provider_get_info(env.provider,&info)==HHSM_OK);
    CHECK((info.capabilities&HHSM_CAP_ASYNC)!=0U);
    hhsm_operation_request_t request;
    hhsm_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_CUSTOM;
    hhsm_operation_t *operation=NULL;
    hhsm_operation_status_t status;
    CHECK(hhsm_operation_submit(env.provider,&request,&operation)==HHSM_OK);
    CHECK(hhsm_operation_wait(operation,1000U,&status)==HHSM_OK);
    CHECK(status.state==HHSM_OPERATION_COMPLETED && status.result==HHSM_OK);
    CHECK(hhsm_operation_release(operation)==HHSM_OK);
    CHECK(ext.async_submit_calls==1 && ext.async_release_calls==1 && ext.async_poll_calls>=2);

    ext.async_polls_needed=100;
    CHECK(hhsm_operation_submit(env.provider,&request,&operation)==HHSM_OK);
    CHECK(hhsm_operation_poll(operation,&status)==HHSM_OK && status.state==HHSM_OPERATION_PENDING);
    CHECK(hhsm_operation_cancel(operation)==HHSM_OK);
    CHECK(hhsm_operation_poll(operation,&status)==HHSM_OK && status.state==HHSM_OPERATION_CANCELLED);
    CHECK(hhsm_operation_release(operation)==HHSM_OK);
    CHECK(ext.async_cancel_calls==1);
    ext.async_fail_result=true;
    ext.async_polls_needed=1;
    CHECK(hhsm_operation_submit(env.provider,&request,&operation)==HHSM_OK);
    CHECK(hhsm_operation_poll(operation,&status)==HHSM_OK && status.state==HHSM_OPERATION_FAILED);
    CHECK(status.result==HHSM_ERR_INTERNAL);
    CHECK(hhsm_operation_release(operation)==HHSM_OK);
    ext.async_fail_result=false;
    ext.fail_async_submit=true;
    CHECK(hhsm_operation_submit(env.provider,&request,&operation)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(operation==NULL);
    ext.fail_async_submit=false;
    CHECK(hhsm_operation_submit(env.provider,&request,&operation)==HHSM_OK);
    ext.fail_async_poll=true;
    CHECK(hhsm_operation_poll(operation,&status)==HHSM_ERR_PROVIDER_FAILURE);
    ext.fail_async_poll=false;
    ext.fail_async_release=true;
    CHECK(hhsm_operation_release(operation)==HHSM_ERR_PROVIDER_FAILURE);
    ext.fail_async_release=false;
    CHECK(env_destroy(&env));

    /* 旧struct_size配置布局兼容。 */
    hhsm_pkcs11_mock_reset();
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    hhsm_context_t *context=NULL;
    hhsm_provider_t *provider=NULL;
    CHECK(hhsm_context_create(&runtime,&context)==HHSM_OK);
    hhsm_pkcs11_config_t config;
    hhsm_pkcs11_config_init(&config);
    config.functions=hhsm_pkcs11_mock_function_list();
    config.struct_size=(uint32_t)offsetof(hhsm_pkcs11_config_t,extension);
    CHECK(hhsm_pkcs11_provider_create(context,&config,&provider)==HHSM_OK);
    CHECK(provider!=NULL);
    CHECK(hhsm_provider_get_info(provider,&info)==HHSM_OK);
    CHECK((info.capabilities&HHSM_CAP_ASYNC)==0U);
    CHECK(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    provider=NULL;

    /* 扩展ABI版本/长度校验与旧扩展表长度兼容。 */
    hhsm_pkcs11_extension_t short_extension;
    test_ext_init_callbacks(&ext,&env.stats,&short_extension);
    short_extension.struct_size=(uint32_t)offsetof(hhsm_pkcs11_extension_t,vendor_call);
    config=hhsm_pkcs11_config_t();
    hhsm_pkcs11_config_init(&config);
    config.functions=hhsm_pkcs11_mock_function_list();
    config.extension=&short_extension;
    CHECK(hhsm_pkcs11_provider_create(context,&config,&provider)==HHSM_OK);
    CHECK(provider!=NULL);
    const uint8_t vendor_input[]={'x','y'};
    uint8_t vendor_output[4];
    size_t vendor_length=0U;
    CHECK(hhsm_provider_vendor_call(provider,0x1234U,vendor_input,sizeof(vendor_input),
            vendor_output,sizeof(vendor_output),&vendor_length)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    provider=NULL;
    hhsm_pkcs11_extension_t bad_extension;
    test_ext_init_callbacks(&ext,&env.stats,&bad_extension);
    bad_extension.abi_version=HHSM_PKCS11_EXTENSION_ABI_VERSION+1U;
    config=hhsm_pkcs11_config_t();
    hhsm_pkcs11_config_init(&config);
    config.functions=hhsm_pkcs11_mock_function_list();
    config.extension=&bad_extension;
    CHECK(hhsm_pkcs11_provider_create(context,&config,&provider)==HHSM_ERR_VERSION);
    bad_extension.abi_version=HHSM_PKCS11_EXTENSION_ABI_VERSION;
    bad_extension.struct_size=4U;
    CHECK(hhsm_pkcs11_provider_create(context,&config,&provider)==HHSM_ERR_INVALID_ARGUMENT);
    bad_extension.struct_size=(uint32_t)sizeof(bad_extension)+4U;
    CHECK(hhsm_pkcs11_provider_create(context,&config,&provider)==HHSM_ERR_INVALID_ARGUMENT);

    hhsm_pkcs11_mechanism_map_t bad_map;
    hhsm_pkcs11_mechanism_map_init(&bad_map);
    config=hhsm_pkcs11_config_t();
    hhsm_pkcs11_config_init(&config);
    config.functions=hhsm_pkcs11_mock_function_list();
    config.mechanism_maps=&bad_map;
    config.mechanism_map_count=1U;
    CHECK(hhsm_pkcs11_provider_create(context,&config,&provider)==HHSM_ERR_INVALID_ARGUMENT);
    bad_map.mechanism=HHSM_MECH_FALCON;
    bad_map.operation_mechanism=CKM_FALCON;
    bad_map.keygen_mechanism=CKM_FALCON_KEY_PAIR_GEN;
    bad_map.key_type=CKK_FALCON;
    CHECK(hhsm_pkcs11_provider_create(context,&config,&provider)==HHSM_OK);
    CHECK(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    provider=NULL;
    hhsm_pkcs11_mechanism_map_t bad_maps[2]={bad_map,bad_map};
    config.mechanism_maps=bad_maps;
    config.mechanism_map_count=2U;
    CHECK(hhsm_pkcs11_provider_create(context,&config,&provider)==HHSM_ERR_INVALID_ARGUMENT);
    config.mechanism_maps=NULL;
    config.mechanism_map_count=1U;
    CHECK(hhsm_pkcs11_provider_create(context,&config,&provider)==HHSM_ERR_INVALID_ARGUMENT);
    config.mechanism_maps=bad_maps;
    config.mechanism_map_count=HHSM_PKCS11_MAX_MECHANISM_MAPS+1U;
    CHECK(hhsm_pkcs11_provider_create(context,&config,&provider)==HHSM_ERR_INVALID_ARGUMENT);
    hhsm_context_destroy(context);
    return true;
}

struct SoftPkcs11Env
{
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    hhsm_session_t *session;
};

static bool soft_pkcs11_env_init(SoftPkcs11Env *env)
{
    memset(env,0,sizeof(*env));
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    if(hhsm_context_create(&runtime,&env->context)!=HHSM_OK) return false;
    hhsm_soft_config_t cfg;
    hhsm_soft_config_init(&cfg);
    cfg.pin_hash_iterations=100U;
    if(hhsm_soft_provider_create(env->context,&cfg,&env->provider)!=HHSM_OK) return false;
    const uint8_t so_pin[]={'S','O','P','I','N','1'};
    if(hhsm_token_init(env->provider,0U,so_pin,sizeof(so_pin),"SoftCompare")!=HHSM_OK) return false;
    hhsm_session_open_params_t op;
    hhsm_session_open_params_init(&op);
    op.slot_id=0U;
    op.flags=HHSM_SESSION_FLAG_READ_WRITE;
    if(hhsm_session_open(env->provider,&op,&env->session)!=HHSM_OK) return false;
    return hhsm_session_login(env->session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK;
}

static bool soft_pkcs11_env_destroy(SoftPkcs11Env *env)
{
    bool ok=true;
    if(env->session!=NULL) ok=ok&&(hhsm_session_close(env->session)==HHSM_OK);
    if((env->provider!=NULL)&&(env->context!=NULL))
    {
        ok=ok&&(hhsm_context_unregister_provider(env->context,env->provider)==HHSM_OK);
    }
    if(env->context!=NULL) hhsm_context_destroy(env->context);
    memset(env,0,sizeof(*env));
    return ok;
}

static bool import_secret_on_session(hhsm_session_t *session,hhsm_mechanism_t algorithm,uint32_t usage,
        const hhsm_mechanism_t *allowed,uint32_t allowed_count,const char *label,
        const uint8_t *material,size_t material_length,hhsm_object_t **out_object)
{
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    tmpl.allowed_mechanism_count=allowed_count;
    for(uint32_t i=0;i<allowed_count;i++) tmpl.allowed_mechanisms[i]=allowed[i];
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.material=material;
    tmpl.material_length=material_length;
    return hhsm_object_import(session,&tmpl,out_object)==HHSM_OK;
}

static bool test_aead_short_plaintext_and_soft_compare()
{
    hhsm_pkcs11_mock_reset();
    Env env;
    env_reset(&env);
    CHECK(env_init(&env)==HHSM_OK);
    CHECK(open_user(&env));
    SoftPkcs11Env soft;
    CHECK(soft_pkcs11_env_init(&soft));

    const hhsm_mechanism_t mechanisms[]={
        HHSM_MECH_AES_GCM,HHSM_MECH_AES_CCM,HHSM_MECH_AES_OCB,HHSM_MECH_CHACHA20_POLY1305
    };
    const uint8_t key_material[32]={
        0x10,0x21,0x32,0x43,0x54,0x65,0x76,0x87,0x98,0xA9,0xBA,0xCB,0xDC,0xED,0xFE,0x0F,
        0x01,0x12,0x23,0x34,0x45,0x56,0x67,0x78,0x89,0x9A,0xAB,0xBC,0xCD,0xDE,0xEF,0xF0
    };
    const uint8_t nonce[12]={1,2,3,4,5,6,7,8,9,10,11,12};
    const uint8_t aad[]="aead-short-aad";
    const size_t lengths[]={0U,1U,8U,16U,17U,32U};
    for(size_t mi=0;mi<sizeof(mechanisms)/sizeof(mechanisms[0]);mi++)
    {
        hhsm_mechanism_t mech=mechanisms[mi];
        hhsm_object_t *pkey=NULL;
        hhsm_object_t *skey=NULL;
        CHECK(import_secret(&env,mech,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
                &mech,1U,"AeadP11",key_material,sizeof(key_material),0U,&pkey));
        CHECK(import_secret_on_session(soft.session,mech,
                HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
                &mech,1U,"AeadSoft",key_material,sizeof(key_material),&skey));
        for(size_t li=0;li<sizeof(lengths)/sizeof(lengths[0]);li++)
        {
            size_t length=lengths[li];
            uint8_t plaintext[32];
            for(size_t i=0;i<sizeof(plaintext);i++) plaintext[i]=(uint8_t)(i*5U+length);
            const uint8_t *input=(length>0U)?plaintext:NULL;
            uint8_t pct[64],pt[64],sct[64],stag[16],st[64];
            size_t pct_len=0U,pt_len=0U,stag_len=0U,st_len=0U;
            uint8_t ptag[16];
            size_t ptag_len=0U;
            hhsm_mechanism_params_t params;
            hhsm_mechanism_params_init(&params);
            params.mechanism=mech;
            params.nonce=nonce; params.nonce_length=sizeof(nonce);
            params.aad=aad; params.aad_length=sizeof(aad)-1U;
            params.tag_out=ptag; params.tag_out_capacity=sizeof(ptag); params.tag_out_length=&ptag_len;
            CHECK(object_use_simple(pkey,HHSM_OPERATION_KIND_ENCRYPT,mech,&params,
                    input,length,pct,sizeof(pct),&pct_len)==HHSM_OK);
            CHECK(pct_len==length && ptag_len==16U);
            hhsm_mechanism_params_t dec;
            hhsm_mechanism_params_init(&dec);
            dec.mechanism=mech;
            dec.nonce=nonce; dec.nonce_length=sizeof(nonce);
            dec.aad=aad; dec.aad_length=sizeof(aad)-1U;
            dec.tag=ptag; dec.tag_length=ptag_len;
            memset(pt,0xAA,sizeof(pt));
            CHECK(object_use_simple(pkey,HHSM_OPERATION_KIND_DECRYPT,mech,&dec,
                    (length>0U)?pct:NULL,length,pt,sizeof(pt),&pt_len)==HHSM_OK);
            CHECK(pt_len==length && ((length==0U)||(memcmp(pt,plaintext,length)==0)));
            uint8_t bad_tag[16];
            memcpy(bad_tag,ptag,sizeof(bad_tag));
            bad_tag[0]^=0x80U;
            dec.tag=bad_tag;
            memset(pt,0x55,sizeof(pt));
            pt_len=99U;
            CHECK(object_use_simple(pkey,HHSM_OPERATION_KIND_DECRYPT,mech,&dec,
                    (length>0U)?pct:NULL,length,pt,sizeof(pt),&pt_len)==HHSM_ERR_AUTHENTICATION);
            CHECK(pt_len==0U);
            for(size_t i=0;i<sizeof(pt);i++) CHECK(pt[i]==0U);
            if(length>0U)
            {
                uint8_t bad_ct[64];
                memcpy(bad_ct,pct,length);
                bad_ct[length-1U]^=0x01U;
                dec.tag=ptag;
                memset(pt,0x66,sizeof(pt));
                pt_len=88U;
                CHECK(object_use_simple(pkey,HHSM_OPERATION_KIND_DECRYPT,mech,&dec,
                        bad_ct,length,pt,sizeof(pt),&pt_len)==HHSM_ERR_AUTHENTICATION);
                CHECK(pt_len==0U);
                for(size_t i=0;i<sizeof(pt);i++) CHECK(pt[i]==0U);
            }

            /* soft后端相同输入对照：长度、明文字节与篡改失败语义一致。 */
            hhsm_mechanism_params_t sp;
            hhsm_mechanism_params_init(&sp);
            sp.mechanism=mech;
            sp.nonce=nonce; sp.nonce_length=sizeof(nonce);
            sp.aad=aad; sp.aad_length=sizeof(aad)-1U;
            sp.tag_out=stag; sp.tag_out_capacity=sizeof(stag); sp.tag_out_length=&stag_len;
            CHECK(object_use_simple(skey,HHSM_OPERATION_KIND_ENCRYPT,mech,&sp,
                    input,length,sct,sizeof(sct),&st_len)==HHSM_OK);
            CHECK(st_len==length && stag_len==16U);
            hhsm_mechanism_params_t sdec;
            hhsm_mechanism_params_init(&sdec);
            sdec.mechanism=mech;
            sdec.nonce=nonce; sdec.nonce_length=sizeof(nonce);
            sdec.aad=aad; sdec.aad_length=sizeof(aad)-1U;
            sdec.tag=stag; sdec.tag_length=stag_len;
            memset(st,0xAA,sizeof(st));
            CHECK(object_use_simple(skey,HHSM_OPERATION_KIND_DECRYPT,mech,&sdec,
                    (length>0U)?sct:NULL,length,st,sizeof(st),&st_len)==HHSM_OK);
            CHECK(st_len==length && ((length==0U)||(memcmp(st,plaintext,length)==0)));
            uint8_t sbad_tag[16];
            memcpy(sbad_tag,stag,sizeof(sbad_tag));
            sbad_tag[0]^=0x80U;
            sdec.tag=sbad_tag;
            CHECK(object_use_simple(skey,HHSM_OPERATION_KIND_DECRYPT,mech,&sdec,
                    (length>0U)?sct:NULL,length,st,sizeof(st),&st_len)==HHSM_ERR_AUTHENTICATION);
        }
        CHECK(close_object(pkey));
        CHECK(close_object(skey));
    }
    CHECK(soft_pkcs11_env_destroy(&soft));
    CHECK(env_destroy(&env));
    return true;
}

static bool test_ecdh_default_lengths_and_curve_check()
{
    hhsm_pkcs11_mock_reset();
    Env env;
    env_reset(&env);
    CHECK(env_init(&env)==HHSM_OK);
    CHECK(open_user(&env));
    const hhsm_curve_t curves[]={HHSM_CURVE_P256,HHSM_CURVE_SECP384R1,HHSM_CURVE_P521};
    const size_t lengths[]={32U,48U,66U};
    for(size_t i=0;i<sizeof(curves)/sizeof(curves[0]);i++)
    {
        hhsm_mechanism_params_t gen;
        hhsm_mechanism_params_init(&gen);
        gen.mechanism=HHSM_MECH_ECDH;
        gen.curve=curves[i];
        hhsm_curve_t wrong=(curves[i]==HHSM_CURVE_P256)?HHSM_CURVE_SECP384R1:HHSM_CURVE_P256;
        char prefix[32];
        snprintf(prefix,sizeof(prefix),"EcdhCurve%zu",i);
        /* 复用本地soft生成对照默认长度；PKCS#11对象由Mock生成。 */
        const hhsm_mechanism_t allowed[2]={HHSM_MECH_ECDH,HHSM_MECH_AES_GCM};
        hhsm_object_t *a=NULL,*b=NULL;
        char la[64],lb[64],ls[64];
        snprintf(la,sizeof(la),"%sA",prefix);
        snprintf(lb,sizeof(lb),"%sB",prefix);
        snprintf(ls,sizeof(ls),"%sS",prefix);
        CHECK(generate_object(&env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ECDH,
                HHSM_OBJECT_USAGE_DERIVE,allowed,1U,la,&gen,0U,&a));
        CHECK(generate_object(&env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ECDH,
                HHSM_OBJECT_USAGE_DERIVE,allowed,1U,lb,&gen,0U,&b));
        uint8_t apub[256],bpub[256];
        size_t apub_len=0U,bpub_len=0U;
        CHECK(hhsm_object_export_public_key(a,apub,sizeof(apub),&apub_len)==HHSM_OK);
        CHECK(hhsm_object_export_public_key(b,bpub,sizeof(bpub),&bpub_len)==HHSM_OK);
        hhsm_object_template_t tmpl;
        hhsm_object_template_init(&tmpl);
        tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
        tmpl.algorithm=HHSM_MECH_AES_GCM;
        tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
        tmpl.allowed_mechanism_count=1U;
        tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_GCM;
        snprintf(tmpl.label,sizeof(tmpl.label),"%s",ls);
        hhsm_mechanism_params_t dp;
        hhsm_mechanism_params_init(&dp);
        dp.mechanism=HHSM_MECH_ECDH;
        dp.kind=HHSM_OPERATION_KIND_DERIVE;
        dp.curve=curves[i];
        hhsm_object_operation_request_t req;
        hhsm_object_operation_request_init(&req);
        req.kind=HHSM_OPERATION_KIND_DERIVE;
        req.mechanism=HHSM_MECH_ECDH;
        req.parameters=&dp;
        req.input=bpub; req.input_length=bpub_len;
        hhsm_object_t *shared=NULL;
        CHECK(hhsm_object_derive_key(a,&req,&tmpl,&shared)==HHSM_OK);
        hhsm_object_attributes_t attrs;
        CHECK(hhsm_object_get_attributes(shared,&attrs)==HHSM_OK);
        CHECK(attrs.material_length==lengths[i]);
        CHECK(close_object(shared));
        shared=NULL;
        /* 错误curve拒绝，且不创建派生对象。 */
        dp.curve=wrong;
        req.parameters=&dp;
        CHECK(hhsm_object_derive_key(a,&req,&tmpl,&shared)==HHSM_ERR_INVALID_ARGUMENT);
        CHECK(shared==NULL);
        /* 错误curve与未指定curve但公钥blob曲线不同（通过另一曲线公钥） */
        hhsm_object_t *ca=NULL,*cb=NULL;
        hhsm_mechanism_params_t gen2;
        hhsm_mechanism_params_init(&gen2);
        gen2.mechanism=HHSM_MECH_ECDH;
        gen2.curve=wrong;
        char lca[64],lcb[64];
        snprintf(lca,sizeof(lca),"%sCA",prefix);
        snprintf(lcb,sizeof(lcb),"%sCB",prefix);
        CHECK(generate_object(&env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ECDH,
                HHSM_OBJECT_USAGE_DERIVE,allowed,1U,lca,&gen2,0U,&ca));
        CHECK(generate_object(&env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ECDH,
                HHSM_OBJECT_USAGE_DERIVE,allowed,1U,lcb,&gen2,0U,&cb));
        uint8_t cpub[256];
        size_t cpub_len=0U;
        CHECK(hhsm_object_export_public_key(ca,cpub,sizeof(cpub),&cpub_len)==HHSM_OK);
        dp.curve=HHSM_CURVE_NONE;
        req.parameters=&dp;
        req.input=cpub; req.input_length=cpub_len;
        CHECK(hhsm_object_derive_key(b,&req,&tmpl,&shared)==HHSM_ERR_INVALID_ARGUMENT);
        CHECK(shared==NULL);
        /* 与soft后端派生默认长度一致。 */
        SoftPkcs11Env soft;
        CHECK(soft_pkcs11_env_init(&soft));
        hhsm_object_t *sa=NULL,*sb=NULL;
        hhsm_object_template_t stmpl;
        hhsm_object_template_init(&stmpl);
        stmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
        stmpl.algorithm=HHSM_MECH_HMAC_SHA256;
        stmpl.usage=HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_VERIFY;
        stmpl.allowed_mechanism_count=1U;
        stmpl.allowed_mechanisms[0]=HHSM_MECH_HMAC_SHA256;
        snprintf(stmpl.label,sizeof(stmpl.label),"SoftEcdhShared");
        hhsm_object_t *spriv_a=NULL,*spriv_b=NULL;
        hhsm_object_template_t priv_tmpl;
        hhsm_object_template_init(&priv_tmpl);
        priv_tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
        priv_tmpl.algorithm=HHSM_MECH_ECDH;
        priv_tmpl.usage=HHSM_OBJECT_USAGE_DERIVE;
        priv_tmpl.allowed_mechanism_count=1U;
        priv_tmpl.allowed_mechanisms[0]=HHSM_MECH_ECDH;
        priv_tmpl.parameters=&gen;
        snprintf(priv_tmpl.label,sizeof(priv_tmpl.label),"SoftEcdhA");
        CHECK(hhsm_object_generate(soft.session,&priv_tmpl,&spriv_a)==HHSM_OK);
        snprintf(priv_tmpl.label,sizeof(priv_tmpl.label),"SoftEcdhB");
        CHECK(hhsm_object_generate(soft.session,&priv_tmpl,&spriv_b)==HHSM_OK);
        uint8_t sapub[256],sbpub[256];
        size_t sapub_len=0U,sbpub_len=0U;
        CHECK(hhsm_object_export_public_key(spriv_a,sapub,sizeof(sapub),&sapub_len)==HHSM_OK);
        CHECK(hhsm_object_export_public_key(spriv_b,sbpub,sizeof(sbpub),&sbpub_len)==HHSM_OK);
        hhsm_mechanism_params_t sdp;
        hhsm_mechanism_params_init(&sdp);
        sdp.mechanism=HHSM_MECH_ECDH;
        sdp.kind=HHSM_OPERATION_KIND_DERIVE;
        sdp.curve=curves[i];
        hhsm_object_operation_request_t sreq;
        hhsm_object_operation_request_init(&sreq);
        sreq.kind=HHSM_OPERATION_KIND_DERIVE;
        sreq.mechanism=HHSM_MECH_ECDH;
        sreq.parameters=&sdp;
        sreq.input=sbpub; sreq.input_length=sbpub_len;
        CHECK(hhsm_object_derive_key(spriv_a,&sreq,&stmpl,&sa)==HHSM_OK);
        hhsm_object_attributes_t sattrs;
        CHECK(hhsm_object_get_attributes(sa,&sattrs)==HHSM_OK);
        CHECK(sattrs.material_length==lengths[i]);
        sdp.curve=wrong;
        sreq.parameters=&sdp;
        CHECK(hhsm_object_derive_key(spriv_a,&sreq,&stmpl,&sb)==HHSM_ERR_INVALID_ARGUMENT);
        CHECK(sb==NULL);
        CHECK(close_object(sa));
        CHECK(close_object(spriv_a));
        CHECK(close_object(spriv_b));
        CHECK(soft_pkcs11_env_destroy(&soft));
        CHECK(close_object(ca));
        CHECK(close_object(cb));
        CHECK(close_object(a));
        CHECK(close_object(b));
    }
    CHECK(env_destroy(&env));
    return true;
}

static bool test_pkcs11_session_scoped_object_handles()
{
    /* 直接验证mock模块句柄会话作用域。 */
    hhsm_pkcs11_mock_reset();
    CK_FUNCTION_LIST_PTR fn=hhsm_pkcs11_mock_function_list();
    CHECK(fn!=NULL);
    CHECK(fn->C_Initialize(NULL)==CKR_OK);
    CK_SESSION_HANDLE sa=CK_INVALID_HANDLE,sb=CK_INVALID_HANDLE;
    CHECK(fn->C_OpenSession(0U,CKF_SERIAL_SESSION|CKF_RW_SESSION,NULL,NULL,&sa)==CKR_OK);
    CHECK(fn->C_OpenSession(0U,CKF_SERIAL_SESSION|CKF_RW_SESSION,NULL,NULL,&sb)==CKR_OK);
    const uint8_t pin[]={'1','2','3','4'};
    CHECK(fn->C_Login(sa,CKU_USER,(CK_UTF8CHAR_PTR)(uintptr_t)pin,sizeof(pin))==CKR_OK);
    CK_OBJECT_CLASS cls=CKO_DATA;
    CK_BYTE label[]={'S','c','o','p','e'};
    CK_BYTE value[]={'v','a','l','u','e'};
    CK_ATTRIBUTE tmpl[4];
    memset(tmpl,0,sizeof(tmpl));
    tmpl[0].type=CKA_CLASS; tmpl[0].pValue=&cls; tmpl[0].ulValueLen=sizeof(cls);
    tmpl[1].type=CKA_TOKEN; CK_BBOOL token_true=CK_TRUE; tmpl[1].pValue=&token_true; tmpl[1].ulValueLen=sizeof(token_true);
    tmpl[2].type=CKA_LABEL; tmpl[2].pValue=label; tmpl[2].ulValueLen=sizeof(label);
    tmpl[3].type=CKA_VALUE; tmpl[3].pValue=value; tmpl[3].ulValueLen=sizeof(value);
    CK_OBJECT_HANDLE ha=CK_INVALID_HANDLE;
    CHECK(fn->C_CreateObject(sa,tmpl,4U,&ha)==CKR_OK);
    CHECK(ha!=CK_INVALID_HANDLE);
    CK_ATTRIBUTE attr;
    CK_BYTE out[16];
    memset(&attr,0,sizeof(attr));
    attr.type=CKA_VALUE; attr.pValue=out; attr.ulValueLen=sizeof(out);
    /* 会话A的句柄在会话B无效。 */
    CHECK(fn->C_GetAttributeValue(sb,ha,&attr,1U)==CKR_OBJECT_HANDLE_INVALID);
    /* 会话B通过查找获得独立句柄。 */
    CK_ATTRIBUTE find_attrs[2];
    memset(find_attrs,0,sizeof(find_attrs));
    find_attrs[0].type=CKA_CLASS; find_attrs[0].pValue=&cls; find_attrs[0].ulValueLen=sizeof(cls);
    find_attrs[1].type=CKA_LABEL; find_attrs[1].pValue=label; find_attrs[1].ulValueLen=sizeof(label);
    CHECK(fn->C_FindObjectsInit(sb,find_attrs,2U)==CKR_OK);
    CK_OBJECT_HANDLE hb=CK_INVALID_HANDLE;
    CK_ULONG found=0U;
    CHECK(fn->C_FindObjects(sb,&hb,1U,&found)==CKR_OK && found==1U && hb!=CK_INVALID_HANDLE);
    CHECK(fn->C_FindObjectsFinal(sb)==CKR_OK);
    CHECK(hb!=ha);
    memset(&attr,0,sizeof(attr));
    attr.type=CKA_VALUE; attr.pValue=out; attr.ulValueLen=sizeof(out);
    CHECK(fn->C_GetAttributeValue(sb,hb,&attr,1U)==CKR_OK);
    /* 关闭源会话A后其句柄失效，会话B句柄仍有效。 */
    CHECK(fn->C_CloseSession(sa)==CKR_OK);
    memset(&attr,0,sizeof(attr));
    attr.type=CKA_VALUE; attr.pValue=out; attr.ulValueLen=sizeof(out);
    CHECK(fn->C_GetAttributeValue(sb,ha,&attr,1U)==CKR_OBJECT_HANDLE_INVALID);
    memset(&attr,0,sizeof(attr));
    attr.type=CKA_VALUE; attr.pValue=out; attr.ulValueLen=sizeof(out);
    CHECK(fn->C_GetAttributeValue(sb,hb,&attr,1U)==CKR_OK);
    CHECK(fn->C_CloseSession(sb)==CKR_OK);
    CHECK(fn->C_Finalize(NULL)==CKR_OK);

    /* 通过适配层跨会话打开同一对象：源会话关闭不影响目标会话，且销毁不被永久BUSY。 */
    hhsm_pkcs11_mock_reset();
    Env env;
    env_reset(&env);
    CHECK(env_init(&env)==HHSM_OK);
    CHECK(open_user(&env));
    const uint8_t key_material[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_AES_GCM};
    hhsm_object_t *key_a=NULL;
    CHECK(import_secret(&env,HHSM_MECH_AES_GCM,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
            allowed,1U,"CrossSessionKey",key_material,sizeof(key_material),0U,&key_a));
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(key_a,&attrs)==HHSM_OK);
    hhsm_session_t *session_b=NULL;
    hhsm_session_open_params_t op;
    hhsm_session_open_params_init(&op);
    op.slot_id=0U;
    op.flags=HHSM_SESSION_FLAG_READ_WRITE;
    CHECK(hhsm_session_open(env.provider,&op,&session_b)==HHSM_OK);
    const uint8_t user_pin[]={'1','2','3','4'};
    CHECK(hhsm_session_login(session_b,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    hhsm_object_t *key_b=NULL;
    CHECK(hhsm_object_open(session_b,attrs.object_id,&key_b)==HHSM_OK);
    const uint8_t nonce[12]={0};
    const uint8_t plain[]="cross session";
    uint8_t ct[64],pt[64],tag[16];
    size_t ct_len=0U,pt_len=0U,tag_len=0U;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_GCM;
    params.nonce=nonce; params.nonce_length=sizeof(nonce);
    params.tag_out=tag; params.tag_out_capacity=sizeof(tag); params.tag_out_length=&tag_len;
    CHECK(object_use_simple(key_b,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_GCM,&params,
            plain,sizeof(plain)-1U,ct,sizeof(ct),&ct_len)==HHSM_OK);
    /* 源会话关闭后，目标会话仍可完成解密并销毁对象。 */
    CHECK(hhsm_session_close(env.session)==HHSM_OK);
    env.session=NULL;
    hhsm_mechanism_params_t dec;
    hhsm_mechanism_params_init(&dec);
    dec.mechanism=HHSM_MECH_AES_GCM;
    dec.nonce=nonce; dec.nonce_length=sizeof(nonce);
    dec.tag=tag; dec.tag_length=tag_len;
    CHECK(object_use_simple(key_b,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_GCM,&dec,
            ct,ct_len,pt,sizeof(pt),&pt_len)==HHSM_OK);
    CHECK(pt_len==sizeof(plain)-1U && memcmp(pt,plain,pt_len)==0);
    CHECK(hhsm_object_destroy(key_b)==HHSM_OK);
    CHECK(close_object(key_b));
    CHECK(close_object(key_a)==true); /* 源会话清理后包装已关闭，close幂等返回OK */
    CHECK(hhsm_session_close(session_b)==HHSM_OK);
    CHECK(env_destroy(&env));
    return true;
}

static bool test_pkcs11_session_cleanup_and_timeout()
{
    hhsm_pkcs11_mock_reset();
    Env env;
    env_reset(&env);
    env.stats.now_ms.store(1000U);
    CHECK(env_init(&env,0U,500U,4U)==HHSM_OK);
    CHECK(open_user(&env));
    const uint8_t key_material[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_AES_GCM};
    hhsm_object_t *key_a=NULL;
    CHECK(import_secret(&env,HHSM_MECH_AES_GCM,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
            allowed,1U,"CleanupKey",key_material,sizeof(key_material),0U,&key_a));
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(key_a,&attrs)==HHSM_OK);
    hhsm_mechanism_params_t hash_params;
    hhsm_mechanism_params_init(&hash_params);
    hash_params.mechanism=HHSM_MECH_SHA256;
    hash_params.kind=HHSM_OPERATION_KIND_DIGEST;
    std::vector<hhsm_mechanism_operation_t *> ops;
    for(size_t i=0U;i<HHSM_PKCS11_MAX_MECHANISM_OPERATIONS;i++)
    {
        hhsm_mechanism_operation_t *op=NULL;
        CHECK(hhsm_mechanism_operation_open(env.session,NULL,&hash_params,&op)==HHSM_OK);
        ops.push_back(op);
    }
    hhsm_mechanism_operation_t *overflow_op=NULL;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&hash_params,&overflow_op)==HHSM_ERR_BUSY);
    env.stats.now_ms.fetch_add(600U);
    hhsm_session_info_t session_info;
    CHECK(hhsm_session_get_info(env.session,&session_info)==HHSM_OK);
    CHECK(session_info.state==HHSM_SESSION_STATE_EXPIRED);
    hhsm_session_t *session_b=NULL;
    hhsm_session_open_params_t op_params;
    hhsm_session_open_params_init(&op_params);
    op_params.slot_id=0U;
    op_params.flags=HHSM_SESSION_FLAG_READ_WRITE;
    CHECK(hhsm_session_open(env.provider,&op_params,&session_b)==HHSM_OK);
    const uint8_t user_pin[]={'1','2','3','4'};
    CHECK(hhsm_session_login(session_b,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    hhsm_mechanism_operation_t *reused_op=NULL;
    CHECK(hhsm_mechanism_operation_open(session_b,NULL,&hash_params,&reused_op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(reused_op)==HHSM_OK);
    hhsm_object_t *key_b=NULL;
    CHECK(hhsm_object_open(session_b,attrs.object_id,&key_b)==HHSM_OK);
    CHECK(hhsm_object_destroy(key_b)==HHSM_OK);
    CHECK(close_object(key_b));
    /* 超时包装幂等关闭。 */
    CHECK(hhsm_mechanism_operation_abort(ops[0])==HHSM_OK);
    CHECK(close_object(key_a));
    CHECK(hhsm_session_close(session_b)==HHSM_OK);
    CHECK(env_destroy(&env));
    return true;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=test_config_and_dynamic_loading()&&ok;
    ok=test_error_mapping()&&ok;
    ok=test_session_token_pin_and_timeouts()&&ok;
    ok=test_objects_lifecycle()&&ok;
    ok=test_symmetric_digest_mac_rng()&&ok;
    ok=test_asymmetric_and_derive()&&ok;
    ok=test_wrap_unwrap()&&ok;
    ok=test_faults_fail_closed_and_unsupported()&&ok;
    ok=test_token_admin_extensions_and_recovery()&&ok;
    ok=test_mechanism_extensions()&&ok;
    ok=test_stateful_state_backup_and_vendor()&&ok;
    ok=test_capability_probe()&&ok;
    ok=test_hpke_extension()&&ok;
    ok=test_async_extension_and_config_compat()&&ok;
    ok=test_aead_short_plaintext_and_soft_compare()&&ok;
    ok=test_ecdh_default_lengths_and_curve_check()&&ok;
    ok=test_pkcs11_session_scoped_object_handles()&&ok;
    ok=test_pkcs11_session_cleanup_and_timeout()&&ok;
    printf("hhsm_pkcs11_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

#endif
