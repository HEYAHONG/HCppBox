/*
 * hbox 单元测试
 * HSM运行时/provider注册/错误矩阵/mock provider/权限/异步契约/回调配对。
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
            fprintf(stderr,"hhsm_api_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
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
    std::atomic<long> time_calls{0};
    std::atomic<long> sleep_calls{0};
    std::atomic<uint64_t> now_ms{0};
};

static thread_local int hhsm_test_lock_depth=0;

static void test_lock_callback(void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    if(hhsm_test_lock_depth!=0)
    {
        stats->nested_locks.fetch_add(1,std::memory_order_relaxed);
    }
    stats->mutex.lock();
    hhsm_test_lock_depth++;
    stats->locks.fetch_add(1,std::memory_order_relaxed);
}

static void test_unlock_callback(void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    if(hhsm_test_lock_depth!=1)
    {
        stats->nested_locks.fetch_add(1,std::memory_order_relaxed);
    }
    if(hhsm_test_lock_depth>0)
    {
        hhsm_test_lock_depth--;
    }
    stats->unlocks.fetch_add(1,std::memory_order_relaxed);
    stats->mutex.unlock();
}

static void test_check_not_locked(CallbackStats *stats)
{
    if(hhsm_test_lock_depth!=0)
    {
        stats->callbacks_under_lock.fetch_add(1,std::memory_order_relaxed);
    }
}

static void *test_alloc_callback(size_t size,void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    test_check_not_locked(stats);
    stats->allocs.fetch_add(1,std::memory_order_relaxed);
    return malloc((size==0U)?1U:size);
}

static void test_free_callback(void *ptr,void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    test_check_not_locked(stats);
    stats->frees.fetch_add(1,std::memory_order_relaxed);
    free(ptr);
}

static uint64_t test_time_callback(void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    test_check_not_locked(stats);
    stats->time_calls.fetch_add(1,std::memory_order_relaxed);
    return stats->now_ms.load(std::memory_order_relaxed);
}

static void test_sleep_callback(uint64_t ms,void *usr)
{
    CallbackStats *stats=(CallbackStats *)usr;
    test_check_not_locked(stats);
    stats->sleep_calls.fetch_add(1,std::memory_order_relaxed);
    stats->now_ms.fetch_add(ms,std::memory_order_relaxed);
}

struct AuditState
{
    CallbackStats *stats;
    std::atomic<hhsm_provider_t *> reenter_target{nullptr};
    std::atomic<int> reentry_count{0};
    std::atomic<int> reentry_failures{0};
    std::mutex mutex;
    std::vector<hhsm_audit_event_t> events;
};

static void test_audit_callback(void *usr,const hhsm_audit_event_t *event)
{
    AuditState *audit=(AuditState *)usr;
    test_check_not_locked(audit->stats);
    audit->stats->audits.fetch_add(1,std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> guard(audit->mutex);
        audit->events.push_back(*event);
    }
    hhsm_provider_t *target=audit->reenter_target.load(std::memory_order_relaxed);
    if((target!=nullptr) && (event->event==HHSM_AUDIT_EVENT_SESSION_OPEN)
            && (audit->reentry_count.fetch_add(1,std::memory_order_relaxed)==0))
    {
        hhsm_provider_info_t info;
        hhsm_error_t err=hhsm_provider_get_info(target,&info);
        if(err!=HHSM_OK)
        {
            audit->reentry_failures.fetch_add(1,std::memory_order_relaxed);
        }
    }
}

static bool test_basic_api_and_error_matrix()
{
    CallbackStats stats;
    AuditState audit;
    audit.stats=&stats;

    hhsm_runtime_config_t config;
    hhsm_runtime_config_init(&config);
    CHECK(config.struct_size==(uint32_t)sizeof(config));
    CHECK(config.lock==nullptr);
    config.lock_usr=&stats;
    config.lock=test_lock_callback;
    config.unlock=test_unlock_callback;
    config.time_usr=&stats;
    config.time_ms=test_time_callback;
    config.sleep_ms=test_sleep_callback;
    config.mem_usr=&stats;
    config.alloc=test_alloc_callback;
    config.free=test_free_callback;
    config.audit_usr=&audit;
    config.audit=test_audit_callback;

    CHECK(hhsm_context_create(NULL,NULL)==HHSM_ERR_INVALID_ARGUMENT);
    hhsm_context_t *bad_context=NULL;
    hhsm_runtime_config_t bad_config=config;
    bad_config.unlock=NULL;
    CHECK(hhsm_context_create(&bad_config,&bad_context)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(bad_context==NULL);
    bad_config=config;
    bad_config.alloc=NULL;
    CHECK(hhsm_context_create(&bad_config,&bad_context)==HHSM_ERR_INVALID_ARGUMENT);
    bad_config=config;
    bad_config.struct_size=4U;
    CHECK(hhsm_context_create(&bad_config,&bad_context)==HHSM_ERR_INVALID_ARGUMENT);

    hhsm_context_t *context=NULL;
    CHECK(hhsm_context_create(&config,&context)==HHSM_OK);
    CHECK(context!=NULL);
    CHECK(hhsm_context_get_provider_count(context)==0U);

    hhsm_provider_t *selected=NULL;
    CHECK(hhsm_context_get_selected_provider(context,&selected)==HHSM_ERR_NOT_FOUND);
    hhsm_provider_t *missing=NULL;
    CHECK(hhsm_context_find_provider(context,"missing",&missing)==HHSM_ERR_NOT_FOUND);

    hhsm_provider_ops_t ops;
    hhsm_provider_ops_init(&ops);
    CHECK(ops.abi_version==HHSM_PROVIDER_ABI_VERSION);
    CHECK(ops.struct_size==(uint32_t)sizeof(ops));

    hhsm_provider_t *minimal=NULL;
    CHECK(hhsm_context_register_provider(context,NULL,&ops,NULL,&minimal)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_context_register_provider(context,"minimal",NULL,NULL,&minimal)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_context_register_provider(context,"",&ops,NULL,&minimal)==HHSM_ERR_INVALID_ARGUMENT);
    char long_name[HHSM_PROVIDER_NAME_MAX+8];
    memset(long_name,'n',sizeof(long_name)-1);
    long_name[sizeof(long_name)-1]='\0';
    CHECK(hhsm_context_register_provider(context,long_name,&ops,NULL,&minimal)==HHSM_ERR_INVALID_ARGUMENT);
    hhsm_provider_ops_t bad_ops=ops;
    bad_ops.abi_version=HHSM_PROVIDER_ABI_VERSION+1U;
    CHECK(hhsm_context_register_provider(context,"minimal",&bad_ops,NULL,&minimal)==HHSM_ERR_NOT_SUPPORTED);
    bad_ops=ops;
    bad_ops.struct_size=4U;
    CHECK(hhsm_context_register_provider(context,"minimal",&bad_ops,NULL,&minimal)==HHSM_ERR_INVALID_ARGUMENT);

    CHECK(hhsm_context_register_provider(context,"minimal",&ops,(void *)0x1234,&minimal)==HHSM_OK);
    CHECK(minimal!=NULL);
    CHECK(hhsm_context_get_provider_count(context)==1U);
    CHECK(strcmp(hhsm_provider_get_name(minimal),"minimal")==0);
    hhsm_provider_t *duplicate=NULL;
    CHECK(hhsm_context_register_provider(context,"minimal",&ops,NULL,&duplicate)==HHSM_ERR_ALREADY_EXISTS);
    CHECK(duplicate==NULL);
    CHECK(hhsm_context_find_provider(context,"minimal",&duplicate)==HHSM_OK);
    CHECK(duplicate==minimal);
    CHECK(hhsm_context_select_provider(context,"minimal",&selected)==HHSM_OK);
    CHECK(selected==minimal);
    CHECK(hhsm_context_get_selected_provider(context,&selected)==HHSM_OK);
    CHECK(selected==minimal);
    CHECK(hhsm_context_select_provider(context,"missing",&selected)==HHSM_ERR_NOT_FOUND);

    hhsm_provider_info_t provider_info;
    CHECK(hhsm_provider_get_info(NULL,&provider_info)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_provider_get_info(minimal,NULL)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_provider_get_info(minimal,&provider_info)==HHSM_ERR_NOT_SUPPORTED);
    size_t slot_count=0U;
    CHECK(hhsm_provider_get_slot_list(minimal,NULL,&slot_count)==HHSM_ERR_NOT_SUPPORTED);
    hhsm_slot_info_t slot_info;
    CHECK(hhsm_slot_get_info(minimal,0,NULL)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_slot_get_info(minimal,0,&slot_info)==HHSM_ERR_NOT_SUPPORTED);
    hhsm_token_info_t token_info;
    CHECK(hhsm_token_get_info(minimal,0,&token_info)==HHSM_ERR_NOT_SUPPORTED);
    bool supported=true;
    CHECK(hhsm_provider_has_mechanism(minimal,HHSM_MECH_AES_GCM,&supported)==HHSM_ERR_NOT_SUPPORTED);
    hhsm_session_open_params_t open_params;
    hhsm_session_open_params_init(&open_params);
    hhsm_session_t *minimal_session=NULL;
    CHECK(hhsm_session_open(minimal,&open_params,&minimal_session)==HHSM_ERR_NOT_SUPPORTED);
    const uint8_t pin1234[]={'1','2','3','4'};
    CHECK(hhsm_token_init(minimal,0,pin1234,sizeof(pin1234),NULL)==HHSM_ERR_NOT_SUPPORTED);

    /* 注册失败注入的mock provider。 */
    hhsm_mock_config_t mock_config;
    hhsm_mock_config_init(&mock_config);
    mock_config.slot_count=1U;
    mock_config.max_sessions=2U;
    hhsm_provider_t *mock=NULL;
    CHECK(hhsm_mock_provider_create(context,&mock_config,&mock)==HHSM_OK);
    CHECK(mock!=NULL);
    CHECK(hhsm_context_get_provider_count(context)==2U);
    CHECK(strcmp(hhsm_provider_get_name(mock),"mock")==0);
    CHECK(hhsm_provider_get_info(mock,&provider_info)==HHSM_OK);
    CHECK(provider_info.struct_size==(uint32_t)sizeof(provider_info));
    CHECK(provider_info.abi_version==HHSM_PROVIDER_ABI_VERSION);
    CHECK(strcmp(provider_info.name,"mock")==0);
    CHECK((provider_info.capabilities&HHSM_CAP_TOKEN_INIT)!=0U);
    CHECK((provider_info.capabilities&HHSM_CAP_ASYNC)==0U);
    CHECK(provider_info.slot_count==1U);

    slot_count=0U;
    CHECK(hhsm_provider_get_slot_list(mock,NULL,&slot_count)==HHSM_OK);
    CHECK(slot_count==1U);
    hhsm_slot_id_t slots[2]={0U,0U};
    slot_count=0U;
    CHECK(hhsm_provider_get_slot_list(mock,slots,&slot_count)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(slot_count==1U);
    slot_count=2U;
    CHECK(hhsm_provider_get_slot_list(mock,slots,&slot_count)==HHSM_OK);
    CHECK((slot_count==1U) && (slots[0]==0U));
    CHECK(hhsm_slot_get_info(mock,0U,&slot_info)==HHSM_OK);
    CHECK((slot_info.slot_id==0U) && ((slot_info.flags&HHSM_SLOT_FLAG_TOKEN_PRESENT)!=0U));
    CHECK(hhsm_slot_get_info(mock,1U,&slot_info)==HHSM_ERR_SLOT_NOT_FOUND);
    CHECK(hhsm_token_get_info(mock,0U,&token_info)==HHSM_OK);
    CHECK((token_info.flags&HHSM_TOKEN_FLAG_INITIALIZED)!=0U);
    CHECK((token_info.flags&HHSM_TOKEN_FLAG_USER_PIN_INITIALIZED)!=0U);
    CHECK(strcmp(token_info.label,"Mock HSM")==0);
    CHECK(hhsm_token_get_info(mock,1U,&token_info)==HHSM_ERR_SLOT_NOT_FOUND);
    supported=true;
    CHECK(hhsm_provider_has_mechanism(mock,HHSM_MECH_AES_GCM,&supported)==HHSM_OK);
    CHECK(supported);
    CHECK(hhsm_provider_has_mechanism(mock,HHSM_MECH_AES_GCM,NULL)==HHSM_ERR_INVALID_ARGUMENT);

    hhsm_session_open_params_init(&open_params);
    open_params.struct_size=4U;
    hhsm_session_t *session=NULL;
    CHECK(hhsm_session_open(mock,&open_params,&session)==HHSM_ERR_INVALID_ARGUMENT);
    hhsm_session_open_params_init(&open_params);
    open_params.flags=0x10U;
    CHECK(hhsm_session_open(mock,&open_params,&session)==HHSM_ERR_INVALID_ARGUMENT);
    hhsm_session_open_params_init(&open_params);
    open_params.slot_id=7U;
    CHECK(hhsm_session_open(mock,&open_params,&session)==HHSM_ERR_SLOT_NOT_FOUND);
    hhsm_session_open_params_init(&open_params);
    open_params.slot_id=0U;
    open_params.flags=HHSM_SESSION_FLAG_READ_WRITE;
    CHECK(hhsm_session_open(mock,&open_params,&session)==HHSM_OK);
    CHECK(session!=NULL);
    hhsm_session_info_t session_info;
    CHECK(hhsm_session_get_info(session,&session_info)==HHSM_OK);
    CHECK(session_info.session_id!=0U);
    CHECK(session_info.state==HHSM_SESSION_STATE_OPEN);
    CHECK(session_info.role==HHSM_ROLE_PUBLIC);
    CHECK((session_info.flags&HHSM_SESSION_FLAG_READ_WRITE)!=0U);
    const uint8_t pin_wrong[]={'9','9','9','9'};
    CHECK(hhsm_session_login(session,HHSM_ROLE_PUBLIC,pin1234,sizeof(pin1234))==HHSM_ERR_ROLE_INVALID);
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,NULL,0U)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,pin1234,0U)==HHSM_ERR_PIN_INVALID);
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,pin_wrong,sizeof(pin_wrong))==HHSM_ERR_PIN_INCORRECT);
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,pin1234,sizeof(pin1234))==HHSM_OK);
    CHECK(hhsm_session_login(session,HHSM_ROLE_SO,pin1234,sizeof(pin1234))==HHSM_ERR_ALREADY_LOGGED_IN);
    CHECK(hhsm_session_get_info(session,&session_info)==HHSM_OK);
    CHECK((session_info.state==HHSM_SESSION_STATE_LOGGED_IN) && (session_info.role==HHSM_ROLE_USER));
    CHECK(hhsm_session_logout(session)==HHSM_OK);
    CHECK(hhsm_session_logout(session)==HHSM_ERR_NOT_LOGGED_IN);
    CHECK(hhsm_session_get_info(session,&session_info)==HHSM_OK);
    CHECK(session_info.state==HHSM_SESSION_STATE_OPEN);

    /* 未关闭会话时禁止注销provider。 */
    CHECK(hhsm_context_unregister_provider(context,mock)==HHSM_ERR_BUSY);
    CHECK(hhsm_session_close(session)==HHSM_OK);
    CHECK(hhsm_session_close(session)==HHSM_ERR_SESSION_CLOSED);
    CHECK(hhsm_session_get_info(session,&session_info)==HHSM_ERR_SESSION_CLOSED);
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,pin1234,sizeof(pin1234))==HHSM_ERR_SESSION_CLOSED);

    /* 未支持异步操作必须返回NOT_SUPPORTED。 */
    hhsm_operation_request_t request;
    hhsm_operation_request_init(&request);
    hhsm_operation_t *operation=NULL;
    CHECK(hhsm_operation_submit(mock,&request,&operation)==HHSM_ERR_INVALID_ARGUMENT);
    request.kind=HHSM_OPERATION_KIND_CUSTOM;
    request.timeout_ms=10U;
    CHECK(hhsm_operation_submit(mock,&request,&operation)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(operation==NULL);
    hhsm_operation_status_t operation_status;
    CHECK(hhsm_operation_poll(NULL,&operation_status)==HHSM_ERR_INVALID_ARGUMENT);

    CHECK(hhsm_operation_release(NULL)==HHSM_ERR_INVALID_ARGUMENT);

    CHECK(hhsm_context_unregister_provider(context,NULL)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_context_unregister_provider(context,minimal)==HHSM_OK);
    CHECK(hhsm_context_unregister_provider(context,mock)==HHSM_OK);
    CHECK(hhsm_context_get_provider_count(context)==0U);
    hhsm_context_destroy(context);

    CHECK(stats.locks.load()==stats.unlocks.load());
    CHECK(stats.nested_locks.load()==0);
    CHECK(stats.callbacks_under_lock.load()==0);
    CHECK(stats.allocs.load()==stats.frees.load());
    CHECK(stats.audits.load()>0);
    CHECK(audit.reentry_failures.load()==0);

    /* 错误字符串不返回NULL。 */
    CHECK(hhsm_error_string(HHSM_OK)!=NULL);
    CHECK(hhsm_error_string((hhsm_error_t)9999)!=NULL);

    /* 可观察缓冲零化。 */
    uint8_t secret[32];
    memset(secret,0xA5,sizeof(secret));
    hhsm_secure_zero(secret,sizeof(secret));
    for(size_t i=0;i<sizeof(secret);i++)
    {
        CHECK(secret[i]==0U);
    }
    hhsm_secure_zero(NULL,0U);
    return true;
}

static bool test_mock_permissions_and_roles()
{
    CallbackStats stats;
    hhsm_runtime_config_t config;
    hhsm_runtime_config_init(&config);
    config.lock_usr=&stats;
    config.lock=test_lock_callback;
    config.unlock=test_unlock_callback;
    config.time_usr=&stats;
    config.time_ms=test_time_callback;
    config.mem_usr=&stats;
    config.alloc=test_alloc_callback;
    config.free=test_free_callback;

    hhsm_context_t *context=NULL;
    CHECK(hhsm_context_create(&config,&context)==HHSM_OK);
    hhsm_mock_config_t mock_config;
    hhsm_mock_config_init(&mock_config);
    mock_config.slot_count=2U;
    mock_config.max_sessions=4U;
    hhsm_provider_t *mock=NULL;
    CHECK(hhsm_mock_provider_create(context,&mock_config,&mock)==HHSM_OK);

    CHECK(hhsm_role_permissions(HHSM_ROLE_PUBLIC)==(HHSM_PERM_TOKEN_INFO|HHSM_PERM_SESSION_OPEN));
    CHECK((hhsm_role_permissions(HHSM_ROLE_USER)&HHSM_PERM_USER_PIN_CHANGE)!=0U);
    CHECK((hhsm_role_permissions(HHSM_ROLE_USER)&HHSM_PERM_TOKEN_UNINIT)==0U);
    CHECK((hhsm_role_permissions(HHSM_ROLE_SO)&HHSM_PERM_TOKEN_UNINIT)!=0U);
    CHECK((hhsm_role_permissions(HHSM_ROLE_SO)&HHSM_PERM_BACKUP)!=0U);
    CHECK((hhsm_role_permissions(HHSM_ROLE_USER)&HHSM_PERM_BACKUP)==0U);
    CHECK((hhsm_role_permissions(HHSM_ROLE_PUBLIC)&HHSM_PERM_BACKUP)==0U);
    CHECK(hhsm_role_permissions((hhsm_role_t)99)==HHSM_PERM_NONE);

    const uint8_t pin[]={'1','2','3','4'};
    hhsm_session_open_params_t params;
    hhsm_session_open_params_init(&params);
    params.slot_id=0U;
    params.flags=0U;
    hhsm_session_t *ro_session=NULL;
    CHECK(hhsm_session_open(mock,&params,&ro_session)==HHSM_OK);
    CHECK(hhsm_session_login(ro_session,HHSM_ROLE_SO,pin,sizeof(pin))==HHSM_OK);
    CHECK(hhsm_session_check_permission(ro_session,HHSM_PERM_TOKEN_UNINIT)==HHSM_ERR_READ_ONLY);
    bool allowed=true;
    CHECK(hhsm_session_has_permission(ro_session,HHSM_PERM_TOKEN_UNINIT,&allowed)==HHSM_OK);
    CHECK(!allowed);
    CHECK(hhsm_session_has_permission(ro_session,HHSM_PERM_TOKEN_INFO,&allowed)==HHSM_OK);
    CHECK(allowed);
    /* 只读会话下SO的管理权限应被读写标志拒绝。 */
    CHECK(hhsm_user_pin_unblock(ro_session)==HHSM_ERR_READ_ONLY);

    params.flags=HHSM_SESSION_FLAG_READ_WRITE;
    hhsm_session_t *rw_so=NULL;
    CHECK(hhsm_session_open(mock,&params,&rw_so)==HHSM_OK);
    CHECK(hhsm_session_login(rw_so,HHSM_ROLE_SO,pin,sizeof(pin))==HHSM_OK);
    CHECK(hhsm_session_check_permission(rw_so,HHSM_PERM_TOKEN_UNINIT)==HHSM_OK);
    CHECK(hhsm_session_check_permission(rw_so,HHSM_PERM_USER_PIN_SET)==HHSM_OK);
    CHECK(hhsm_session_check_permission(rw_so,HHSM_PERM_USER_PIN_CHANGE)==HHSM_ERR_ACCESS_DENIED);
    CHECK(hhsm_user_pin_change(rw_so,pin,sizeof(pin),pin,sizeof(pin))==HHSM_ERR_ACCESS_DENIED);
    const uint8_t user_pin_new[]={'5','6','7','8'};
    CHECK(hhsm_user_pin_set(rw_so,user_pin_new,sizeof(user_pin_new))==HHSM_OK);

    hhsm_session_t *rw_user=NULL;
    CHECK(hhsm_session_open(mock,&params,&rw_user)==HHSM_OK);
    CHECK(hhsm_session_login(rw_user,HHSM_ROLE_USER,pin,sizeof(pin))==HHSM_ERR_PIN_INCORRECT);
    CHECK(hhsm_session_login(rw_user,HHSM_ROLE_USER,user_pin_new,sizeof(user_pin_new))==HHSM_OK);
    CHECK(hhsm_session_check_permission(rw_user,HHSM_PERM_USER_PIN_CHANGE)==HHSM_OK);
    CHECK(hhsm_session_check_permission(rw_user,HHSM_PERM_USER_PIN_SET)==HHSM_ERR_ACCESS_DENIED);
    CHECK(hhsm_session_check_permission(rw_user,HHSM_PERM_OBJECT_WRITE)==HHSM_OK);
    CHECK(hhsm_session_has_permission(rw_user,HHSM_PERM_TOKEN_UNINIT,&allowed)==HHSM_OK);
    CHECK(!allowed);

    /* 多令牌/多槽位权限隔离。 */
    params.slot_id=1U;
    hhsm_session_t *slot1_session=NULL;
    CHECK(hhsm_session_open(mock,&params,&slot1_session)==HHSM_OK);
    hhsm_session_info_t info;
    CHECK(hhsm_session_get_info(slot1_session,&info)==HHSM_OK);
    CHECK((info.slot_id==1U) && (info.token_id==2U));
    CHECK(hhsm_session_check_permission(slot1_session,HHSM_PERM_TOKEN_UNINIT)==HHSM_ERR_ACCESS_DENIED);
    CHECK(hhsm_session_login(slot1_session,HHSM_ROLE_SO,user_pin_new,sizeof(user_pin_new))==HHSM_OK);
    CHECK(hhsm_session_check_permission(slot1_session,HHSM_PERM_TOKEN_UNINIT)==HHSM_OK);

    CHECK(hhsm_session_close(ro_session)==HHSM_OK);
    CHECK(hhsm_session_close(rw_so)==HHSM_OK);
    CHECK(hhsm_session_close(rw_user)==HHSM_OK);
    CHECK(hhsm_session_close(slot1_session)==HHSM_OK);
    CHECK(hhsm_context_unregister_provider(context,mock)==HHSM_OK);
    hhsm_context_destroy(context);
    CHECK(stats.locks.load()==stats.unlocks.load());
    CHECK(stats.nested_locks.load()==0);
    CHECK(stats.callbacks_under_lock.load()==0);
    return true;
}

static bool test_mock_failure_injection()
{
    CallbackStats stats;
    hhsm_runtime_config_t config;
    hhsm_runtime_config_init(&config);
    config.lock_usr=&stats;
    config.lock=test_lock_callback;
    config.unlock=test_unlock_callback;
    config.time_usr=&stats;
    config.time_ms=test_time_callback;
    config.mem_usr=&stats;
    config.alloc=test_alloc_callback;
    config.free=test_free_callback;

    hhsm_context_t *context=NULL;
    CHECK(hhsm_context_create(&config,&context)==HHSM_OK);
    hhsm_mock_config_t mock_config;
    hhsm_mock_config_init(&mock_config);
    mock_config.fail_mask=HHSM_MOCK_FAIL_GET_INFO|HHSM_MOCK_FAIL_OPEN_SESSION|HHSM_MOCK_FAIL_LOGIN;
    hhsm_provider_t *failing=NULL;
    CHECK(hhsm_mock_provider_create(context,&mock_config,&failing)==HHSM_OK);
    hhsm_provider_info_t info;
    CHECK(hhsm_provider_get_info(failing,&info)==HHSM_ERR_PROVIDER_FAILURE);
    hhsm_session_open_params_t params;
    hhsm_session_open_params_init(&params);
    hhsm_session_t *session=NULL;
    CHECK(hhsm_session_open(failing,&params,&session)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(session==NULL);

    mock_config.fail_mask=0U;
    CHECK(hhsm_context_unregister_provider(context,failing)==HHSM_OK);
    hhsm_provider_t *mock=NULL;
    CHECK(hhsm_mock_provider_create(context,&mock_config,&mock)==HHSM_OK);
    CHECK(hhsm_session_open(mock,&params,&session)==HHSM_OK);
    const uint8_t pin[]={'1','2','3','4'};
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,pin,sizeof(pin))==HHSM_OK);
    CHECK(hhsm_session_close(session)==HHSM_OK);

    mock_config.fail_mask=HHSM_MOCK_FAIL_LOGIN;
    hhsm_provider_t *login_fail=NULL;
    hhsm_context_t *context2=NULL;
    CHECK(hhsm_context_create(&config,&context2)==HHSM_OK);
    CHECK(hhsm_mock_provider_create(context2,&mock_config,&login_fail)==HHSM_OK);
    hhsm_session_t *session2=NULL;
    CHECK(hhsm_session_open(login_fail,&params,&session2)==HHSM_OK);
    CHECK(hhsm_session_login(session2,HHSM_ROLE_USER,pin,sizeof(pin))==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(hhsm_session_close(session2)==HHSM_OK);

    CHECK(hhsm_context_unregister_provider(context,mock)==HHSM_OK);
    hhsm_context_destroy(context2);
    hhsm_context_destroy(context);
    CHECK(stats.locks.load()==stats.unlocks.load());
    CHECK(stats.nested_locks.load()==0);
    CHECK(stats.callbacks_under_lock.load()==0);
    return true;
}

static bool test_mock_async_and_reentry()
{
    CallbackStats stats;
    AuditState audit;
    audit.stats=&stats;
    hhsm_runtime_config_t config;
    hhsm_runtime_config_init(&config);
    config.lock_usr=&stats;
    config.lock=test_lock_callback;
    config.unlock=test_unlock_callback;
    config.time_usr=&stats;
    config.time_ms=test_time_callback;
    config.sleep_ms=test_sleep_callback;
    config.mem_usr=&stats;
    config.alloc=test_alloc_callback;
    config.free=test_free_callback;
    config.audit_usr=&audit;
    config.audit=test_audit_callback;

    hhsm_context_t *context=NULL;
    CHECK(hhsm_context_create(&config,&context)==HHSM_OK);
    hhsm_mock_config_t mock_config;
    hhsm_mock_config_init(&mock_config);
    mock_config.enable_async=true;
    mock_config.async_delay_ms=50U;
    mock_config.async_cancel_supported=true;
    hhsm_provider_t *mock=NULL;
    CHECK(hhsm_mock_provider_create(context,&mock_config,&mock)==HHSM_OK);
    audit.reenter_target.store(mock);

    hhsm_provider_info_t provider_info;
    CHECK(hhsm_provider_get_info(mock,&provider_info)==HHSM_OK);
    CHECK((provider_info.capabilities&HHSM_CAP_ASYNC)!=0U);
    bool supported=true;
    CHECK(hhsm_provider_has_mechanism(mock,HHSM_MECH_RSA_PSS,&supported)==HHSM_OK);
    CHECK(supported);

    /* 触发审计回调重入provider查询，必须无死锁且无失败。 */
    hhsm_session_open_params_t params;
    hhsm_session_open_params_init(&params);
    hhsm_session_t *session=NULL;
    CHECK(hhsm_session_open(mock,&params,&session)==HHSM_OK);
    CHECK(audit.reentry_count.load()==1);
    CHECK(audit.reentry_failures.load()==0);
    const uint8_t pin[]={'1','2','3','4'};
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,pin,sizeof(pin))==HHSM_OK);
    CHECK(hhsm_session_close(session)==HHSM_OK);

    hhsm_operation_request_t request;
    hhsm_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_CUSTOM;
    request.timeout_ms=0U;
    hhsm_operation_t *operation=NULL;
    CHECK(hhsm_operation_submit(mock,&request,&operation)==HHSM_OK);
    CHECK(operation!=NULL);
    hhsm_operation_status_t status;
    CHECK(hhsm_operation_poll(operation,&status)==HHSM_OK);
    CHECK(status.state==HHSM_OPERATION_PENDING);
    CHECK(hhsm_operation_release(NULL)==HHSM_ERR_INVALID_ARGUMENT);
    stats.now_ms.fetch_add(100U);
    CHECK(hhsm_operation_poll(operation,&status)==HHSM_OK);
    CHECK(status.state==HHSM_OPERATION_COMPLETED);
    CHECK(status.result==HHSM_OK);
    CHECK(hhsm_operation_release(operation)==HHSM_OK);

    /* 运行时操作超时：请求超时先于mock完成时间。 */
    stats.now_ms.store(1000U);
    hhsm_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_CUSTOM;
    request.timeout_ms=20U;
    operation=NULL;
    CHECK(hhsm_operation_submit(mock,&request,&operation)==HHSM_OK);
    stats.now_ms.fetch_add(30U);
    CHECK(hhsm_operation_poll(operation,&status)==HHSM_OK);
    CHECK(status.state==HHSM_OPERATION_TIMED_OUT);
    CHECK(status.result==HHSM_ERR_OPERATION_TIMEOUT);
    CHECK(hhsm_operation_cancel(operation)==HHSM_ERR_OPERATION_TIMEOUT);
    CHECK(hhsm_operation_release(operation)==HHSM_OK);

    /* 取消。 */
    stats.now_ms.store(2000U);
    hhsm_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_CUSTOM;
    request.timeout_ms=0U;
    operation=NULL;
    CHECK(hhsm_operation_submit(mock,&request,&operation)==HHSM_OK);
    CHECK(hhsm_operation_cancel(operation)==HHSM_OK);
    CHECK(hhsm_operation_poll(operation,&status)==HHSM_OK);
    CHECK(status.state==HHSM_OPERATION_CANCELLED);
    CHECK(status.result==HHSM_ERR_OPERATION_CANCELLED);
    CHECK(hhsm_operation_cancel(operation)==HHSM_ERR_INVALID_STATE);
    CHECK(hhsm_operation_release(operation)==HHSM_OK);

    /* wait: 注入sleep推进时间后完成。 */
    stats.now_ms.store(3000U);
    hhsm_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_CUSTOM;
    request.timeout_ms=0U;
    operation=NULL;
    CHECK(hhsm_operation_submit(mock,&request,&operation)==HHSM_OK);
    CHECK(hhsm_operation_wait(operation,200U,&status)==HHSM_OK);
    CHECK(status.state==HHSM_OPERATION_COMPLETED);
    CHECK(hhsm_operation_release(operation)==HHSM_OK);
    CHECK(stats.sleep_calls.load()>0);

    /* wait: 外部等待超时返回OPERATION_TIMEOUT。 */
    stats.now_ms.store(4000U);
    mock_config.async_delay_ms=500U;
    hhsm_provider_t *slow_mock=NULL;
    hhsm_context_t *context2=NULL;
    CHECK(hhsm_context_create(&config,&context2)==HHSM_OK);
    CHECK(hhsm_mock_provider_create(context2,&mock_config,&slow_mock)==HHSM_OK);
    hhsm_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_CUSTOM;
    request.timeout_ms=0U;
    operation=NULL;
    CHECK(hhsm_operation_submit(slow_mock,&request,&operation)==HHSM_OK);
    CHECK(hhsm_operation_wait(operation,30U,&status)==HHSM_ERR_OPERATION_TIMEOUT);
    CHECK(status.state==HHSM_OPERATION_PENDING);
    CHECK(hhsm_operation_release(operation)==HHSM_OK);
    hhsm_context_destroy(context2);

    /* 结果失败与取消不支持路径。 */
    stats.now_ms.store(5000U);
    mock_config.async_delay_ms=0U;
    mock_config.async_result=HHSM_ERR_INTERNAL;
    mock_config.async_cancel_supported=false;
    hhsm_context_t *context3=NULL;
    hhsm_provider_t *fail_mock=NULL;
    CHECK(hhsm_context_create(&config,&context3)==HHSM_OK);
    CHECK(hhsm_mock_provider_create(context3,&mock_config,&fail_mock)==HHSM_OK);
    hhsm_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_CUSTOM;
    request.timeout_ms=0U;
    operation=NULL;
    CHECK(hhsm_operation_submit(fail_mock,&request,&operation)==HHSM_OK);
    CHECK(hhsm_operation_poll(operation,&status)==HHSM_OK);
    CHECK(status.state==HHSM_OPERATION_FAILED);
    CHECK(status.result==HHSM_ERR_INTERNAL);
    CHECK(hhsm_operation_release(operation)==HHSM_OK);

    hhsm_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_CUSTOM;
    request.timeout_ms=0U;
    operation=NULL;
    CHECK(hhsm_operation_submit(fail_mock,&request,&operation)==HHSM_OK);
    CHECK(hhsm_operation_cancel(operation)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(hhsm_operation_release(operation)==HHSM_OK);
    hhsm_context_destroy(context3);

    /* 故障注入：提交/poll/release错误传播。 */
    stats.now_ms.store(6000U);
    mock_config.async_cancel_supported=true;
    mock_config.async_result=HHSM_OK;
    mock_config.fail_mask=HHSM_MOCK_FAIL_ASYNC_SUBMIT;
    hhsm_context_t *context4=NULL;
    hhsm_provider_t *fail_submit=NULL;
    CHECK(hhsm_context_create(&config,&context4)==HHSM_OK);
    CHECK(hhsm_mock_provider_create(context4,&mock_config,&fail_submit)==HHSM_OK);
    hhsm_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_CUSTOM;
    request.timeout_ms=0U;
    operation=NULL;
    CHECK(hhsm_operation_submit(fail_submit,&request,&operation)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(operation==NULL);
    hhsm_context_destroy(context4);

    mock_config.fail_mask=HHSM_MOCK_FAIL_ASYNC_POLL|HHSM_MOCK_FAIL_ASYNC_RELEASE;
    hhsm_context_t *context5=NULL;
    hhsm_provider_t *fail_async=NULL;
    CHECK(hhsm_context_create(&config,&context5)==HHSM_OK);
    CHECK(hhsm_mock_provider_create(context5,&mock_config,&fail_async)==HHSM_OK);
    hhsm_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_CUSTOM;
    request.timeout_ms=0U;
    operation=NULL;
    CHECK(hhsm_operation_submit(fail_async,&request,&operation)==HHSM_OK);
    CHECK(hhsm_operation_poll(operation,&status)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(hhsm_operation_release(operation)==HHSM_ERR_PROVIDER_FAILURE);
    hhsm_context_destroy(context5);

    CHECK(hhsm_context_unregister_provider(context,mock)==HHSM_OK);
    hhsm_context_destroy(context);

    CHECK(stats.locks.load()==stats.unlocks.load());
    CHECK(stats.nested_locks.load()==0);
    CHECK(stats.callbacks_under_lock.load()==0);
    CHECK(stats.allocs.load()==stats.frees.load());
    CHECK(audit.reentry_failures.load()==0);
    return true;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(test_basic_api_and_error_matrix()&&ok);
    ok=(test_mock_permissions_and_roles()&&ok);
    ok=(test_mock_failure_injection()&&ok);
    ok=(test_mock_async_and_reentry()&&ok);
    printf("hhsm_api_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
