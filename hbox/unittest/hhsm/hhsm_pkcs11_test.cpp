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

static hhsm_error_t env_init(Env *env,uint32_t mechanism_policy=0U,uint64_t session_timeout_ms=0U,
        uint32_t max_sessions=0U)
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
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ML_DSA,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ML_KEM,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_SLH_DSA,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_AES_OCB,&supported)==HHSM_OK && !supported);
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
    hhsm_object_t *target=NULL;
    CHECK(import_secret(&env,HHSM_MECH_AES_GCM,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
            target_allowed,1U,"WrapExTarget",target_material,sizeof(target_material),
            HHSM_OBJECT_FLAG_EXTRACTABLE,&target));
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
        hhsm_object_template_init(&unwrap_tmpl);
        unwrap_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
        snprintf(unwrap_tmpl.label,sizeof(unwrap_tmpl.label),"WrapExUnwrapped");
        hhsm_object_t *unwrapped=NULL;
        CHECK(hhsm_object_unwrap_key_ex(wrap_key,&params,&unwrap_tmpl,wrapped,wrapped_len,&unwrapped)==HHSM_OK);
        CHECK(hhsm_object_get_attributes(unwrapped,&attrs)==HHSM_OK);
        CHECK(attrs.object_class==HHSM_OBJECT_CLASS_SECRET_KEY);
        CHECK(attrs.material_length==sizeof(target_material));
        CHECK(strcmp(attrs.label,"WrapExUnwrapped")==0);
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
        CHECK(hhsm_object_unwrap_key_ex(wrap_key,&params,&unwrap_tmpl,wrapped,wrapped_len-1U,&bad_unwrapped)==HHSM_ERR_INTEGRITY);
        CHECK(bad_unwrapped==NULL);
        CHECK(hhsm_object_unwrap_key_ex(wrap_key,&params,&unwrap_tmpl,wrapped,10U,&bad_unwrapped)==HHSM_ERR_INTEGRITY);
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
    hhsm_object_template_init(&hut);
    hut.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    snprintf(hut.label,sizeof(hut.label),"RsaUnwrapped");
    hhsm_object_t *hunwrapped=NULL;
    CHECK(hhsm_object_unwrap_key_ex(rsa_priv,&hybrid,&hut,hybrid_wrapped,wrapped_len,&hunwrapped)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(hunwrapped,&attrs)==HHSM_OK);
    CHECK(attrs.material_length==sizeof(target_material));
    CHECK(strcmp(attrs.label,"RsaUnwrapped")==0);
    hybrid_wrapped[wrapped_len-1U]^=1U;
    hhsm_object_t *hbad=NULL;
    CHECK(hhsm_object_unwrap_key_ex(rsa_priv,&hybrid,&hut,hybrid_wrapped,wrapped_len,&hbad)==HHSM_ERR_AUTHENTICATION);
    CHECK(hbad==NULL);
    /* 旧包装入口默认机制。 */
    wrapped_len=0U;
    CHECK(hhsm_object_wrap_key(wrap_key,target,wrapped_buf,sizeof(wrapped_buf),&wrapped_len)==HHSM_OK);
    hhsm_object_template_t legacy_tmpl;
    hhsm_object_template_init(&legacy_tmpl);
    legacy_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    snprintf(legacy_tmpl.label,sizeof(legacy_tmpl.label),"LegacyUnwrap");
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
    CHECK(hhsm_atomic_state_open(key,&state)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(state==NULL);
    hhsm_backup_params_t backup;
    hhsm_backup_params_init(&backup);
    const uint8_t passphrase[]={'p','a','s','s'};
    backup.passphrase=passphrase; backup.passphrase_length=sizeof(passphrase);
    uint8_t backup_out[64];
    size_t backup_len=0U;
    CHECK(hhsm_backup_export(env.provider,0U,&backup,backup_out,sizeof(backup_out),&backup_len)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(hhsm_backup_restore(env.provider,0U,&backup,backup_out,sizeof(backup_out))==HHSM_ERR_NOT_SUPPORTED);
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
    printf("hhsm_pkcs11_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

#endif
