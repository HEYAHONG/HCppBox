/*
 * hbox 单元测试
 * HSM故障注入、资源/并发补充：会话过期/关闭输出清零、多段操作槽位清理、
 * provider注销在途操作、存储部分写/CAS/回滚、分配失败注入与并发访问。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

#include "hbox.h"

#define CHECK(cond) \
    do \
    { \
        if(!(cond)) \
        { \
            fprintf(stderr,"hhsm_fault_concurrency_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
            return false; \
        } \
    } while(0)

struct Stats
{
    std::recursive_mutex mutex;
    std::atomic<long> locks{0};
    std::atomic<long> unlocks{0};
    std::atomic<long> nested_locks{0};
    std::atomic<long> callbacks_under_lock{0};
    std::atomic<long> allocs{0};
    std::atomic<long> frees{0};
    std::atomic<long> nonzero_frees{0};
    std::atomic<long> live_allocs{0};
    std::atomic<uint64_t> now_ms{0};
};

static thread_local int test_lock_depth=0;

static void stats_lock(void *usr)
{
    Stats *stats=(Stats *)usr;
    if(test_lock_depth!=0)
    {
        stats->nested_locks.fetch_add(1,std::memory_order_relaxed);
    }
    stats->mutex.lock();
    test_lock_depth++;
    stats->locks.fetch_add(1,std::memory_order_relaxed);
}

static void stats_unlock(void *usr)
{
    Stats *stats=(Stats *)usr;
    if(test_lock_depth!=1)
    {
        stats->nested_locks.fetch_add(1,std::memory_order_relaxed);
    }
    if(test_lock_depth>0)
    {
        test_lock_depth--;
    }
    stats->unlocks.fetch_add(1,std::memory_order_relaxed);
    stats->mutex.unlock();
}

static void check_not_locked(Stats *stats,const char *where)
{
    (void)where;
    if(test_lock_depth!=0)
    {
        stats->callbacks_under_lock.fetch_add(1,std::memory_order_relaxed);
    }
}

struct Tracker
{
    Stats *stats;
    std::recursive_mutex mutex;
    std::vector<std::pair<void *,size_t> > live;
    std::atomic<size_t> allocation_calls{0};
    std::atomic<size_t> fail_at{0};
};

static void *tracked_alloc(size_t size,void *usr)
{
    Tracker *tracker=(Tracker *)usr;
    check_not_locked(tracker->stats,"alloc/free");
    size_t call=tracker->allocation_calls.fetch_add(1,std::memory_order_relaxed)+1U;
    size_t fail_at=tracker->fail_at.load(std::memory_order_relaxed);
    if((fail_at!=0U)&&(call==fail_at))
    {
        return NULL;
    }
    size_t bytes=(size==0U)?1U:size;
    void *ptr=malloc(bytes);
    if(ptr!=NULL)
    {
        tracker->stats->allocs.fetch_add(1,std::memory_order_relaxed);
        std::lock_guard<std::recursive_mutex> guard(tracker->mutex);
        tracker->live.push_back(std::make_pair(ptr,bytes));
        tracker->stats->live_allocs.fetch_add(1,std::memory_order_relaxed);
    }
    return ptr;
}

static void tracked_free(void *ptr,void *usr)
{
    Tracker *tracker=(Tracker *)usr;
    check_not_locked(tracker->stats,"alloc/free");
    if(ptr!=NULL)
    {
        std::lock_guard<std::recursive_mutex> guard(tracker->mutex);
        for(size_t i=0U;i<tracker->live.size();i++)
        {
            if(tracker->live[i].first==ptr)
            {
                const volatile uint8_t *bytes=(const volatile uint8_t *)ptr;
                for(size_t j=0U;j<tracker->live[i].second;j++)
                {
                    if(bytes[j]!=0U)
                    {
                        tracker->stats->nonzero_frees.fetch_add(1,std::memory_order_relaxed);
                        break;
                    }
                }
                tracker->live.erase(tracker->live.begin()+(long)i);
                tracker->stats->live_allocs.fetch_sub(1,std::memory_order_relaxed);
                break;
            }
        }
    }
    tracker->stats->frees.fetch_add(1,std::memory_order_relaxed);
    free(ptr);
}

static uint64_t stats_time(void *usr)
{
    Stats *stats=(Stats *)usr;
    check_not_locked(stats,"time/sleep");
    return stats->now_ms.load(std::memory_order_relaxed);
}

static void stats_sleep(uint64_t ms,void *usr)
{
    Stats *stats=(Stats *)usr;
    check_not_locked(stats,"time/sleep");
    stats->now_ms.fetch_add(ms,std::memory_order_relaxed);
}

struct Env
{
    Stats stats;
    Tracker tracker;
    hhsm_runtime_config_t runtime;
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    hhsm_session_t *session;
    Env():context(NULL),provider(NULL),session(NULL)
    {
        memset(&runtime,0,sizeof(runtime));
    }
};

static hhsm_error_t env_init_runtime(Env *env)
{
    memset(&env->runtime,0,sizeof(env->runtime));
    env->tracker.stats=&env->stats;
    env->tracker.fail_at.store(0U);
    env->context=NULL;
    env->provider=NULL;
    env->session=NULL;
    hhsm_runtime_config_init(&env->runtime);
    env->runtime.lock_usr=&env->stats;
    env->runtime.lock=stats_lock;
    env->runtime.unlock=stats_unlock;
    env->runtime.time_usr=&env->stats;
    env->runtime.time_ms=stats_time;
    env->runtime.sleep_ms=stats_sleep;
    env->runtime.mem_usr=&env->tracker;
    env->runtime.alloc=tracked_alloc;
    env->runtime.free=tracked_free;
    return hhsm_context_create(&env->runtime,&env->context);
}

static bool env_create_soft(Env *env,const hhsm_soft_config_t *soft_config)
{
    hhsm_error_t err=env_init_runtime(env);
    if(err!=HHSM_OK)
    {
        return false;
    }
    err=hhsm_soft_provider_create(env->context,soft_config,&env->provider);
    if(err!=HHSM_OK)
    {
        hhsm_context_destroy(env->context);
        env->context=NULL;
        return false;
    }
    return true;
}

static bool env_create_mock(Env *env,const hhsm_mock_config_t *mock_config)
{
    hhsm_error_t err=env_init_runtime(env);
    if(err!=HHSM_OK)
    {
        return false;
    }
    err=hhsm_mock_provider_create(env->context,mock_config,&env->provider);
    if(err!=HHSM_OK)
    {
        hhsm_context_destroy(env->context);
        env->context=NULL;
        return false;
    }
    return true;
}

static bool env_cleanup(Env *env,bool expect_clean=true)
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
    if(expect_clean)
    {
        ok=ok&&(env->stats.locks.load()==env->stats.unlocks.load());
        ok=ok&&(env->stats.nested_locks.load()==0);
        ok=ok&&(env->stats.callbacks_under_lock.load()==0);
        ok=ok&&(env->stats.allocs.load()==env->stats.frees.load());
        ok=ok&&(env->stats.nonzero_frees.load()==0);
        ok=ok&&(env->stats.live_allocs.load()==0);
    }
    {
        std::lock_guard<std::recursive_mutex> guard(env->tracker.mutex);
        ok=ok&&env->tracker.live.empty();
    }
    return ok;
}

static bool init_token_and_session(Env *env,hhsm_soft_config_t *cfg_override=NULL,
        hhsm_provider_t *provider_override=NULL,hhsm_session_t **session_out=NULL)
{
    hhsm_soft_config_t cfg;
    hhsm_soft_config_init(&cfg);
    cfg.pin_hash_iterations=100U;
    hhsm_provider_t *provider=provider_override;
    if(provider==NULL)
    {
        if(cfg_override!=NULL)
        {
            cfg=*cfg_override;
        }
        if(!env_create_soft(env,&cfg))
        {
            return false;
        }
        provider=env->provider;
    }
    const uint8_t so_pin[]={'S','O','P','I','N','1'};
    const uint8_t user_pin[]={'U','S','E','R','1'};
    if(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"FaultTok")!=HHSM_OK)
    {
        return false;
    }
    hhsm_session_open_params_t op;
    hhsm_session_open_params_init(&op);
    op.slot_id=0U;
    op.flags=HHSM_SESSION_FLAG_READ_WRITE;
    hhsm_session_t *so_session=NULL;
    if(hhsm_session_open(provider,&op,&so_session)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_user_pin_set(so_session,user_pin,sizeof(user_pin))!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_logout(so_session)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_close(so_session)!=HHSM_OK)
    {
        return false;
    }
    hhsm_session_t *session=NULL;
    if(hhsm_session_open(provider,&op,&session)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_login(session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))!=HHSM_OK)
    {
        return false;
    }
    if(session_out!=NULL)
    {
        *session_out=session;
    }
    else
    {
        env->session=session;
    }
    return true;
}

static bool all_zero(const uint8_t *data,size_t length)
{
    for(size_t i=0U;i<length;i++)
    {
        if(data[i]!=0U)
        {
            return false;
        }
    }
    return true;
}

static bool destroy_and_close(hhsm_object_t *object)
{
    if(object==NULL)
    {
        return true;
    }
    hhsm_error_t err=hhsm_object_destroy(object);
    if((err!=HHSM_OK)&&(err!=HHSM_ERR_INVALID_HANDLE))
    {
        return false;
    }
    return hhsm_object_close(object)==HHSM_OK;
}

static bool close_object(hhsm_object_t *object)
{
    if(object==NULL)
    {
        return true;
    }
    return hhsm_object_close(object)==HHSM_OK;
}

static bool import_secret(hhsm_session_t *session,hhsm_mechanism_t algorithm,uint32_t usage,
        const hhsm_mechanism_t *allowed,uint32_t allowed_count,const char *label,
        const uint8_t *material,size_t material_length,uint32_t flags,hhsm_object_t **out)
{
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    tmpl.flags=flags;
    for(uint32_t i=0U;i<allowed_count&&i<HHSM_OBJECT_MAX_MECHANISMS;i++)
    {
        tmpl.allowed_mechanisms[i]=allowed[i];
    }
    tmpl.allowed_mechanism_count=allowed_count;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.material=material;
    tmpl.material_length=material_length;
    return hhsm_object_import(session,&tmpl,out)==HHSM_OK;
}

static bool generate_key(hhsm_session_t *session,hhsm_object_class_t object_class,
        hhsm_mechanism_t algorithm,uint32_t usage,const hhsm_mechanism_t *allowed,
        uint32_t allowed_count,const char *label,const hhsm_mechanism_params_t *params,
        hhsm_object_t **out)
{
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=object_class;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    for(uint32_t i=0U;i<allowed_count&&i<HHSM_OBJECT_MAX_MECHANISMS;i++)
    {
        tmpl.allowed_mechanisms[i]=allowed[i];
    }
    tmpl.allowed_mechanism_count=allowed_count;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.parameters=params;
    return hhsm_object_generate(session,&tmpl,out)==HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* 失败输出清零：会话过期/关闭后的对象、机制、HPKE与状态接口                       */
/* ------------------------------------------------------------------------- */

static bool test_expired_session_output_zero(void)
{
    hhsm_soft_config_t cfg;
    hhsm_soft_config_init(&cfg);
    cfg.pin_hash_iterations=100U;
    cfg.session_timeout_ms=1000U;
    Env env;
    CHECK(init_token_and_session(&env,&cfg));
    hhsm_session_t *session=env.session;

    const uint8_t aes_material[32]={0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,
        0x99,0xAA,0xBB,0xCC,0xDD,0xEE,0xFF,0x10,0x20,0x30,0x40,0x50,0x60,0x70,0x80,0x90,
        0xA0,0xB0,0xC0,0xD0,0xE0,0xF0,0x01,0x02};
    const hhsm_mechanism_t gcm_allowed[1]={HHSM_MECH_AES_GCM};
    hhsm_object_t *aes_key=NULL;
    CHECK(import_secret(session,HHSM_MECH_AES_GCM,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,gcm_allowed,1U,"ExpAes",
            aes_material,sizeof(aes_material),0U,&aes_key));
    const hhsm_mechanism_t wrap_allowed[1]={HHSM_MECH_AES_KEY_WRAP};
    hhsm_object_t *wrap_key=NULL;
    CHECK(import_secret(session,HHSM_MECH_AES_GCM,
            HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP,wrap_allowed,1U,"ExpWrap",
            aes_material,32U,0U,&wrap_key));
    const uint8_t data_material[]={'e','x','p','-','d','a','t','a'};
    hhsm_object_template_t data_tmpl;
    hhsm_object_template_init(&data_tmpl);
    data_tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(data_tmpl.label,sizeof(data_tmpl.label),"ExpData");
    data_tmpl.material=data_material;
    data_tmpl.material_length=sizeof(data_material);
    hhsm_object_t *data_object=NULL;
    CHECK(hhsm_object_import(session,&data_tmpl,&data_object)==HHSM_OK);
    hhsm_object_attributes_t data_attrs;
    CHECK(hhsm_object_get_attributes(data_object,&data_attrs)==HHSM_OK);

    /* HPKE密钥对 */
    hhsm_mechanism_params_t hpke_gen;
    hhsm_mechanism_params_init(&hpke_gen);
    hpke_gen.mechanism=HHSM_MECH_HPKE;
    hpke_gen.curve=HHSM_CURVE_X25519;
    const hhsm_mechanism_t hpke_priv_allowed[1]={HHSM_MECH_HPKE};
    hhsm_object_t *rpriv=NULL;
    CHECK(generate_key(session,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_HPKE,
            HHSM_OBJECT_USAGE_DECRYPT|HHSM_OBJECT_USAGE_DERIVE,hpke_priv_allowed,1U,
            "ExpHpkePriv",&hpke_gen,&rpriv));
    uint8_t pub_blob[256];
    size_t pub_len=0U;
    CHECK(hhsm_object_export_public_key(rpriv,pub_blob,sizeof(pub_blob),&pub_len)==HHSM_OK);
    hhsm_object_template_t pub_tmpl;
    hhsm_object_template_init(&pub_tmpl);
    pub_tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    pub_tmpl.algorithm=HHSM_MECH_HPKE;
    pub_tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_VERIFY;
    pub_tmpl.allowed_mechanisms[0]=HHSM_MECH_HPKE;
    pub_tmpl.allowed_mechanism_count=1U;
    snprintf(pub_tmpl.label,sizeof(pub_tmpl.label),"ExpHpkePub");
    pub_tmpl.material=pub_blob;
    pub_tmpl.material_length=pub_len;
    hhsm_object_t *rpub=NULL;
    CHECK(hhsm_object_import(session,&pub_tmpl,&rpub)==HHSM_OK);
    hhsm_hpke_params_t hpke;
    hhsm_hpke_params_init(&hpke);
    hpke.mode=HHSM_HPKE_MODE_BASE;
    hpke.kem_id=HHSM_HPKE_KEM_X25519;
    hpke.kdf_id=HHSM_HPKE_KDF_SHA256;
    hpke.aead_id=HHSM_HPKE_AEAD_AES128_GCM;
    uint8_t enc[HHPKE_MAX_KEM_ENC_LENGTH];
    size_t enc_len=0U;
    hhsm_hpke_context_t *sender=NULL;
    CHECK(hhsm_hpke_sender_setup(session,rpub,NULL,&hpke,enc,sizeof(enc),&enc_len,&sender)==HHSM_OK);
    hhsm_hpke_context_t *receiver=NULL;
    CHECK(hhsm_hpke_receiver_setup(session,rpriv,NULL,&hpke,enc,enc_len,&receiver)==HHSM_OK);
    const uint8_t plaintext[]={'h','p','k','e','-','p','t'};
    uint8_t ciphertext[128];
    size_t ciphertext_len=0U;
    CHECK(hhsm_hpke_seal(sender,NULL,0U,plaintext,sizeof(plaintext),ciphertext,
            sizeof(ciphertext),&ciphertext_len)==HHSM_OK);

    /* 打开多段机制操作与原子状态句柄 */
    hhsm_mechanism_params_t hash_params;
    hhsm_mechanism_params_init(&hash_params);
    hash_params.mechanism=HHSM_MECH_SHA256;
    hash_params.kind=HHSM_OPERATION_KIND_DIGEST;
    hhsm_mechanism_operation_t *operation=NULL;
    CHECK(hhsm_mechanism_operation_open(session,NULL,&hash_params,&operation)==HHSM_OK);
    const uint8_t msg[]={'e','x','p'};
    CHECK(hhsm_mechanism_operation_update(operation,msg,sizeof(msg),NULL,0U,NULL)==HHSM_OK);
    hhsm_atomic_state_t *atomic_state=NULL;
    CHECK(hhsm_atomic_state_open(data_object,&atomic_state)==HHSM_OK);
    const uint8_t state_data[]={'s','t'};
    uint64_t state_gen=0U;
    CHECK(hhsm_atomic_state_compare_and_swap(atomic_state,0U,state_data,sizeof(state_data),&state_gen)==HHSM_OK);

    /* 会话超时 */
    env.stats.now_ms.fetch_add(2000U);
    uint8_t output[256];
    size_t output_length=0U;

    memset(output,0xA5,sizeof(output));
    output_length=123U;
    hhsm_mechanism_params_t gcm_params;
    hhsm_mechanism_params_init(&gcm_params);
    gcm_params.mechanism=HHSM_MECH_AES_GCM;
    gcm_params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    const uint8_t nonce[12]={1,2,3,4,5,6,7,8,9,10,11,12};
    gcm_params.nonce=nonce;
    gcm_params.nonce_length=sizeof(nonce);
    hhsm_object_operation_request_t request;
    hhsm_object_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_ENCRYPT;
    request.mechanism=HHSM_MECH_AES_GCM;
    request.parameters=&gcm_params;
    request.input=plaintext;
    request.input_length=sizeof(plaintext);
    request.output=output;
    request.output_capacity=sizeof(output);
    request.output_length=&output_length;
    CHECK(hhsm_object_use(aes_key,&request)==HHSM_ERR_SESSION_EXPIRED);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));

    memset(output,0x5A,sizeof(output));
    output_length=77U;
    CHECK(hhsm_object_export(data_object,output,sizeof(output),&output_length)==HHSM_ERR_SESSION_EXPIRED);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));

    memset(output,0x6B,sizeof(output));
    output_length=55U;
    CHECK(hhsm_object_wrap_key(wrap_key,data_object,output,sizeof(output),&output_length)==HHSM_ERR_SESSION_EXPIRED);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    memset(output,0x7C,sizeof(output));
    output_length=66U;
    hhsm_mechanism_params_t wrap_params;
    hhsm_mechanism_params_init(&wrap_params);
    wrap_params.mechanism=HHSM_MECH_AES_KEY_WRAP;
    CHECK(hhsm_object_wrap_key_ex(wrap_key,data_object,&wrap_params,output,sizeof(output),&output_length)==HHSM_ERR_SESSION_EXPIRED);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));

    memset(output,0x3D,sizeof(output));
    output_length=88U;
    CHECK(hhsm_mechanism_operation_update(operation,msg,1U,output,sizeof(output),&output_length)==HHSM_ERR_SESSION_EXPIRED);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    memset(output,0x4E,sizeof(output));
    output_length=99U;
    CHECK(hhsm_mechanism_operation_final(operation,output,sizeof(output),&output_length)==HHSM_ERR_SESSION_EXPIRED);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    CHECK(hhsm_mechanism_operation_abort(operation)==HHSM_OK);

    memset(output,0x77,sizeof(output));
    output_length=0U;
    CHECK(hhsm_hpke_seal(sender,NULL,0U,plaintext,sizeof(plaintext),output,sizeof(output),&output_length)==HHSM_ERR_SESSION_EXPIRED);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    memset(output,0x88,sizeof(output));
    output_length=0U;
    CHECK(hhsm_hpke_open(receiver,NULL,0U,ciphertext,ciphertext_len,output,sizeof(output),&output_length)==HHSM_ERR_SESSION_EXPIRED);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    memset(output,0x99,sizeof(output));
    output_length=32U;
    const uint8_t exp_ctx[]={'e'};
    CHECK(hhsm_hpke_export(sender,exp_ctx,sizeof(exp_ctx),output,sizeof(output),&output_length)==HHSM_ERR_SESSION_EXPIRED);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    memset(enc,0xAA,sizeof(enc));
    enc_len=99U;
    hhsm_hpke_context_t *expired_sender=NULL;
    CHECK(hhsm_hpke_sender_setup(session,rpub,NULL,&hpke,enc,sizeof(enc),&enc_len,&expired_sender)==HHSM_ERR_SESSION_EXPIRED);
    CHECK(expired_sender==NULL && enc_len==0U && all_zero(enc,sizeof(enc)));

    memset(output,0xAB,sizeof(output));
    size_t state_length=sizeof(output);
    uint64_t read_generation=0U;
    CHECK(hhsm_atomic_state_read(atomic_state,output,&state_length,&read_generation)==HHSM_ERR_SESSION_EXPIRED);
    CHECK(all_zero(output,sizeof(output)));

    CHECK(hhsm_hpke_close(sender)==HHSM_OK);
    CHECK(hhsm_hpke_close(receiver)==HHSM_OK);
    CHECK(hhsm_atomic_state_close(atomic_state)==HHSM_OK);
    CHECK(close_object(rpub));
    CHECK(close_object(rpriv));
    CHECK(close_object(data_object));
    CHECK(close_object(wrap_key));
    CHECK(close_object(aes_key));
    CHECK(env_cleanup(&env));
    return true;
}

static bool test_closed_session_operation_cleanup(void)
{
    Env env;
    CHECK(init_token_and_session(&env,NULL));
    hhsm_session_t *session=env.session;
    hhsm_mechanism_params_t hash_params;
    hhsm_mechanism_params_init(&hash_params);
    hash_params.mechanism=HHSM_MECH_SHA256;
    hash_params.kind=HHSM_OPERATION_KIND_DIGEST;
    hhsm_mechanism_operation_t *operation=NULL;
    CHECK(hhsm_mechanism_operation_open(session,NULL,&hash_params,&operation)==HHSM_OK);
    /* 关闭会话立即释放该会话操作槽位与包装引用，注销不再BUSY。 */
    CHECK(hhsm_session_close(session)==HHSM_OK);
    env.session=NULL;
    uint8_t output[64];
    memset(output,0xCC,sizeof(output));
    size_t output_length=12U;
    const uint8_t input[]={'a','b','c'};
    CHECK(hhsm_mechanism_operation_update(operation,input,sizeof(input),output,sizeof(output),&output_length)==HHSM_ERR_SESSION_CLOSED);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    memset(output,0xDD,sizeof(output));
    output_length=13U;
    CHECK(hhsm_mechanism_operation_final(operation,output,sizeof(output),&output_length)==HHSM_ERR_SESSION_CLOSED);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    CHECK(hhsm_mechanism_operation_abort(operation)==HHSM_OK);
    CHECK(hhsm_context_unregister_provider(env.context,env.provider)==HHSM_OK);
    env.provider=NULL;
    CHECK(env_cleanup(&env));
    return true;
}

static bool test_session_close_and_timeout_resource_cleanup()
{
    /* 显式关闭会话：对象/状态引用、机制与HPKE槽位全部释放并可复用。 */
    {
        Env env;
        CHECK(init_token_and_session(&env,NULL));
        hhsm_session_t *session_a=env.session;
        hhsm_object_template_t data_tmpl;
        hhsm_object_template_init(&data_tmpl);
        data_tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
        snprintf(data_tmpl.label,sizeof(data_tmpl.label),"CloseData");
        const uint8_t data_material[]={'c','l','o','s','e'};
        data_tmpl.material=data_material;
        data_tmpl.material_length=sizeof(data_material);
        hhsm_object_t *data_a=NULL;
        CHECK(hhsm_object_import(session_a,&data_tmpl,&data_a)==HHSM_OK);
        hhsm_object_attributes_t data_attrs;
        CHECK(hhsm_object_get_attributes(data_a,&data_attrs)==HHSM_OK);
        hhsm_atomic_state_t *state_a=NULL;
        CHECK(hhsm_atomic_state_open(data_a,&state_a)==HHSM_OK);
        hhsm_mechanism_params_t hash_params;
        hhsm_mechanism_params_init(&hash_params);
        hash_params.mechanism=HHSM_MECH_SHA256;
        hash_params.kind=HHSM_OPERATION_KIND_DIGEST;
        std::vector<hhsm_mechanism_operation_t *> ops;
        for(size_t i=0U;i<HHSM_SOFT_MAX_MECHANISM_OPERATIONS;i++)
        {
            hhsm_mechanism_operation_t *op=NULL;
            CHECK(hhsm_mechanism_operation_open(session_a,NULL,&hash_params,&op)==HHSM_OK);
            ops.push_back(op);
        }
        hhsm_mechanism_operation_t *overflow_op=NULL;
        CHECK(hhsm_mechanism_operation_open(session_a,NULL,&hash_params,&overflow_op)==HHSM_ERR_BUSY);
        /* HPKE密钥与满槽位上下文 */
        hhsm_mechanism_params_t hpke_gen;
        hhsm_mechanism_params_init(&hpke_gen);
        hpke_gen.mechanism=HHSM_MECH_HPKE;
        hpke_gen.curve=HHSM_CURVE_X25519;
        const hhsm_mechanism_t hpke_allowed[1]={HHSM_MECH_HPKE};
        hhsm_object_t *rpriv=NULL;
        CHECK(generate_key(session_a,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_HPKE,
                HHSM_OBJECT_USAGE_DECRYPT|HHSM_OBJECT_USAGE_DERIVE,hpke_allowed,1U,
                "CloseHpkePriv",&hpke_gen,&rpriv));
        uint8_t pub_blob[256];
        size_t pub_len=0U;
        CHECK(hhsm_object_export_public_key(rpriv,pub_blob,sizeof(pub_blob),&pub_len)==HHSM_OK);
        hhsm_object_template_t pub_tmpl;
        hhsm_object_template_init(&pub_tmpl);
        pub_tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
        pub_tmpl.algorithm=HHSM_MECH_HPKE;
        pub_tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_VERIFY;
        pub_tmpl.allowed_mechanisms[0]=HHSM_MECH_HPKE;
        pub_tmpl.allowed_mechanism_count=1U;
        snprintf(pub_tmpl.label,sizeof(pub_tmpl.label),"CloseHpkePub");
        pub_tmpl.material=pub_blob;
        pub_tmpl.material_length=pub_len;
        hhsm_object_t *rpub=NULL;
        CHECK(hhsm_object_import(session_a,&pub_tmpl,&rpub)==HHSM_OK);
        hhsm_object_attributes_t rpub_attrs;
        CHECK(hhsm_object_get_attributes(rpub,&rpub_attrs)==HHSM_OK);
        hhsm_hpke_params_t hpke;
        hhsm_hpke_params_init(&hpke);
        hpke.mode=HHSM_HPKE_MODE_BASE;
        hpke.kem_id=HHSM_HPKE_KEM_X25519;
        hpke.kdf_id=HHSM_HPKE_KDF_SHA256;
        hpke.aead_id=HHSM_HPKE_AEAD_AES128_GCM;
        std::vector<hhsm_hpke_context_t *> contexts;
        for(size_t i=0U;i<HHSM_SOFT_MAX_HPKE_CONTEXTS;i++)
        {
            uint8_t enc[HHPKE_MAX_KEM_ENC_LENGTH];
            size_t enc_len=0U;
            hhsm_hpke_context_t *ctx=NULL;
            CHECK(hhsm_hpke_sender_setup(session_a,rpub,NULL,&hpke,enc,sizeof(enc),&enc_len,&ctx)==HHSM_OK);
            contexts.push_back(ctx);
        }
        {
            uint8_t enc[HHPKE_MAX_KEM_ENC_LENGTH];
            size_t enc_len=0U;
            hhsm_hpke_context_t *overflow_ctx=NULL;
            CHECK(hhsm_hpke_sender_setup(session_a,rpub,NULL,&hpke,enc,sizeof(enc),&enc_len,&overflow_ctx)==HHSM_ERR_BUSY);
        }
        /* 第二会话打开同一对象与HPKE公钥，源会话关闭后仍可使用。 */
        hhsm_session_open_params_t op_params;
        hhsm_session_open_params_init(&op_params);
        op_params.slot_id=0U;
        op_params.flags=HHSM_SESSION_FLAG_READ_WRITE;
        hhsm_session_t *session_b=NULL;
        CHECK(hhsm_session_open(env.provider,&op_params,&session_b)==HHSM_OK);
        const uint8_t user_pin[]={'U','S','E','R','1'};
        CHECK(hhsm_session_login(session_b,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
        hhsm_object_t *data_b=NULL;
        CHECK(hhsm_object_open(session_b,data_attrs.object_id,&data_b)==HHSM_OK);
        hhsm_object_t *rpub_b=NULL;
        CHECK(hhsm_object_open(session_b,rpub_attrs.object_id,&rpub_b)==HHSM_OK);
        CHECK(hhsm_session_close(session_a)==HHSM_OK);
        env.session=NULL;
        /* 关闭后包装幂等清理返回成功。 */
        CHECK(hhsm_atomic_state_close(state_a)==HHSM_OK);
        CHECK(close_object(data_a));
        CHECK(hhsm_mechanism_operation_abort(ops[0])==HHSM_OK);
        CHECK(hhsm_hpke_close(contexts[0])==HHSM_OK);
        /* 引用释放后对象可从另一会话销毁；机制/HPKE槽位可复用。 */
        CHECK(hhsm_object_destroy(data_b)==HHSM_OK);
        CHECK(close_object(data_b));
        hhsm_mechanism_operation_t *reused_op=NULL;
        CHECK(hhsm_mechanism_operation_open(session_b,NULL,&hash_params,&reused_op)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_abort(reused_op)==HHSM_OK);
        uint8_t enc[HHPKE_MAX_KEM_ENC_LENGTH];
        size_t enc_len=0U;
        hhsm_hpke_context_t *reused_ctx=NULL;
        CHECK(hhsm_hpke_sender_setup(session_b,rpub_b,NULL,&hpke,enc,sizeof(enc),&enc_len,&reused_ctx)==HHSM_OK);
        CHECK(hhsm_hpke_close(reused_ctx)==HHSM_OK);
        CHECK(close_object(rpub_b));
        CHECK(hhsm_session_close(session_b)==HHSM_OK);
        CHECK(env_cleanup(&env));
    }

    /* 会话超时：同样释放状态/对象引用及机制/HPKE槽位。 */
    {
        Env env;
        hhsm_soft_config_t cfg;
        hhsm_soft_config_init(&cfg);
        cfg.pin_hash_iterations=100U;
        cfg.session_timeout_ms=1000U;
        CHECK(init_token_and_session(&env,&cfg));
        hhsm_session_t *session_a=env.session;
        hhsm_object_template_t data_tmpl;
        hhsm_object_template_init(&data_tmpl);
        data_tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
        snprintf(data_tmpl.label,sizeof(data_tmpl.label),"TimeoutData");
        const uint8_t data_material[]={'t','i','m','e','o','u','t'};
        data_tmpl.material=data_material;
        data_tmpl.material_length=sizeof(data_material);
        hhsm_object_t *data_a=NULL;
        CHECK(hhsm_object_import(session_a,&data_tmpl,&data_a)==HHSM_OK);
        hhsm_object_attributes_t data_attrs;
        CHECK(hhsm_object_get_attributes(data_a,&data_attrs)==HHSM_OK);
        hhsm_atomic_state_t *state_a=NULL;
        CHECK(hhsm_atomic_state_open(data_a,&state_a)==HHSM_OK);
        hhsm_mechanism_params_t hash_params;
        hhsm_mechanism_params_init(&hash_params);
        hash_params.mechanism=HHSM_MECH_SHA256;
        hash_params.kind=HHSM_OPERATION_KIND_DIGEST;
        std::vector<hhsm_mechanism_operation_t *> ops;
        for(size_t i=0U;i<HHSM_SOFT_MAX_MECHANISM_OPERATIONS;i++)
        {
            hhsm_mechanism_operation_t *op=NULL;
            CHECK(hhsm_mechanism_operation_open(session_a,NULL,&hash_params,&op)==HHSM_OK);
            ops.push_back(op);
        }
        hhsm_mechanism_params_t hpke_gen;
        hhsm_mechanism_params_init(&hpke_gen);
        hpke_gen.mechanism=HHSM_MECH_HPKE;
        hpke_gen.curve=HHSM_CURVE_X25519;
        const hhsm_mechanism_t hpke_allowed[1]={HHSM_MECH_HPKE};
        hhsm_object_t *rpriv=NULL;
        CHECK(generate_key(session_a,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_HPKE,
                HHSM_OBJECT_USAGE_DECRYPT|HHSM_OBJECT_USAGE_DERIVE,hpke_allowed,1U,
                "TimeoutHpkePriv",&hpke_gen,&rpriv));
        uint8_t pub_blob[256];
        size_t pub_len=0U;
        CHECK(hhsm_object_export_public_key(rpriv,pub_blob,sizeof(pub_blob),&pub_len)==HHSM_OK);
        hhsm_object_template_t pub_tmpl;
        hhsm_object_template_init(&pub_tmpl);
        pub_tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
        pub_tmpl.algorithm=HHSM_MECH_HPKE;
        pub_tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_VERIFY;
        pub_tmpl.allowed_mechanisms[0]=HHSM_MECH_HPKE;
        pub_tmpl.allowed_mechanism_count=1U;
        snprintf(pub_tmpl.label,sizeof(pub_tmpl.label),"TimeoutHpkePub");
        pub_tmpl.material=pub_blob;
        pub_tmpl.material_length=pub_len;
        hhsm_object_t *rpub=NULL;
        CHECK(hhsm_object_import(session_a,&pub_tmpl,&rpub)==HHSM_OK);
        hhsm_object_attributes_t rpub_attrs;
        CHECK(hhsm_object_get_attributes(rpub,&rpub_attrs)==HHSM_OK);
        hhsm_hpke_params_t hpke;
        hhsm_hpke_params_init(&hpke);
        hpke.mode=HHSM_HPKE_MODE_BASE;
        hpke.kem_id=HHSM_HPKE_KEM_X25519;
        hpke.kdf_id=HHSM_HPKE_KDF_SHA256;
        hpke.aead_id=HHSM_HPKE_AEAD_AES128_GCM;
        std::vector<hhsm_hpke_context_t *> contexts;
        for(size_t i=0U;i<HHSM_SOFT_MAX_HPKE_CONTEXTS;i++)
        {
            uint8_t enc[HHPKE_MAX_KEM_ENC_LENGTH];
            size_t enc_len=0U;
            hhsm_hpke_context_t *ctx=NULL;
            CHECK(hhsm_hpke_sender_setup(session_a,rpub,NULL,&hpke,enc,sizeof(enc),&enc_len,&ctx)==HHSM_OK);
            contexts.push_back(ctx);
        }
        env.stats.now_ms.fetch_add(2000U);
        hhsm_session_info_t session_info;
        CHECK(hhsm_session_get_info(session_a,&session_info)==HHSM_OK);
        CHECK(session_info.state==HHSM_SESSION_STATE_EXPIRED);
        hhsm_session_t *session_b=NULL;
        hhsm_session_open_params_t op_params;
        hhsm_session_open_params_init(&op_params);
        op_params.slot_id=0U;
        op_params.flags=HHSM_SESSION_FLAG_READ_WRITE;
        CHECK(hhsm_session_open(env.provider,&op_params,&session_b)==HHSM_OK);
        const uint8_t user_pin[]={'U','S','E','R','1'};
        CHECK(hhsm_session_login(session_b,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
        hhsm_object_t *data_b=NULL;
        CHECK(hhsm_object_open(session_b,data_attrs.object_id,&data_b)==HHSM_OK);
        CHECK(hhsm_object_destroy(data_b)==HHSM_OK);
        CHECK(close_object(data_b));
        hhsm_mechanism_operation_t *reused_op=NULL;
        CHECK(hhsm_mechanism_operation_open(session_b,NULL,&hash_params,&reused_op)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_abort(reused_op)==HHSM_OK);
        hhsm_object_t *rpub_b=NULL;
        CHECK(hhsm_object_open(session_b,rpub_attrs.object_id,&rpub_b)==HHSM_OK);
        uint8_t enc[HHPKE_MAX_KEM_ENC_LENGTH];
        size_t enc_len=0U;
        hhsm_hpke_context_t *reused_ctx=NULL;
        CHECK(hhsm_hpke_sender_setup(session_b,rpub_b,NULL,&hpke,enc,sizeof(enc),&enc_len,&reused_ctx)==HHSM_OK);
        CHECK(hhsm_hpke_close(reused_ctx)==HHSM_OK);
        CHECK(close_object(rpub_b));
        /* 超时包装幂等清理。 */
        CHECK(hhsm_atomic_state_close(state_a)==HHSM_OK);
        CHECK(close_object(data_a));
        CHECK(hhsm_mechanism_operation_abort(ops[0])==HHSM_OK);
        CHECK(hhsm_hpke_close(contexts[0])==HHSM_OK);
        CHECK(hhsm_session_close(session_b)==HHSM_OK);
        CHECK(env_cleanup(&env));
    }
    return true;
}

/* ------------------------------------------------------------------------- */
/* 多段操作/HPKE上下文槽位上限、失败清理与provider注销在途操作                    */
/* ------------------------------------------------------------------------- */

static bool test_mechanism_slots_and_unregister(void)
{
    Env env;
    CHECK(init_token_and_session(&env,NULL));
    hhsm_mechanism_params_t hash_params;
    hhsm_mechanism_params_init(&hash_params);
    hash_params.mechanism=HHSM_MECH_SHA256;
    hash_params.kind=HHSM_OPERATION_KIND_DIGEST;
    std::vector<hhsm_mechanism_operation_t *> operations;
    for(size_t i=0U;i<HHSM_SOFT_MAX_MECHANISM_OPERATIONS;i++)
    {
        hhsm_mechanism_operation_t *operation=NULL;
        CHECK(hhsm_mechanism_operation_open(env.session,NULL,&hash_params,&operation)==HHSM_OK);
        CHECK(operation!=NULL);
        operations.push_back(operation);
    }
    hhsm_mechanism_operation_t *overflow=NULL;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&hash_params,&overflow)==HHSM_ERR_BUSY);
    CHECK(overflow==NULL);
    /* 中止一个后槽位可复用 */
    CHECK(hhsm_mechanism_operation_abort(operations.back())==HHSM_OK);
    operations.pop_back();
    hhsm_mechanism_operation_t *reused=NULL;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&hash_params,&reused)==HHSM_OK);
    operations.push_back(reused);
    /* 失败更新不得泄露输出，且槽位在final失败后释放 */
    const uint8_t input[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    uint8_t output[8];
    memset(output,0xA5,sizeof(output));
    size_t output_length=0U;
    CHECK(hhsm_mechanism_operation_update(reused,NULL,1U,output,sizeof(output),&output_length)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    /* 失败update后上下文标记失败，后续操作失败关闭；中止释放。 */
    CHECK(hhsm_mechanism_operation_update(reused,input,sizeof(input),NULL,0U,NULL)!=HHSM_OK ||
          hhsm_mechanism_operation_update(reused,input,sizeof(input),NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(reused)==HHSM_OK);
    operations.pop_back();
    for(size_t i=0U;i<operations.size();i++)
    {
        CHECK(hhsm_mechanism_operation_abort(operations[i])==HHSM_OK);
    }
    operations.clear();

    /* final输出过小失败后操作槽位已释放，且输出清零。 */
    const uint8_t key_material[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    const hhsm_mechanism_t gcm_allowed[1]={HHSM_MECH_AES_GCM};
    hhsm_object_t *aes_key=NULL;
    CHECK(import_secret(env.session,HHSM_MECH_AES_GCM,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,gcm_allowed,1U,"SlotAes",
            key_material,sizeof(key_material),0U,&aes_key));
    hhsm_mechanism_params_t gcm_params;
    hhsm_mechanism_params_init(&gcm_params);
    gcm_params.mechanism=HHSM_MECH_AES_GCM;
    gcm_params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    const uint8_t nonce[12]={0};
    gcm_params.nonce=nonce;
    gcm_params.nonce_length=sizeof(nonce);
    hhsm_mechanism_operation_t *aead_op=NULL;
    CHECK(hhsm_mechanism_operation_open(env.session,aes_key,&gcm_params,&aead_op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(aead_op,input,sizeof(input),NULL,0U,NULL)==HHSM_OK);
    uint8_t short_buffer[8];
    memset(short_buffer,0x5A,sizeof(short_buffer));
    size_t small_len=0U;
    CHECK(hhsm_mechanism_operation_final(aead_op,short_buffer,sizeof(short_buffer),&small_len)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(small_len==0U && all_zero(short_buffer,sizeof(short_buffer)));
    /* 槽位已释放，可立即重新打开。 */
    hhsm_mechanism_operation_t *after_fail=NULL;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&hash_params,&after_fail)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(after_fail)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(aead_op)==HHSM_OK);

    /* HPKE上下文上限与注销占用 */
    hhsm_mechanism_params_t hpke_gen;
    hhsm_mechanism_params_init(&hpke_gen);
    hpke_gen.mechanism=HHSM_MECH_HPKE;
    hpke_gen.curve=HHSM_CURVE_X25519;
    const hhsm_mechanism_t hpke_allowed[1]={HHSM_MECH_HPKE};
    hhsm_object_t *rpriv=NULL;
    CHECK(generate_key(env.session,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_HPKE,
            HHSM_OBJECT_USAGE_DECRYPT|HHSM_OBJECT_USAGE_DERIVE,hpke_allowed,1U,
            "SlotHpkePriv",&hpke_gen,&rpriv));
    uint8_t pub_blob[256];
    size_t pub_len=0U;
    CHECK(hhsm_object_export_public_key(rpriv,pub_blob,sizeof(pub_blob),&pub_len)==HHSM_OK);
    hhsm_object_template_t pub_tmpl;
    hhsm_object_template_init(&pub_tmpl);
    pub_tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    pub_tmpl.algorithm=HHSM_MECH_HPKE;
    pub_tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_VERIFY;
    pub_tmpl.allowed_mechanisms[0]=HHSM_MECH_HPKE;
    pub_tmpl.allowed_mechanism_count=1U;
    snprintf(pub_tmpl.label,sizeof(pub_tmpl.label),"SlotHpkePub");
    pub_tmpl.material=pub_blob;
    pub_tmpl.material_length=pub_len;
    hhsm_object_t *rpub=NULL;
    CHECK(hhsm_object_import(env.session,&pub_tmpl,&rpub)==HHSM_OK);
    hhsm_hpke_params_t hpke;
    hhsm_hpke_params_init(&hpke);
    hpke.mode=HHSM_HPKE_MODE_BASE;
    hpke.kem_id=HHSM_HPKE_KEM_X25519;
    hpke.kdf_id=HHSM_HPKE_KDF_SHA256;
    hpke.aead_id=HHSM_HPKE_AEAD_AES128_GCM;
    std::vector<hhsm_hpke_context_t *> contexts;
    for(size_t i=0U;i<HHSM_SOFT_MAX_HPKE_CONTEXTS;i++)
    {
        uint8_t enc[HHPKE_MAX_KEM_ENC_LENGTH];
        size_t enc_len=0U;
        hhsm_hpke_context_t *ctx=NULL;
        CHECK(hhsm_hpke_sender_setup(env.session,rpub,NULL,&hpke,enc,sizeof(enc),&enc_len,&ctx)==HHSM_OK);
        contexts.push_back(ctx);
    }
    {
        uint8_t enc[HHPKE_MAX_KEM_ENC_LENGTH];
        size_t enc_len=0U;
        hhsm_hpke_context_t *overflow_ctx=NULL;
        CHECK(hhsm_hpke_sender_setup(env.session,rpub,NULL,&hpke,enc,sizeof(enc),&enc_len,&overflow_ctx)==HHSM_ERR_BUSY);
        CHECK(overflow_ctx==NULL);
    }
    CHECK(hhsm_context_unregister_provider(env.context,env.provider)==HHSM_ERR_BUSY);
    for(size_t i=0U;i<contexts.size();i++)
    {
        CHECK(hhsm_hpke_close(contexts[i])==HHSM_OK);
    }
    contexts.clear();
    CHECK(close_object(rpub));
    CHECK(close_object(rpriv));
    CHECK(close_object(aes_key));

    /* 活动对象/状态句柄同样阻止注销，关闭后可注销。 */
    hhsm_atomic_state_t *state=NULL;
    hhsm_object_t *data_object=NULL;
    {
        hhsm_object_template_t tmpl;
        hhsm_object_template_init(&tmpl);
        tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
        snprintf(tmpl.label,sizeof(tmpl.label),"UnregData");
        const uint8_t material[]={'x'};
        tmpl.material=material;
        tmpl.material_length=1U;
        CHECK(hhsm_object_import(env.session,&tmpl,&data_object)==HHSM_OK);
        CHECK(hhsm_atomic_state_open(data_object,&state)==HHSM_OK);
        CHECK(hhsm_context_unregister_provider(env.context,env.provider)==HHSM_ERR_BUSY);
        CHECK(hhsm_atomic_state_close(state)==HHSM_OK);
        CHECK(hhsm_context_unregister_provider(env.context,env.provider)==HHSM_ERR_BUSY);
        CHECK(close_object(data_object));
    }
    CHECK(env_cleanup(&env));
    return true;
}

static bool test_async_unregister_inflight(void)
{
    Env env;
    hhsm_mock_config_t cfg;
    hhsm_mock_config_init(&cfg);
    cfg.enable_async=true;
    cfg.async_delay_ms=500U;
    cfg.async_cancel_supported=true;
    CHECK(env_create_mock(&env,&cfg));
    hhsm_operation_request_t request;
    hhsm_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_CUSTOM;
    request.timeout_ms=0U;
    hhsm_operation_t *operation=NULL;
    CHECK(hhsm_operation_submit(env.provider,&request,&operation)==HHSM_OK);
    CHECK(operation!=NULL);
    CHECK(hhsm_context_unregister_provider(env.context,env.provider)==HHSM_ERR_BUSY);
    hhsm_operation_status_t status;
    CHECK(hhsm_operation_poll(operation,&status)==HHSM_OK);
    CHECK(status.state==HHSM_OPERATION_PENDING);
    CHECK(hhsm_operation_cancel(operation)==HHSM_OK);
    /* 取消在mock中立即标记完成；仍占用引用直到release。 */
    CHECK(hhsm_context_unregister_provider(env.context,env.provider)==HHSM_ERR_BUSY);
    CHECK(hhsm_operation_release(operation)==HHSM_OK);
    CHECK(env_cleanup(&env));
    return true;
}

/* ------------------------------------------------------------------------- */
/* 存储回调故障：部分写/CAS冲突/加载失败/回滚                                     */
/* ------------------------------------------------------------------------- */

struct FaultStore
{
    hhsm_store_ops_t base_ops;
    void *base_usr;
    std::atomic<int> fail_load{0};
    std::atomic<int> fail_store{0};
    std::atomic<int> partial_store{0};
    std::atomic<int> inconsistent_load{0};
    std::atomic<int> load_calls{0};
};

static hhsm_error_t fault_store_load(void *usr,const char *key,uint8_t *data,size_t *length,uint64_t *generation)
{
    FaultStore *store=(FaultStore *)usr;
    int call=store->load_calls.fetch_add(1,std::memory_order_relaxed);
    if(store->fail_load.load(std::memory_order_relaxed)!=0)
    {
        return HHSM_ERR_STORAGE;
    }
    if((store->inconsistent_load.load(std::memory_order_relaxed)!=0)&&(data!=NULL)&&(call>0))
    {
        hhsm_error_t err=store->base_ops.load(store->base_usr,key,data,length,generation);
        if((err==HHSM_OK)&&(generation!=NULL))
        {
            *generation+=1U;
        }
        return err;
    }
    return store->base_ops.load(store->base_usr,key,data,length,generation);
}

static hhsm_error_t fault_store_store(void *usr,const char *key,const uint8_t *data,size_t length,
        uint64_t expected_generation,uint64_t new_generation)
{
    FaultStore *store=(FaultStore *)usr;
    if(store->fail_store.load(std::memory_order_relaxed)!=0)
    {
        return HHSM_ERR_STORAGE;
    }
    hhsm_error_t err=store->base_ops.store(store->base_usr,key,data,length,expected_generation,new_generation);
    if((err==HHSM_OK)&&(store->partial_store.load(std::memory_order_relaxed)!=0))
    {
        return HHSM_ERR_STORAGE;
    }
    return err;
}

static hhsm_error_t fault_store_remove(void *usr,const char *key,uint64_t expected_generation)
{
    FaultStore *store=(FaultStore *)usr;
    return store->base_ops.remove(store->base_usr,key,expected_generation);
}

static bool fault_store_init(FaultStore *store)
{
    store->base_usr=NULL;
    store->fail_load.store(0);
    store->fail_store.store(0);
    store->partial_store.store(0);
    store->inconsistent_load.store(0);
    store->load_calls.store(0);
    hhsm_memory_store_config_t config;
    hhsm_memory_store_config_init(&config);
    config.max_entries=16U;
    config.max_value_bytes=HHSM_MEMORY_STORE_MAX_VALUE_BYTES;
    if(hhsm_memory_store_create(&config,&store->base_ops,&store->base_usr)!=HHSM_OK)
    {
        store->base_usr=NULL;
        return false;
    }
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

static void fault_store_fill_soft_config(hhsm_soft_config_t *cfg,FaultStore *store)
{
    hhsm_soft_config_init(cfg);
    cfg->slot_count=1U;
    cfg->pin_hash_iterations=100U;
    const char pass[]="fault-pass";
    memcpy(cfg->persistence_passphrase,pass,sizeof(pass)-1U);
    cfg->persistence_passphrase_length=(uint32_t)(sizeof(pass)-1U);
    cfg->persistence_kdf_iterations=100U;
    hhsm_store_ops_t ops;
    hhsm_store_ops_init(&ops);
    ops.load=fault_store_load;
    ops.store=fault_store_store;
    ops.remove=fault_store_remove;
    cfg->store_ops=ops;
    cfg->store_usr=store;
    snprintf(cfg->persistence_key,sizeof(cfg->persistence_key),"fault-key");
}

static bool test_storage_partial_write_and_conflicts(void)
{
    FaultStore store;
    CHECK(fault_store_init(&store));
    hhsm_soft_config_t cfg;
    fault_store_fill_soft_config(&cfg,&store);

    /* 加载回调失败：provider创建失败并清理资源。 */
    {
        FaultStore bad;
        CHECK(fault_store_init(&bad));
        bad.fail_load.store(1);
        hhsm_soft_config_t bad_cfg;
        fault_store_fill_soft_config(&bad_cfg,&bad);
        Env env;
        CHECK(!env_create_soft(&env,&bad_cfg));
        CHECK(env.context==NULL);
        fault_store_destroy(&bad);
    }
    /* 加载两次generation不一致（并发外部修改）：CONFLICT失败关闭。 */
    {
        FaultStore bad;
        CHECK(fault_store_init(&bad));
        hhsm_soft_config_t temp_cfg;
        fault_store_fill_soft_config(&temp_cfg,&bad);
        Env seed_env;
        CHECK(env_create_soft(&seed_env,&temp_cfg));
        const uint8_t so_pin[]={'1','2','3','4'};
        CHECK(hhsm_token_init(seed_env.provider,0U,so_pin,sizeof(so_pin),"Seed")==HHSM_OK);
        CHECK(env_cleanup(&seed_env));
        bad.inconsistent_load.store(1);
        Env env;
        CHECK(!env_create_soft(&env,&temp_cfg));
        CHECK(env.context==NULL);
        fault_store_destroy(&bad);
    }

    Env env;
    hhsm_soft_config_t env_cfg=cfg;
    CHECK(init_token_and_session(&env,&env_cfg));
    hhsm_session_t *session=env.session;
    const hhsm_mechanism_t gcm_allowed[1]={HHSM_MECH_AES_GCM};
    const uint8_t key_material[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    hhsm_object_t *base_key=NULL;
    CHECK(import_secret(session,HHSM_MECH_AES_GCM,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,gcm_allowed,1U,"BaseKey",
            key_material,sizeof(key_material),0U,&base_key));
    hhsm_object_attributes_t base_attrs;
    CHECK(hhsm_object_get_attributes(base_key,&base_attrs)==HHSM_OK);

    /* 普通写失败回滚：对象不可见。 */
    hhsm_object_template_t data_tmpl;
    hhsm_object_template_init(&data_tmpl);
    data_tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(data_tmpl.label,sizeof(data_tmpl.label),"FailWriteData");
    const uint8_t data_material[]={'d','a','t','a'};
    data_tmpl.material=data_material;
    data_tmpl.material_length=sizeof(data_material);
    hhsm_object_template_t state_tmpl;
    hhsm_object_template_init(&state_tmpl);
    state_tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(state_tmpl.label,sizeof(state_tmpl.label),"StateAnchor");
    state_tmpl.material=data_material;
    state_tmpl.material_length=sizeof(data_material);
    hhsm_object_t *state_object=NULL;
    CHECK(hhsm_object_import(session,&state_tmpl,&state_object)==HHSM_OK);
    store.fail_store.store(1);
    hhsm_object_t *failed=NULL;
    CHECK(hhsm_object_import(session,&data_tmpl,&failed)==HHSM_ERR_STORAGE);
    CHECK(failed==NULL);
    store.fail_store.store(0);
    size_t count=0U;
    CHECK(hhsm_object_enumerate(session,HHSM_OBJECT_CLASS_DATA,NULL,&count)==HHSM_OK);
    CHECK(count==1U);

    /* 部分写：底层已写入但回调返回错误，当前provider回滚且后续写因CAS冲突失败。 */
    store.partial_store.store(1);
    CHECK(hhsm_object_import(session,&data_tmpl,&failed)==HHSM_ERR_STORAGE);
    CHECK(failed==NULL);
    store.partial_store.store(0);
    CHECK(hhsm_object_enumerate(session,HHSM_OBJECT_CLASS_DATA,NULL,&count)==HHSM_OK);
    CHECK(count==1U);
    hhsm_object_t *conflict_object=NULL;
    CHECK(hhsm_object_import(session,&data_tmpl,&conflict_object)==HHSM_ERR_CONFLICT);
    CHECK(conflict_object==NULL);
    CHECK(hhsm_object_enumerate(session,HHSM_OBJECT_CLASS_DATA,NULL,&count)==HHSM_OK);
    CHECK(count==1U);
    hhsm_object_attributes_t after;
    CHECK(hhsm_object_get_attributes(base_key,&after)==HHSM_OK);
    CHECK(after.generation==base_attrs.generation);

    /* 存储已与内核generation失步后，对象创建/销毁/状态推进均CAS冲突失败关闭。 */
    hhsm_atomic_state_t *state=NULL;
    CHECK(hhsm_atomic_state_open(base_key,&state)==HHSM_ERR_POLICY);
    CHECK(state==NULL);
    CHECK(hhsm_atomic_state_open(state_object,&state)==HHSM_OK);
    uint64_t new_gen=0U;
    const uint8_t value[]={1};
    CHECK(hhsm_atomic_state_compare_and_swap(state,0U,value,sizeof(value),&new_gen)==HHSM_ERR_CONFLICT);
    CHECK(hhsm_atomic_state_close(state)==HHSM_OK);
    CHECK(close_object(state_object));
    CHECK(close_object(base_key));
    CHECK(env_cleanup(&env));
    fault_store_destroy(&store);
    return true;
}

/* ------------------------------------------------------------------------- */
/* 分配失败注入：HKDF/AES-GCM/HPKE/包装/备份/有状态签名失败路径                  */
/* ------------------------------------------------------------------------- */

static size_t tracked_live_count(Tracker *tracker)
{
    std::lock_guard<std::recursive_mutex> guard(tracker->mutex);
    return tracker->live.size();
}

static bool test_oom_injection_flows(void)
{
    hhsm_soft_config_t cfg;
    hhsm_soft_config_init(&cfg);
    cfg.pin_hash_iterations=100U;
    cfg.slot_count=2U;
    Env env;
    CHECK(init_token_and_session(&env,&cfg));
    hhsm_session_t *session=env.session;
    bool saw_no_memory=false;

    const uint8_t aes_material[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    const hhsm_mechanism_t gcm_allowed[1]={HHSM_MECH_AES_GCM};
    hhsm_object_t *aes_key=NULL;
    CHECK(import_secret(session,HHSM_MECH_AES_GCM,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,gcm_allowed,1U,"OomAes",
            aes_material,sizeof(aes_material),0U,&aes_key));
    const hhsm_mechanism_t hkdf_allowed[1]={HHSM_MECH_HKDF};
    hhsm_object_t *hkdf_key=NULL;
    CHECK(import_secret(session,HHSM_MECH_HKDF,HHSM_OBJECT_USAGE_DERIVE,hkdf_allowed,1U,"OomHkdf",
            aes_material,sizeof(aes_material),0U,&hkdf_key));
    const hhsm_mechanism_t wrap_allowed[1]={HHSM_MECH_AES_KEY_WRAP};
    hhsm_object_t *wrap_key=NULL;
    CHECK(import_secret(session,HHSM_MECH_AES_GCM,
            HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP,wrap_allowed,1U,"OomWrap",
            aes_material,16U,0U,&wrap_key));
    hhsm_object_t *target=NULL;
    CHECK(import_secret(session,HHSM_MECH_AES_GCM,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,gcm_allowed,1U,"OomTarget",
            aes_material,sizeof(aes_material),HHSM_OBJECT_FLAG_EXTRACTABLE,&target));
    std::vector<uint8_t> wrapped_blob(4096U,0U);
    size_t wrapped_len=0U;
    hhsm_mechanism_params_t wrap_params;
    hhsm_mechanism_params_init(&wrap_params);
    wrap_params.mechanism=HHSM_MECH_AES_KEY_WRAP;
    CHECK(hhsm_object_wrap_key_ex(wrap_key,target,&wrap_params,wrapped_blob.data(),
            wrapped_blob.size(),&wrapped_len)==HHSM_OK);

    hhsm_mechanism_params_t hpke_gen;
    hhsm_mechanism_params_init(&hpke_gen);
    hpke_gen.mechanism=HHSM_MECH_HPKE;
    hpke_gen.curve=HHSM_CURVE_X25519;
    const hhsm_mechanism_t hpke_allowed[1]={HHSM_MECH_HPKE};
    hhsm_object_t *rpriv=NULL;
    CHECK(generate_key(session,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_HPKE,
            HHSM_OBJECT_USAGE_DECRYPT|HHSM_OBJECT_USAGE_DERIVE,hpke_allowed,1U,
            "OomHpkePriv",&hpke_gen,&rpriv));
    uint8_t pub_blob[256];
    size_t pub_len=0U;
    CHECK(hhsm_object_export_public_key(rpriv,pub_blob,sizeof(pub_blob),&pub_len)==HHSM_OK);
    hhsm_object_template_t pub_tmpl;
    hhsm_object_template_init(&pub_tmpl);
    pub_tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    pub_tmpl.algorithm=HHSM_MECH_HPKE;
    pub_tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_VERIFY;
    pub_tmpl.allowed_mechanisms[0]=HHSM_MECH_HPKE;
    pub_tmpl.allowed_mechanism_count=1U;
    snprintf(pub_tmpl.label,sizeof(pub_tmpl.label),"OomHpkePub");
    pub_tmpl.material=pub_blob;
    pub_tmpl.material_length=pub_len;
    hhsm_object_t *rpub=NULL;
    CHECK(hhsm_object_import(session,&pub_tmpl,&rpub)==HHSM_OK);
    hhsm_hpke_params_t hpke;
    hhsm_hpke_params_init(&hpke);
    hpke.mode=HHSM_HPKE_MODE_BASE;
    hpke.kem_id=HHSM_HPKE_KEM_X25519;
    hpke.kdf_id=HHSM_HPKE_KDF_SHA256;
    hpke.aead_id=HHSM_HPKE_AEAD_AES128_GCM;

    /* HKDF多段操作在任意分配点失败均无泄漏且输出清零（已关闭包装句柄在provider生命周期内保留）。 */
    for(size_t k=1U;k<=24U;k++)
    {
        size_t before=tracked_live_count(&env.tracker);
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_HKDF;
        params.kind=HHSM_OPERATION_KIND_DERIVE;
        params.hash=HHSM_HASH_SHA256;
        const uint8_t salt[8]={1,2,3,4,5,6,7,8};
        const uint8_t info[4]={9,8,7,6};
        params.salt=salt;
        params.salt_length=sizeof(salt);
        params.info=info;
        params.info_length=sizeof(info);
        params.output_length=32U;
        uint8_t output[64];
        memset(output,0xA5,sizeof(output));
        size_t output_length=0U;
        env.tracker.fail_at.store(env.tracker.allocation_calls.load()+k);
        hhsm_mechanism_operation_t *operation=NULL;
        hhsm_error_t err=hhsm_mechanism_operation_open(session,hkdf_key,&params,&operation);
        if(err==HHSM_OK)
        {
            err=hhsm_mechanism_operation_update(operation,info,sizeof(info),NULL,0U,NULL);
            if(err==HHSM_OK)
            {
                err=hhsm_mechanism_operation_final(operation,output,sizeof(output),&output_length);
                if(err!=HHSM_OK)
                {
                    CHECK(output_length==0U && all_zero(output,sizeof(output)));
                }
            }
            (void)hhsm_mechanism_operation_abort(operation);
        }
        else
        {
            CHECK(operation==NULL);
        }
        env.tracker.fail_at.store(0U);
        if(err==HHSM_ERR_NO_MEMORY)
        {
            saw_no_memory=true;
        }
        size_t after=tracked_live_count(&env.tracker);
        CHECK(after==(before+((operation!=NULL)?1U:0U)));
    }

    /* 一次性AES-GCM对象使用失败路径。 */
    for(size_t k=1U;k<=24U;k++)
    {
        size_t before=tracked_live_count(&env.tracker);
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_AES_GCM;
        params.kind=HHSM_OPERATION_KIND_ENCRYPT;
        const uint8_t nonce[12]={1,2,3,4,5,6,7,8,9,10,11,12};
        params.nonce=nonce;
        params.nonce_length=sizeof(nonce);
        hhsm_object_operation_request_t request;
        hhsm_object_operation_request_init(&request);
        request.kind=HHSM_OPERATION_KIND_ENCRYPT;
        request.mechanism=HHSM_MECH_AES_GCM;
        request.parameters=&params;
        const uint8_t plaintext[]="oom aes gcm payload";
        request.input=plaintext;
        request.input_length=sizeof(plaintext)-1U;
        uint8_t output[128];
        memset(output,0x5A,sizeof(output));
        size_t output_length=0U;
        request.output=output;
        request.output_capacity=sizeof(output);
        request.output_length=&output_length;
        env.tracker.fail_at.store(env.tracker.allocation_calls.load()+k);
        hhsm_error_t err=hhsm_object_use(aes_key,&request);
        env.tracker.fail_at.store(0U);
        if(err!=HHSM_OK)
        {
            CHECK(output_length==0U && all_zero(output,sizeof(output)));
        }
        if(err==HHSM_ERR_NO_MEMORY)
        {
            saw_no_memory=true;
        }
        CHECK(tracked_live_count(&env.tracker)==before);
    }

    /* 扩展包装/解包失败路径。 */
    for(size_t k=1U;k<=24U;k++)
    {
        size_t before=tracked_live_count(&env.tracker);
        std::vector<uint8_t> output(4096U,0x33U);
        size_t output_length=0U;
        env.tracker.fail_at.store(env.tracker.allocation_calls.load()+k);
        hhsm_error_t err=hhsm_object_wrap_key_ex(wrap_key,target,&wrap_params,
                output.data(),output.size(),&output_length);
        env.tracker.fail_at.store(0U);
        if(err!=HHSM_OK)
        {
            CHECK((err==HHSM_ERR_BUFFER_TOO_SMALL)||(output_length==0U && all_zero(output.data(),output.size())));
        }
        if(err==HHSM_ERR_NO_MEMORY)
        {
            saw_no_memory=true;
        }
        CHECK(tracked_live_count(&env.tracker)==before);
    }
    for(size_t k=1U;k<=24U;k++)
    {
        size_t before=tracked_live_count(&env.tracker);
        hhsm_object_template_t unwrap_tmpl;
        hhsm_object_template_init(&unwrap_tmpl);
        unwrap_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
        snprintf(unwrap_tmpl.label,sizeof(unwrap_tmpl.label),"OomUnwrapped");
        hhsm_object_t *unwrapped=NULL;
        env.tracker.fail_at.store(env.tracker.allocation_calls.load()+k);
        hhsm_error_t err=hhsm_object_unwrap_key_ex(wrap_key,&wrap_params,&unwrap_tmpl,
                wrapped_blob.data(),wrapped_len,&unwrapped);
        env.tracker.fail_at.store(0U);
        if(err==HHSM_OK)
        {
            CHECK(unwrapped!=NULL);
            CHECK(destroy_and_close(unwrapped));
        }
        else
        {
            CHECK(unwrapped==NULL);
        }
        if(err==HHSM_ERR_NO_MEMORY)
        {
            saw_no_memory=true;
        }
        CHECK(tracked_live_count(&env.tracker)==(before+((err==HHSM_OK)?1U:0U)));
    }

    /* HPKE setup/seal/open/export失败路径。 */
    for(size_t k=1U;k<=24U;k++)
    {
        size_t before=tracked_live_count(&env.tracker);
        uint8_t enc[HHPKE_MAX_KEM_ENC_LENGTH];
        memset(enc,0xA5,sizeof(enc));
        size_t enc_len=0U;
        hhsm_hpke_context_t *sender=NULL;
        env.tracker.fail_at.store(env.tracker.allocation_calls.load()+k);
        hhsm_error_t err=hhsm_hpke_sender_setup(session,rpub,NULL,&hpke,
                enc,sizeof(enc),&enc_len,&sender);
        env.tracker.fail_at.store(0U);
        if(err==HHSM_OK)
        {
            CHECK(sender!=NULL);
            CHECK(hhsm_hpke_close(sender)==HHSM_OK);
        }
        else
        {
            CHECK(sender==NULL && enc_len==0U && all_zero(enc,sizeof(enc)));
        }
        if(err==HHSM_ERR_NO_MEMORY)
        {
            saw_no_memory=true;
        }
        CHECK(tracked_live_count(&env.tracker)==(before+((err==HHSM_OK)?1U:0U)));
    }
    {
        uint8_t enc[HHPKE_MAX_KEM_ENC_LENGTH];
        size_t enc_len=0U;
        hhsm_hpke_context_t *sender=NULL;
        hhsm_hpke_context_t *receiver=NULL;
        CHECK(hhsm_hpke_sender_setup(session,rpub,NULL,&hpke,enc,sizeof(enc),&enc_len,&sender)==HHSM_OK);
        CHECK(hhsm_hpke_receiver_setup(session,rpriv,NULL,&hpke,enc,enc_len,&receiver)==HHSM_OK);
        const uint8_t plaintext[]="oom hpke";
        uint8_t ciphertext[64];
        size_t ciphertext_len=0U;
        CHECK(hhsm_hpke_seal(sender,NULL,0U,plaintext,sizeof(plaintext)-1U,ciphertext,
                sizeof(ciphertext),&ciphertext_len)==HHSM_OK);
        for(size_t k=1U;k<=24U;k++)
        {
            size_t before=tracked_live_count(&env.tracker);
            uint8_t out[64];
            memset(out,0xCC,sizeof(out));
            size_t out_len=0U;
            env.tracker.fail_at.store(env.tracker.allocation_calls.load()+k);
            hhsm_error_t err=hhsm_hpke_open(receiver,NULL,0U,ciphertext,ciphertext_len,out,sizeof(out),&out_len);
            env.tracker.fail_at.store(0U);
            if(err!=HHSM_OK)
            {
                CHECK(out_len==0U && all_zero(out,sizeof(out)));
            }
            if(err==HHSM_ERR_NO_MEMORY)
            {
                saw_no_memory=true;
            }
            CHECK(tracked_live_count(&env.tracker)==before);
        }
        for(size_t k=1U;k<=24U;k++)
        {
            size_t before=tracked_live_count(&env.tracker);
            uint8_t out[64];
            memset(out,0xD0,sizeof(out));
            size_t out_len=32U;
            const uint8_t exp_ctx[]={'e'};
            env.tracker.fail_at.store(env.tracker.allocation_calls.load()+k);
            hhsm_error_t err=hhsm_hpke_export(sender,exp_ctx,sizeof(exp_ctx),out,sizeof(out),&out_len);
            env.tracker.fail_at.store(0U);
            if(err!=HHSM_OK)
            {
                CHECK(out_len==0U && all_zero(out,sizeof(out)));
            }
            if(err==HHSM_ERR_NO_MEMORY)
            {
                saw_no_memory=true;
            }
            CHECK(tracked_live_count(&env.tracker)==before);
        }
        CHECK(hhsm_hpke_close(receiver)==HHSM_OK);
        CHECK(hhsm_hpke_close(sender)==HHSM_OK);
    }

    /* 备份导出失败路径。 */
    {
        const uint8_t backup_pass[]={'o','o','m','-','p','a','s','s'};
        hhsm_backup_params_t backup;
        hhsm_backup_params_init(&backup);
        backup.passphrase=backup_pass;
        backup.passphrase_length=sizeof(backup_pass);
        backup.kdf_iterations=100U;
        hhsm_session_open_params_t so_open;
        hhsm_session_open_params_init(&so_open);
        so_open.slot_id=0U;
        so_open.flags=HHSM_SESSION_FLAG_READ_WRITE;
        hhsm_session_t *so_session=NULL;
        CHECK(hhsm_session_open(env.provider,&so_open,&so_session)==HHSM_OK);
        const uint8_t so_pin[]={'S','O','P','I','N','1'};
        CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
        size_t required=0U;
        CHECK(hhsm_session_backup_export(so_session,0U,&backup,NULL,0U,&required)==HHSM_ERR_BUFFER_TOO_SMALL);
        for(size_t k=1U;k<=24U;k++)
        {
            size_t before=tracked_live_count(&env.tracker);
            std::vector<uint8_t> blob(required,0x55U);
            size_t out_len=0U;
            env.tracker.fail_at.store(env.tracker.allocation_calls.load()+k);
            hhsm_error_t err=hhsm_session_backup_export(so_session,0U,&backup,blob.data(),blob.size(),&out_len);
            env.tracker.fail_at.store(0U);
            if(err!=HHSM_OK)
            {
                CHECK(out_len==0U && all_zero(blob.data(),blob.size()));
            }
            if(err==HHSM_ERR_NO_MEMORY)
            {
                saw_no_memory=true;
            }
            CHECK(tracked_live_count(&env.tracker)==before);
        }
        CHECK(hhsm_session_close(so_session)==HHSM_OK);
    }

    /* 有状态LMS签名在分配失败下不输出签名、不推进状态且不泄漏。 */
    {
        hhsm_mechanism_params_t lms_params;
        hhsm_mechanism_params_init(&lms_params);
        lms_params.mechanism=HHSM_MECH_LMS;
        lms_params.lms_type=HLMS_LMS_TYPE_SHA256_M32_H5;
        lms_params.ots_type=HLMS_LMOTS_TYPE_SHA256_N32_W8;
        const hhsm_mechanism_t lms_allowed[1]={HHSM_MECH_LMS};
        for(size_t k=1U;k<=8U;k++)
        {
            size_t before=tracked_live_count(&env.tracker);
            hhsm_object_t *lms_key=NULL;
            env.tracker.fail_at.store(0U);
            hhsm_mechanism_params_t key_params=lms_params;
            uint8_t seed[48];
            memset(seed,(int)(k+1U),sizeof(seed));
            key_params.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
            key_params.seed=seed;
            key_params.seed_length=sizeof(seed);
            CHECK(generate_key(session,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_LMS,
                    HHSM_OBJECT_USAGE_SIGN,lms_allowed,1U,"OomLms",&key_params,&lms_key));
            hhsm_mechanism_params_t sign_params=lms_params;
            sign_params.kind=HHSM_OPERATION_KIND_SIGN;
            sign_params.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
            sign_params.randomizer=seed;
            sign_params.randomizer_length=32U;
            hhsm_object_operation_request_t request;
            hhsm_object_operation_request_init(&request);
            request.kind=HHSM_OPERATION_KIND_SIGN;
            request.mechanism=HHSM_MECH_LMS;
            request.parameters=&sign_params;
            const uint8_t message[]="oom stateful lms";
            request.input=message;
            request.input_length=sizeof(message)-1U;
            std::vector<uint8_t> signature(4096U,0xAAU);
            size_t signature_len=0U;
            request.output=signature.data();
            request.output_capacity=signature.size();
            request.output_length=&signature_len;
            env.tracker.fail_at.store(env.tracker.allocation_calls.load()+k);
            hhsm_error_t err=hhsm_object_stateful_sign(lms_key,&request);
            env.tracker.fail_at.store(0U);
            if(err!=HHSM_OK)
            {
                CHECK(signature_len==0U && all_zero(signature.data(),signature.size()));
                hhsm_stateful_signature_info_t info;
                hhsm_error_t info_err=hhsm_object_stateful_signature_info(lms_key,&info);
                if(info_err==HHSM_OK)
                {
                    CHECK((info.leaf_index==0U)||info.failed);
                }
            }
            if(err==HHSM_ERR_NO_MEMORY)
            {
                saw_no_memory=true;
            }
            CHECK(destroy_and_close(lms_key));
            CHECK(tracked_live_count(&env.tracker)==(before+1U));
        }
    }

    CHECK(saw_no_memory);
    CHECK(hhsm_object_close(target)==HHSM_OK);
    CHECK(hhsm_object_close(wrap_key)==HHSM_OK);
    CHECK(hhsm_object_close(hkdf_key)==HHSM_OK);
    CHECK(hhsm_object_close(aes_key)==HHSM_OK);
    CHECK(hhsm_object_close(rpub)==HHSM_OK);
    CHECK(hhsm_object_close(rpriv)==HHSM_OK);
    CHECK(env_cleanup(&env));
    return true;
}

static bool test_concurrent_object_use(void)
{
    Env env;
    CHECK(init_token_and_session(&env,NULL));
    hhsm_session_t *main_session=env.session;
    const uint8_t key_material[16]={9,8,7,6,5,4,3,2,1,0,1,2,3,4,5,6};
    const hhsm_mechanism_t gcm_allowed[1]={HHSM_MECH_AES_GCM};
    hhsm_object_t *main_key=NULL;
    CHECK(import_secret(main_session,HHSM_MECH_AES_GCM,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,gcm_allowed,1U,"ConcurrentAes",
            key_material,sizeof(key_material),0U,&main_key));
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(main_key,&attrs)==HHSM_OK);
    const int thread_count=4;
    const int rounds=8;
    std::atomic<int> failures(0);
    std::vector<std::thread> threads;
    for(int t=0;t<thread_count;t++)
    {
        threads.emplace_back([&,t]()
        {
            hhsm_session_open_params_t op;
            hhsm_session_open_params_init(&op);
            op.slot_id=0U;
            op.flags=HHSM_SESSION_FLAG_READ_WRITE;
            hhsm_session_t *session=NULL;
            if(hhsm_session_open(env.provider,&op,&session)!=HHSM_OK)
            {
                failures.fetch_add(1);
                return;
            }
            const uint8_t user_pin[]={'U','S','E','R','1'};
            if(hhsm_session_login(session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))!=HHSM_OK)
            {
                failures.fetch_add(1);
                hhsm_session_close(session);
                return;
            }
            hhsm_object_t *key=NULL;
            if(hhsm_object_open(session,attrs.object_id,&key)!=HHSM_OK)
            {
                failures.fetch_add(1);
                hhsm_session_close(session);
                return;
            }
            for(int round=0;round<rounds;round++)
            {
                hhsm_mechanism_params_t params;
                hhsm_mechanism_params_init(&params);
                params.mechanism=HHSM_MECH_AES_GCM;
                params.kind=HHSM_OPERATION_KIND_ENCRYPT;
                uint8_t nonce[12]={0};
                nonce[0]=(uint8_t)t;
                nonce[1]=(uint8_t)round;
                params.nonce=nonce;
                params.nonce_length=sizeof(nonce);
                uint8_t plaintext[32];
                memset(plaintext,(uint8_t)(t+round),sizeof(plaintext));
                uint8_t ciphertext[64];
                size_t ciphertext_len=0U;
                hhsm_object_operation_request_t request;
                hhsm_object_operation_request_init(&request);
                request.kind=HHSM_OPERATION_KIND_ENCRYPT;
                request.mechanism=HHSM_MECH_AES_GCM;
                request.parameters=&params;
                request.input=plaintext;
                request.input_length=sizeof(plaintext);
                request.output=ciphertext;
                request.output_capacity=sizeof(ciphertext);
                request.output_length=&ciphertext_len;
                if(hhsm_object_use(key,&request)!=HHSM_OK ||
                        ciphertext_len!=sizeof(plaintext)+16U)
                {
                    failures.fetch_add(1);
                }
            }
            hhsm_object_close(key);
            hhsm_session_close(session);
        });
    }
    for(size_t i=0U;i<threads.size();i++)
    {
        threads[i].join();
    }
    CHECK(failures.load()==0);
    CHECK(hhsm_object_close(main_key)==HHSM_OK);
    CHECK(env_cleanup(&env));
    return true;
}

int main(void)
{
    bool ok=true;
    ok=(test_expired_session_output_zero()&&ok);
    ok=(test_closed_session_operation_cleanup()&&ok);
    ok=(test_session_close_and_timeout_resource_cleanup()&&ok);
    ok=(test_mechanism_slots_and_unregister()&&ok);
    ok=(test_async_unregister_inflight()&&ok);
    ok=(test_storage_partial_write_and_conflicts()&&ok);
    ok=(test_oom_injection_flows()&&ok);
    ok=(test_concurrent_object_use()&&ok);
    printf("hhsm_fault_concurrency_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
