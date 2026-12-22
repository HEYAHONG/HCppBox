/***************************************************************
 * Name:      hhsm_runtime.c
 * Purpose:   实现hhsm运行时、provider管理与会话公共接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_internal.h"

struct hhsm_context
{
    uint32_t magic;
    hhsm_services_t services;
    hhsm_provider_t *providers;
    hhsm_provider_t *selected;
};

struct hhsm_provider
{
    uint32_t magic;
    hhsm_context_t *context;
    hhsm_provider_ops_t ops;
    void *usr;
    char name[HHSM_PROVIDER_NAME_MAX];
    hhsm_provider_t *next;
    hhsm_session_t *sessions;
    uint32_t refcount;
    bool registered;
    bool removing;
    struct hhsm_object *object_handles;
    struct hhsm_atomic_state *state_handles;
    struct hhsm_mechanism_operation *mechanism_handles;
    struct hhsm_hpke_context *hpke_handles;
};

struct hhsm_session
{
    uint32_t magic;
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    void *session_usr;
    hhsm_session_id_t session_id;
    hhsm_slot_id_t slot_id;
    hhsm_token_id_t token_id;
    hhsm_session_state_t state;
    hhsm_role_t role;
    uint32_t flags;
    bool closed;
    bool closing;
    struct hhsm_session *next;
};

struct hhsm_object
{
    uint32_t magic;
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    hhsm_session_t *session;
    void *backend_session;
    hhsm_session_id_t session_id;
    hhsm_slot_id_t slot_id;
    hhsm_object_id_t object_id;
    uint64_t backend_handle;
    bool closed;
    bool destroyed;
    uint8_t cleanup_reason;
    struct hhsm_object *next;
};

struct hhsm_mechanism_operation
{
    uint32_t magic;
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    hhsm_session_t *session;
    void *backend_session;
    hhsm_session_id_t session_id;
    hhsm_mechanism_t mechanism;
    hhsm_operation_kind_t kind;
    void *backend_operation;
    bool closed;
    bool finished;
    uint8_t cleanup_reason;
    struct hhsm_mechanism_operation *next;
};

#define HHSM_HPKE_CONTEXT_MAGIC (0x48485348UL) /* "HHSH" */
struct hhsm_hpke_context
{
    uint32_t magic;
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    hhsm_session_t *session;
    void *backend_session;
    hhsm_session_id_t session_id;
    void *backend_context;
    bool sender;
    bool closed;
    uint8_t cleanup_reason;
    struct hhsm_hpke_context *next;
};

struct hhsm_atomic_state
{
    uint32_t magic;
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    hhsm_session_t *session;
    void *backend_session;
    hhsm_session_id_t session_id;
    hhsm_object_id_t object_id;
    hhsm_object_class_t object_class;
    uint64_t backend_handle;
    bool closed;
    uint8_t cleanup_reason;
    struct hhsm_atomic_state *next;
};

#define HHSM_WRAPPER_CLEANUP_NONE    (0U)
#define HHSM_WRAPPER_CLEANUP_CLOSED  (1U)
#define HHSM_WRAPPER_CLEANUP_EXPIRED (2U)

static hhsm_error_t hhsm_wrapper_cleanup_error(uint8_t reason)
{
    if(reason==HHSM_WRAPPER_CLEANUP_CLOSED) return HHSM_ERR_SESSION_CLOSED;
    if(reason==HHSM_WRAPPER_CLEANUP_EXPIRED) return HHSM_ERR_SESSION_EXPIRED;
    return HHSM_ERR_INVALID_HANDLE;
}

struct hhsm_operation
{
    uint32_t magic;
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    void *backend_operation;
    hhsm_operation_kind_t kind;
    hhsm_slot_id_t slot_id;
    hhsm_session_id_t session_id;
    uint64_t timeout_ms;
    uint64_t deadline_ms;
    bool has_deadline;
    bool timed_out;
};

typedef struct hhsm_session_call
{
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    void *backend_session;
    hhsm_session_id_t session_id;
} hhsm_session_call_t;

static void *hhsm_default_alloc(size_t size,void *usr)
{
    (void)usr;
    if(size==0U)
    {
        size=1U;
    }
    return hdefaults_malloc(size,NULL);
}

static void hhsm_default_free(void *ptr,void *usr)
{
    (void)usr;
    hdefaults_free(ptr,NULL);
}

static void hhsm_default_lock(void *usr)
{
    (void)usr;
    hdefaults_mutex_lock(NULL);
}

static void hhsm_default_unlock(void *usr)
{
    (void)usr;
    hdefaults_mutex_unlock(NULL);
}

static uint64_t hhsm_default_time_ms(void *usr)
{
    (void)usr;
    return (uint64_t)hdefaults_tick_get();
}

static void hhsm_default_sleep_ms(uint64_t ms,void *usr)
{
    (void)ms;
    (void)usr;
}

static bool hhsm_context_valid(const hhsm_context_t *context)
{
    return (context!=NULL) && (context->magic==HHSM_CONTEXT_MAGIC);
}

static void hhsm_context_lock(hhsm_context_t *context)
{
    context->services.lock(context->services.lock_usr);
}

static void hhsm_context_unlock(hhsm_context_t *context)
{
    context->services.unlock(context->services.lock_usr);
}

void hhsm_runtime_config_init(hhsm_runtime_config_t *config)
{
    if(config==NULL)
    {
        return;
    }
    memset(config,0,sizeof(*config));
    config->struct_size=(uint32_t)sizeof(*config);
}

hhsm_error_t hhsm_context_create(const hhsm_runtime_config_t *config,hhsm_context_t **out_context)
{
    if(out_context==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_context=NULL;
    hhsm_runtime_config_t effective;
    hhsm_runtime_config_init(&effective);
    if(config!=NULL)
    {
        if(!hhsm_struct_size_ok(config->struct_size,sizeof(hhsm_runtime_config_t)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        memcpy(&effective,config,sizeof(effective));
        effective.struct_size=(uint32_t)sizeof(effective);
    }
    if(((effective.lock==NULL)!=(effective.unlock==NULL))
            || ((effective.alloc==NULL)!=(effective.free==NULL)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(effective.lock==NULL)
    {
        effective.lock=hhsm_default_lock;
        effective.unlock=hhsm_default_unlock;
    }
    if(effective.alloc==NULL)
    {
        effective.alloc=hhsm_default_alloc;
        effective.free=hhsm_default_free;
    }
    if(effective.time_ms==NULL)
    {
        effective.time_ms=hhsm_default_time_ms;
    }
    if(effective.sleep_ms==NULL)
    {
        effective.sleep_ms=hhsm_default_sleep_ms;
    }

    hhsm_context_t *context=(hhsm_context_t *)effective.alloc(sizeof(hhsm_context_t),effective.mem_usr);
    if(context==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    memset(context,0,sizeof(*context));
    context->magic=HHSM_CONTEXT_MAGIC;
    context->services.lock_usr=effective.lock_usr;
    context->services.lock=effective.lock;
    context->services.unlock=effective.unlock;
    context->services.time_usr=effective.time_usr;
    context->services.time_ms=effective.time_ms;
    context->services.sleep_ms=effective.sleep_ms;
    context->services.mem_usr=effective.mem_usr;
    context->services.alloc=effective.alloc;
    context->services.free=effective.free;
    context->services.audit_usr=effective.audit_usr;
    context->services.audit=effective.audit;
    *out_context=context;
    return HHSM_OK;
}

static void hhsm_free_session_wrappers(hhsm_context_t *context,hhsm_session_t *session)
{
    while(session!=NULL)
    {
        hhsm_session_t *next=session->next;
        session->magic=0U;
        hhsm_secure_zero(session,sizeof(*session));
        context->services.free(session,context->services.mem_usr);
        session=next;
    }
}

static void hhsm_runtime_free_handle_wrappers(hhsm_context_t *context,hhsm_object_t *object_handles,hhsm_atomic_state_t *state_handles,
        struct hhsm_mechanism_operation *mechanism_handles,struct hhsm_hpke_context *hpke_handles)
{
    while(object_handles!=NULL)
    {
        hhsm_object_t *next=object_handles->next;
        object_handles->magic=0U;
        hhsm_secure_zero(object_handles,sizeof(*object_handles));
        context->services.free(object_handles,context->services.mem_usr);
        object_handles=next;
    }
    while(state_handles!=NULL)
    {
        hhsm_atomic_state_t *next=state_handles->next;
        state_handles->magic=0U;
        hhsm_secure_zero(state_handles,sizeof(*state_handles));
        context->services.free(state_handles,context->services.mem_usr);
        state_handles=next;
    }
    while(mechanism_handles!=NULL)
    {
        struct hhsm_mechanism_operation *next=mechanism_handles->next;
        mechanism_handles->magic=0U;
        hhsm_secure_zero(mechanism_handles,sizeof(*mechanism_handles));
        context->services.free(mechanism_handles,context->services.mem_usr);
        mechanism_handles=next;
    }
    while(hpke_handles!=NULL)
    {
        struct hhsm_hpke_context *next=hpke_handles->next;
        hpke_handles->magic=0U;
        hhsm_secure_zero(hpke_handles,sizeof(*hpke_handles));
        context->services.free(hpke_handles,context->services.mem_usr);
        hpke_handles=next;
    }
}

static void hhsm_destroy_provider_internal(hhsm_context_t *context,hhsm_provider_t *provider)
{
    hhsm_session_t *sessions=provider->sessions;
    provider->sessions=NULL;
    struct hhsm_object *object_handles=provider->object_handles;
    provider->object_handles=NULL;
    struct hhsm_atomic_state *state_handles=provider->state_handles;
    provider->state_handles=NULL;
    struct hhsm_mechanism_operation *mechanism_handles=provider->mechanism_handles;
    provider->mechanism_handles=NULL;
    struct hhsm_hpke_context *hpke_handles=provider->hpke_handles;
    provider->hpke_handles=NULL;
    if(provider->ops.destroy!=NULL)
    {
        provider->ops.destroy(provider->usr);
    }
    hhsm_runtime_free_handle_wrappers(context,object_handles,state_handles,mechanism_handles,hpke_handles);
    hhsm_free_session_wrappers(context,sessions);
    provider->magic=0U;
    hhsm_secure_zero(provider,sizeof(*provider));
    context->services.free(provider,context->services.mem_usr);
}

void hhsm_context_destroy(hhsm_context_t *context)
{
    if(!hhsm_context_valid(context))
    {
        return;
    }
    hhsm_context_lock(context);
    hhsm_provider_t *providers=context->providers;
    context->providers=NULL;
    context->selected=NULL;
    hhsm_context_unlock(context);

    while(providers!=NULL)
    {
        hhsm_provider_t *next=providers->next;
        providers->next=NULL;
        hhsm_destroy_provider_internal(context,providers);
        providers=next;
    }

    hhsm_free_callback_t free_callback=context->services.free;
    void *mem_usr=context->services.mem_usr;
    context->magic=0U;
    hhsm_secure_zero(context,sizeof(*context));
    free_callback(context,mem_usr);
}

static hhsm_error_t hhsm_context_copy_services(hhsm_context_t *context,hhsm_services_t *out_services)
{
    if((out_services==NULL) || !hhsm_context_valid(context))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    memset(out_services,0,sizeof(*out_services));
    const hhsm_services_t *services=&context->services;
    out_services->lock_usr=services->lock_usr;
    out_services->lock=services->lock;
    out_services->unlock=services->unlock;
    out_services->time_usr=services->time_usr;
    out_services->time_ms=services->time_ms;
    out_services->sleep_ms=services->sleep_ms;
    out_services->mem_usr=services->mem_usr;
    out_services->alloc=services->alloc;
    out_services->free=services->free;
    out_services->audit_usr=services->audit_usr;
    out_services->audit=services->audit;
    return HHSM_OK;
}

void hhsm_provider_ops_init(hhsm_provider_ops_t *ops)
{
    if(ops==NULL)
    {
        return;
    }
    memset(ops,0,sizeof(*ops));
    ops->abi_version=HHSM_PROVIDER_ABI_VERSION;
    ops->struct_size=(uint32_t)sizeof(*ops);
}

hhsm_error_t hhsm_context_register_provider(hhsm_context_t *context,const char *name,
        const hhsm_provider_ops_t *ops,void *usr,hhsm_provider_t **out_provider)
{
    if(out_provider==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_provider=NULL;
    if((!hhsm_context_valid(context)) || (name==NULL) || (ops==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t name_length=hhsm_bounded_string_length(name,HHSM_PROVIDER_NAME_MAX);
    if((name_length==0U) || (name_length>=HHSM_PROVIDER_NAME_MAX))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(ops->abi_version!=HHSM_PROVIDER_ABI_VERSION)
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    size_t base_ops_size=(size_t)((const uint8_t *)&ops->object_create-(const uint8_t *)ops);
    if((ops->struct_size!=0U) && (((size_t)ops->struct_size<base_ops_size) ||
                                  ((size_t)ops->struct_size>sizeof(hhsm_provider_ops_t))))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }

    hhsm_provider_t *provider=(hhsm_provider_t *)context->services.alloc(sizeof(hhsm_provider_t),context->services.mem_usr);
    if(provider==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    memset(provider,0,sizeof(*provider));
    provider->magic=HHSM_PROVIDER_MAGIC;
    provider->context=context;
    provider->usr=usr;
    if(ops->struct_size==0U)
    {
        memcpy(&provider->ops,ops,sizeof(provider->ops));
    }
    else
    {
        memcpy(&provider->ops,ops,(size_t)ops->struct_size);
    }
    provider->ops.abi_version=HHSM_PROVIDER_ABI_VERSION;
    provider->ops.struct_size=(uint32_t)sizeof(provider->ops);
    hhsm_copy_string(provider->name,sizeof(provider->name),name);

    hhsm_context_lock(context);
    hhsm_error_t err=HHSM_OK;
    for(hhsm_provider_t *current=context->providers; current!=NULL; current=current->next)
    {
        if(strcmp(current->name,provider->name)==0)
        {
            err=HHSM_ERR_ALREADY_EXISTS;
            break;
        }
    }
    if(err==HHSM_OK)
    {
        provider->registered=true;
        provider->next=context->providers;
        context->providers=provider;
    }
    hhsm_context_unlock(context);

    if(err!=HHSM_OK)
    {
        provider->magic=0U;
        hhsm_secure_zero(provider,sizeof(*provider));
        context->services.free(provider,context->services.mem_usr);
        return err;
    }
    *out_provider=provider;
    return HHSM_OK;
}

hhsm_error_t hhsm_context_unregister_provider(hhsm_context_t *context,hhsm_provider_t *provider)
{
    if((!hhsm_context_valid(context)) || (provider==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_context_lock(context);
    if((provider->magic!=HHSM_PROVIDER_MAGIC) || (provider->context!=context) || (!provider->registered))
    {
        hhsm_context_unlock(context);
        return HHSM_ERR_INVALID_HANDLE;
    }
    if((provider->refcount>0U) || provider->removing)
    {
        hhsm_context_unlock(context);
        return HHSM_ERR_BUSY;
    }
    for(hhsm_session_t *session=provider->sessions; session!=NULL; session=session->next)
    {
        if(!session->closed)
        {
            hhsm_context_unlock(context);
            return HHSM_ERR_BUSY;
        }
    }
    for(hhsm_object_t *object=provider->object_handles; object!=NULL; object=object->next)
    {
        if(!object->closed)
        {
            hhsm_context_unlock(context);
            return HHSM_ERR_BUSY;
        }
    }
    for(hhsm_atomic_state_t *state=provider->state_handles; state!=NULL; state=state->next)
    {
        if(!state->closed)
        {
            hhsm_context_unlock(context);
            return HHSM_ERR_BUSY;
        }
    }
    for(struct hhsm_mechanism_operation *operation=provider->mechanism_handles; operation!=NULL; operation=operation->next)
    {
        if((!operation->closed) && (!operation->finished))
        {
            hhsm_context_unlock(context);
            return HHSM_ERR_BUSY;
        }
    }
    for(struct hhsm_hpke_context *hpke=provider->hpke_handles; hpke!=NULL; hpke=hpke->next)
    {
        if(!hpke->closed)
        {
            hhsm_context_unlock(context);
            return HHSM_ERR_BUSY;
        }
    }
    hhsm_provider_t **link=&context->providers;
    while((*link)!=NULL)
    {
        if((*link)==provider)
        {
            *link=provider->next;
            break;
        }
        link=&(*link)->next;
    }
    if(context->selected==provider)
    {
        context->selected=NULL;
    }
    provider->registered=false;
    provider->removing=true;
    provider->next=NULL;
    hhsm_context_unlock(context);

    hhsm_destroy_provider_internal(context,provider);
    return HHSM_OK;
}

hhsm_error_t hhsm_context_find_provider(hhsm_context_t *context,const char *name,hhsm_provider_t **out_provider)
{
    if(out_provider==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_provider=NULL;
    if((!hhsm_context_valid(context)) || (name==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_context_lock(context);
    hhsm_provider_t *found=NULL;
    for(hhsm_provider_t *current=context->providers; current!=NULL; current=current->next)
    {
        if((current->registered) && (strcmp(current->name,name)==0))
        {
            found=current;
            break;
        }
    }
    hhsm_context_unlock(context);
    if(found==NULL)
    {
        return HHSM_ERR_NOT_FOUND;
    }
    *out_provider=found;
    return HHSM_OK;
}

hhsm_error_t hhsm_context_select_provider(hhsm_context_t *context,const char *name,hhsm_provider_t **out_provider)
{
    if(out_provider==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_provider=NULL;
    if((!hhsm_context_valid(context)) || (name==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_context_lock(context);
    hhsm_provider_t *found=NULL;
    for(hhsm_provider_t *current=context->providers; current!=NULL; current=current->next)
    {
        if((current->registered) && (strcmp(current->name,name)==0))
        {
            found=current;
            break;
        }
    }
    if(found!=NULL)
    {
        context->selected=found;
    }
    hhsm_context_unlock(context);
    if(found==NULL)
    {
        return HHSM_ERR_NOT_FOUND;
    }
    *out_provider=found;
    return HHSM_OK;
}

hhsm_error_t hhsm_context_get_selected_provider(hhsm_context_t *context,hhsm_provider_t **out_provider)
{
    if(out_provider==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_provider=NULL;
    if(!hhsm_context_valid(context))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_context_lock(context);
    hhsm_provider_t *selected=context->selected;
    if((selected!=NULL) && (!selected->registered))
    {
        selected=NULL;
    }
    hhsm_context_unlock(context);
    if(selected==NULL)
    {
        return HHSM_ERR_NOT_FOUND;
    }
    *out_provider=selected;
    return HHSM_OK;
}

size_t hhsm_context_get_provider_count(hhsm_context_t *context)
{
    if(!hhsm_context_valid(context))
    {
        return 0U;
    }
    size_t count=0;
    hhsm_context_lock(context);
    for(hhsm_provider_t *current=context->providers; current!=NULL; current=current->next)
    {
        if(current->registered)
        {
            count++;
        }
    }
    hhsm_context_unlock(context);
    return count;
}

const char *hhsm_provider_get_name(const hhsm_provider_t *provider)
{
    if((provider==NULL) || (provider->magic!=HHSM_PROVIDER_MAGIC) || !provider->registered)
    {
        return NULL;
    }
    return provider->name;
}

static hhsm_error_t hhsm_provider_acquire(hhsm_provider_t *provider)
{
    if((provider==NULL) || (provider->magic!=HHSM_PROVIDER_MAGIC) || (provider->context==NULL))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_context_t *context=provider->context;
    if(!hhsm_context_valid(context))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_context_lock(context);
    hhsm_error_t err=HHSM_OK;
    if((provider->magic!=HHSM_PROVIDER_MAGIC) || (provider->context!=context)
            || (!provider->registered) || provider->removing)
    {
        err=HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        provider->refcount++;
    }
    hhsm_context_unlock(context);
    return err;
}

static void hhsm_provider_release(hhsm_provider_t *provider)
{
    hhsm_context_t *context=provider->context;
    hhsm_context_lock(context);
    if(provider->refcount>0U)
    {
        provider->refcount--;
    }
    hhsm_context_unlock(context);
}

static void hhsm_runtime_cleanup_session_wrappers(hhsm_context_t *context,hhsm_provider_t *provider,
        hhsm_session_t *session,uint8_t reason)
{
    if((context==NULL)||(provider==NULL)||(session==NULL)||(reason==HHSM_WRAPPER_CLEANUP_NONE))
    {
        return;
    }
    hhsm_session_id_t session_id=session->session_id;
    for(;;)
    {
        int kind=0;
        uint64_t backend_handle=0U;
        void *backend_session=NULL;
        void *backend_operation=NULL;
        hhsm_session_id_t target_session_id=0U;
        hhsm_context_lock(context);
        for(hhsm_object_t *object=provider->object_handles;object!=NULL;object=object->next)
        {
            if((!object->closed)&&(object->session==session)&&(object->session_id==session_id))
            {
                kind=1;
                object->closed=true;
                object->cleanup_reason=reason;
                backend_handle=object->backend_handle;
                object->backend_handle=0U;
                break;
            }
        }
        if(kind==0)
        {
            for(hhsm_atomic_state_t *state=provider->state_handles;state!=NULL;state=state->next)
            {
                if((!state->closed)&&(state->session==session)&&(state->session_id==session_id))
                {
                    kind=2;
                    state->closed=true;
                    state->cleanup_reason=reason;
                    backend_handle=state->backend_handle;
                    state->backend_handle=0U;
                    break;
                }
            }
        }
        if(kind==0)
        {
            for(hhsm_mechanism_operation_t *operation=provider->mechanism_handles;operation!=NULL;operation=operation->next)
            {
                if((!operation->closed)&&(operation->session==session)&&(operation->session_id==session_id))
                {
                    kind=3;
                    backend_operation=operation->backend_operation;
                    backend_session=operation->backend_session;
                    target_session_id=operation->session_id;
                    operation->closed=true;
                    operation->finished=true;
                    operation->cleanup_reason=reason;
                    operation->backend_operation=NULL;
                    break;
                }
            }
        }
        if(kind==0)
        {
            for(hhsm_hpke_context_t *hpke=provider->hpke_handles;hpke!=NULL;hpke=hpke->next)
            {
                if((!hpke->closed)&&(hpke->session==session)&&(hpke->session_id==session_id))
                {
                    kind=4;
                    backend_operation=hpke->backend_context;
                    hpke->closed=true;
                    hpke->cleanup_reason=reason;
                    hpke->backend_context=NULL;
                    break;
                }
            }
        }
        hhsm_context_unlock(context);
        if(kind==0)
        {
            break;
        }
        if(kind==1)
        {
            if((backend_handle!=0U)&&(provider->ops.object_release!=NULL))
            {
                (void)provider->ops.object_release(provider->usr,backend_handle);
            }
        }
        else if(kind==2)
        {
            if((backend_handle!=0U)&&(provider->ops.state_release!=NULL))
            {
                (void)provider->ops.state_release(provider->usr,backend_handle);
            }
        }
        else if(kind==3)
        {
            if((backend_operation!=NULL)&&(provider->ops.mechanism_operation_abort!=NULL))
            {
                (void)provider->ops.mechanism_operation_abort(provider->usr,backend_session,
                        target_session_id,backend_operation);
            }
        }
        else if(kind==4)
        {
            if((backend_operation!=NULL)&&(provider->ops.hpke_release!=NULL))
            {
                (void)provider->ops.hpke_release(provider->usr,backend_operation);
            }
        }
    }
}

hhsm_error_t hhsm_provider_get_info(hhsm_provider_t *provider,hhsm_provider_info_t *info)
{
    if((provider==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=hhsm_provider_acquire(provider);
    if(err!=HHSM_OK)
    {
        return err;
    }
    memset(info,0,sizeof(*info));
    if(provider->ops.get_info==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.get_info(provider->usr,info);
        if(err==HHSM_OK)
        {
            info->struct_size=(uint32_t)sizeof(*info);
            if(info->name[0]=='\0')
            {
                hhsm_copy_string(info->name,sizeof(info->name),provider->name);
            }
        }
    }
    hhsm_provider_release(provider);
    return err;
}

hhsm_error_t hhsm_provider_get_slot_list(hhsm_provider_t *provider,hhsm_slot_id_t *slots,size_t *count)
{
    if((provider==NULL) || (count==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=hhsm_provider_acquire(provider);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(provider->ops.get_slot_list==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.get_slot_list(provider->usr,slots,count);
    }
    hhsm_provider_release(provider);
    return err;
}

hhsm_error_t hhsm_slot_get_info(hhsm_provider_t *provider,hhsm_slot_id_t slot_id,hhsm_slot_info_t *info)
{
    if((provider==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=hhsm_provider_acquire(provider);
    if(err!=HHSM_OK)
    {
        return err;
    }
    memset(info,0,sizeof(*info));
    if(provider->ops.get_slot_info==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.get_slot_info(provider->usr,slot_id,info);
        if(err==HHSM_OK)
        {
            info->struct_size=(uint32_t)sizeof(*info);
        }
    }
    hhsm_provider_release(provider);
    return err;
}

hhsm_error_t hhsm_token_get_info(hhsm_provider_t *provider,hhsm_slot_id_t slot_id,hhsm_token_info_t *info)
{
    if((provider==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=hhsm_provider_acquire(provider);
    if(err!=HHSM_OK)
    {
        return err;
    }
    memset(info,0,sizeof(*info));
    if(provider->ops.get_token_info==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.get_token_info(provider->usr,slot_id,info);
        if(err==HHSM_OK)
        {
            info->struct_size=(uint32_t)sizeof(*info);
        }
    }
    hhsm_provider_release(provider);
    return err;
}

hhsm_error_t hhsm_provider_has_mechanism(hhsm_provider_t *provider,hhsm_mechanism_t mechanism,bool *supported)
{
    if((provider==NULL) || (supported==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *supported=false;
    hhsm_error_t err=hhsm_provider_acquire(provider);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(provider->ops.has_mechanism==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.has_mechanism(provider->usr,mechanism,supported);
    }
    hhsm_provider_release(provider);
    return err;
}

void hhsm_session_open_params_init(hhsm_session_open_params_t *params)
{
    if(params==NULL)
    {
        return;
    }
    memset(params,0,sizeof(*params));
    params->struct_size=(uint32_t)sizeof(*params);
}

hhsm_error_t hhsm_session_open(hhsm_provider_t *provider,const hhsm_session_open_params_t *params,hhsm_session_t **out_session)
{
    if(out_session==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_session=NULL;
    if((provider==NULL) || (params==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_session_open_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->flags & ~HHSM_SESSION_FLAG_MASK)!=0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_open_params_t local_params;
    memset(&local_params,0,sizeof(local_params));
    local_params.struct_size=(uint32_t)sizeof(local_params);
    local_params.flags=params->flags;
    local_params.slot_id=params->slot_id;

    hhsm_error_t err=hhsm_provider_acquire(provider);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(provider->ops.open_session==NULL)
    {
        hhsm_provider_release(provider);
        return HHSM_ERR_NOT_SUPPORTED;
    }
    void *backend_session=NULL;
    hhsm_session_info_t info;
    memset(&info,0,sizeof(info));
    err=provider->ops.open_session(provider->usr,&local_params,&backend_session,&info);
    if((err==HHSM_OK) && ((backend_session==NULL) || (info.session_id==0U)))
    {
        if((backend_session!=NULL) && (provider->ops.close_session!=NULL))
        {
            (void)provider->ops.close_session(provider->usr,backend_session,info.session_id);
        }
        err=HHSM_ERR_PROVIDER_FAILURE;
    }
    if(err!=HHSM_OK)
    {
        hhsm_provider_release(provider);
        return err;
    }

    hhsm_context_t *context=provider->context;
    hhsm_session_t *session=(hhsm_session_t *)context->services.alloc(sizeof(hhsm_session_t),context->services.mem_usr);
    if(session==NULL)
    {
        if(provider->ops.close_session!=NULL)
        {
            (void)provider->ops.close_session(provider->usr,backend_session,info.session_id);
        }
        hhsm_provider_release(provider);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(session,0,sizeof(*session));
    session->magic=HHSM_SESSION_MAGIC;
    session->context=context;
    session->provider=provider;
    session->session_usr=backend_session;
    session->session_id=info.session_id;
    session->slot_id=(info.slot_id!=0U)?info.slot_id:local_params.slot_id;
    session->token_id=info.token_id;
    session->state=info.state;
    session->role=info.role;
    session->flags=local_params.flags;
    session->closed=false;
    session->closing=false;

    hhsm_context_lock(context);
    if((!provider->registered) || provider->removing)
    {
        hhsm_context_unlock(context);
        if(provider->ops.close_session!=NULL)
        {
            (void)provider->ops.close_session(provider->usr,backend_session,info.session_id);
        }
        session->magic=0U;
        hhsm_secure_zero(session,sizeof(*session));
        context->services.free(session,context->services.mem_usr);
        hhsm_provider_release(provider);
        return HHSM_ERR_INVALID_HANDLE;
    }
    session->next=provider->sessions;
    provider->sessions=session;
    hhsm_context_unlock(context);
    hhsm_provider_release(provider);
    *out_session=session;
    return HHSM_OK;
}

static hhsm_error_t hhsm_session_acquire(hhsm_session_t *session,hhsm_provider_t **out_provider,void **out_backend)
{
    if((session==NULL) || (out_provider==NULL) || (out_backend==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((session->magic!=HHSM_SESSION_MAGIC) || (session->context==NULL))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_context_t *context=session->context;
    if(!hhsm_context_valid(context))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_context_lock(context);
    hhsm_error_t err=HHSM_OK;
    if(session->magic!=HHSM_SESSION_MAGIC)
    {
        err=HHSM_ERR_INVALID_HANDLE;
    }
    else if(session->closed || session->closing)
    {
        err=HHSM_ERR_SESSION_CLOSED;
    }
    else
    {
        hhsm_provider_t *provider=session->provider;
        if((provider==NULL) || (provider->magic!=HHSM_PROVIDER_MAGIC) || (provider->context!=context)
                || (!provider->registered) || provider->removing)
        {
            err=HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            provider->refcount++;
            *out_provider=provider;
            *out_backend=session->session_usr;
        }
    }
    hhsm_context_unlock(context);
    return err;
}

hhsm_error_t hhsm_session_close(hhsm_session_t *session)
{
    if(session==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((session->magic!=HHSM_SESSION_MAGIC) || (session->context==NULL))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_context_t *context=session->context;
    if(!hhsm_context_valid(context))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_context_lock(context);
    if(session->magic!=HHSM_SESSION_MAGIC)
    {
        hhsm_context_unlock(context);
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(session->closed || session->closing)
    {
        hhsm_context_unlock(context);
        return HHSM_ERR_SESSION_CLOSED;
    }
    hhsm_provider_t *provider=session->provider;
    if((provider==NULL) || (provider->magic!=HHSM_PROVIDER_MAGIC) || (provider->context!=context)
            || (!provider->registered) || provider->removing)
    {
        hhsm_context_unlock(context);
        return HHSM_ERR_INVALID_HANDLE;
    }
    provider->refcount++;
    session->closing=true;
    void *backend_session=session->session_usr;
    hhsm_session_id_t session_id=session->session_id;
    hhsm_context_unlock(context);

    hhsm_runtime_cleanup_session_wrappers(context,provider,session,HHSM_WRAPPER_CLEANUP_CLOSED);
    hhsm_error_t err=HHSM_OK;
    if(provider->ops.close_session==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.close_session(provider->usr,backend_session,session_id);
    }
    if(err==HHSM_ERR_SESSION_CLOSED)
    {
        err=HHSM_OK;
    }

    hhsm_context_lock(context);
    session->closing=false;
    if(err==HHSM_OK)
    {
        session->closed=true;
        session->state=HHSM_SESSION_STATE_CLOSED;
        session->role=HHSM_ROLE_PUBLIC;
    }
    if(provider->refcount>0U)
    {
        provider->refcount--;
    }
    hhsm_context_unlock(context);
    return err;
}

hhsm_error_t hhsm_session_get_info(hhsm_session_t *session,hhsm_session_info_t *info)
{
    if((session==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_provider_t *provider=NULL;
    void *backend_session=NULL;
    hhsm_error_t err=hhsm_session_acquire(session,&provider,&backend_session);
    if(err!=HHSM_OK)
    {
        return err;
    }
    memset(info,0,sizeof(*info));
    hhsm_session_id_t session_id=session->session_id;
    if(provider->ops.get_session_info==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.get_session_info(provider->usr,backend_session,session_id,info);
        if(err==HHSM_OK)
        {
            info->struct_size=(uint32_t)sizeof(*info);
            if(info->state==HHSM_SESSION_STATE_EXPIRED)
            {
                hhsm_runtime_cleanup_session_wrappers(session->context,provider,session,
                        HHSM_WRAPPER_CLEANUP_EXPIRED);
            }
        }
        else if(err==HHSM_ERR_SESSION_CLOSED)
        {
            hhsm_runtime_cleanup_session_wrappers(session->context,provider,session,
                    HHSM_WRAPPER_CLEANUP_CLOSED);
        }
    }
    hhsm_provider_release(provider);
    return err;
}

hhsm_error_t hhsm_session_login(hhsm_session_t *session,hhsm_role_t role,const uint8_t *pin,size_t pin_length)
{
    if(session==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((role!=HHSM_ROLE_USER) && (role!=HHSM_ROLE_SO))
    {
        return HHSM_ERR_ROLE_INVALID;
    }
    if(pin==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(pin_length==0U)
    {
        return HHSM_ERR_PIN_INVALID;
    }
    hhsm_provider_t *provider=NULL;
    void *backend_session=NULL;
    hhsm_error_t err=hhsm_session_acquire(session,&provider,&backend_session);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_session_id_t session_id=session->session_id;
    if(provider->ops.login==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.login(provider->usr,backend_session,session_id,role,pin,pin_length);
    }
    hhsm_provider_release(provider);
    return err;
}

hhsm_error_t hhsm_session_logout(hhsm_session_t *session)
{
    if(session==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_provider_t *provider=NULL;
    void *backend_session=NULL;
    hhsm_error_t err=hhsm_session_acquire(session,&provider,&backend_session);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_session_id_t session_id=session->session_id;
    if(provider->ops.logout==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.logout(provider->usr,backend_session,session_id);
    }
    hhsm_provider_release(provider);
    return err;
}

hhsm_permission_t hhsm_role_permissions(hhsm_role_t role)
{
    hhsm_permission_t common=HHSM_PERM_TOKEN_INFO|HHSM_PERM_SESSION_OPEN;
    switch(role)
    {
    case HHSM_ROLE_PUBLIC:
        return common;
    case HHSM_ROLE_USER:
        return common|HHSM_PERM_USER_PIN_CHANGE|HHSM_PERM_USER_LOGIN
               |HHSM_PERM_OBJECT_READ|HHSM_PERM_OBJECT_WRITE|HHSM_PERM_CRYPTO_USE;
    case HHSM_ROLE_SO:
        return common|HHSM_PERM_TOKEN_INIT|HHSM_PERM_TOKEN_UNINIT
               |HHSM_PERM_SO_PIN_CHANGE|HHSM_PERM_USER_PIN_SET|HHSM_PERM_USER_PIN_UNBLOCK
               |HHSM_PERM_SO_LOGIN|HHSM_PERM_FACTORY_RESET
               |HHSM_PERM_OBJECT_READ|HHSM_PERM_OBJECT_WRITE
               |HHSM_PERM_CRYPTO_USE|HHSM_PERM_KEY_MANAGE|HHSM_PERM_BACKUP;
    default:
        return HHSM_PERM_NONE;
    }
}

static hhsm_error_t hhsm_permission_evaluate(const hhsm_session_info_t *info,hhsm_permission_t permissions)
{
    if(info==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(info->state==HHSM_SESSION_STATE_CLOSED)
    {
        return HHSM_ERR_SESSION_CLOSED;
    }
    if(info->state==HHSM_SESSION_STATE_EXPIRED)
    {
        return HHSM_ERR_SESSION_EXPIRED;
    }
    if(permissions==HHSM_PERM_NONE)
    {
        return HHSM_OK;
    }
    hhsm_permission_t role_permissions=hhsm_role_permissions(info->role);
    if((info->role==HHSM_ROLE_PUBLIC) && (info->state!=HHSM_SESSION_STATE_OPEN))
    {
        return HHSM_ERR_INVALID_STATE;
    }
    if((info->role!=HHSM_ROLE_PUBLIC) && (info->state!=HHSM_SESSION_STATE_LOGGED_IN))
    {
        return HHSM_ERR_INVALID_STATE;
    }
    if((permissions & ~role_permissions)!=0U)
    {
        return HHSM_ERR_ACCESS_DENIED;
    }
    if(((permissions & HHSM_PERM_REQUIRES_RW)!=0U)
            && ((info->flags & HHSM_SESSION_FLAG_READ_WRITE)==0U))
    {
        return HHSM_ERR_READ_ONLY;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_session_fetch_info(hhsm_session_t *session,hhsm_provider_t **out_provider,
        void **out_backend,hhsm_session_info_t *out_info)
{
    hhsm_provider_t *provider=NULL;
    void *backend_session=NULL;
    hhsm_error_t err=hhsm_session_acquire(session,&provider,&backend_session);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(provider->ops.get_session_info==NULL)
    {
        hhsm_provider_release(provider);
        return HHSM_ERR_NOT_SUPPORTED;
    }
    memset(out_info,0,sizeof(*out_info));
    err=provider->ops.get_session_info(provider->usr,backend_session,session->session_id,out_info);
    if(err!=HHSM_OK)
    {
        if(err==HHSM_ERR_SESSION_CLOSED)
        {
            hhsm_runtime_cleanup_session_wrappers(session->context,provider,session,
                    HHSM_WRAPPER_CLEANUP_CLOSED);
        }
        hhsm_provider_release(provider);
        return err;
    }
    out_info->struct_size=(uint32_t)sizeof(*out_info);
    if(out_info->state==HHSM_SESSION_STATE_EXPIRED)
    {
        hhsm_runtime_cleanup_session_wrappers(session->context,provider,session,HHSM_WRAPPER_CLEANUP_EXPIRED);
    }
    if(out_provider!=NULL)
    {
        *out_provider=provider;
    }
    else
    {
        hhsm_provider_release(provider);
    }
    if(out_backend!=NULL)
    {
        *out_backend=backend_session;
    }
    return HHSM_OK;
}

static void hhsm_audit_permission_denied(hhsm_context_t *context,const hhsm_session_info_t *info,hhsm_error_t result)
{
    if((context==NULL) || (info==NULL) || (context->services.audit==NULL))
    {
        return;
    }
    uint64_t now=0;
    if(context->services.time_ms!=NULL)
    {
        now=context->services.time_ms(context->services.time_usr);
    }
    hhsm_audit_emit(context->services.audit,context->services.audit_usr,
                    HHSM_AUDIT_EVENT_ACCESS_DENIED,result,info->role,
                    info->slot_id,info->token_id,info->session_id,0U,now);
}

hhsm_error_t hhsm_session_check_permission(hhsm_session_t *session,hhsm_permission_t permissions)
{
    if(session==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_provider_t *provider=NULL;
    hhsm_session_info_t info;
    hhsm_error_t err=hhsm_session_fetch_info(session,&provider,NULL,&info);
    if(err!=HHSM_OK)
    {
        return err;
    }
    err=hhsm_permission_evaluate(&info,permissions);
    hhsm_provider_release(provider);
    if((err==HHSM_ERR_ACCESS_DENIED) || (err==HHSM_ERR_READ_ONLY))
    {
        hhsm_audit_permission_denied(session->context,&info,err);
    }
    return err;
}

hhsm_error_t hhsm_session_has_permission(hhsm_session_t *session,hhsm_permission_t permissions,bool *allowed)
{
    if((session==NULL) || (allowed==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *allowed=false;
    hhsm_provider_t *provider=NULL;
    hhsm_session_info_t info;
    hhsm_error_t err=hhsm_session_fetch_info(session,&provider,NULL,&info);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_error_t permission_result=hhsm_permission_evaluate(&info,permissions);
    hhsm_provider_release(provider);
    if((permission_result==HHSM_ERR_ACCESS_DENIED) || (permission_result==HHSM_ERR_READ_ONLY))
    {
        hhsm_error_t state_error=hhsm_permission_evaluate(&info,HHSM_PERM_NONE);
        if((state_error!=HHSM_OK) && (state_error!=HHSM_ERR_INVALID_STATE))
        {
            return state_error;
        }
        *allowed=false;
        return HHSM_OK;
    }
    if(permission_result!=HHSM_OK)
    {
        if((permission_result==HHSM_ERR_INVALID_STATE) && (info.state==HHSM_SESSION_STATE_EXPIRED))
        {
            return HHSM_ERR_SESSION_EXPIRED;
        }
        if(info.state==HHSM_SESSION_STATE_CLOSED)
        {
            return HHSM_ERR_SESSION_CLOSED;
        }
        if(info.state==HHSM_SESSION_STATE_EXPIRED)
        {
            return HHSM_ERR_SESSION_EXPIRED;
        }
        *allowed=false;
        return HHSM_OK;
    }
    *allowed=true;
    return HHSM_OK;
}

static hhsm_error_t hhsm_session_admin_begin(hhsm_session_t *session,hhsm_permission_t permission,hhsm_session_call_t *call)
{
    if((session==NULL) || (call==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(call,0,sizeof(*call));
    hhsm_provider_t *provider=NULL;
    void *backend_session=NULL;
    hhsm_error_t err=hhsm_session_acquire(session,&provider,&backend_session);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(provider->ops.get_session_info==NULL)
    {
        hhsm_provider_release(provider);
        return HHSM_ERR_NOT_SUPPORTED;
    }
    hhsm_session_info_t info;
    memset(&info,0,sizeof(info));
    hhsm_session_id_t session_id=session->session_id;
    err=provider->ops.get_session_info(provider->usr,backend_session,session_id,&info);
    if(err!=HHSM_OK)
    {
        if(err==HHSM_ERR_SESSION_CLOSED)
        {
            hhsm_runtime_cleanup_session_wrappers(session->context,provider,session,
                    HHSM_WRAPPER_CLEANUP_CLOSED);
        }
        hhsm_provider_release(provider);
        return err;
    }
    if(info.state==HHSM_SESSION_STATE_EXPIRED)
    {
        hhsm_runtime_cleanup_session_wrappers(session->context,provider,session,HHSM_WRAPPER_CLEANUP_EXPIRED);
    }
    err=hhsm_permission_evaluate(&info,permission);
    if(err!=HHSM_OK)
    {
        hhsm_provider_release(provider);
        if((err==HHSM_ERR_ACCESS_DENIED) || (err==HHSM_ERR_READ_ONLY))
        {
            hhsm_audit_permission_denied(session->context,&info,err);
        }
        return err;
    }
    call->context=session->context;
    call->provider=provider;
    call->backend_session=backend_session;
    call->session_id=session_id;
    return HHSM_OK;
}

static void hhsm_session_admin_end(hhsm_session_call_t *call)
{
    if((call!=NULL) && (call->provider!=NULL))
    {
        hhsm_provider_release(call->provider);
        call->provider=NULL;
    }
}

hhsm_error_t hhsm_token_init(hhsm_provider_t *provider,hhsm_slot_id_t slot_id,
                             const uint8_t *so_pin,size_t so_pin_length,const char *label)
{
    if(provider==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((so_pin==NULL) || (so_pin_length==0U))
    {
        return (so_pin==NULL)?HHSM_ERR_INVALID_ARGUMENT:HHSM_ERR_PIN_INVALID;
    }
    hhsm_error_t err=hhsm_provider_acquire(provider);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(provider->ops.token_init==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.token_init(provider->usr,slot_id,so_pin,so_pin_length,label);
    }
    hhsm_provider_release(provider);
    return err;
}

hhsm_error_t hhsm_token_uninit(hhsm_session_t *session)
{
    if(session==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_session_admin_begin(session,HHSM_PERM_TOKEN_UNINIT,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(call.provider->ops.token_uninit==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=call.provider->ops.token_uninit(call.provider->usr,call.backend_session,call.session_id);
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_token_factory_reset(hhsm_session_t *session)
{
    if(session==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_session_admin_begin(session,HHSM_PERM_FACTORY_RESET,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(call.provider->ops.token_factory_reset==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=call.provider->ops.token_factory_reset(call.provider->usr,call.backend_session,call.session_id);
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_so_pin_change(hhsm_session_t *session,
                                const uint8_t *old_pin,size_t old_pin_length,
                                const uint8_t *new_pin,size_t new_pin_length)
{
    if((session==NULL) || (old_pin==NULL) || (new_pin==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((old_pin_length==0U) || (new_pin_length==0U))
    {
        return HHSM_ERR_PIN_INVALID;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_session_admin_begin(session,HHSM_PERM_SO_PIN_CHANGE,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(call.provider->ops.so_pin_change==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=call.provider->ops.so_pin_change(call.provider->usr,call.backend_session,call.session_id,
                                             old_pin,old_pin_length,new_pin,new_pin_length);
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_user_pin_set(hhsm_session_t *session,const uint8_t *user_pin,size_t user_pin_length)
{
    if((session==NULL) || (user_pin==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(user_pin_length==0U)
    {
        return HHSM_ERR_PIN_INVALID;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_session_admin_begin(session,HHSM_PERM_USER_PIN_SET,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(call.provider->ops.user_pin_set==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=call.provider->ops.user_pin_set(call.provider->usr,call.backend_session,call.session_id,
                                            user_pin,user_pin_length);
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_user_pin_change(hhsm_session_t *session,
                                  const uint8_t *old_pin,size_t old_pin_length,
                                  const uint8_t *new_pin,size_t new_pin_length)
{
    if((session==NULL) || (old_pin==NULL) || (new_pin==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((old_pin_length==0U) || (new_pin_length==0U))
    {
        return HHSM_ERR_PIN_INVALID;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_session_admin_begin(session,HHSM_PERM_USER_PIN_CHANGE,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(call.provider->ops.user_pin_change==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=call.provider->ops.user_pin_change(call.provider->usr,call.backend_session,call.session_id,
                                               old_pin,old_pin_length,new_pin,new_pin_length);
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_user_pin_unblock(hhsm_session_t *session)
{
    if(session==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_session_admin_begin(session,HHSM_PERM_USER_PIN_UNBLOCK,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(call.provider->ops.user_pin_unblock==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=call.provider->ops.user_pin_unblock(call.provider->usr,call.backend_session,call.session_id);
    }
    hhsm_session_admin_end(&call);
    return err;
}

void hhsm_operation_request_init(hhsm_operation_request_t *request)
{
    if(request==NULL)
    {
        return;
    }
    memset(request,0,sizeof(*request));
    request->struct_size=(uint32_t)sizeof(*request);
}

hhsm_error_t hhsm_operation_submit(hhsm_provider_t *provider,const hhsm_operation_request_t *request,hhsm_operation_t **out_operation)
{
    if(out_operation==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_operation=NULL;
    if((provider==NULL) || (request==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_struct_size_ok(request->struct_size,sizeof(hhsm_operation_request_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(request->kind==HHSM_OPERATION_KIND_NONE)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((request->input==NULL) && (request->input_length!=0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((request->output==NULL) && (request->output_capacity!=0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=hhsm_provider_acquire(provider);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if((provider->ops.async_submit==NULL) || (provider->ops.async_poll==NULL)
            || (provider->ops.async_release==NULL) || (provider->ops.get_info==NULL))
    {
        hhsm_provider_release(provider);
        return HHSM_ERR_NOT_SUPPORTED;
    }
    hhsm_provider_info_t provider_info;
    memset(&provider_info,0,sizeof(provider_info));
    err=provider->ops.get_info(provider->usr,&provider_info);
    if(err!=HHSM_OK)
    {
        hhsm_provider_release(provider);
        return err;
    }
    if((provider_info.capabilities & HHSM_CAP_ASYNC)==0U)
    {
        hhsm_provider_release(provider);
        return HHSM_ERR_NOT_SUPPORTED;
    }
    hhsm_operation_request_t local_request;
    memset(&local_request,0,sizeof(local_request));
    local_request.struct_size=(uint32_t)sizeof(local_request);
    local_request.kind=request->kind;
    local_request.flags=request->flags;
    local_request.slot_id=request->slot_id;
    local_request.session_id=request->session_id;
    local_request.timeout_ms=request->timeout_ms;
    local_request.input=request->input;
    local_request.input_length=request->input_length;
    local_request.output=request->output;
    local_request.output_capacity=request->output_capacity;
    local_request.output_length=request->output_length;
    void *backend_operation=NULL;
    err=provider->ops.async_submit(provider->usr,&local_request,&backend_operation);
    if(err!=HHSM_OK)
    {
        hhsm_provider_release(provider);
        return err;
    }
    if(backend_operation==NULL)
    {
        hhsm_provider_release(provider);
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    hhsm_context_t *context=provider->context;
    hhsm_operation_t *operation=(hhsm_operation_t *)context->services.alloc(sizeof(hhsm_operation_t),context->services.mem_usr);
    if(operation==NULL)
    {
        (void)provider->ops.async_release(provider->usr,backend_operation);
        hhsm_provider_release(provider);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(operation,0,sizeof(*operation));
    operation->magic=HHSM_OPERATION_MAGIC;
    operation->context=context;
    operation->provider=provider;
    operation->backend_operation=backend_operation;
    operation->kind=local_request.kind;
    operation->slot_id=local_request.slot_id;
    operation->session_id=local_request.session_id;
    operation->timeout_ms=local_request.timeout_ms;
    if(local_request.timeout_ms>0U)
    {
        uint64_t now=context->services.time_ms(context->services.time_usr);
        operation->has_deadline=true;
        operation->deadline_ms=hhsm_time_add_saturate(now,local_request.timeout_ms);
    }
    *out_operation=operation;
    return HHSM_OK;
}

hhsm_error_t hhsm_operation_poll(hhsm_operation_t *operation,hhsm_operation_status_t *status)
{
    if((operation==NULL) || (status==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(operation->magic!=HHSM_OPERATION_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    memset(status,0,sizeof(*status));
    status->struct_size=(uint32_t)sizeof(*status);
    status->state=HHSM_OPERATION_PENDING;
    status->result=HHSM_OK;

    hhsm_context_t *context=operation->context;
    hhsm_provider_t *provider=operation->provider;
    void *backend_operation=operation->backend_operation;
    bool timed_out=false;
    bool has_deadline=false;
    uint64_t deadline_ms=0;
    hhsm_context_lock(context);
    timed_out=operation->timed_out;
    has_deadline=operation->has_deadline;
    deadline_ms=operation->deadline_ms;
    hhsm_context_unlock(context);

    if(timed_out)
    {
        status->state=HHSM_OPERATION_TIMED_OUT;
        status->result=HHSM_ERR_OPERATION_TIMEOUT;
        return HHSM_OK;
    }
    if(has_deadline)
    {
        uint64_t now=context->services.time_ms(context->services.time_usr);
        if(now>=deadline_ms)
        {
            hhsm_context_lock(context);
            operation->timed_out=true;
            hhsm_context_unlock(context);
            if(provider->ops.async_cancel!=NULL)
            {
                (void)provider->ops.async_cancel(provider->usr,backend_operation);
            }
            status->state=HHSM_OPERATION_TIMED_OUT;
            status->result=HHSM_ERR_OPERATION_TIMEOUT;
            return HHSM_OK;
        }
    }
    if(provider->ops.async_poll==NULL)
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    hhsm_operation_status_t local_status;
    memset(&local_status,0,sizeof(local_status));
    local_status.struct_size=(uint32_t)sizeof(local_status);
    local_status.state=HHSM_OPERATION_PENDING;
    local_status.result=HHSM_OK;
    hhsm_error_t err=provider->ops.async_poll(provider->usr,backend_operation,&local_status);
    if(err!=HHSM_OK)
    {
        return err;
    }
    local_status.struct_size=(uint32_t)sizeof(local_status);
    *status=local_status;
    return HHSM_OK;
}

hhsm_error_t hhsm_operation_cancel(hhsm_operation_t *operation)
{
    if(operation==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(operation->magic!=HHSM_OPERATION_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_context_t *context=operation->context;
    hhsm_context_lock(context);
    bool timed_out=operation->timed_out;
    hhsm_provider_t *provider=operation->provider;
    void *backend_operation=operation->backend_operation;
    hhsm_context_unlock(context);
    if(timed_out)
    {
        return HHSM_ERR_OPERATION_TIMEOUT;
    }
    if(provider->ops.async_cancel==NULL)
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    return provider->ops.async_cancel(provider->usr,backend_operation);
}

hhsm_error_t hhsm_operation_wait(hhsm_operation_t *operation,uint64_t timeout_ms,hhsm_operation_status_t *status)
{
    if((operation==NULL) || (status==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(operation->magic!=HHSM_OPERATION_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_context_t *context=operation->context;
    bool has_wait_deadline=(timeout_ms>0U) && (timeout_ms!=UINT64_MAX);
    uint64_t wait_deadline=0;
    if(has_wait_deadline)
    {
        uint64_t start=context->services.time_ms(context->services.time_usr);
        wait_deadline=hhsm_time_add_saturate(start,timeout_ms);
    }
    for(;;)
    {
        hhsm_error_t err=hhsm_operation_poll(operation,status);
        if(err!=HHSM_OK)
        {
            return err;
        }
        if(status->state!=HHSM_OPERATION_PENDING)
        {
            return HHSM_OK;
        }
        if(timeout_ms==0U)
        {
            return HHSM_ERR_OPERATION_TIMEOUT;
        }
        if(has_wait_deadline)
        {
            uint64_t now=context->services.time_ms(context->services.time_usr);
            if(now>=wait_deadline)
            {
                return HHSM_ERR_OPERATION_TIMEOUT;
            }
            uint64_t remaining=wait_deadline-now;
            uint64_t slice=(remaining<10U)?remaining:10U;
            if(slice==0U)
            {
                slice=1U;
            }
            context->services.sleep_ms(slice,context->services.time_usr);
        }
        else
        {
            context->services.sleep_ms(1U,context->services.time_usr);
        }
    }
}

hhsm_error_t hhsm_operation_release(hhsm_operation_t *operation)
{
    if(operation==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(operation->magic!=HHSM_OPERATION_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_context_t *context=operation->context;
    hhsm_provider_t *provider=operation->provider;
    void *backend_operation=operation->backend_operation;
    hhsm_free_callback_t free_callback=context->services.free;
    void *mem_usr=context->services.mem_usr;
    hhsm_error_t err=HHSM_OK;
    if(provider->ops.async_release==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.async_release(provider->usr,backend_operation);
    }
    operation->magic=0U;
    hhsm_secure_zero(operation,sizeof(*operation));
    hhsm_provider_release(provider);
    free_callback(operation,mem_usr);
    return err;
}

#if HHSM_PKCS11_ENABLE
hhsm_error_t hhsm_provider_vendor_call(hhsm_provider_t *provider,uint32_t operation,
                                       const uint8_t *input,size_t input_length,
                                       uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *output_length=0U;
    if((provider==NULL) || ((input==NULL)&&(input_length>0U)) ||
            ((output==NULL)&&(output_capacity>0U)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=hhsm_provider_acquire(provider);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(provider->ops.vendor_call==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.vendor_call(provider->usr,operation,input,input_length,output,output_capacity,output_length);
    }
    hhsm_provider_release(provider);
    if((err!=HHSM_OK) && (err!=HHSM_ERR_BUFFER_TOO_SMALL))
    {
        if((output!=NULL) && (output_capacity>0U)) hsecure_zero(output,output_capacity);
        *output_length=0U;
    }
    return err;
}
#endif

const char *hhsm_error_string(hhsm_error_t error)
{
    switch(error)
    {
    case HHSM_OK:
        return "ok";
    case HHSM_ERR_INVALID_ARGUMENT:
        return "invalid argument";
    case HHSM_ERR_NOT_INITIALIZED:
        return "not initialized";
    case HHSM_ERR_NOT_SUPPORTED:
        return "not supported";
    case HHSM_ERR_NOT_FOUND:
        return "not found";
    case HHSM_ERR_ALREADY_EXISTS:
        return "already exists";
    case HHSM_ERR_NO_MEMORY:
        return "no memory";
    case HHSM_ERR_BUFFER_TOO_SMALL:
        return "buffer too small";
    case HHSM_ERR_BUSY:
        return "busy";
    case HHSM_ERR_PROVIDER_FAILURE:
        return "provider failure";
    case HHSM_ERR_INVALID_HANDLE:
        return "invalid handle";
    case HHSM_ERR_INVALID_STATE:
        return "invalid state";
    case HHSM_ERR_SLOT_NOT_FOUND:
        return "slot not found";
    case HHSM_ERR_TOKEN_NOT_PRESENT:
        return "token not present";
    case HHSM_ERR_TOKEN_NOT_INITIALIZED:
        return "token not initialized";
    case HHSM_ERR_TOKEN_ALREADY_INITIALIZED:
        return "token already initialized";
    case HHSM_ERR_TOKEN_REMOVED:
        return "token removed";
    case HHSM_ERR_TOKEN_LOCKED:
        return "token locked";
    case HHSM_ERR_SESSION_CLOSED:
        return "session closed";
    case HHSM_ERR_SESSION_EXPIRED:
        return "session expired";
    case HHSM_ERR_SESSION_LIMIT:
        return "session limit reached";
    case HHSM_ERR_NOT_LOGGED_IN:
        return "not logged in";
    case HHSM_ERR_ALREADY_LOGGED_IN:
        return "already logged in";
    case HHSM_ERR_ROLE_INVALID:
        return "invalid role";
    case HHSM_ERR_ACCESS_DENIED:
        return "access denied";
    case HHSM_ERR_READ_ONLY:
        return "read-only session";
    case HHSM_ERR_PIN_INVALID:
        return "invalid pin";
    case HHSM_ERR_PIN_TOO_SHORT:
        return "pin too short";
    case HHSM_ERR_PIN_TOO_LONG:
        return "pin too long";
    case HHSM_ERR_PIN_INCORRECT:
        return "pin incorrect";
    case HHSM_ERR_PIN_LOCKED:
        return "pin locked";
    case HHSM_ERR_PIN_DELAY:
        return "pin retry delay";
    case HHSM_ERR_PIN_NOT_INITIALIZED:
        return "pin not initialized";
    case HHSM_ERR_OPERATION_PENDING:
        return "operation pending";
    case HHSM_ERR_OPERATION_CANCELLED:
        return "operation cancelled";
    case HHSM_ERR_OPERATION_TIMEOUT:
        return "operation timed out";
    case HHSM_ERR_POLICY:
        return "policy denied";
    case HHSM_ERR_INTERNAL:
        return "internal error";
    case HHSM_ERR_INTEGRITY:
        return "integrity failure";
    case HHSM_ERR_AUTHENTICATION:
        return "authentication failure";
    case HHSM_ERR_VERSION:
        return "unsupported version";
    case HHSM_ERR_ROLLBACK:
        return "rollback detected";
    case HHSM_ERR_CONFLICT:
        return "conflict";
    case HHSM_ERR_STORAGE:
        return "storage failure";
    default:
        return "unknown error";
    }
}

void hhsm_secure_zero(void *buffer,size_t length)
{
    if((buffer!=NULL) && (length>0U))
    {
        hsecure_zero(buffer,length);
    }
}
