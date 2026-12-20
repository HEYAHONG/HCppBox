/*
 * hbox 单元测试
 * HSM对象模型、属性规范化、策略矩阵、句柄生命周期与包装导出。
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
            fprintf(stderr,"hhsm_object_policy_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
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
    std::atomic<long> audits{0};
    std::atomic<uint64_t> now_ms{0};
};

static thread_local int object_test_lock_depth=0;

static void object_lock_callback(void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    if(object_test_lock_depth!=0)
    {
        stats->nested_locks.fetch_add(1,std::memory_order_relaxed);
    }
    stats->mutex.lock();
    object_test_lock_depth++;
    stats->locks.fetch_add(1,std::memory_order_relaxed);
}

static void object_unlock_callback(void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    if(object_test_lock_depth!=1)
    {
        stats->nested_locks.fetch_add(1,std::memory_order_relaxed);
    }
    if(object_test_lock_depth>0)
    {
        object_test_lock_depth--;
    }
    stats->unlocks.fetch_add(1,std::memory_order_relaxed);
    stats->mutex.unlock();
}

static void object_check_not_locked(CallbackStats *stats)
{
    if(object_test_lock_depth!=0)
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

static void *object_alloc_callback(size_t size,void *usr)
{
    TrackAlloc *allocator=(TrackAlloc *)usr;
    object_check_not_locked(allocator->stats);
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

static void object_free_callback(void *ptr,void *usr)
{
    TrackAlloc *allocator=(TrackAlloc *)usr;
    object_check_not_locked(allocator->stats);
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

static uint64_t object_time_callback(void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    object_check_not_locked(stats);
    return stats->now_ms.load(std::memory_order_relaxed);
}

static void object_sleep_callback(uint64_t ms,void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    object_check_not_locked(stats);
    stats->now_ms.fetch_add(ms,std::memory_order_relaxed);
}

struct AuditState
{
    CallbackStats *stats;
    std::mutex mutex;
    std::vector<hhsm_audit_event_t> events;
};

static void object_audit_callback(void *usr,const hhsm_audit_event_t *event)
{
    AuditState *audit=(AuditState *)usr;
    object_check_not_locked(audit->stats);
    audit->stats->audits.fetch_add(1,std::memory_order_relaxed);
    std::lock_guard<std::mutex> guard(audit->mutex);
    audit->events.push_back(*event);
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
    env->runtime_config.lock=object_lock_callback;
    env->runtime_config.unlock=object_unlock_callback;
    env->runtime_config.time_usr=&env->stats;
    env->runtime_config.time_ms=object_time_callback;
    env->runtime_config.sleep_ms=object_sleep_callback;
    env->runtime_config.mem_usr=&env->allocator;
    env->runtime_config.alloc=object_alloc_callback;
    env->runtime_config.free=object_free_callback;
    env->runtime_config.audit_usr=&env->audit;
    env->runtime_config.audit=object_audit_callback;
    if(hhsm_context_create(&env->runtime_config,&env->context)!=HHSM_OK)
    {
        return false;
    }
    return hhsm_soft_provider_create(env->context,soft_config,&env->provider)==HHSM_OK;
}

static bool soft_env_destroy(SoftEnv *env)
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

static bool test_soft_object_lifecycle_and_policy()
{
    hhsm_soft_config_t config;
    hhsm_soft_config_init(&config);
    config.slot_count=1U;
    config.max_sessions=4U;
    config.pin_min_length=4U;
    config.pin_max_length=16U;
    SoftEnv env;
    CHECK(soft_env_init(&env,&config));
    hhsm_provider_t *provider=env.provider;

    hhsm_provider_info_t provider_info;
    CHECK(hhsm_provider_get_info(provider,&provider_info)==HHSM_OK);
    CHECK((provider_info.capabilities&HHSM_CAP_OBJECT_STORE)!=0U);
    CHECK((provider_info.capabilities&HHSM_CAP_STATEFUL_SIGNATURE)!=0U);
    bool mechanism_supported=true;
    CHECK(hhsm_provider_has_mechanism(provider,HHSM_MECH_AES_GCM,&mechanism_supported)==HHSM_OK);
    CHECK(mechanism_supported);
    CHECK(hhsm_provider_has_mechanism(provider,HHSM_MECH_LMS,&mechanism_supported)==HHSM_OK);
    CHECK(mechanism_supported);

    const uint8_t so_pin[]={'S','O','P','I','N','1'};
    const uint8_t user_pin[]={'U','S','E','R','1'};
    CHECK(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"ObjectTok")==HHSM_OK);
    hhsm_session_t *so_session=NULL;
    CHECK(open_rw_session(provider,0U,&so_session));
    CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_user_pin_set(so_session,user_pin,sizeof(user_pin))==HHSM_OK);
    CHECK(hhsm_session_logout(so_session)==HHSM_OK);
    CHECK(hhsm_session_close(so_session)==HHSM_OK);

    hhsm_session_t *session=NULL;
    CHECK(open_rw_session(provider,0U,&session));
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);

    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    CHECK(tmpl.struct_size==(uint32_t)sizeof(tmpl));

    /* 数据对象创建、属性与明文导出。 */
    const uint8_t data_material[]={'d','a','t','a','-','o','b','j','e','c','t'};
    tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    set_label(tmpl.label,sizeof(tmpl.label),"DataOne");
    tmpl.id[0]=0x11U;
    tmpl.id[1]=0x22U;
    tmpl.id_length=2U;
    tmpl.material=data_material;
    tmpl.material_length=sizeof(data_material);
    hhsm_object_t *data_object=NULL;
    CHECK(hhsm_object_create(session,&tmpl,&data_object)==HHSM_OK);
    CHECK(data_object!=NULL);
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(data_object,&attrs)==HHSM_OK);
    CHECK(attrs.object_id!=0U);
    CHECK(attrs.object_class==HHSM_OBJECT_CLASS_DATA);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_EXTRACTABLE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)==0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)==0U);
    CHECK(attrs.material_length==sizeof(data_material));
    CHECK(attrs.id_length==2U);
    CHECK(attrs.id[0]==0x11U && attrs.id[1]==0x22U);
    CHECK(strcmp(attrs.label,"DataOne")==0);
    CHECK(attrs.generation==1U);

    size_t export_length=0U;
    CHECK(hhsm_object_export(data_object,NULL,0U,&export_length)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(export_length==sizeof(data_material));
    uint8_t export_buffer[64];
    CHECK(hhsm_object_export(data_object,export_buffer,sizeof(export_buffer),&export_length)==HHSM_OK);
    CHECK((export_length==sizeof(data_material)) && (memcmp(export_buffer,data_material,export_length)==0));

    /* 枚举与按模板查找。 */
    size_t count=0U;
    CHECK(hhsm_object_enumerate(session,HHSM_OBJECT_CLASS_DATA,NULL,&count)==HHSM_OK);
    CHECK(count==1U);
    hhsm_object_id_t ids[8];
    count=0U;
    CHECK(hhsm_object_enumerate(session,HHSM_OBJECT_CLASS_DATA,ids,&count)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(count==1U);
    count=8U;
    CHECK(hhsm_object_enumerate(session,HHSM_OBJECT_CLASS_DATA,ids,&count)==HHSM_OK);
    CHECK((count==1U) && (ids[0]==attrs.object_id));
    hhsm_object_find_params_t filter;
    hhsm_object_find_params_init(&filter);
    filter.match_flags=HHSM_OBJECT_FIND_MATCH_LABEL;
    set_label(filter.label,sizeof(filter.label),"DataOne");
    count=8U;
    CHECK(hhsm_object_find(session,&filter,ids,&count)==HHSM_OK);
    CHECK((count==1U) && (ids[0]==attrs.object_id));
    set_label(filter.label,sizeof(filter.label),"Missing");
    count=8U;
    CHECK(hhsm_object_find(session,&filter,ids,&count)==HHSM_OK);
    CHECK(count==0U);

    /* 按ID打开并验证重复句柄占用保护。 */
    hhsm_object_t *opened=NULL;
    CHECK(hhsm_object_open(session,attrs.object_id,&opened)==HHSM_OK);
    CHECK(opened!=data_object);
    hhsm_object_t *missing_opened=NULL;
    CHECK(hhsm_object_open(session,9999U,&missing_opened)==HHSM_ERR_NOT_FOUND);
    CHECK(missing_opened==NULL);
    hhsm_object_t *second_opened=NULL;
    CHECK(hhsm_object_open(session,attrs.object_id,&second_opened)==HHSM_OK);
    CHECK(hhsm_object_destroy(data_object)==HHSM_ERR_BUSY);
    CHECK(hhsm_object_close(second_opened)==HHSM_OK);
    CHECK(hhsm_object_close(opened)==HHSM_OK);

    /* 前置校验与属性规范化。 */
    hhsm_object_t *bad_object=NULL;
    hhsm_object_template_t bad_tmpl=tmpl;
    bad_tmpl.object_class=HHSM_OBJECT_CLASS_NONE;
    CHECK(hhsm_object_create(session,&bad_tmpl,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);
    bad_tmpl=tmpl;
    bad_tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    bad_tmpl.algorithm=HHSM_MECH_NONE;
    bad_tmpl.material=data_material;
    bad_tmpl.material_length=sizeof(data_material);
    CHECK(hhsm_object_create(session,&bad_tmpl,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);
    bad_tmpl.algorithm=HHSM_MECH_ECDSA;
    bad_tmpl.material=NULL;
    bad_tmpl.material_length=0U;
    CHECK(hhsm_object_create(session,&bad_tmpl,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);
    bad_tmpl=tmpl;
    bad_tmpl.flags=0x80000000U;
    CHECK(hhsm_object_create(session,&bad_tmpl,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);
    bad_tmpl=tmpl;
    bad_tmpl.allowed_mechanism_count=1U;
    bad_tmpl.allowed_mechanisms[0]=(hhsm_mechanism_t)0x7FFFFFFF;
    CHECK(hhsm_object_create(session,&bad_tmpl,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);
    bad_tmpl=tmpl;
    memset(bad_tmpl.label,'L',sizeof(bad_tmpl.label));
    CHECK(hhsm_object_create(session,&bad_tmpl,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);
    bad_tmpl=tmpl;
    bad_tmpl.material=NULL;
    CHECK(hhsm_object_import(session,&bad_tmpl,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);

    /* 私钥默认敏感、永不可导出、不可复制；用途/机制策略生效。 */
    const uint8_t private_material[32]={
        0x10,0x21,0x32,0x43,0x54,0x65,0x76,0x87,0x98,0xA9,0xBA,0xCB,0xDC,0xED,0xFE,0x0F,
        0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xAA,0xBB,0xCC,0xDD,0xEE,0xFF,0x01
    };
    hhsm_object_template_t private_tmpl;
    hhsm_object_template_init(&private_tmpl);
    private_tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    private_tmpl.algorithm=HHSM_MECH_ECDSA;
    private_tmpl.usage=HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT;
    private_tmpl.allowed_mechanisms[0]=HHSM_MECH_ECDSA;
    private_tmpl.allowed_mechanisms[1]=HHSM_MECH_RSA_OAEP;
    private_tmpl.allowed_mechanisms[2]=HHSM_MECH_ECDSA;
    private_tmpl.allowed_mechanism_count=3U;
    memcpy(private_tmpl.id,private_material,8U);
    private_tmpl.id_length=8U;
    set_label(private_tmpl.label,sizeof(private_tmpl.label),"PrivDefault");
    private_tmpl.material=private_material;
    private_tmpl.material_length=sizeof(private_material);
    hhsm_object_t *private_object=NULL;
    CHECK(hhsm_object_import(session,&private_tmpl,&private_object)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(private_object,&attrs)==HHSM_OK);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_EXTRACTABLE)==0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_COPYABLE)==0U);
    CHECK(attrs.allowed_mechanism_count==2U);
    CHECK(attrs.allowed_mechanisms[0]==HHSM_MECH_RSA_OAEP);
    CHECK(attrs.allowed_mechanisms[1]==HHSM_MECH_ECDSA);
    CHECK(attrs.material_length==sizeof(private_material));
    export_length=0U;
    CHECK(hhsm_object_export(private_object,NULL,0U,&export_length)==HHSM_ERR_POLICY);
    CHECK(hhsm_object_check_operation(private_object,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_ECDSA)==HHSM_OK);
    CHECK(hhsm_object_check_operation(private_object,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_RSA_OAEP)==HHSM_OK);
    CHECK(hhsm_object_check_operation(private_object,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_ECDSA)==HHSM_ERR_POLICY);
    CHECK(hhsm_object_check_operation(private_object,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_RSA_PSS)==HHSM_ERR_POLICY);
    CHECK(hhsm_object_check_operation(private_object,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_NONE)==HHSM_ERR_POLICY);
    CHECK(hhsm_object_check_operation(private_object,HHSM_OPERATION_KIND_DIGEST,HHSM_MECH_ECDSA)==HHSM_ERR_POLICY);
    hhsm_object_operation_request_t operation_request;
    hhsm_object_operation_request_init(&operation_request);
    operation_request.kind=HHSM_OPERATION_KIND_SIGN;
    operation_request.mechanism=HHSM_MECH_ECDSA;
    const uint8_t operation_input[]={'m','s','g'};
    uint8_t operation_output[160];
    size_t operation_output_length=0U;
    operation_request.input=operation_input;
    operation_request.input_length=sizeof(operation_input);
    operation_request.output=operation_output;
    operation_request.output_capacity=sizeof(operation_output);
    operation_request.output_length=&operation_output_length;
    CHECK(hhsm_object_use(private_object,&operation_request)==HHSM_OK);
    CHECK(operation_output_length>0U);
    operation_request.mechanism=HHSM_MECH_RSA_PSS;
    CHECK(hhsm_object_use(private_object,&operation_request)==HHSM_ERR_POLICY);
    CHECK(hhsm_object_copy(private_object,NULL,NULL)==HHSM_ERR_INVALID_ARGUMENT);
    hhsm_object_t *copy_object=NULL;
    hhsm_object_copy_params_t copy_params;
    hhsm_object_copy_params_init(&copy_params);
    CHECK(hhsm_object_copy(private_object,&copy_params,&copy_object)==HHSM_ERR_POLICY);

    /* 属性更新与不可逆安全标志。 */
    hhsm_object_update_params_t update;
    hhsm_object_update_params_init(&update);
    update.update_mask=HHSM_OBJECT_UPDATE_FLAGS;
    update.flags=HHSM_OBJECT_FLAG_TRUSTED|HHSM_OBJECT_FLAG_MODIFIABLE|HHSM_OBJECT_FLAG_DESTROYABLE;
    CHECK(hhsm_object_update_attributes(private_object,&update,&attrs)==HHSM_ERR_POLICY);
    update.update_mask=HHSM_OBJECT_UPDATE_FLAGS;
    update.flags=HHSM_OBJECT_FLAG_SENSITIVE|HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE|
                 HHSM_OBJECT_FLAG_MODIFIABLE|HHSM_OBJECT_FLAG_DESTROYABLE;
    CHECK(hhsm_object_update_attributes(private_object,&update,&attrs)==HHSM_OK);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_TRUSTED)==0U);
    update.update_mask=HHSM_OBJECT_UPDATE_FLAGS;
    update.flags=HHSM_OBJECT_FLAG_SENSITIVE|HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE|
                 HHSM_OBJECT_FLAG_EXTRACTABLE|HHSM_OBJECT_FLAG_MODIFIABLE|HHSM_OBJECT_FLAG_DESTROYABLE;
    CHECK(hhsm_object_update_attributes(private_object,&update,&attrs)==HHSM_ERR_POLICY);
    update.update_mask=HHSM_OBJECT_UPDATE_USAGE;
    update.usage=HHSM_OBJECT_USAGE_SIGN;
    CHECK(hhsm_object_update_attributes(private_object,&update,&attrs)==HHSM_OK);
    CHECK(attrs.usage==HHSM_OBJECT_USAGE_SIGN);
    CHECK(attrs.generation==3U);
    CHECK(hhsm_object_check_operation(private_object,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_RSA_OAEP)==HHSM_ERR_POLICY);
    update.update_mask=HHSM_OBJECT_UPDATE_LABEL;
    set_label(update.label,sizeof(update.label),"PrivRenamed");
    CHECK(hhsm_object_update_attributes(private_object,&update,&attrs)==HHSM_OK);
    CHECK(strcmp(attrs.label,"PrivRenamed")==0);
    update.update_mask=0x80000000U;
    CHECK(hhsm_object_update_attributes(private_object,&update,&attrs)==HHSM_ERR_INVALID_ARGUMENT);
    update.update_mask=HHSM_OBJECT_UPDATE_FLAGS;
    update.flags=HHSM_OBJECT_FLAG_SENSITIVE|HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE;
    CHECK(hhsm_object_update_attributes(private_object,&update,&attrs)==HHSM_OK);
    update.update_mask=HHSM_OBJECT_UPDATE_LABEL;
    set_label(update.label,sizeof(update.label),"NoModify");
    CHECK(hhsm_object_update_attributes(private_object,&update,&attrs)==HHSM_ERR_POLICY);
    CHECK(hhsm_object_destroy(private_object)==HHSM_ERR_POLICY);

    /* 包装导出：仅显式可导出私钥允许，密钥内容不落入密文明文。 */
    const uint8_t wrap_material[32]={
        0xA0,0xA1,0xA2,0xA3,0xA4,0xA5,0xA6,0xA7,0xA8,0xA9,0xAA,0xAB,0xAC,0xAD,0xAE,0xAF,
        0xB0,0xB1,0xB2,0xB3,0xB4,0xB5,0xB6,0xB7,0xB8,0xB9,0xBA,0xBB,0xBC,0xBD,0xBE,0xBF
    };
    hhsm_object_template_t wrap_tmpl;
    hhsm_object_template_init(&wrap_tmpl);
    wrap_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    wrap_tmpl.algorithm=HHSM_MECH_AES_GCM;
    wrap_tmpl.usage=HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP;
    wrap_tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_KEY_WRAP;
    wrap_tmpl.allowed_mechanism_count=1U;
    set_label(wrap_tmpl.label,sizeof(wrap_tmpl.label),"WrapKey");
    wrap_tmpl.material=wrap_material;
    wrap_tmpl.material_length=sizeof(wrap_material);
    hhsm_object_t *wrap_key=NULL;
    CHECK(hhsm_object_import(session,&wrap_tmpl,&wrap_key)==HHSM_OK);

    hhsm_object_template_t export_tmpl=private_tmpl;
    memset(export_tmpl.label,0,sizeof(export_tmpl.label));
    set_label(export_tmpl.label,sizeof(export_tmpl.label),"PrivExport");
    export_tmpl.flags=HHSM_OBJECT_FLAG_EXTRACTABLE;
    export_tmpl.material=private_material;
    export_tmpl.material_length=sizeof(private_material);
    hhsm_object_t *exportable_private=NULL;
    CHECK(hhsm_object_import(session,&export_tmpl,&exportable_private)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(exportable_private,&attrs)==HHSM_OK);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_EXTRACTABLE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)==0U);
    export_length=0U;
    CHECK(hhsm_object_export(exportable_private,NULL,0U,&export_length)==HHSM_ERR_POLICY);

    hhsm_object_template_t nonextract_tmpl=private_tmpl;
    memset(nonextract_tmpl.label,0,sizeof(nonextract_tmpl.label));
    set_label(nonextract_tmpl.label,sizeof(nonextract_tmpl.label),"PrivNever");
    nonextract_tmpl.flags=HHSM_OBJECT_FLAG_EXTRACTABLE|HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE;
    hhsm_object_t *never_private=NULL;
    CHECK(hhsm_object_import(session,&nonextract_tmpl,&never_private)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(never_private,&attrs)==HHSM_OK);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_EXTRACTABLE)==0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
    size_t wrapped_length=0U;
    CHECK(hhsm_object_wrap_key(wrap_key,never_private,NULL,0U,&wrapped_length)==HHSM_ERR_POLICY);
    CHECK(hhsm_object_wrap_key(wrap_key,private_object,NULL,0U,&wrapped_length)==HHSM_ERR_POLICY);

    CHECK(hhsm_object_wrap_key(wrap_key,exportable_private,NULL,0U,&wrapped_length)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(wrapped_length>64U);
    uint8_t wrapped[1024];
    size_t wrap_capacity=32U;
    CHECK(hhsm_object_wrap_key(wrap_key,exportable_private,wrapped,wrap_capacity,&wrapped_length)==HHSM_ERR_BUFFER_TOO_SMALL);
    size_t required_wrapped=wrapped_length;
    CHECK(required_wrapped<=sizeof(wrapped));
    CHECK(hhsm_object_wrap_key(wrap_key,exportable_private,wrapped,sizeof(wrapped),&wrapped_length)==HHSM_OK);
    CHECK(wrapped_length==required_wrapped);
    CHECK(!contains_bytes(wrapped,wrapped_length,private_material,sizeof(private_material)));

    hhsm_object_template_t unwrap_tmpl;
    hhsm_object_template_init(&unwrap_tmpl);
    unwrap_tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    set_label(unwrap_tmpl.label,sizeof(unwrap_tmpl.label),"PrivUnwrapped");
    hhsm_object_t *unwrapped=NULL;
    CHECK(hhsm_object_unwrap_key(wrap_key,&unwrap_tmpl,wrapped,wrapped_length,&unwrapped)==HHSM_OK);
    CHECK(unwrapped!=NULL);
    CHECK(hhsm_object_get_attributes(unwrapped,&attrs)==HHSM_OK);
    CHECK(attrs.object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY);
    CHECK(strcmp(attrs.label,"PrivUnwrapped")==0);
    CHECK(attrs.material_length==sizeof(private_material));
    CHECK(attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE);
    export_length=0U;
    CHECK(hhsm_object_export(unwrapped,NULL,0U,&export_length)==HHSM_ERR_POLICY);
    hhsm_object_t *unwrap_twice=NULL;
    CHECK(hhsm_object_unwrap_key(wrap_key,&unwrap_tmpl,wrapped,wrapped_length,&unwrap_twice)==HHSM_OK);
    CHECK(hhsm_object_close(unwrap_twice)==HHSM_OK);
    CHECK(hhsm_object_close(unwrapped)==HHSM_OK);

    uint8_t tampered[1024];
    memcpy(tampered,wrapped,wrapped_length);
    tampered[wrapped_length-1U]^=0x01U;
    CHECK(hhsm_object_unwrap_key(wrap_key,&unwrap_tmpl,tampered,wrapped_length,&unwrapped)==HHSM_ERR_AUTHENTICATION);
    CHECK(hhsm_object_unwrap_key(wrap_key,&unwrap_tmpl,wrapped,wrapped_length-3U,&unwrapped)==HHSM_ERR_INTEGRITY);
    tampered[0]^=0xFFU;
    CHECK(hhsm_object_unwrap_key(wrap_key,&unwrap_tmpl,tampered,wrapped_length,&unwrapped)==HHSM_ERR_INTEGRITY);

    const uint8_t other_wrap_material[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    hhsm_object_template_t other_wrap_tmpl=wrap_tmpl;
    memset(other_wrap_tmpl.label,0,sizeof(other_wrap_tmpl.label));
    set_label(other_wrap_tmpl.label,sizeof(other_wrap_tmpl.label),"OtherWrap");
    other_wrap_tmpl.material=other_wrap_material;
    other_wrap_tmpl.material_length=sizeof(other_wrap_material);
    hhsm_object_t *other_wrap_key=NULL;
    CHECK(hhsm_object_import(session,&other_wrap_tmpl,&other_wrap_key)==HHSM_OK);
    CHECK(hhsm_object_unwrap_key(other_wrap_key,&unwrap_tmpl,wrapped,wrapped_length,&unwrapped)==HHSM_ERR_AUTHENTICATION);

    hhsm_object_template_t bad_wrap_tmpl=wrap_tmpl;
    memset(bad_wrap_tmpl.label,0,sizeof(bad_wrap_tmpl.label));
    set_label(bad_wrap_tmpl.label,sizeof(bad_wrap_tmpl.label),"WrapOnly");
    bad_wrap_tmpl.usage=HHSM_OBJECT_USAGE_WRAP;
    hhsm_object_t *wrap_only_key=NULL;
    CHECK(hhsm_object_import(session,&bad_wrap_tmpl,&wrap_only_key)==HHSM_OK);
    CHECK(hhsm_object_unwrap_key(wrap_only_key,&unwrap_tmpl,wrapped,wrapped_length,&unwrapped)==HHSM_ERR_POLICY);
    CHECK(hhsm_object_wrap_key(wrap_only_key,exportable_private,wrapped,sizeof(wrapped),&wrapped_length)==HHSM_OK);
    hhsm_object_template_t bad_mech_tmpl=wrap_tmpl;
    memset(bad_mech_tmpl.label,0,sizeof(bad_mech_tmpl.label));
    set_label(bad_mech_tmpl.label,sizeof(bad_mech_tmpl.label),"WrapBadMech");
    bad_mech_tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_GCM;
    hhsm_object_t *wrap_bad_mech=NULL;
    CHECK(hhsm_object_import(session,&bad_mech_tmpl,&wrap_bad_mech)==HHSM_OK);
    CHECK(hhsm_object_wrap_key(wrap_bad_mech,exportable_private,wrapped,sizeof(wrapped),&wrapped_length)==HHSM_ERR_POLICY);

    /* 复制与轮换。 */
    export_tmpl.flags=HHSM_OBJECT_FLAG_EXTRACTABLE|HHSM_OBJECT_FLAG_COPYABLE;
    memset(export_tmpl.label,0,sizeof(export_tmpl.label));
    set_label(export_tmpl.label,sizeof(export_tmpl.label),"PrivCopySrc");
    hhsm_object_t *copy_source=NULL;
    CHECK(hhsm_object_import(session,&export_tmpl,&copy_source)==HHSM_OK);
    hhsm_object_copy_params_init(&copy_params);
    copy_params.flags=HHSM_OBJECT_COPY_FLAG_SET_LABEL|HHSM_OBJECT_COPY_FLAG_SET_ID;
    set_label(copy_params.label,sizeof(copy_params.label),"PrivCopyDst");
    copy_params.id[0]=0xABU;
    copy_params.id_length=1U;
    CHECK(hhsm_object_copy(copy_source,&copy_params,&copy_object)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(copy_object,&attrs)==HHSM_OK);
    CHECK(strcmp(attrs.label,"PrivCopyDst")==0);
    CHECK((attrs.id_length==1U) && (attrs.id[0]==0xABU));
    CHECK(attrs.object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY);
    CHECK(attrs.generation==1U);

    hhsm_object_rotate_params_t rotate;
    hhsm_object_rotate_params_init(&rotate);
    const uint8_t rotated_material[32]={
        0x55,0x55,0x55,0x55,0x66,0x66,0x66,0x66,0x77,0x77,0x77,0x77,0x88,0x88,0x88,0x88,
        0x99,0x99,0x99,0x99,0xAA,0xAA,0xAA,0xAA,0xBB,0xBB,0xBB,0xBB,0xCC,0xCC,0xCC,0xCC
    };
    rotate.expected_generation=attrs.generation;
    rotate.new_material=rotated_material;
    rotate.new_material_length=sizeof(rotated_material);
    CHECK(hhsm_object_rotate(copy_object,&rotate,&attrs)==HHSM_OK);
    CHECK(attrs.generation==2U);
    CHECK(attrs.material_length==sizeof(rotated_material));
    CHECK(hhsm_object_rotate(copy_object,&rotate,&attrs)==HHSM_ERR_CONFLICT);
    rotate.expected_generation=2U;
    CHECK(hhsm_object_rotate(data_object,&rotate,&attrs)==HHSM_ERR_POLICY);
    std::vector<uint8_t> too_large(HHSM_SOFT_MAX_OBJECT_BYTES+1U,0x42U);
    rotate.new_material=too_large.data();
    rotate.new_material_length=too_large.size();
    CHECK(hhsm_object_rotate(copy_object,&rotate,&attrs)==HHSM_ERR_INVALID_ARGUMENT);

    /* 敏感数据禁止明文导出但可包装。 */
    hhsm_object_template_t sensitive_data=export_tmpl;
    sensitive_data.object_class=HHSM_OBJECT_CLASS_DATA;
    sensitive_data.algorithm=HHSM_MECH_NONE;
    sensitive_data.usage=HHSM_OBJECT_USAGE_NONE;
    sensitive_data.allowed_mechanism_count=0U;
    sensitive_data.flags=HHSM_OBJECT_FLAG_SENSITIVE|HHSM_OBJECT_FLAG_EXTRACTABLE;
    memset(sensitive_data.label,0,sizeof(sensitive_data.label));
    set_label(sensitive_data.label,sizeof(sensitive_data.label),"SensitiveData");
    sensitive_data.material=data_material;
    sensitive_data.material_length=sizeof(data_material);
    hhsm_object_t *sensitive_object=NULL;
    CHECK(hhsm_object_import(session,&sensitive_data,&sensitive_object)==HHSM_OK);
    export_length=0U;
    CHECK(hhsm_object_export(sensitive_object,NULL,0U,&export_length)==HHSM_ERR_POLICY);
    CHECK(hhsm_object_wrap_key(wrap_key,sensitive_object,NULL,0U,&wrapped_length)==HHSM_ERR_BUFFER_TOO_SMALL);

    /* 生成接口不伪装支持；状态/备份接口语法可调用但mock不支持。 */
    hhsm_object_template_t gen_tmpl;
    hhsm_object_template_init(&gen_tmpl);
    gen_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    gen_tmpl.algorithm=HHSM_MECH_AES_GCM;
    gen_tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
    set_label(gen_tmpl.label,sizeof(gen_tmpl.label),"Generated");
    hhsm_object_t *generated_object=NULL;
    CHECK(hhsm_object_generate(session,&gen_tmpl,&generated_object)==HHSM_OK);
    CHECK(generated_object!=NULL);
    CHECK(hhsm_object_get_attributes(generated_object,&attrs)==HHSM_OK);
    CHECK(attrs.object_class==HHSM_OBJECT_CLASS_SECRET_KEY);
    CHECK(attrs.material_length==32U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
    CHECK(hhsm_object_close(generated_object)==HHSM_OK);

    /* 对象销毁与句柄失效。 */
    hhsm_object_t *to_destroy=NULL;
    hhsm_object_template_t destroy_tmpl=tmpl;
    memset(destroy_tmpl.label,0,sizeof(destroy_tmpl.label));
    set_label(destroy_tmpl.label,sizeof(destroy_tmpl.label),"DestroyMe");
    CHECK(hhsm_object_create(session,&destroy_tmpl,&to_destroy)==HHSM_OK);
    hhsm_object_id_t destroyed_id=0U;
    CHECK(hhsm_object_get_attributes(to_destroy,&attrs)==HHSM_OK);
    destroyed_id=attrs.object_id;
    CHECK(hhsm_object_destroy(to_destroy)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(to_destroy,&attrs)==HHSM_ERR_INVALID_HANDLE);
    CHECK(hhsm_object_close(to_destroy)==HHSM_OK);
    CHECK(hhsm_object_open(session,destroyed_id,&to_destroy)==HHSM_ERR_NOT_FOUND);

    /* 权限与只读会话拒绝。 */
    hhsm_session_t *ro_session=NULL;
    hhsm_session_open_params_t ro_params;
    hhsm_session_open_params_init(&ro_params);
    ro_params.slot_id=0U;
    ro_params.flags=0U;
    CHECK(hhsm_session_open(provider,&ro_params,&ro_session)==HHSM_OK);
    CHECK(hhsm_session_login(ro_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    hhsm_object_t *ro_object=NULL;
    CHECK(hhsm_object_create(ro_session,&tmpl,&ro_object)==HHSM_ERR_READ_ONLY);
    CHECK(ro_object==NULL);
    CHECK(hhsm_session_close(ro_session)==HHSM_OK);
    CHECK(hhsm_session_logout(session)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(data_object,&attrs)==HHSM_ERR_ACCESS_DENIED);
    CHECK(hhsm_session_close(session)==HHSM_OK);

    CHECK(hhsm_object_close(data_object)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(data_object,&attrs)==HHSM_ERR_INVALID_HANDLE);
    CHECK(hhsm_object_close(data_object)==HHSM_ERR_INVALID_HANDLE);
    CHECK(hhsm_object_close(wrap_key)==HHSM_OK);
    CHECK(hhsm_object_close(other_wrap_key)==HHSM_OK);
    CHECK(hhsm_object_close(wrap_only_key)==HHSM_OK);
    CHECK(hhsm_object_close(wrap_bad_mech)==HHSM_OK);
    CHECK(hhsm_object_close(private_object)==HHSM_OK);
    CHECK(hhsm_object_close(exportable_private)==HHSM_OK);
    CHECK(hhsm_object_close(never_private)==HHSM_OK);
    CHECK(hhsm_object_close(copy_source)==HHSM_OK);
    CHECK(hhsm_object_close(copy_object)==HHSM_OK);
    CHECK(hhsm_object_close(sensitive_object)==HHSM_OK);
    CHECK(hhsm_object_close(NULL)==HHSM_ERR_INVALID_ARGUMENT);
    bool audit_has_object=false;
    {
        std::lock_guard<std::mutex> guard(env.audit.mutex);
        for(size_t i=0;i<env.audit.events.size();i++)
        {
            if(env.audit.events[i].event==HHSM_AUDIT_EVENT_OBJECT_CREATE)
            {
                audit_has_object=true;
            }
        }
    }
    CHECK(audit_has_object);
    CHECK(soft_env_destroy(&env));
    return true;
}

static bool test_mock_object_policy_and_faults()
{
    CallbackStats stats;
    hhsm_runtime_config_t runtime_config;
    hhsm_runtime_config_init(&runtime_config);
    runtime_config.lock_usr=&stats;
    runtime_config.lock=object_lock_callback;
    runtime_config.unlock=object_unlock_callback;
    runtime_config.time_usr=&stats;
    runtime_config.time_ms=object_time_callback;
    runtime_config.sleep_ms=object_sleep_callback;
    hhsm_context_t *context=NULL;
    CHECK(hhsm_context_create(&runtime_config,&context)==HHSM_OK);
    hhsm_mock_config_t mock_config;
    hhsm_mock_config_init(&mock_config);
    mock_config.slot_count=1U;
    mock_config.max_sessions=4U;
    hhsm_provider_t *provider=NULL;
    CHECK(hhsm_mock_provider_create(context,&mock_config,&provider)==HHSM_OK);

    hhsm_provider_info_t provider_info;
    CHECK(hhsm_provider_get_info(provider,&provider_info)==HHSM_OK);
    CHECK((provider_info.capabilities&HHSM_CAP_OBJECT_STORE)!=0U);
    CHECK((provider_info.capabilities&HHSM_CAP_STATEFUL_SIGNATURE)!=0U);

    hhsm_session_open_params_t open_params;
    hhsm_session_open_params_init(&open_params);
    open_params.flags=HHSM_SESSION_FLAG_READ_WRITE;
    hhsm_session_t *session=NULL;
    CHECK(hhsm_session_open(provider,&open_params,&session)==HHSM_OK);
    const uint8_t pin[]={'1','2','3','4'};
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,pin,sizeof(pin))==HHSM_OK);

    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    tmpl.algorithm=HHSM_MECH_AES_GCM;
    tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_GCM;
    tmpl.allowed_mechanism_count=1U;
    set_label(tmpl.label,sizeof(tmpl.label),"MockKey");
    const uint8_t key_material[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    tmpl.material=key_material;
    tmpl.material_length=sizeof(key_material);
    hhsm_object_t *object=NULL;
    CHECK(hhsm_object_import(session,&tmpl,&object)==HHSM_OK);
    CHECK(hhsm_object_check_operation(object,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_GCM)==HHSM_OK);
    CHECK(hhsm_object_check_operation(object,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_GCM)==HHSM_ERR_POLICY);
    hhsm_object_operation_request_t request;
    hhsm_object_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_ENCRYPT;
    request.mechanism=HHSM_MECH_AES_GCM;
    CHECK(hhsm_object_use(object,&request)==HHSM_ERR_INVALID_ARGUMENT);

    /* mock提供原子状态回调，但未实现备份回调时返回NOT_SUPPORTED。 */
    hhsm_atomic_state_t *state=NULL;
    CHECK(hhsm_atomic_state_open(object,&state)==HHSM_OK);
    CHECK(hhsm_atomic_state_close(state)==HHSM_OK);
    uint8_t backup_buffer[64];
    size_t backup_length=0U;
    hhsm_backup_params_t backup_params;
    hhsm_backup_params_init(&backup_params);
    const uint8_t passphrase[]={'p','a','s','s'};
    backup_params.passphrase=passphrase;
    backup_params.passphrase_length=sizeof(passphrase);
    CHECK(hhsm_backup_export(provider,0U,&backup_params,backup_buffer,sizeof(backup_buffer),&backup_length)==HHSM_ERR_NOT_SUPPORTED);
    hhsm_object_template_t mock_gen_tmpl=tmpl;
    mock_gen_tmpl.material=NULL;
    mock_gen_tmpl.material_length=0U;
    hhsm_object_t *mock_generated=NULL;
    CHECK(hhsm_object_generate(session,&mock_gen_tmpl,&mock_generated)==HHSM_OK);
    CHECK(mock_generated!=NULL);
    CHECK(hhsm_object_close(mock_generated)==HHSM_OK);

    /* 包装可用，故障注入失败关闭。 */
    hhsm_object_template_t wrap_tmpl=tmpl;
    wrap_tmpl.usage=HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP;
    wrap_tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_KEY_WRAP;
    memset(wrap_tmpl.label,0,sizeof(wrap_tmpl.label));
    set_label(wrap_tmpl.label,sizeof(wrap_tmpl.label),"MockWrap");
    hhsm_object_t *wrap_key=NULL;
    CHECK(hhsm_object_import(session,&wrap_tmpl,&wrap_key)==HHSM_OK);
    hhsm_object_template_t target_tmpl=tmpl;
    target_tmpl.flags=HHSM_OBJECT_FLAG_EXTRACTABLE;
    memset(target_tmpl.label,0,sizeof(target_tmpl.label));
    set_label(target_tmpl.label,sizeof(target_tmpl.label),"MockTarget");
    hhsm_object_t *target=NULL;
    CHECK(hhsm_object_import(session,&target_tmpl,&target)==HHSM_OK);
    uint8_t wrapped[512];
    size_t wrapped_length=0U;
    CHECK(hhsm_object_wrap_key(wrap_key,target,wrapped,sizeof(wrapped),&wrapped_length)==HHSM_OK);
    hhsm_object_template_t unwrap_tmpl;
    hhsm_object_template_init(&unwrap_tmpl);
    unwrap_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    set_label(unwrap_tmpl.label,sizeof(unwrap_tmpl.label),"MockUnwrapped");
    hhsm_object_t *unwrapped=NULL;
    CHECK(hhsm_object_unwrap_key(wrap_key,&unwrap_tmpl,wrapped,wrapped_length,&unwrapped)==HHSM_OK);
    CHECK(hhsm_object_close(unwrapped)==HHSM_OK);

    mock_config.fail_mask=HHSM_MOCK_FAIL_OBJECT_CREATE;
    hhsm_context_t *fault_context=NULL;
    hhsm_provider_t *fault_provider=NULL;
    CHECK(hhsm_context_create(&runtime_config,&fault_context)==HHSM_OK);
    CHECK(hhsm_mock_provider_create(fault_context,&mock_config,&fault_provider)==HHSM_OK);
    hhsm_session_t *fault_session=NULL;
    CHECK(hhsm_session_open(fault_provider,&open_params,&fault_session)==HHSM_OK);
    CHECK(hhsm_session_login(fault_session,HHSM_ROLE_USER,pin,sizeof(pin))==HHSM_OK);
    hhsm_object_t *fault_object=NULL;
    CHECK(hhsm_object_import(fault_session,&tmpl,&fault_object)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(fault_object==NULL);
    CHECK(hhsm_session_close(fault_session)==HHSM_OK);
    hhsm_context_destroy(fault_context);

    mock_config.fail_mask=HHSM_MOCK_FAIL_OBJECT_DESTROY;
    hhsm_context_t *fault_context2=NULL;
    hhsm_provider_t *fault_provider2=NULL;
    CHECK(hhsm_context_create(&runtime_config,&fault_context2)==HHSM_OK);
    CHECK(hhsm_mock_provider_create(fault_context2,&mock_config,&fault_provider2)==HHSM_OK);
    fault_session=NULL;
    CHECK(hhsm_session_open(fault_provider2,&open_params,&fault_session)==HHSM_OK);
    CHECK(hhsm_session_login(fault_session,HHSM_ROLE_USER,pin,sizeof(pin))==HHSM_OK);
    fault_object=NULL;
    CHECK(hhsm_object_import(fault_session,&tmpl,&fault_object)==HHSM_OK);
    CHECK(hhsm_object_destroy(fault_object)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(hhsm_object_close(fault_object)==HHSM_OK);
    CHECK(hhsm_session_close(fault_session)==HHSM_OK);
    hhsm_context_destroy(fault_context2);

    CHECK(hhsm_object_close(object)==HHSM_OK);
    CHECK(hhsm_object_close(wrap_key)==HHSM_OK);
    CHECK(hhsm_object_close(target)==HHSM_OK);
    CHECK(hhsm_session_close(session)==HHSM_OK);
    CHECK(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    hhsm_context_destroy(context);
    CHECK(stats.locks.load()==stats.unlocks.load());
    CHECK(stats.nested_locks.load()==0);
    CHECK(stats.callbacks_under_lock.load()==0);
    return true;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(test_soft_object_lifecycle_and_policy()&&ok);
    ok=(test_mock_object_policy_and_faults()&&ok);
    printf("hhsm_object_policy_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
