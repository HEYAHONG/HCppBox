/***************************************************************
 * Name:      hhsm_mock.c
 * Purpose:   实现hhsm模拟provider
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_internal.h"
#include "hhsm_object_internal.h"
#include "hhsm_mechanism_internal.h"

typedef struct hhsm_mock_session
{
    bool in_use;
    hhsm_session_state_t state;
    hhsm_role_t role;
    uint32_t flags;
    hhsm_session_id_t session_id;
    hhsm_slot_id_t slot_id;
    hhsm_token_id_t token_id;
    uint64_t last_activity_ms;
} hhsm_mock_session_t;

typedef struct hhsm_mock_operation
{
    bool in_use;
    bool cancel_supported;
    hhsm_operation_state_t state;
    hhsm_error_t result;
    uint64_t ready_ms;
} hhsm_mock_operation_t;

typedef struct hhsm_mock_state
{
    uint32_t magic;
    hhsm_services_t services;
    hhsm_mock_config_t config;
    bool token_initialized[HHSM_MOCK_MAX_SLOTS];
    char label[HHSM_MOCK_MAX_SLOTS][HHSM_LABEL_MAX];
    uint8_t pin[HHSM_SOFT_PIN_MAX_LENGTH];
    uint32_t pin_length;
    hhsm_mock_session_t sessions[HHSM_MOCK_MAX_SESSIONS];
    hhsm_mock_operation_t operations[HHSM_MOCK_MAX_OPERATIONS];
    uint64_t next_session_id;
    uint32_t active_sessions;
    hhsm_object_record_t objects[HHSM_MOCK_MAX_SLOTS][HHSM_MOCK_MAX_OBJECTS];
    hhsm_state_record_t states[HHSM_MOCK_MAX_SLOTS][HHSM_SOFT_MAX_STATES];
    uint64_t next_object_id[HHSM_MOCK_MAX_SLOTS];
    hhsm_provider_mech_op_t mech_ops[HHSM_MOCK_MAX_MECHANISM_OPERATIONS];
    hhsm_provider_hpke_op_t hpke_ops[HHSM_MOCK_MAX_HPKE_CONTEXTS];
} hhsm_mock_state_t;

static uint64_t hhsm_mock_capabilities(const hhsm_mock_state_t *state)
{
    uint64_t capabilities=HHSM_CAP_TOKEN_INIT|HHSM_CAP_TOKEN_UNINIT|HHSM_CAP_FACTORY_RESET
                          |HHSM_CAP_SO_PIN|HHSM_CAP_USER_PIN|HHSM_CAP_USER_PIN_UNBLOCK
                          |HHSM_CAP_SESSION_RO|HHSM_CAP_SESSION_RW|HHSM_CAP_PIN_LOCKOUT
                          |HHSM_CAP_AUDIT|HHSM_CAP_OBJECT_STORE|HHSM_CAP_SYMMETRIC
                          |HHSM_CAP_ASYMMETRIC|HHSM_CAP_RANDOM|HHSM_CAP_KEY_AGREEMENT
                          |HHSM_CAP_KEM|HHSM_CAP_HPKE|HHSM_CAP_POST_QUANTUM
                          |HHSM_CAP_STATEFUL_SIGNATURE;
    if(state->config.enable_async)
    {
        capabilities|=HHSM_CAP_ASYNC;
    }
    return capabilities;
}

static void hhsm_mock_lock(hhsm_mock_state_t *state)
{
    state->services.lock(state->services.lock_usr);
}

static void hhsm_mock_unlock(hhsm_mock_state_t *state)
{
    state->services.unlock(state->services.lock_usr);
}

static uint64_t hhsm_mock_now(const hhsm_mock_state_t *state)
{
    if((state==NULL) || (state->services.time_ms==NULL))
    {
        return 0U;
    }
    return state->services.time_ms(state->services.time_usr);
}

static bool hhsm_mock_failed(const hhsm_mock_state_t *state,uint32_t bit)
{
    return (state->config.fail_mask&bit)!=0U;
}

static bool hhsm_mock_slot_valid(const hhsm_mock_state_t *state,hhsm_slot_id_t slot_id)
{
    return slot_id<(hhsm_slot_id_t)state->config.slot_count;
}

static hhsm_mock_session_t *hhsm_mock_session_in_range(hhsm_mock_state_t *state,void *session_usr)
{
    if((state==NULL) || (session_usr==NULL))
    {
        return NULL;
    }
    uintptr_t base=(uintptr_t)(void *)&state->sessions[0];
    uintptr_t address=(uintptr_t)session_usr;
    size_t total=sizeof(state->sessions);
    if((address<base) || ((address-base)>=total))
    {
        return NULL;
    }
    size_t offset=(size_t)(address-base);
    if((offset%sizeof(hhsm_mock_session_t))!=0U)
    {
        return NULL;
    }
    return (hhsm_mock_session_t *)session_usr;
}

static hhsm_mock_session_t *hhsm_mock_session_lookup_locked(hhsm_mock_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,bool *out_in_range)
{
    if(out_in_range!=NULL)
    {
        *out_in_range=false;
    }
    hhsm_mock_session_t *session=hhsm_mock_session_in_range(state,session_usr);
    if(session==NULL)
    {
        return NULL;
    }
    if(out_in_range!=NULL)
    {
        *out_in_range=true;
    }
    if((session->in_use) && (session->session_id==session_id))
    {
        return session;
    }
    return NULL;
}

static hhsm_mock_operation_t *hhsm_mock_operation_in_range(hhsm_mock_state_t *state,void *operation_usr)
{
    if((state==NULL) || (operation_usr==NULL))
    {
        return NULL;
    }
    uintptr_t base=(uintptr_t)(void *)&state->operations[0];
    uintptr_t address=(uintptr_t)operation_usr;
    size_t total=sizeof(state->operations);
    if((address<base) || ((address-base)>=total))
    {
        return NULL;
    }
    size_t offset=(size_t)(address-base);
    if((offset%sizeof(hhsm_mock_operation_t))!=0U)
    {
        return NULL;
    }
    return (hhsm_mock_operation_t *)operation_usr;
}

static void hhsm_mock_cleanup_session_resources_locked(hhsm_mock_state_t *state,void *session_usr,
        hhsm_session_id_t session_id)
{
    if((state==NULL)||(session_usr==NULL))
    {
        return;
    }
    for(size_t i=0U;i<HHSM_MOCK_MAX_MECHANISM_OPERATIONS;i++)
    {
        hhsm_provider_mech_op_t *slot=&state->mech_ops[i];
        if(slot->in_use&&(slot->session_usr==session_usr)&&(slot->session_id==session_id)&&(!slot->busy))
        {
            hhsm_mech_context_cleanup(&slot->context);
            memset(slot,0,sizeof(*slot));
        }
    }
    for(size_t i=0U;i<HHSM_MOCK_MAX_HPKE_CONTEXTS;i++)
    {
        hhsm_provider_hpke_op_t *slot=&state->hpke_ops[i];
        if(slot->in_use&&(slot->session_usr==session_usr)&&(slot->session_id==session_id)&&(!slot->busy))
        {
            hhpke_cleanup_ex(&slot->context);
            hsecure_zero(slot,sizeof(*slot));
        }
    }
}

static bool hhsm_mock_session_expire_locked(hhsm_mock_state_t *state,hhsm_mock_session_t *session,uint64_t now)
{
    if((session->state!=HHSM_SESSION_STATE_OPEN) && (session->state!=HHSM_SESSION_STATE_LOGGED_IN))
    {
        return false;
    }
    if(now<session->last_activity_ms)
    {
        return false;
    }
    if((now-session->last_activity_ms)<state->config.session_timeout_ms)
    {
        return false;
    }
    hhsm_mock_cleanup_session_resources_locked(state,session,session->session_id);
    session->state=HHSM_SESSION_STATE_EXPIRED;
    session->role=HHSM_ROLE_PUBLIC;
    return true;
}

static hhsm_error_t hhsm_mock_session_require_locked(hhsm_mock_state_t *state,hhsm_mock_session_t *session,uint64_t now)
{
    if(session==NULL)
    {
        return HHSM_ERR_SESSION_CLOSED;
    }
    if(session->state==HHSM_SESSION_STATE_CLOSED)
    {
        return HHSM_ERR_SESSION_CLOSED;
    }
    if(session->state==HHSM_SESSION_STATE_EXPIRED)
    {
        return HHSM_ERR_SESSION_EXPIRED;
    }
    if(hhsm_mock_session_expire_locked(state,session,now))
    {
        return HHSM_ERR_SESSION_EXPIRED;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_session_require_role_locked(hhsm_mock_state_t *state,hhsm_mock_session_t *session,
        hhsm_role_t role,uint64_t now)
{
    hhsm_error_t err=hhsm_mock_session_require_locked(state,session,now);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(session->state!=HHSM_SESSION_STATE_LOGGED_IN)
    {
        return HHSM_ERR_NOT_LOGGED_IN;
    }
    if(session->role!=role)
    {
        return HHSM_ERR_ACCESS_DENIED;
    }
    if((session->flags&HHSM_SESSION_FLAG_READ_WRITE)==0U)
    {
        return HHSM_ERR_READ_ONLY;
    }
    return HHSM_OK;
}

static void hhsm_mock_session_to_info(const hhsm_mock_session_t *session,hhsm_session_info_t *info)
{
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    info->state=session->state;
    info->role=session->role;
    info->flags=session->flags;
    info->session_id=session->session_id;
    info->slot_id=session->slot_id;
    info->token_id=session->token_id;
}

static void hhsm_mock_close_sessions_for_slot_locked(hhsm_mock_state_t *state,hhsm_slot_id_t slot_id)
{
    for(size_t i=0;i<HHSM_MOCK_MAX_SESSIONS;i++)
    {
        hhsm_mock_session_t *session=&state->sessions[i];
        if((session->in_use) && (session->slot_id==slot_id))
        {
            hhsm_mock_cleanup_session_resources_locked(state,session,session->session_id);
            if(state->active_sessions>0U)
            {
                state->active_sessions--;
            }
            hsecure_zero(session,sizeof(*session));
        }
    }
}

static hhsm_error_t hhsm_mock_get_info(void *usr,hhsm_provider_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_GET_INFO))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    info->abi_version=HHSM_PROVIDER_ABI_VERSION;
    info->capabilities=hhsm_mock_capabilities(state);
    info->slot_count=state->config.slot_count;
    hhsm_copy_string(info->name,sizeof(info->name),"mock");
    hhsm_copy_string(info->manufacturer,sizeof(info->manufacturer),"HBox");
    hhsm_copy_string(info->model,sizeof(info->model),"Mock HSM");
    hhsm_copy_string(info->version,sizeof(info->version),"1");
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_get_slot_list(void *usr,hhsm_slot_id_t *slots,size_t *count)
{
    if((usr==NULL) || (count==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_GET_SLOT_LIST))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    size_t slot_count=(size_t)state->config.slot_count;
    if(slots==NULL)
    {
        *count=slot_count;
        return HHSM_OK;
    }
    if(*count<slot_count)
    {
        *count=slot_count;
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    for(size_t i=0;i<slot_count;i++)
    {
        slots[i]=(hhsm_slot_id_t)i;
    }
    *count=slot_count;
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_get_slot_info(void *usr,hhsm_slot_id_t slot_id,hhsm_slot_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_GET_SLOT_INFO))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    if(!hhsm_mock_slot_valid(state,slot_id))
    {
        return HHSM_ERR_SLOT_NOT_FOUND;
    }
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    info->slot_id=slot_id;
    info->flags=state->token_initialized[slot_id]?HHSM_SLOT_FLAG_TOKEN_PRESENT:0U;
    hhsm_copy_string(info->description,sizeof(info->description),"Mock HSM slot");
    hhsm_copy_string(info->manufacturer,sizeof(info->manufacturer),"HBox");
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_get_token_info(void *usr,hhsm_slot_id_t slot_id,hhsm_token_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_GET_TOKEN_INFO))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    if(!hhsm_mock_slot_valid(state,slot_id))
    {
        return HHSM_ERR_SLOT_NOT_FOUND;
    }
    if(!state->token_initialized[slot_id])
    {
        return HHSM_ERR_TOKEN_NOT_INITIALIZED;
    }
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    info->slot_id=slot_id;
    info->token_id=slot_id+1U;
    info->capabilities=hhsm_mock_capabilities(state);
    info->flags=HHSM_TOKEN_FLAG_INITIALIZED|HHSM_TOKEN_FLAG_USER_PIN_INITIALIZED
                |HHSM_TOKEN_FLAG_LOGIN_REQUIRED;
    info->min_pin_length=1U;
    info->max_pin_length=HHSM_SOFT_PIN_MAX_LENGTH;
    info->pin_max_tries=3U;
    info->user_pin_retries_left=3U;
    info->so_pin_retries_left=3U;
    hhsm_copy_string(info->label,sizeof(info->label),state->label[slot_id]);
    hhsm_copy_string(info->manufacturer,sizeof(info->manufacturer),"HBox");
    hhsm_copy_string(info->model,sizeof(info->model),"Mock HSM");
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_open_session(void *usr,const hhsm_session_open_params_t *params,
        void **out_session_usr,hhsm_session_info_t *info)
{
    if((usr==NULL) || (params==NULL) || (out_session_usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OPEN_SESSION))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    if((params->flags&~HHSM_SESSION_FLAG_MASK)!=0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_mock_now(state);
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_session_t *session=NULL;
    hhsm_slot_id_t slot_id=params->slot_id;
    hhsm_session_id_t session_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_mock_lock(state);
    if(!hhsm_mock_slot_valid(state,slot_id))
    {
        err=HHSM_ERR_SLOT_NOT_FOUND;
    }
    else if(!state->token_initialized[slot_id])
    {
        err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
    }
    else if(state->active_sessions>=state->config.max_sessions)
    {
        err=HHSM_ERR_SESSION_LIMIT;
    }
    else
    {
        for(size_t i=0;i<HHSM_MOCK_MAX_SESSIONS;i++)
        {
            if(!state->sessions[i].in_use)
            {
                session=&state->sessions[i];
                break;
            }
        }
        if(session==NULL)
        {
            err=HHSM_ERR_SESSION_LIMIT;
        }
        else
        {
            state->next_session_id++;
            if(state->next_session_id==0U)
            {
                state->next_session_id=1U;
            }
            session_id=state->next_session_id;
            token_id=slot_id+1U;
            memset(session,0,sizeof(*session));
            session->in_use=true;
            session->state=HHSM_SESSION_STATE_OPEN;
            session->role=HHSM_ROLE_PUBLIC;
            session->flags=params->flags;
            session->session_id=session_id;
            session->slot_id=slot_id;
            session->token_id=token_id;
            session->last_activity_ms=now;
            state->active_sessions++;
            hhsm_mock_session_to_info(session,info);
            *out_session_usr=session;
        }
    }
    hhsm_mock_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_SESSION_OPEN,err,HHSM_ROLE_PUBLIC,
                    slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_mock_close_session(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_CLOSE_SESSION))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    hhsm_mock_session_t *session=hhsm_mock_session_in_range(state,session_usr);
    if(session==NULL)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    bool emit_audit=false;
    hhsm_mock_lock(state);
    if((session->in_use) && (session->session_id==session_id))
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        role=session->role;
        emit_audit=true;
        hhsm_mock_cleanup_session_resources_locked(state,session,session->session_id);
        if(state->active_sessions>0U)
        {
            state->active_sessions--;
        }
        hsecure_zero(session,sizeof(*session));
    }
    hhsm_mock_unlock(state);
    if(emit_audit)
    {
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_SESSION_CLOSE,HHSM_OK,role,
                        slot_id,token_id,session_id,0U,now);
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_get_session_info(void *usr,void *session_usr,hhsm_session_id_t session_id,
        hhsm_session_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_GET_SESSION_INFO))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    bool expired_now=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        expired_now=hhsm_mock_session_expire_locked(state,session,now);
        if(!expired_now)
        {
            session->last_activity_ms=now;
        }
        hhsm_mock_session_to_info(session,info);
    }
    hhsm_mock_unlock(state);
    if(expired_now)
    {
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_SESSION_EXPIRED,HHSM_ERR_SESSION_EXPIRED,HHSM_ROLE_PUBLIC,
                        info->slot_id,info->token_id,session_id,0U,now);
    }
    return err;
}

static hhsm_error_t hhsm_mock_login(void *usr,void *session_usr,hhsm_session_id_t session_id,
        hhsm_role_t role,const uint8_t *pin,size_t pin_length)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_LOGIN))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        err=hhsm_mock_session_require_locked(state,session,now);
        if(err==HHSM_OK)
        {
            if(session->state==HHSM_SESSION_STATE_LOGGED_IN)
            {
                err=HHSM_ERR_ALREADY_LOGGED_IN;
            }
            else if((role!=HHSM_ROLE_USER) && (role!=HHSM_ROLE_SO))
            {
                err=HHSM_ERR_ROLE_INVALID;
            }
            else if((pin==NULL) || (pin_length==0U) || (pin_length!=state->pin_length)
                    || (!hhsm_constant_time_equal(pin,state->pin,pin_length)))
            {
                err=HHSM_ERR_PIN_INCORRECT;
            }
            else
            {
                session->state=HHSM_SESSION_STATE_LOGGED_IN;
                session->role=role;
                session->last_activity_ms=now;
            }
        }
    }
    hhsm_mock_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    (err==HHSM_OK)?HHSM_AUDIT_EVENT_SESSION_LOGIN:HHSM_AUDIT_EVENT_AUTH_FAILURE,
                    err,role,slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_mock_logout(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_LOGOUT))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t previous_role=HHSM_ROLE_PUBLIC;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        err=hhsm_mock_session_require_locked(state,session,now);
        if(err==HHSM_OK)
        {
            if(session->state!=HHSM_SESSION_STATE_LOGGED_IN)
            {
                err=HHSM_ERR_NOT_LOGGED_IN;
            }
            else
            {
                previous_role=session->role;
                session->state=HHSM_SESSION_STATE_OPEN;
                session->role=HHSM_ROLE_PUBLIC;
                session->last_activity_ms=now;
            }
        }
    }
    hhsm_mock_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_SESSION_LOGOUT,err,previous_role,
                    slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_mock_token_init(void *usr,hhsm_slot_id_t slot_id,
        const uint8_t *so_pin,size_t so_pin_length,const char *label)
{
    if((usr==NULL) || (so_pin==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_TOKEN_ADMIN))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    const char *effective_label=(label==NULL)?"Mock HSM":label;
    size_t label_length=hhsm_bounded_string_length(effective_label,HHSM_LABEL_MAX);
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    if(!hhsm_mock_slot_valid(state,slot_id))
    {
        err=HHSM_ERR_SLOT_NOT_FOUND;
    }
    else if(state->token_initialized[slot_id])
    {
        err=HHSM_ERR_TOKEN_ALREADY_INITIALIZED;
    }
    else if((label_length>=HHSM_LABEL_MAX) || (so_pin_length==0U)
            || (so_pin_length>HHSM_SOFT_PIN_MAX_LENGTH))
    {
        err=HHSM_ERR_INVALID_ARGUMENT;
    }
    else
    {
        state->token_initialized[slot_id]=true;
        hhsm_copy_string(state->label[slot_id],sizeof(state->label[slot_id]),effective_label);
        memcpy(state->pin,so_pin,so_pin_length);
        if(state->pin_length>so_pin_length)
        {
            memset(state->pin+so_pin_length,0,state->pin_length-so_pin_length);
        }
        state->pin_length=(uint32_t)so_pin_length;
    }
    hhsm_mock_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_TOKEN_INIT,err,HHSM_ROLE_SO,
                    slot_id,slot_id+1U,0U,0U,now);
    return err;
}

static hhsm_error_t hhsm_mock_token_wipe(void *usr,void *session_usr,hhsm_session_id_t session_id,
        bool factory_reset)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_TOKEN_ADMIN))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        err=hhsm_mock_session_require_role_locked(state,session,HHSM_ROLE_SO,now);
        if(err==HHSM_OK)
        {
            if(!hhsm_mock_slot_valid(state,slot_id) || !state->token_initialized[slot_id])
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_mock_close_sessions_for_slot_locked(state,slot_id);
                state->token_initialized[slot_id]=false;
                hsecure_zero(state->label[slot_id],sizeof(state->label[slot_id]));
                hsecure_zero(state->objects[slot_id],sizeof(state->objects[slot_id]));
                hsecure_zero(state->states[slot_id],sizeof(state->states[slot_id]));
                state->next_object_id[slot_id]=0U;
                hsecure_zero(state->pin,sizeof(state->pin));
                state->pin_length=0U;
            }
        }
    }
    hhsm_mock_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    factory_reset?HHSM_AUDIT_EVENT_TOKEN_FACTORY_RESET:HHSM_AUDIT_EVENT_TOKEN_UNINIT,
                    err,HHSM_ROLE_SO,slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_mock_token_uninit(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    return hhsm_mock_token_wipe(usr,session_usr,session_id,false);
}

static hhsm_error_t hhsm_mock_token_factory_reset(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    return hhsm_mock_token_wipe(usr,session_usr,session_id,true);
}

static hhsm_error_t hhsm_mock_pin_change_common(hhsm_mock_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,hhsm_role_t role,
        const uint8_t *old_pin,size_t old_pin_length,
        const uint8_t *new_pin,size_t new_pin_length,bool require_old,
        hhsm_slot_id_t *out_slot_id,hhsm_token_id_t *out_token_id)
{
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        err=hhsm_mock_session_require_role_locked(state,session,role,now);
        if(err==HHSM_OK)
        {
            if((new_pin==NULL) || (new_pin_length==0U) || (new_pin_length>HHSM_SOFT_PIN_MAX_LENGTH))
            {
                err=HHSM_ERR_PIN_INVALID;
            }
            else if(require_old && ((old_pin==NULL) || (old_pin_length!=state->pin_length)
                                    || (!hhsm_constant_time_equal(old_pin,state->pin,old_pin_length))))
            {
                err=HHSM_ERR_PIN_INCORRECT;
            }
            else
            {
                memcpy(state->pin,new_pin,new_pin_length);
                if(state->pin_length>new_pin_length)
                {
                    memset(state->pin+new_pin_length,0,state->pin_length-new_pin_length);
                }
                state->pin_length=(uint32_t)new_pin_length;
            }
        }
    }
    hhsm_mock_unlock(state);
    if(out_slot_id!=NULL)
    {
        *out_slot_id=slot_id;
    }
    if(out_token_id!=NULL)
    {
        *out_token_id=token_id;
    }
    return err;
}

static hhsm_error_t hhsm_mock_so_pin_change(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const uint8_t *old_pin,size_t old_pin_length,const uint8_t *new_pin,size_t new_pin_length)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_TOKEN_ADMIN))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_error_t err=hhsm_mock_pin_change_common(state,session_usr,session_id,HHSM_ROLE_SO,
                                                  old_pin,old_pin_length,new_pin,new_pin_length,true,
                                                  &slot_id,&token_id);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_SO_PIN_CHANGE,err,HHSM_ROLE_SO,
                    slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_mock_user_pin_set(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const uint8_t *user_pin,size_t user_pin_length)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_TOKEN_ADMIN))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_error_t err=hhsm_mock_pin_change_common(state,session_usr,session_id,HHSM_ROLE_SO,
                                                  NULL,0U,user_pin,user_pin_length,false,
                                                  &slot_id,&token_id);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_USER_PIN_SET,err,HHSM_ROLE_SO,
                    slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_mock_user_pin_change(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const uint8_t *old_pin,size_t old_pin_length,const uint8_t *new_pin,size_t new_pin_length)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_TOKEN_ADMIN))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_error_t err=hhsm_mock_pin_change_common(state,session_usr,session_id,HHSM_ROLE_USER,
                                                  old_pin,old_pin_length,new_pin,new_pin_length,true,
                                                  &slot_id,&token_id);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_USER_PIN_CHANGE,err,HHSM_ROLE_USER,
                    slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_mock_user_pin_unblock(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_TOKEN_ADMIN))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        err=hhsm_mock_session_require_role_locked(state,session,HHSM_ROLE_SO,now);
    }
    hhsm_mock_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_USER_PIN_UNBLOCK,err,HHSM_ROLE_SO,
                    slot_id,token_id,session_id,0U,now);
    return err;
}


static hhsm_error_t hhsm_mock_session_require_user_locked(hhsm_mock_state_t *state,hhsm_mock_session_t *session,
        uint64_t now,bool require_rw)
{
    hhsm_error_t err=hhsm_mock_session_require_locked(state,session,now);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(session->state!=HHSM_SESSION_STATE_LOGGED_IN)
    {
        return HHSM_ERR_NOT_LOGGED_IN;
    }
    if((session->role!=HHSM_ROLE_USER) && (session->role!=HHSM_ROLE_SO))
    {
        return HHSM_ERR_ACCESS_DENIED;
    }
    if(require_rw && ((session->flags&HHSM_SESSION_FLAG_READ_WRITE)==0U))
    {
        return HHSM_ERR_READ_ONLY;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_object_create_common(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const hhsm_object_template_t *params,uint64_t *out_handle,hhsm_object_attributes_t *out_attributes,
        bool generate_mode)
{
    if((usr==NULL) || (params==NULL) || (out_handle==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_CREATE))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    if(!hhsm_struct_size_ok(params->struct_size,offsetof(hhsm_object_template_t,parameters)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_object_template_t local;
    memset(&local,0,sizeof(local));
    size_t template_copy_size=sizeof(local);
    if((params->struct_size!=0U)&&((size_t)params->struct_size<template_copy_size))
    {
        template_copy_size=(size_t)params->struct_size;
    }
    memcpy(&local,params,template_copy_size);
    local.struct_size=(uint32_t)sizeof(local);
    params=&local;
    uint64_t now=hhsm_mock_now(state);
    bool import_mode=(params->create_flags&HHSM_OBJECT_CREATE_FLAG_IMPORT)!=0U;
    hhsm_object_record_t record;
    memset(&record,0,sizeof(record));
    record.object_class=params->object_class;
    record.flags=params->flags;
    record.usage=params->usage;
    record.algorithm=params->algorithm;
    record.allowed_mechanism_count=params->allowed_mechanism_count;
    memcpy(record.allowed_mechanisms,params->allowed_mechanisms,sizeof(record.allowed_mechanisms));
    record.id_length=params->id_length;
    if(params->id_length<=HHSM_OBJECT_ID_MAX)
    {
        memcpy(record.id,params->id,params->id_length);
    }
    memcpy(record.label,params->label,sizeof(record.label));
    if(generate_mode && ((params->material!=NULL) || (params->material_length!=0U)))
    {
        hsecure_zero(&record,sizeof(record));
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=HHSM_OK;
    if(generate_mode)
    {
        if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_KEY_GENERATE))
        {
            hsecure_zero(&record,sizeof(record));
            return HHSM_ERR_PROVIDER_FAILURE;
        }
        if(!hhsm_mech_lookup_info(record.algorithm,NULL))
        {
            hsecure_zero(&record,sizeof(record));
            return HHSM_ERR_NOT_SUPPORTED;
        }
        if(!hhsm_mech_policy_allows(record.algorithm,state->config.mechanism_flags))
        {
            hsecure_zero(&record,sizeof(record));
            return HHSM_ERR_POLICY;
        }
        err=hhsm_mech_generate_key(&record,params->parameters,&state->services);
        if(err!=HHSM_OK)
        {
            hsecure_zero(&record,sizeof(record));
            return err;
        }
        err=hhsm_object_normalize_record(&record,record.material,record.material_length,false,now);
    }
    else
    {
        uint8_t *prepared=NULL;
        const uint8_t *input_material=params->material;
        size_t input_length=params->material_length;
        if((input_material!=NULL)&&(input_length>0U)&&(!hhsm_asym_is_blob(input_material,input_length))&&
                (hhsm_mech_pq_handles(record.algorithm)||hhsm_mech_stateful_handles(record.algorithm)))
        {
            prepared=(uint8_t *)state->services.alloc(HHSM_SOFT_MAX_OBJECT_BYTES,state->services.mem_usr);
            if(prepared==NULL)
            {
                hsecure_zero(&record,sizeof(record));
                return HHSM_ERR_NO_MEMORY;
            }
            memset(prepared,0,HHSM_SOFT_MAX_OBJECT_BYTES);
            size_t prepared_length=0U;
            if(hhsm_mech_pq_handles(record.algorithm))
            {
                err=hhsm_mech_pq_prepare_import(record.object_class,record.algorithm,
                        input_material,input_length,params->parameters,
                        prepared,HHSM_SOFT_MAX_OBJECT_BYTES,&prepared_length);
            }
            else
            {
                err=hhsm_mech_stateful_prepare_import(record.object_class,record.algorithm,
                        input_material,input_length,params->parameters,
                        prepared,HHSM_SOFT_MAX_OBJECT_BYTES,&prepared_length);
            }
            if(err==HHSM_OK)
            {
                input_material=prepared;
                input_length=prepared_length;
            }
        }
        if(err==HHSM_OK)
        {
            err=hhsm_object_normalize_record(&record,input_material,input_length,
                                             import_mode,now);
        }
        if(prepared!=NULL)
        {
            hsecure_zero(prepared,HHSM_SOFT_MAX_OBJECT_BYTES);
            state->services.free(prepared,state->services.mem_usr);
        }
    }
    if(err!=HHSM_OK)
    {
        hsecure_zero(&record,sizeof(record));
        return err;
    }
    if((record.object_class==HHSM_OBJECT_CLASS_SECRET_KEY)||
            (record.object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY)||
            (record.object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY))
    {
        err=hhsm_mech_validate_key(&record);
        if(err!=HHSM_OK)
        {
            hsecure_zero(&record,sizeof(record));
            return err;
        }
    }
    bool in_range=false;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    uint64_t backend_handle=0U;
    uint64_t object_id=0U;
    hhsm_object_attributes_t attributes;
    memset(&attributes,0,sizeof(attributes));
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        role=session->role;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_mock_slot_valid(state,slot_id) || !state->token_initialized[slot_id])
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_error_t alloc_error=HHSM_OK;
                hhsm_object_record_t *stored=hhsm_object_record_alloc(state->objects[slot_id],
                        HHSM_MOCK_MAX_OBJECTS,slot_id,&state->next_object_id[slot_id],
                        &backend_handle,&alloc_error);
                if(stored==NULL)
                {
                    err=alloc_error;
                }
                else
                {
                    uint64_t stored_id=stored->object_id;
                    uint32_t stored_handle_generation=stored->handle_generation;
                    *stored=record;
                    stored->in_use=true;
                    stored->object_id=stored_id;
                    stored->handle_generation=stored_handle_generation;
                    stored->handle_refs=1U;
                    object_id=stored->object_id;
                    hhsm_object_attributes_from_record(stored,&attributes);
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    hsecure_zero(&record,sizeof(record));
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    (params->create_flags&HHSM_OBJECT_CREATE_FLAG_IMPORT)?
                    HHSM_AUDIT_EVENT_OBJECT_IMPORT:HHSM_AUDIT_EVENT_OBJECT_CREATE,
                    err,role,slot_id,token_id,session_id,object_id,now);
    if(err==HHSM_OK)
    {
        *out_handle=backend_handle;
        *out_attributes=attributes;
    }
    return err;
}

static hhsm_error_t hhsm_mock_object_create(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const hhsm_object_template_t *params,uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    return hhsm_mock_object_create_common(usr,session_usr,session_id,params,out_handle,out_attributes,false);
}

static hhsm_error_t hhsm_mock_object_generate(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const hhsm_object_template_t *params,uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    return hhsm_mock_object_create_common(usr,session_usr,session_id,params,out_handle,out_attributes,true);
}

static hhsm_error_t hhsm_mock_object_lookup_locked(hhsm_mock_state_t *state,hhsm_slot_id_t slot_id,
        uint64_t handle,hhsm_object_record_t **out_record)
{
    if((state==NULL) || (!hhsm_mock_slot_valid(state,slot_id)))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_object_record_t *record=hhsm_object_record_lookup(state->objects[slot_id],
            HHSM_MOCK_MAX_OBJECTS,slot_id,handle);
    if(record==NULL)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *out_record=record;
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_object_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        hhsm_object_id_t object_id,uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (out_handle==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,false);
        if(err==HHSM_OK)
        {
            if(!hhsm_mock_slot_valid(state,slot_id) || !state->token_initialized[slot_id])
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_object_record_t *record=hhsm_object_record_find_id(state->objects[slot_id],
                        HHSM_MOCK_MAX_OBJECTS,object_id);
                if(record==NULL)
                {
                    err=HHSM_ERR_NOT_FOUND;
                }
                else
                {
                    size_t index=(size_t)(record-&state->objects[slot_id][0]);
                    record->handle_refs++;
                    *out_handle=hhsm_object_handle_encode(slot_id,index,record->handle_generation);
                    hhsm_object_attributes_from_record(record,out_attributes);
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_object_get_attributes(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    memset(out_attributes,0,sizeof(*out_attributes));
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,false);
        if(err==HHSM_OK)
        {
            hhsm_object_record_t *record=NULL;
            err=hhsm_mock_object_lookup_locked(state,slot_id,handle,&record);
            if(err==HHSM_OK)
            {
                hhsm_object_attributes_from_record(record,out_attributes);
            }
        }
    }
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_object_update_attributes(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_update_params_t *params,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (params==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    memset(out_attributes,0,sizeof(*out_attributes));
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_object_update_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_object_record_t *record=NULL;
            err=hhsm_mock_object_lookup_locked(state,slot_id,handle,&record);
            if(err==HHSM_OK)
            {
                err=hhsm_object_apply_update(record,params,now);
                if(err==HHSM_OK)
                {
                    hhsm_object_attributes_from_record(record,out_attributes);
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_object_find(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const hhsm_object_find_params_t *filter,hhsm_object_id_t *object_ids,size_t *count)
{
    if((usr==NULL) || (filter==NULL) || (count==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    if(!hhsm_struct_size_ok(filter->struct_size,sizeof(hhsm_object_find_params_t)) ||
            ((filter->match_flags&~HHSM_OBJECT_FIND_MATCH_MASK)!=0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,false);
        if(err==HHSM_OK)
        {
            if(!hhsm_mock_slot_valid(state,slot_id) || !state->token_initialized[slot_id])
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                size_t total=0U;
                for(size_t i=0U;i<HHSM_MOCK_MAX_OBJECTS;i++)
                {
                    if(hhsm_object_find_match(&state->objects[slot_id][i],filter))
                    {
                        total++;
                    }
                }
                if(object_ids==NULL)
                {
                    *count=total;
                }
                else if(*count<total)
                {
                    *count=total;
                    err=HHSM_ERR_BUFFER_TOO_SMALL;
                }
                else
                {
                    size_t position=0U;
                    for(size_t i=0U;i<HHSM_MOCK_MAX_OBJECTS;i++)
                    {
                        if(hhsm_object_find_match(&state->objects[slot_id][i],filter))
                        {
                            object_ids[position++]=state->objects[slot_id][i].object_id;
                        }
                    }
                    *count=total;
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_object_release(void *usr,uint64_t handle)
{
    if((usr==NULL) || (handle==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_slot_id_t slot_id=0U;
    size_t index=0U;
    uint32_t handle_generation=0U;
    if(hhsm_object_handle_decode(handle,&slot_id,&index,&handle_generation)!=HHSM_OK)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_mock_lock(state);
    if(hhsm_mock_slot_valid(state,slot_id))
    {
        hhsm_object_record_t *record=hhsm_object_record_lookup(state->objects[slot_id],
                HHSM_MOCK_MAX_OBJECTS,slot_id,handle);
        if((record!=NULL) && (record->handle_refs>0U))
        {
            record->handle_refs--;
        }
    }
    hhsm_mock_unlock(state);
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_object_destroy(void *usr,void *session_usr,hhsm_session_id_t session_id,uint64_t handle)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_DESTROY))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_object_record_t *record=NULL;
            err=hhsm_mock_object_lookup_locked(state,slot_id,handle,&record);
            if(err==HHSM_OK)
            {
                if((record->handle_refs>1U) || (record->state_refs>0U))
                {
                    err=HHSM_ERR_BUSY;
                }
                else if((record->flags&HHSM_OBJECT_FLAG_DESTROYABLE)==0U)
                {
                    err=HHSM_ERR_POLICY;
                }
                else
                {
                    hhsm_state_record_t *state_record=hhsm_state_record_lookup(state->states[slot_id],
                            HHSM_SOFT_MAX_STATES,record->object_id);
                    if(state_record!=NULL)
                    {
                        hsecure_zero(state_record,sizeof(*state_record));
                    }
                    hsecure_zero(record,sizeof(*record));
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_object_copy(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_copy_params_t *params,uint64_t *out_handle,
        hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (params==NULL) || (out_handle==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_object_copy_params_t)) ||
            ((params->flags&~HHSM_OBJECT_COPY_FLAG_MASK)!=0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_object_record_t *source=NULL;
            err=hhsm_mock_object_lookup_locked(state,slot_id,handle,&source);
            if(err==HHSM_OK)
            {
                if(((source->flags&HHSM_OBJECT_FLAG_COPYABLE)==0U)||
                        ((source->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY)&&
                         hhsm_mech_stateful_handles(source->algorithm)))
                {
                    err=HHSM_ERR_POLICY;
                }
                else
                {
                    hhsm_object_record_t copy_record=*source;
                    copy_record.object_id=0U;
                    copy_record.handle_refs=0U;
                    copy_record.state_refs=0U;
                    copy_record.handle_generation=0U;
                    copy_record.generation=1U;
                    if((params->flags&HHSM_OBJECT_COPY_FLAG_SET_LABEL)!=0U)
                    {
                        memset(copy_record.label,0,sizeof(copy_record.label));
                        memcpy(copy_record.label,params->label,sizeof(copy_record.label));
                    }
                    if((params->flags&HHSM_OBJECT_COPY_FLAG_SET_ID)!=0U)
                    {
                        if(params->id_length>HHSM_OBJECT_ID_MAX)
                        {
                            err=HHSM_ERR_INVALID_ARGUMENT;
                        }
                        else
                        {
                            memset(copy_record.id,0,sizeof(copy_record.id));
                            memcpy(copy_record.id,params->id,params->id_length);
                            copy_record.id_length=params->id_length;
                        }
                    }
                    if(err==HHSM_OK)
                    {
                        err=hhsm_object_normalize_record(&copy_record,copy_record.material,
                                                         copy_record.material_length,false,now);
                    }
                    if(err==HHSM_OK)
                    {
                        hhsm_error_t alloc_error=HHSM_OK;
                        hhsm_object_record_t *stored=hhsm_object_record_alloc(state->objects[slot_id],
                                HHSM_MOCK_MAX_OBJECTS,slot_id,&state->next_object_id[slot_id],
                                out_handle,&alloc_error);
                        if(stored==NULL)
                        {
                            err=alloc_error;
                        }
                        else
                        {
                            uint64_t stored_id=stored->object_id;
                            uint32_t stored_handle_generation=stored->handle_generation;
                            *stored=copy_record;
                            stored->in_use=true;
                            stored->object_id=stored_id;
                            stored->handle_generation=stored_handle_generation;
                            stored->handle_refs=1U;
                            hhsm_object_attributes_from_record(stored,out_attributes);
                        }
                    }
                    hsecure_zero(&copy_record,sizeof(copy_record));
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_object_rotate(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_rotate_params_t *params,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (params==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    memset(out_attributes,0,sizeof(*out_attributes));
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    if((!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_object_rotate_params_t))) ||
            (params->new_material==NULL) || (params->new_material_length==0U) ||
            (params->new_material_length>HHSM_SOFT_MAX_OBJECT_BYTES))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_mock_now(state);
    hhsm_object_record_t *candidate=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    if(candidate==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    memset(candidate,0,sizeof(*candidate));
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_object_record_t *record=NULL;
            err=hhsm_mock_object_lookup_locked(state,slot_id,handle,&record);
            if(err==HHSM_OK)
            {
                bool key_class=(record->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) ||
                               (record->object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY) ||
                               (record->object_class==HHSM_OBJECT_CLASS_SECRET_KEY);
                if((!key_class)||
                        ((record->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY)&&
                         hhsm_mech_stateful_handles(record->algorithm)))
                {
                    err=HHSM_ERR_POLICY;
                }
                else if(record->generation!=params->expected_generation)
                {
                    err=HHSM_ERR_CONFLICT;
                }
                else
                {
                    *candidate=*record;
                    memset(candidate->material,0,sizeof(candidate->material));
                    memcpy(candidate->material,params->new_material,params->new_material_length);
                    candidate->material_length=params->new_material_length;
                    if((candidate->object_class==HHSM_OBJECT_CLASS_SECRET_KEY)||
                            (candidate->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY)||
                            (candidate->object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY))
                    {
                        err=hhsm_mech_validate_key(candidate);
                    }
                    if(err==HHSM_OK)
                    {
                        candidate->generation++;
                        if(candidate->generation==0U)
                        {
                            candidate->generation=1U;
                        }
                        candidate->modified_ms=now;
                        *record=*candidate;
                        hhsm_object_attributes_from_record(record,out_attributes);
                    }
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    hsecure_zero(candidate,sizeof(*candidate));
    state->services.free(candidate,state->services.mem_usr);
    return err;
}

static hhsm_error_t hhsm_mock_object_export(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL) || (output_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *output_length=0U;
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_object_record_t *record=NULL;
            err=hhsm_mock_object_lookup_locked(state,slot_id,handle,&record);
            if(err==HHSM_OK)
            {
                err=hhsm_object_check_plain_export(record);
                if(err==HHSM_OK)
                {
                    *output_length=record->material_length;
                    if((output==NULL) || (output_capacity<record->material_length))
                    {
                        err=HHSM_ERR_BUFFER_TOO_SMALL;
                    }
                    else
                    {
                        if(record->material_length>0U)
                        {
                            memcpy(output,record->material,record->material_length);
                        }
                        *output_length=record->material_length;
                    }
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_object_policy_check(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,hhsm_operation_kind_t kind,hhsm_mechanism_t mechanism)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_object_record_t *record=NULL;
            err=hhsm_mock_object_lookup_locked(state,slot_id,handle,&record);
            if(err==HHSM_OK)
            {
                err=hhsm_object_check_usage(record,kind,mechanism);
            }
        }
    }
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_object_export_public_key(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL)||(output_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS)) return HHSM_ERR_PROVIDER_FAILURE;
    *output_length=0U;
    uint64_t now=hhsm_mock_now(state);
    hhsm_mock_lock(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_object_record_t snapshot;
    memset(&snapshot,0,sizeof(snapshot));
    bool have_snapshot=false;
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_object_record_t *record=NULL;
            err=hhsm_mock_object_lookup_locked(state,slot_id,handle,&record);
            if(err==HHSM_OK)
            {
                snapshot=*record;
                have_snapshot=true;
            }
        }
    }
    hhsm_mock_unlock(state);
    if(err==HHSM_OK&&have_snapshot)
    {
        err=hhsm_mech_export_public_key(&snapshot,output,output_capacity,output_length,&state->services);
    }
    if(have_snapshot) hsecure_zero(&snapshot,sizeof(snapshot));
    return err;
}

static hhsm_error_t hhsm_mock_resolve_stateful_request(const hhsm_object_operation_request_t *request,
        hhsm_mechanism_params_t *out_params,hhsm_mechanism_t *out_mechanism)
{
    if((request==NULL)||(out_params==NULL)||(out_mechanism==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    bool has_parameters=(request->struct_size==0U)||
            ((size_t)request->struct_size>=offsetof(hhsm_object_operation_request_t,parameters)+sizeof(request->parameters));
    if(has_parameters && (request->parameters!=NULL))
    {
        const hhsm_mechanism_params_t *provided=request->parameters;
        if(!hhsm_struct_size_ok(provided->struct_size,sizeof(hhsm_mechanism_params_t)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        size_t copy_size=sizeof(params);
        if((provided->struct_size!=0U)&&((size_t)provided->struct_size<copy_size))
        {
            copy_size=provided->struct_size;
        }
        memcpy(&params,provided,copy_size);
        params.struct_size=(uint32_t)sizeof(params);
    }
    if(params.mechanism==HHSM_MECH_NONE) params.mechanism=request->mechanism;
    else if((request->mechanism!=HHSM_MECH_NONE)&&(params.mechanism!=request->mechanism)) return HHSM_ERR_INVALID_ARGUMENT;
    if(params.kind==HHSM_OPERATION_KIND_NONE) params.kind=request->kind;
    else if((request->kind!=HHSM_OPERATION_KIND_NONE)&&(params.kind!=request->kind)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_error_t err=hhsm_mech_validate_params(&params);
    if(err!=HHSM_OK) return err;
    *out_params=params;
    *out_mechanism=params.mechanism;
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_state_cas_internal(hhsm_mock_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,uint64_t object_handle,uint64_t expected_generation,
        const uint8_t *data,size_t length,uint64_t *new_generation,bool allow_stateful_key)
{
    if((state==NULL)||((data==NULL)&&(length>0U))||(length>HHSM_SOFT_MAX_STATE_BYTES))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t object_id=0U;
    uint64_t updated_generation=0U;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        role=session->role;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_mock_slot_valid(state,slot_id)||!state->token_initialized[slot_id])
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_mock_object_lookup_locked(state,slot_id,object_handle,&record);
                if(err==HHSM_OK)
                {
                    if((!allow_stateful_key)&&hhsm_object_class_is_key(record->object_class))
                    {
                        err=HHSM_ERR_POLICY;
                    }
                    else if(allow_stateful_key&&record->stateful_failed)
                    {
                        err=HHSM_ERR_INVALID_STATE;
                    }
                    else
                    {
                        object_id=record->object_id;
                        if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_STATE_CONFLICT))
                        {
                            err=HHSM_ERR_CONFLICT;
                        }
                        else
                        {
                            hhsm_state_record_t *state_record=hhsm_state_record_lookup(state->states[slot_id],
                                    HHSM_SOFT_MAX_STATES,record->object_id);
                            uint64_t current_generation=(state_record!=NULL)?state_record->generation:0U;
                            if(expected_generation!=current_generation)
                            {
                                err=HHSM_ERR_CONFLICT;
                            }
                            else if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_STATE_WRITE))
                            {
                                err=HHSM_ERR_PROVIDER_FAILURE;
                            }
                            else if(current_generation==UINT64_MAX)
                            {
                                err=HHSM_ERR_INTERNAL;
                            }
                            else
                            {
                                if(state_record==NULL)
                                {
                                    state_record=hhsm_state_record_alloc(state->states[slot_id],
                                            HHSM_SOFT_MAX_STATES,record->object_id);
                                }
                                if(state_record==NULL)
                                {
                                    err=HHSM_ERR_NO_MEMORY;
                                }
                                else
                                {
                                    state_record->generation=current_generation+1U;
                                    state_record->length=length;
                                    memset(state_record->data,0,sizeof(state_record->data));
                                    if(length>0U) memcpy(state_record->data,data,length);
                                    updated_generation=state_record->generation;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_STATE_UPDATE,err,
            role,slot_id,token_id,session_id,object_id,now);
    if((err==HHSM_OK)&&(new_generation!=NULL)) *new_generation=updated_generation;
    return err;
}

static hhsm_error_t hhsm_mock_stateful_sign_impl(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_operation_request_t *request)
{
    if((usr==NULL)||(request==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if((request->output==NULL)&&(request->output_capacity>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    if((request->input==NULL)&&(request->input_length>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    if(request->input_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) return HHSM_ERR_INVALID_ARGUMENT;
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_MECHANISM)||hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS)||
            hhsm_mock_failed(state,HHSM_MOCK_FAIL_STATEFUL_SIGN)||hhsm_mock_failed(state,HHSM_MOCK_FAIL_STATE_READ))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    hhsm_mechanism_params_t params;
    hhsm_mechanism_t mechanism=HHSM_MECH_NONE;
    hhsm_error_t err=hhsm_mock_resolve_stateful_request(request,&params,&mechanism);
    if(err!=HHSM_OK) return err;
    if((params.kind!=HHSM_OPERATION_KIND_SIGN)||(!hhsm_mech_stateful_handles(mechanism)))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    uint64_t now=hhsm_mock_now(state);
    hhsm_object_record_t *snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    uint8_t *state_copy=(uint8_t *)state->services.alloc(HHSM_SOFT_MAX_STATE_BYTES,state->services.mem_usr);
    uint8_t *new_state=(uint8_t *)state->services.alloc(HHSM_SOFT_MAX_STATE_BYTES,state->services.mem_usr);
    if((snapshot==NULL)||(state_copy==NULL)||(new_state==NULL))
    {
        if(snapshot!=NULL) { hsecure_zero(snapshot,sizeof(*snapshot)); state->services.free(snapshot,state->services.mem_usr); }
        if(state_copy!=NULL) { hsecure_zero(state_copy,HHSM_SOFT_MAX_STATE_BYTES); state->services.free(state_copy,state->services.mem_usr); }
        if(new_state!=NULL) { hsecure_zero(new_state,HHSM_SOFT_MAX_STATE_BYTES); state->services.free(new_state,state->services.mem_usr); }
        return HHSM_ERR_NO_MEMORY;
    }
    memset(snapshot,0,sizeof(*snapshot));
    memset(state_copy,0,HHSM_SOFT_MAX_STATE_BYTES);
    memset(new_state,0,HHSM_SOFT_MAX_STATE_BYTES);
    size_t state_len=0U;
    uint64_t state_gen=0U;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t object_id=0U;
    bool in_range=false;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        role=session->role;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_mock_slot_valid(state,slot_id)||!state->token_initialized[slot_id])
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_mock_object_lookup_locked(state,slot_id,handle,&record);
                if(err==HHSM_OK)
                {
                    if(record->object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY) err=HHSM_ERR_POLICY;
                    else if(record->algorithm!=mechanism) err=HHSM_ERR_POLICY;
                    else if(record->stateful_failed) err=HHSM_ERR_INVALID_STATE;
                    else if(!hhsm_mech_policy_allows(record->algorithm,state->config.mechanism_flags)) err=HHSM_ERR_POLICY;
                    else
                    {
                        err=hhsm_object_check_usage(record,HHSM_OPERATION_KIND_SIGN,mechanism);
                        if(err==HHSM_OK)
                        {
                            *snapshot=*record;
                            object_id=record->object_id;
                            hhsm_state_record_t *state_record=hhsm_state_record_lookup(state->states[slot_id],
                                    HHSM_SOFT_MAX_STATES,record->object_id);
                            if(state_record!=NULL)
                            {
                                state_gen=state_record->generation;
                                state_len=state_record->length;
                                if(state_len>0U) memcpy(state_copy,state_record->data,state_len);
                            }
                        }
                    }
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    size_t signature_length=0U,new_state_length=0U;
    if(err==HHSM_OK)
    {
        err=hhsm_mech_stateful_sign_core(snapshot,&params,request->input,request->input_length,
                state_gen,state_copy,state_len,request->output,request->output_capacity,&signature_length,
                new_state,HHSM_SOFT_MAX_STATE_BYTES,&new_state_length);
    }
    if(err==HHSM_OK)
    {
        uint64_t new_generation=0U;
        err=hhsm_mock_state_cas_internal(state,session_usr,session_id,handle,state_gen,
                new_state,new_state_length,&new_generation,true);
        if(err==HHSM_OK)
        {
            if(request->output_length!=NULL) *request->output_length=signature_length;
        }
        else
        {
            if((request->output!=NULL)&&(request->output_capacity>0U)) hsecure_zero(request->output,request->output_capacity);
            if(request->output_length!=NULL) *request->output_length=0U;
            if(err!=HHSM_ERR_CONFLICT)
            {
                hhsm_mock_lock(state);
                hhsm_mock_session_t *sess=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
                if(sess!=NULL)
                {
                    hhsm_slot_id_t sid=sess->slot_id;
                    if(hhsm_mock_slot_valid(state,sid)&&state->token_initialized[sid])
                    {
                        hhsm_object_record_t *record=NULL;
                        if(hhsm_mock_object_lookup_locked(state,sid,handle,&record)==HHSM_OK)
                        {
                            record->stateful_failed=true;
                        }
                    }
                }
                hhsm_mock_unlock(state);
            }
        }
    }
    else
    {
        if((request->output!=NULL)&&(request->output_capacity>0U)) hsecure_zero(request->output,request->output_capacity);
        if(request->output_length!=NULL) *request->output_length=0U;
    }
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_OBJECT_USE,err,
            role,slot_id,token_id,session_id,object_id,now);
    hsecure_zero(snapshot,sizeof(*snapshot));
    hsecure_zero(state_copy,HHSM_SOFT_MAX_STATE_BYTES);
    hsecure_zero(new_state,HHSM_SOFT_MAX_STATE_BYTES);
    state->services.free(snapshot,state->services.mem_usr);
    state->services.free(state_copy,state->services.mem_usr);
    state->services.free(new_state,state->services.mem_usr);
    return err;
}

static hhsm_error_t hhsm_mock_stateful_info_impl(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,hhsm_stateful_signature_info_t *info)
{
    if((usr==NULL)||(info==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    memset(info,0,sizeof(*info));
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS)||hhsm_mock_failed(state,HHSM_MOCK_FAIL_STATE_READ))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    hhsm_object_record_t *snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    uint8_t *state_copy=(uint8_t *)state->services.alloc(HHSM_SOFT_MAX_STATE_BYTES,state->services.mem_usr);
    if((snapshot==NULL)||(state_copy==NULL))
    {
        if(snapshot!=NULL) { hsecure_zero(snapshot,sizeof(*snapshot)); state->services.free(snapshot,state->services.mem_usr); }
        if(state_copy!=NULL) { hsecure_zero(state_copy,HHSM_SOFT_MAX_STATE_BYTES); state->services.free(state_copy,state->services.mem_usr); }
        return HHSM_ERR_NO_MEMORY;
    }
    memset(snapshot,0,sizeof(*snapshot));
    memset(state_copy,0,HHSM_SOFT_MAX_STATE_BYTES);
    size_t state_len=0U;
    uint64_t state_gen=0U;
    hhsm_object_id_t object_id=0U;
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_mock_slot_valid(state,slot_id)||!state->token_initialized[slot_id])
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_mock_object_lookup_locked(state,slot_id,handle,&record);
                if(err==HHSM_OK)
                {
                    if((record->object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY)||
                            !hhsm_mech_stateful_handles(record->algorithm))
                    {
                        err=HHSM_ERR_NOT_SUPPORTED;
                    }
                    else
                    {
                        *snapshot=*record;
                        object_id=record->object_id;
                        hhsm_state_record_t *state_record=hhsm_state_record_lookup(state->states[slot_id],
                                HHSM_SOFT_MAX_STATES,record->object_id);
                        if(state_record!=NULL)
                        {
                            state_gen=state_record->generation;
                            state_len=state_record->length;
                            if(state_len>0U) memcpy(state_copy,state_record->data,state_len);
                        }
                    }
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    if(err==HHSM_OK)
    {
        err=hhsm_mech_stateful_check_state(snapshot,object_id,state_gen,state_copy,state_len,info);
    }
    hsecure_zero(snapshot,sizeof(*snapshot));
    hsecure_zero(state_copy,HHSM_SOFT_MAX_STATE_BYTES);
    state->services.free(snapshot,state->services.mem_usr);
    state->services.free(state_copy,state->services.mem_usr);
    return err;
}

static hhsm_error_t hhsm_mock_state_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle)
{
    if(usr==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_mock_slot_valid(state,slot_id)||!state->token_initialized[slot_id])
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_mock_object_lookup_locked(state,slot_id,object_handle,&record);
                if(err==HHSM_OK)
                {
                    if(hhsm_object_class_is_key(record->object_class))
                    {
                        err=HHSM_ERR_POLICY;
                    }
                    else
                    {
                        record->state_refs++;
                    }
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_state_read(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle,uint8_t *data,size_t *length,uint64_t *generation)
{
    if((usr==NULL)||(length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_STATE_READ)) return HHSM_ERR_PROVIDER_FAILURE;
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_mock_slot_valid(state,slot_id)||!state->token_initialized[slot_id])
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_mock_object_lookup_locked(state,slot_id,object_handle,&record);
                if((err==HHSM_OK)&&hhsm_object_class_is_key(record->object_class))
                {
                    err=HHSM_ERR_POLICY;
                }
                if(err==HHSM_OK)
                {
                    hhsm_state_record_t *state_record=hhsm_state_record_lookup(state->states[slot_id],
                            HHSM_SOFT_MAX_STATES,record->object_id);
                    size_t current_length=(state_record!=NULL)?state_record->length:0U;
                    uint64_t current_generation=(state_record!=NULL)?state_record->generation:0U;
                    if(generation!=NULL) *generation=current_generation;
                    if(data==NULL) *length=current_length;
                    else if(*length<current_length)
                    {
                        *length=current_length;
                        err=HHSM_ERR_BUFFER_TOO_SMALL;
                    }
                    else
                    {
                        if(current_length>0U) memcpy(data,state_record->data,current_length);
                        *length=current_length;
                    }
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_state_compare_and_swap(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle,uint64_t expected_generation,const uint8_t *data,size_t length,
        uint64_t *new_generation)
{
    return hhsm_mock_state_cas_internal((hhsm_mock_state_t *)usr,session_usr,session_id,object_handle,
            expected_generation,data,length,new_generation,false);
}

static hhsm_error_t hhsm_mock_state_release(void *usr,uint64_t object_handle)
{
    if((usr==NULL)||(object_handle==0U)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    hhsm_slot_id_t slot_id=0U;
    size_t index=0U;
    uint32_t handle_generation=0U;
    if(hhsm_object_handle_decode(object_handle,&slot_id,&index,&handle_generation)!=HHSM_OK)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_mock_lock(state);
    if(hhsm_mock_slot_valid(state,slot_id))
    {
        hhsm_object_record_t *record=hhsm_object_record_lookup(state->objects[slot_id],
                HHSM_MOCK_MAX_OBJECTS,slot_id,object_handle);
        if((record!=NULL)&&(record->state_refs>0U)) record->state_refs--;
    }
    hhsm_mock_unlock(state);
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_object_stateful_sign(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_operation_request_t *request)
{
    return hhsm_mock_stateful_sign_impl(usr,session_usr,session_id,handle,request);
}

static hhsm_error_t hhsm_mock_object_stateful_info(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,hhsm_stateful_signature_info_t *info)
{
    return hhsm_mock_stateful_info_impl(usr,session_usr,session_id,handle,info);
}

static hhsm_error_t hhsm_mock_object_use(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_operation_request_t *request)
{
    if((usr==NULL) || (request==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    {
        hhsm_mechanism_t detect_mech=request->mechanism;
        hhsm_operation_kind_t detect_kind=request->kind;
        bool has_parameters=(request->struct_size==0U)||
                ((size_t)request->struct_size>=offsetof(hhsm_object_operation_request_t,parameters)+sizeof(request->parameters));
        if(has_parameters && (request->parameters!=NULL))
        {
            if(request->parameters->mechanism!=HHSM_MECH_NONE) detect_mech=request->parameters->mechanism;
            if(request->parameters->kind!=HHSM_OPERATION_KIND_NONE) detect_kind=request->parameters->kind;
        }
        if((detect_kind==HHSM_OPERATION_KIND_SIGN)&&hhsm_mech_stateful_handles(detect_mech))
        {
            return hhsm_mock_stateful_sign_impl(usr,session_usr,session_id,handle,request);
        }
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_MECHANISM)||hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t object_id=0U;
    hhsm_object_record_t snapshot;
    memset(&snapshot,0,sizeof(snapshot));
    bool have_snapshot=false;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        role=session->role;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_object_record_t *record=NULL;
            err=hhsm_mock_object_lookup_locked(state,slot_id,handle,&record);
            if(err==HHSM_OK)
            {
                err=hhsm_object_check_usage(record,request->kind,request->mechanism);
                if(err==HHSM_OK)
                {
                    if(!hhsm_mech_lookup_info(request->mechanism,NULL))
                    {
                        err=HHSM_ERR_NOT_SUPPORTED;
                    }
                    else
                    {
                        const hhsm_mechanism_params_t *provided=NULL;
                        bool has_parameters_field=(request->struct_size==0U) ||
                                ((size_t)request->struct_size>=offsetof(hhsm_object_operation_request_t,parameters)+
                                 sizeof(request->parameters));
                        if(has_parameters_field)
                        {
                            provided=request->parameters;
                        }
                        if((provided!=NULL)&&
                                (!hhsm_struct_size_ok(provided->struct_size,sizeof(hhsm_mechanism_params_t))))
                        {
                            err=HHSM_ERR_INVALID_ARGUMENT;
                        }
                        else
                        {
                            bool policy_ok=hhsm_mech_policy_allows(request->mechanism,state->config.mechanism_flags);
                            if(policy_ok&&provided!=NULL)
                            {
                                policy_ok=hhsm_mech_hash_policy_allows(provided->hash,state->config.mechanism_flags)&&
                                          hhsm_mech_hash_policy_allows(provided->mgf_hash,state->config.mechanism_flags)&&
                                          hhsm_mech_hash_policy_allows(provided->prf_hash,state->config.mechanism_flags);
                            }
                            if(!policy_ok)
                            {
                                err=HHSM_ERR_POLICY;
                            }
                            else
                            {
                                snapshot=*record;
                                object_id=record->object_id;
                                have_snapshot=true;
                            }
                        }
                    }
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    if(err==HHSM_OK&&have_snapshot)
    {
        err=hhsm_mech_execute_once(&snapshot,request,&state->services);
    }
    if(have_snapshot) hsecure_zero(&snapshot,sizeof(snapshot));
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_OBJECT_USE,err,
                    role,slot_id,token_id,session_id,object_id,now);
    return err;
}

static hhsm_provider_mech_op_t *hhsm_mock_mech_op_in_range(hhsm_mock_state_t *state,void *operation_usr)
{
    if((state==NULL)||(operation_usr==NULL)) return NULL;
    uintptr_t base=(uintptr_t)(void *)&state->mech_ops[0];
    uintptr_t address=(uintptr_t)operation_usr;
    if((address<base)||((address-base)>=sizeof(state->mech_ops))) return NULL;
    size_t offset=(size_t)(address-base);
    if((offset%sizeof(hhsm_provider_mech_op_t))!=0U) return NULL;
    return (hhsm_provider_mech_op_t *)operation_usr;
}

static hhsm_error_t hhsm_mock_mechanism_get_info(void *usr,hhsm_mechanism_t mechanism,hhsm_mechanism_info_t *info)
{
    if((usr==NULL)||(info==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_mech_lookup_info(mechanism,info)) return HHSM_ERR_NOT_SUPPORTED;
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_mechanism_operation_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_mechanism_params_t *params,void **out_operation_usr)
{
    if((usr==NULL)||(params==NULL)||(out_operation_usr==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *out_operation_usr=NULL;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_MECHANISM)) return HHSM_ERR_PROVIDER_FAILURE;
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_mechanism_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->flags&~HHSM_PARAM_FLAG_MASK)!=0U) return HHSM_ERR_INVALID_ARGUMENT;
    if(!hhsm_mech_lookup_info(params->mechanism,NULL)) return HHSM_ERR_NOT_SUPPORTED;
    if(!hhsm_mech_params_policy_allows(params,state->config.mechanism_flags)) return HHSM_ERR_POLICY;
    if(!hhsm_mech_is_supported_kind(params->mechanism,params->kind)) return HHSM_ERR_INVALID_ARGUMENT;
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_mock_lock(state);
    hhsm_error_t err=HHSM_OK;
    hhsm_object_record_t snapshot;
    memset(&snapshot,0,sizeof(snapshot));
    bool have_snapshot=false;
    hhsm_provider_mech_op_t *slot=NULL;
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(handle!=0U)
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_mock_object_lookup_locked(state,slot_id,handle,&record);
                if(err==HHSM_OK)
                {
                    err=hhsm_object_check_usage(record,params->kind,params->mechanism);
                    if(err==HHSM_OK)
                    {
                        snapshot=*record;
                        have_snapshot=true;
                    }
                }
            }
            else if(hhsm_mech_requires_key(params->mechanism))
            {
                err=HHSM_ERR_INVALID_ARGUMENT;
            }
            if(err==HHSM_OK)
            {
                for(size_t i=0;i<HHSM_MOCK_MAX_MECHANISM_OPERATIONS;i++)
                {
                    if(!state->mech_ops[i].in_use)
                    {
                        slot=&state->mech_ops[i];
                        break;
                    }
                }
                if(slot==NULL) err=HHSM_ERR_BUSY;
                else
                {
                    memset(slot,0,sizeof(*slot));
                    slot->in_use=true;
                    slot->busy=true;
                    slot->session_usr=session_usr;
                    slot->session_id=session_id;
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    if(err==HHSM_OK&&slot!=NULL)
    {
        err=hhsm_mech_context_init(&slot->context,have_snapshot?&snapshot:NULL,params,&state->services);
        if(err!=HHSM_OK)
        {
            hhsm_mock_lock(state);
            slot->in_use=false;
            slot->busy=false;
            hhsm_mock_unlock(state);
        }
        else
        {
            hhsm_mock_lock(state);
            slot->busy=false;
            hhsm_mock_unlock(state);
            *out_operation_usr=slot;
        }
    }
    if(have_snapshot) hsecure_zero(&snapshot,sizeof(snapshot));
    return err;
}

static hhsm_error_t hhsm_mock_mechanism_operation_update(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *operation_usr,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL)||(operation_usr==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_MECHANISM)) return HHSM_ERR_PROVIDER_FAILURE;
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_mock_lock(state);
    hhsm_provider_mech_op_t *slot=hhsm_mock_mech_op_in_range(state,operation_usr);
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(slot==NULL) err=HHSM_ERR_INVALID_HANDLE;
    else if(session==NULL) err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    else if((!slot->in_use)||(slot->session_usr!=session_usr)||(slot->session_id!=session_id)) err=HHSM_ERR_INVALID_HANDLE;
    else if(slot->busy) err=HHSM_ERR_BUSY;
    else
    {
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK) slot->busy=true;
    }
    hhsm_mock_unlock(state);
    if(err!=HHSM_OK) return err;
    err=hhsm_mech_context_update(&slot->context,input,input_length,output,output_capacity,output_length);
    hhsm_mock_lock(state);
    slot->busy=false;
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_mechanism_operation_final(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *operation_usr,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL)||(operation_usr==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_mock_lock(state);
    hhsm_provider_mech_op_t *slot=hhsm_mock_mech_op_in_range(state,operation_usr);
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(slot==NULL) err=HHSM_ERR_INVALID_HANDLE;
    else if(session==NULL) err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    else if((!slot->in_use)||(slot->session_usr!=session_usr)||(slot->session_id!=session_id)) err=HHSM_ERR_INVALID_HANDLE;
    else if(slot->busy) err=HHSM_ERR_BUSY;
    else
    {
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK) slot->busy=true;
    }
    hhsm_mock_unlock(state);
    if(err!=HHSM_OK) return err;
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_MECHANISM))
    {
        err=HHSM_ERR_PROVIDER_FAILURE;
    }
    else
    {
        err=hhsm_mech_context_final(&slot->context,output,output_capacity,output_length);
    }
    hhsm_mech_context_cleanup(&slot->context);
    hhsm_mock_lock(state);
    slot->in_use=false;
    slot->busy=false;
    slot->session_usr=NULL;
    slot->session_id=0U;
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_mechanism_operation_abort(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *operation_usr)
{
    (void)session_usr; (void)session_id;
    if((usr==NULL)||(operation_usr==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    hhsm_mock_lock(state);
    hhsm_provider_mech_op_t *slot=hhsm_mock_mech_op_in_range(state,operation_usr);
    hhsm_error_t err=HHSM_OK;
    if(slot==NULL) err=HHSM_ERR_INVALID_HANDLE;
    else if(!slot->in_use) err=HHSM_OK;
    else if(slot->busy) err=HHSM_ERR_BUSY;
    else slot->busy=true;
    if(err==HHSM_OK&&slot!=NULL&&!slot->in_use)
    {
        hhsm_mock_unlock(state);
        return HHSM_OK;
    }
    hhsm_mock_unlock(state);
    if(err!=HHSM_OK) return err;
    hhsm_mech_context_cleanup(&slot->context);
    hhsm_mock_lock(state);
    slot->in_use=false;
    slot->busy=false;
    slot->session_usr=NULL;
    slot->session_id=0U;
    hhsm_mock_unlock(state);
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_object_wrap(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,uint64_t target_handle,uint8_t *output,size_t output_capacity,
        size_t *output_length)
{
    if((usr==NULL) || (output_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *output_length=0U;
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_WRAP) ||
            hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_object_record_t *wrapping_key=NULL;
            hhsm_object_record_t *target=NULL;
            err=hhsm_mock_object_lookup_locked(state,slot_id,wrapping_key_handle,&wrapping_key);
            if(err==HHSM_OK)
            {
                err=hhsm_mock_object_lookup_locked(state,slot_id,target_handle,&target);
            }
            if(err==HHSM_OK)
            {
                err=hhsm_object_wrap_record(wrapping_key,target,output,output_capacity,output_length);
            }
        }
    }
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_object_unwrap(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,const hhsm_object_template_t *params,const uint8_t *wrapped,
        size_t wrapped_length,uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (wrapped==NULL) || (out_handle==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_WRAP) ||
            hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_object_record_t *wrapping_key=NULL;
            err=hhsm_mock_object_lookup_locked(state,slot_id,wrapping_key_handle,&wrapping_key);
            if(err==HHSM_OK)
            {
                hhsm_object_record_t unwrapped;
                memset(&unwrapped,0,sizeof(unwrapped));
                err=hhsm_object_unwrap_record(wrapping_key,wrapped,wrapped_length,&unwrapped);
                if(err==HHSM_OK)
                {
                    if((params!=NULL) &&
                            ((params->object_class!=HHSM_OBJECT_CLASS_NONE) &&
                             (params->object_class!=unwrapped.object_class)))
                    {
                        err=HHSM_ERR_INVALID_ARGUMENT;
                    }
                    if((err==HHSM_OK) && (params!=NULL))
                    {
                        if(params->label[0]!='\0')
                        {
                            memset(unwrapped.label,0,sizeof(unwrapped.label));
                            memcpy(unwrapped.label,params->label,sizeof(unwrapped.label));
                        }
                        if(params->id_length>0U)
                        {
                            if(params->id_length>HHSM_OBJECT_ID_MAX)
                            {
                                err=HHSM_ERR_INVALID_ARGUMENT;
                            }
                            else
                            {
                                memset(unwrapped.id,0,sizeof(unwrapped.id));
                                memcpy(unwrapped.id,params->id,params->id_length);
                                unwrapped.id_length=params->id_length;
                            }
                        }
                    }
                    if(err==HHSM_OK)
                    {
                        unwrapped.generation=1U;
                        err=hhsm_object_normalize_record(&unwrapped,unwrapped.material,
                                                         unwrapped.material_length,false,now);
                    }
                    if(err==HHSM_OK)
                    {
                        if((unwrapped.object_class==HHSM_OBJECT_CLASS_SECRET_KEY)||
                                (unwrapped.object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY)||
                                (unwrapped.object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY))
                        {
                            err=hhsm_mech_validate_key(&unwrapped);
                        }
                    }
                    if(err==HHSM_OK)
                    {
                        hhsm_error_t alloc_error=HHSM_OK;
                        hhsm_object_record_t *stored=hhsm_object_record_alloc(state->objects[slot_id],
                                HHSM_MOCK_MAX_OBJECTS,slot_id,&state->next_object_id[slot_id],
                                out_handle,&alloc_error);
                        if(stored==NULL)
                        {
                            err=alloc_error;
                        }
                        else
                        {
                            uint64_t stored_id=stored->object_id;
                            uint32_t stored_handle_generation=stored->handle_generation;
                            *stored=unwrapped;
                            stored->in_use=true;
                            stored->object_id=stored_id;
                            stored->handle_generation=stored_handle_generation;
                            stored->handle_refs=1U;
                            hhsm_object_attributes_from_record(stored,out_attributes);
                        }
                    }
                    hsecure_zero(&unwrapped,sizeof(unwrapped));
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_has_mechanism(void *usr,hhsm_mechanism_t mechanism,bool *supported)
{
    if((usr==NULL) || (supported==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *supported=hhsm_mech_policy_allows(mechanism,state->config.mechanism_flags);
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_async_submit(void *usr,const hhsm_operation_request_t *request,void **out_operation_usr)
{
    if((usr==NULL) || (request==NULL) || (out_operation_usr==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_ASYNC_SUBMIT))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    if(!state->config.enable_async)
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    uint64_t now=hhsm_mock_now(state);
    hhsm_error_t err=HHSM_OK;
    hhsm_mock_operation_t *operation=NULL;
    hhsm_mock_lock(state);
    for(size_t i=0;i<HHSM_MOCK_MAX_OPERATIONS;i++)
    {
        if(!state->operations[i].in_use)
        {
            operation=&state->operations[i];
            break;
        }
    }
    if(operation==NULL)
    {
        err=HHSM_ERR_NO_MEMORY;
    }
    else
    {
        memset(operation,0,sizeof(*operation));
        operation->in_use=true;
        operation->cancel_supported=state->config.async_cancel_supported;
        operation->state=HHSM_OPERATION_PENDING;
        operation->result=state->config.async_result;
        operation->ready_ms=hhsm_time_add_saturate(now,state->config.async_delay_ms);
        *out_operation_usr=operation;
    }
    hhsm_mock_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_OPERATION_SUBMIT,err,HHSM_ROLE_PUBLIC,
                    request->slot_id,0U,request->session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_mock_async_poll(void *usr,void *operation_usr,hhsm_operation_status_t *status)
{
    if((usr==NULL) || (status==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_ASYNC_POLL))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    hhsm_mock_operation_t *operation=hhsm_mock_operation_in_range(state,operation_usr);
    if((operation==NULL) || (!operation->in_use))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_mock_lock(state);
    if((operation->state==HHSM_OPERATION_PENDING) && (now>=operation->ready_ms))
    {
        operation->state=(operation->result==HHSM_OK)?HHSM_OPERATION_COMPLETED:HHSM_OPERATION_FAILED;
    }
    memset(status,0,sizeof(*status));
    status->struct_size=(uint32_t)sizeof(*status);
    status->state=operation->state;
    status->result=operation->result;
    hhsm_mock_unlock(state);
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_async_cancel(void *usr,void *operation_usr)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_ASYNC_CANCEL))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    hhsm_mock_operation_t *operation=hhsm_mock_operation_in_range(state,operation_usr);
    if((operation==NULL) || (!operation->in_use))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_mock_lock(state);
    hhsm_error_t err=HHSM_OK;
    if(!operation->cancel_supported)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else if(operation->state!=HHSM_OPERATION_PENDING)
    {
        err=HHSM_ERR_INVALID_STATE;
    }
    else
    {
        operation->state=HHSM_OPERATION_CANCELLED;
        operation->result=HHSM_ERR_OPERATION_CANCELLED;
    }
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_async_release(void *usr,void *operation_usr)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_ASYNC_RELEASE))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    hhsm_mock_operation_t *operation=hhsm_mock_operation_in_range(state,operation_usr);
    if((operation==NULL) || (!operation->in_use))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_mock_lock(state);
    hsecure_zero(operation,sizeof(*operation));
    hhsm_mock_unlock(state);
    return HHSM_OK;
}


static hhsm_provider_hpke_op_t *hhsm_mock_hpke_in_range(hhsm_mock_state_t *state,void *context)
{
    if((state==NULL)||(context==NULL)) return NULL;
    uintptr_t base=(uintptr_t)(void *)&state->hpke_ops[0];
    uintptr_t address=(uintptr_t)context;
    if((address<base)||((address-base)>=sizeof(state->hpke_ops))) return NULL;
    size_t offset=(size_t)(address-base);
    if((offset%sizeof(hhsm_provider_hpke_op_t))!=0U) return NULL;
    return (hhsm_provider_hpke_op_t *)context;
}

static hhsm_provider_hpke_op_t *hhsm_mock_hpke_slot_alloc_locked(hhsm_mock_state_t *state,
        void *session_usr,hhsm_session_id_t session_id,bool sender)
{
    for(size_t i=0;i<HHSM_MOCK_MAX_HPKE_CONTEXTS;i++)
    {
        if(!state->hpke_ops[i].in_use)
        {
            hhsm_provider_hpke_op_t *slot=&state->hpke_ops[i];
            memset(slot,0,sizeof(*slot));
            slot->in_use=true;
            slot->busy=true;
            slot->sender=sender;
            slot->session_usr=session_usr;
            slot->session_id=session_id;
            return slot;
        }
    }
    return NULL;
}

static hhsm_error_t hhsm_mock_hpke_sender_setup(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t recipient_handle,uint64_t sender_handle,const hhsm_hpke_params_t *params,
        uint8_t *enc,size_t enc_capacity,size_t *enc_length,void **out_context)
{
    if((usr==NULL)||(params==NULL)||(enc_length==NULL)||(out_context==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_context=NULL;
    *enc_length=0U;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_MECHANISM)||hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_object_record_t *recipient_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    hhsm_object_record_t *sender_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    if((recipient_snapshot==NULL)||(sender_snapshot==NULL))
    {
        if(recipient_snapshot!=NULL) state->services.free(recipient_snapshot,state->services.mem_usr);
        if(sender_snapshot!=NULL) state->services.free(sender_snapshot,state->services.mem_usr);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(recipient_snapshot,0,sizeof(*recipient_snapshot));
    memset(sender_snapshot,0,sizeof(*sender_snapshot));
    bool have_sender=false;
    hhsm_provider_hpke_op_t *slot=NULL;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_slot_id_t slot_id=session->slot_id;
            if(!hhsm_mech_policy_allows(HHSM_MECH_HPKE,state->config.mechanism_flags))
            {
                err=HHSM_ERR_POLICY;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_mock_object_lookup_locked(state,slot_id,recipient_handle,&record);
                if(err==HHSM_OK)
                {
                    err=hhsm_object_check_usage(record,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_HPKE);
                    if(err==HHSM_OK) *recipient_snapshot=*record;
                }
                if((err==HHSM_OK)&&(sender_handle!=0U))
                {
                    err=hhsm_mock_object_lookup_locked(state,slot_id,sender_handle,&record);
                    if(err==HHSM_OK)
                    {
                        err=hhsm_object_check_usage(record,HHSM_OPERATION_KIND_DERIVE,HHSM_MECH_HPKE);
                        if(err==HHSM_OK)
                        {
                            *sender_snapshot=*record;
                            have_sender=true;
                        }
                    }
                }
                if(err==HHSM_OK)
                {
                    slot=hhsm_mock_hpke_slot_alloc_locked(state,session_usr,session_id,true);
                    if(slot==NULL) err=HHSM_ERR_BUSY;
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    if(err==HHSM_OK)
    {
        err=hhsm_mech_hpke_sender_setup(&slot->context,recipient_snapshot,have_sender?sender_snapshot:NULL,
                params,enc,enc_capacity,enc_length);
        if(err!=HHSM_OK)
        {
            hhpke_cleanup_ex(&slot->context);
            hhsm_mock_lock(state);
            hsecure_zero(slot,sizeof(*slot));
            hhsm_mock_unlock(state);
        }
        else
        {
            hhsm_mock_lock(state);
            slot->busy=false;
            hhsm_mock_unlock(state);
            *out_context=slot;
        }
    }
    hsecure_zero(recipient_snapshot,sizeof(*recipient_snapshot));
    hsecure_zero(sender_snapshot,sizeof(*sender_snapshot));
    state->services.free(recipient_snapshot,state->services.mem_usr);
    state->services.free(sender_snapshot,state->services.mem_usr);
    return err;
}

static hhsm_error_t hhsm_mock_hpke_receiver_setup(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t recipient_handle,uint64_t sender_handle,const hhsm_hpke_params_t *params,
        const uint8_t *enc,size_t enc_length,void **out_context)
{
    if((usr==NULL)||(params==NULL)||(out_context==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *out_context=NULL;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_MECHANISM)||hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_object_record_t *recipient_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    hhsm_object_record_t *sender_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    if((recipient_snapshot==NULL)||(sender_snapshot==NULL))
    {
        if(recipient_snapshot!=NULL) state->services.free(recipient_snapshot,state->services.mem_usr);
        if(sender_snapshot!=NULL) state->services.free(sender_snapshot,state->services.mem_usr);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(recipient_snapshot,0,sizeof(*recipient_snapshot));
    memset(sender_snapshot,0,sizeof(*sender_snapshot));
    bool have_sender=false;
    hhsm_provider_hpke_op_t *slot=NULL;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_slot_id_t slot_id=session->slot_id;
            if(!hhsm_mech_policy_allows(HHSM_MECH_HPKE,state->config.mechanism_flags))
            {
                err=HHSM_ERR_POLICY;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_mock_object_lookup_locked(state,slot_id,recipient_handle,&record);
                if(err==HHSM_OK)
                {
                    err=hhsm_object_check_usage(record,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_HPKE);
                    if(err==HHSM_OK) *recipient_snapshot=*record;
                }
                if((err==HHSM_OK)&&(sender_handle!=0U))
                {
                    err=hhsm_mock_object_lookup_locked(state,slot_id,sender_handle,&record);
                    if(err==HHSM_OK)
                    {
                        err=hhsm_object_check_usage(record,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_HPKE);
                        if(err==HHSM_OK)
                        {
                            *sender_snapshot=*record;
                            have_sender=true;
                        }
                    }
                }
                if(err==HHSM_OK)
                {
                    slot=hhsm_mock_hpke_slot_alloc_locked(state,session_usr,session_id,false);
                    if(slot==NULL) err=HHSM_ERR_BUSY;
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    if(err==HHSM_OK)
    {
        err=hhsm_mech_hpke_receiver_setup(&slot->context,recipient_snapshot,
                have_sender?sender_snapshot:NULL,params,enc,enc_length);
        if(err!=HHSM_OK)
        {
            hhpke_cleanup_ex(&slot->context);
            hhsm_mock_lock(state);
            hsecure_zero(slot,sizeof(*slot));
            hhsm_mock_unlock(state);
        }
        else
        {
            hhsm_mock_lock(state);
            slot->busy=false;
            hhsm_mock_unlock(state);
            *out_context=slot;
        }
    }
    hsecure_zero(recipient_snapshot,sizeof(*recipient_snapshot));
    hsecure_zero(sender_snapshot,sizeof(*sender_snapshot));
    state->services.free(recipient_snapshot,state->services.mem_usr);
    state->services.free(sender_snapshot,state->services.mem_usr);
    return err;
}

static hhsm_error_t hhsm_mock_hpke_lookup_locked(hhsm_mock_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,void *context,uint64_t now,hhsm_provider_hpke_op_t **out_slot)
{
    if((state==NULL)||(context==NULL)||(out_slot==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *out_slot=NULL;
    bool in_range=false;
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL) return in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    hhsm_error_t err=hhsm_mock_session_require_user_locked(state,session,now,true);
    if(err!=HHSM_OK) return err;
    hhsm_provider_hpke_op_t *slot=hhsm_mock_hpke_in_range(state,context);
    if(slot==NULL) return HHSM_ERR_INVALID_HANDLE;
    if((!slot->in_use)||(slot->session_usr!=session_usr)||(slot->session_id!=session_id))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(slot->busy) return HHSM_ERR_BUSY;
    slot->busy=true;
    *out_slot=slot;
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_hpke_seal(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *context,const uint8_t *aad,size_t aad_length,
        const uint8_t *plaintext,size_t plaintext_length,
        uint8_t *ciphertext,size_t ciphertext_capacity,size_t *ciphertext_length)
{
    if((usr==NULL)||(context==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_MECHANISM)) return HHSM_ERR_PROVIDER_FAILURE;
    uint64_t now=hhsm_mock_now(state);
    hhsm_mock_lock(state);
    hhsm_provider_hpke_op_t *slot=NULL;
    hhsm_error_t err=hhsm_mock_hpke_lookup_locked(state,session_usr,session_id,context,now,&slot);
    if((err==HHSM_OK)&&(!slot->sender)) err=HHSM_ERR_INVALID_STATE;
    hhsm_mock_unlock(state);
    if(err!=HHSM_OK) return err;
    err=hhsm_mech_hpke_seal(&slot->context,aad,aad_length,plaintext,plaintext_length,
            ciphertext,ciphertext_capacity,ciphertext_length);
    hhsm_mock_lock(state);
    slot->busy=false;
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_hpke_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *context,const uint8_t *aad,size_t aad_length,
        const uint8_t *ciphertext,size_t ciphertext_length,
        uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length)
{
    if((usr==NULL)||(context==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_MECHANISM)) return HHSM_ERR_PROVIDER_FAILURE;
    uint64_t now=hhsm_mock_now(state);
    hhsm_mock_lock(state);
    hhsm_provider_hpke_op_t *slot=NULL;
    hhsm_error_t err=hhsm_mock_hpke_lookup_locked(state,session_usr,session_id,context,now,&slot);
    if((err==HHSM_OK)&&(slot->sender)) err=HHSM_ERR_INVALID_STATE;
    hhsm_mock_unlock(state);
    if(err!=HHSM_OK) return err;
    err=hhsm_mech_hpke_open(&slot->context,aad,aad_length,ciphertext,ciphertext_length,
            plaintext,plaintext_capacity,plaintext_length);
    hhsm_mock_lock(state);
    slot->busy=false;
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_hpke_export(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *context,const uint8_t *exporter_context,size_t exporter_context_length,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL)||(context==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_MECHANISM)) return HHSM_ERR_PROVIDER_FAILURE;
    uint64_t now=hhsm_mock_now(state);
    hhsm_mock_lock(state);
    hhsm_provider_hpke_op_t *slot=NULL;
    hhsm_error_t err=hhsm_mock_hpke_lookup_locked(state,session_usr,session_id,context,now,&slot);
    hhsm_mock_unlock(state);
    if(err!=HHSM_OK) return err;
    err=hhsm_mech_hpke_export(&slot->context,exporter_context,exporter_context_length,
            output,output_capacity,output_length);
    hhsm_mock_lock(state);
    slot->busy=false;
    hhsm_mock_unlock(state);
    return err;
}

static hhsm_error_t hhsm_mock_hpke_release(void *usr,void *context)
{
    if(usr==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    hhsm_mock_lock(state);
    hhsm_provider_hpke_op_t *slot=hhsm_mock_hpke_in_range(state,context);
    hhsm_error_t err=HHSM_OK;
    if(slot==NULL) err=HHSM_ERR_INVALID_HANDLE;
    else if(!slot->in_use)
    {
        hhsm_mock_unlock(state);
        return HHSM_OK;
    }
    else if(slot->busy) err=HHSM_ERR_BUSY;
    else slot->busy=true;
    hhsm_mock_unlock(state);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhpke_cleanup_ex(&slot->context);
    hhsm_mock_lock(state);
    hsecure_zero(slot,sizeof(*slot));
    hhsm_mock_unlock(state);
    return HHSM_OK;
}

static hhsm_error_t hhsm_mock_object_wrap_ex(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,uint64_t target_handle,
        const hhsm_mechanism_params_t *mechanism_params,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL)||(output_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=0U;
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_WRAP)||hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_object_record_t *wrapping_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    hhsm_object_record_t *target_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    if((wrapping_snapshot==NULL)||(target_snapshot==NULL))
    {
        if(wrapping_snapshot!=NULL) state->services.free(wrapping_snapshot,state->services.mem_usr);
        if(target_snapshot!=NULL) state->services.free(target_snapshot,state->services.mem_usr);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(wrapping_snapshot,0,sizeof(*wrapping_snapshot));
    memset(target_snapshot,0,sizeof(*target_snapshot));
    bool have_snapshots=false;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_slot_id_t slot_id=session->slot_id;
            hhsm_object_record_t *record=NULL;
            err=hhsm_mock_object_lookup_locked(state,slot_id,wrapping_key_handle,&record);
            if(err==HHSM_OK)
            {
                *wrapping_snapshot=*record;
                err=hhsm_mock_object_lookup_locked(state,slot_id,target_handle,&record);
            }
            if(err==HHSM_OK)
            {
                *target_snapshot=*record;
                have_snapshots=true;
            }
        }
    }
    hhsm_mock_unlock(state);
    if(err==HHSM_OK&&have_snapshots)
    {
        err=hhsm_object_wrap_record_ex(wrapping_snapshot,target_snapshot,mechanism_params,
                output,output_capacity,output_length,&state->services,state->config.mechanism_flags);
    }
    hsecure_zero(wrapping_snapshot,sizeof(*wrapping_snapshot));
    hsecure_zero(target_snapshot,sizeof(*target_snapshot));
    state->services.free(wrapping_snapshot,state->services.mem_usr);
    state->services.free(target_snapshot,state->services.mem_usr);
    return err;
}

static hhsm_error_t hhsm_mock_object_unwrap_ex(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,const hhsm_mechanism_params_t *mechanism_params,
        const hhsm_object_template_t *params,const uint8_t *wrapped,size_t wrapped_length,
        uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL)||(wrapped==NULL)||(out_handle==NULL)||(out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_WRAP)||hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_object_record_t *wrapping_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    hhsm_object_record_t *unwrapped=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    if((wrapping_snapshot==NULL)||(unwrapped==NULL))
    {
        if(wrapping_snapshot!=NULL) state->services.free(wrapping_snapshot,state->services.mem_usr);
        if(unwrapped!=NULL) state->services.free(unwrapped,state->services.mem_usr);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(wrapping_snapshot,0,sizeof(*wrapping_snapshot));
    memset(unwrapped,0,sizeof(*unwrapped));
    bool have_key=false;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_object_record_t *record=NULL;
            err=hhsm_mock_object_lookup_locked(state,session->slot_id,wrapping_key_handle,&record);
            if(err==HHSM_OK)
            {
                *wrapping_snapshot=*record;
                have_key=true;
            }
        }
    }
    hhsm_mock_unlock(state);
    if(err==HHSM_OK&&have_key)
    {
        err=hhsm_object_unwrap_record_ex(wrapping_snapshot,wrapped,wrapped_length,mechanism_params,
                unwrapped,&state->services,state->config.mechanism_flags);
        if(err==HHSM_OK) err=hhsm_object_prepare_unwrapped_record(unwrapped,params,now);
    }
    if(err==HHSM_OK)
    {
        hhsm_mock_lock(state);
        session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            err=hhsm_mock_session_require_user_locked(state,session,now,true);
            if(err==HHSM_OK)
            {
                hhsm_error_t alloc_error=HHSM_OK;
                hhsm_object_record_t *stored=hhsm_object_record_alloc(state->objects[session->slot_id],
                        HHSM_MOCK_MAX_OBJECTS,session->slot_id,&state->next_object_id[session->slot_id],
                        out_handle,&alloc_error);
                if(stored==NULL) err=alloc_error;
                else
                {
                    uint64_t stored_id=stored->object_id;
                    uint32_t stored_handle_generation=stored->handle_generation;
                    *stored=*unwrapped;
                    stored->in_use=true;
                    stored->object_id=stored_id;
                    stored->handle_generation=stored_handle_generation;
                    stored->handle_refs=1U;
                    hhsm_object_attributes_from_record(stored,out_attributes);
                }
            }
        }
        hhsm_mock_unlock(state);
    }
    hsecure_zero(wrapping_snapshot,sizeof(*wrapping_snapshot));
    hsecure_zero(unwrapped,sizeof(*unwrapped));
    state->services.free(wrapping_snapshot,state->services.mem_usr);
    state->services.free(unwrapped,state->services.mem_usr);
    if(err!=HHSM_OK)
    {
        *out_handle=0U;
        hsecure_zero(out_attributes,sizeof(*out_attributes));
    }
    return err;
}

static hhsm_error_t hhsm_mock_object_derive(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t base_handle,const hhsm_object_operation_request_t *request,
        const hhsm_object_template_t *derived_template,
        uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL)||(request==NULL)||(derived_template==NULL)||(out_handle==NULL)||(out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    if(hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_CREATE)||hhsm_mock_failed(state,HHSM_MOCK_FAIL_MECHANISM)||
            hhsm_mock_failed(state,HHSM_MOCK_FAIL_OBJECT_ACCESS))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    uint64_t now=hhsm_mock_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_object_record_t *base_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    hhsm_object_record_t *derived=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    if((base_snapshot==NULL)||(derived==NULL))
    {
        if(base_snapshot!=NULL) state->services.free(base_snapshot,state->services.mem_usr);
        if(derived!=NULL) state->services.free(derived,state->services.mem_usr);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(base_snapshot,0,sizeof(*base_snapshot));
    memset(derived,0,sizeof(*derived));
    bool have_base=false;
    hhsm_mock_lock(state);
    hhsm_mock_session_t *session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        err=hhsm_mock_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_object_record_t *record=NULL;
            err=hhsm_mock_object_lookup_locked(state,session->slot_id,base_handle,&record);
            if(err==HHSM_OK)
            {
                const hhsm_mechanism_params_t *provided=NULL;
                bool has_parameters=(request->struct_size==0U)||
                        ((size_t)request->struct_size>=offsetof(hhsm_object_operation_request_t,parameters)+
                         sizeof(request->parameters));
                if(has_parameters) provided=request->parameters;
                hhsm_mechanism_t mechanism=request->mechanism;
                if((mechanism==HHSM_MECH_NONE)&&(provided!=NULL)) mechanism=provided->mechanism;
                bool policy_ok=hhsm_mech_lookup_info(mechanism,NULL)&&
                        hhsm_mech_policy_allows(mechanism,state->config.mechanism_flags);
                if(policy_ok&&(provided!=NULL))
                {
                    if(!hhsm_struct_size_ok(provided->struct_size,sizeof(hhsm_mechanism_params_t)))
                    {
                        err=HHSM_ERR_INVALID_ARGUMENT;
                        policy_ok=false;
                    }
                    else
                    {
                        policy_ok=hhsm_mech_hash_policy_allows(provided->hash,state->config.mechanism_flags)&&
                                  hhsm_mech_hash_policy_allows(provided->mgf_hash,state->config.mechanism_flags)&&
                                  hhsm_mech_hash_policy_allows(provided->prf_hash,state->config.mechanism_flags);
                    }
                }
                if(err==HHSM_OK&&!policy_ok) err=HHSM_ERR_POLICY;
                if(err==HHSM_OK)
                {
                    *base_snapshot=*record;
                    have_base=true;
                }
            }
        }
    }
    hhsm_mock_unlock(state);
    if(err==HHSM_OK&&have_base)
    {
        err=hhsm_mech_derive_to_record(base_snapshot,request,derived_template,derived,now,&state->services);
    }
    if(err==HHSM_OK)
    {
        hhsm_mock_lock(state);
        session=hhsm_mock_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            err=hhsm_mock_session_require_user_locked(state,session,now,true);
            if(err==HHSM_OK)
            {
                hhsm_error_t alloc_error=HHSM_OK;
                hhsm_object_record_t *stored=hhsm_object_record_alloc(state->objects[session->slot_id],
                        HHSM_MOCK_MAX_OBJECTS,session->slot_id,&state->next_object_id[session->slot_id],
                        out_handle,&alloc_error);
                if(stored==NULL) err=alloc_error;
                else
                {
                    uint64_t stored_id=stored->object_id;
                    uint32_t stored_handle_generation=stored->handle_generation;
                    *stored=*derived;
                    stored->in_use=true;
                    stored->object_id=stored_id;
                    stored->handle_generation=stored_handle_generation;
                    stored->handle_refs=1U;
                    hhsm_object_attributes_from_record(stored,out_attributes);
                }
            }
        }
        hhsm_mock_unlock(state);
    }
    hsecure_zero(base_snapshot,sizeof(*base_snapshot));
    hsecure_zero(derived,sizeof(*derived));
    state->services.free(base_snapshot,state->services.mem_usr);
    state->services.free(derived,state->services.mem_usr);
    if(err!=HHSM_OK)
    {
        *out_handle=0U;
        hsecure_zero(out_attributes,sizeof(*out_attributes));
    }
    return err;
}

static void hhsm_mock_destroy(void *usr)
{
    if(usr==NULL)
    {
        return;
    }
    hhsm_mock_state_t *state=(hhsm_mock_state_t *)usr;
    if(state->magic!=HHSM_MOCK_MAGIC)
    {
        return;
    }
    for(size_t i=0;i<HHSM_MOCK_MAX_MECHANISM_OPERATIONS;i++)
    {
        if(state->mech_ops[i].in_use)
        {
            hhsm_mech_context_cleanup(&state->mech_ops[i].context);
            state->mech_ops[i].in_use=false;
        }
    }
    for(size_t i=0;i<HHSM_MOCK_MAX_HPKE_CONTEXTS;i++)
    {
        if(state->hpke_ops[i].in_use)
        {
            hhpke_cleanup_ex(&state->hpke_ops[i].context);
            hsecure_zero(&state->hpke_ops[i],sizeof(state->hpke_ops[i]));
        }
    }
    hhsm_free_callback_t free_callback=state->services.free;
    void *mem_usr=state->services.mem_usr;
    state->magic=0U;
    hsecure_zero(state,sizeof(*state));
    if(free_callback!=NULL)
    {
        free_callback(state,mem_usr);
    }
}

static const hhsm_provider_ops_t hhsm_mock_ops=
{
    HHSM_PROVIDER_ABI_VERSION,
    (uint32_t)sizeof(hhsm_provider_ops_t),
    hhsm_mock_get_info,
    hhsm_mock_get_slot_list,
    hhsm_mock_get_slot_info,
    hhsm_mock_get_token_info,
    hhsm_mock_open_session,
    hhsm_mock_close_session,
    hhsm_mock_get_session_info,
    hhsm_mock_login,
    hhsm_mock_logout,
    hhsm_mock_token_init,
    hhsm_mock_token_uninit,
    hhsm_mock_token_factory_reset,
    hhsm_mock_so_pin_change,
    hhsm_mock_user_pin_set,
    hhsm_mock_user_pin_change,
    hhsm_mock_user_pin_unblock,
    hhsm_mock_has_mechanism,
    hhsm_mock_async_submit,
    hhsm_mock_async_poll,
    hhsm_mock_async_cancel,
    hhsm_mock_async_release,
    hhsm_mock_destroy,
    hhsm_mock_object_create,
    hhsm_mock_object_generate,
    hhsm_mock_object_open,
    hhsm_mock_object_get_attributes,
    hhsm_mock_object_update_attributes,
    hhsm_mock_object_find,
    hhsm_mock_object_release,
    hhsm_mock_object_destroy,
    hhsm_mock_object_copy,
    hhsm_mock_object_rotate,
    hhsm_mock_object_export,
    hhsm_mock_object_policy_check,
    hhsm_mock_object_use,
    hhsm_mock_object_wrap,
    hhsm_mock_object_unwrap,
    hhsm_mock_state_open,
    hhsm_mock_state_read,
    hhsm_mock_state_compare_and_swap,
    hhsm_mock_state_release,
    NULL,
    NULL,
    hhsm_mock_mechanism_get_info,
    hhsm_mock_object_export_public_key,
    hhsm_mock_mechanism_operation_open,
    hhsm_mock_mechanism_operation_update,
    hhsm_mock_mechanism_operation_final,
    hhsm_mock_mechanism_operation_abort,
    hhsm_mock_object_derive,
    hhsm_mock_object_wrap_ex,
    hhsm_mock_object_unwrap_ex,
    hhsm_mock_hpke_sender_setup,
    hhsm_mock_hpke_receiver_setup,
    hhsm_mock_hpke_seal,
    hhsm_mock_hpke_open,
    hhsm_mock_hpke_export,
    hhsm_mock_hpke_release,
    hhsm_mock_object_stateful_sign,
    hhsm_mock_object_stateful_info
#if HHSM_PKCS11_ENABLE
    ,NULL
#endif
    ,NULL,
    NULL
};

void hhsm_mock_config_init(hhsm_mock_config_t *config)
{
    if(config==NULL)
    {
        return;
    }
    memset(config,0,sizeof(*config));
    config->struct_size=(uint32_t)sizeof(*config);
    config->slot_count=1U;
    config->max_sessions=HHSM_MOCK_MAX_SESSIONS;
    config->session_timeout_ms=HHSM_SOFT_SESSION_TIMEOUT_MS;
    config->pin[0]='1';
    config->pin[1]='2';
    config->pin[2]='3';
    config->pin[3]='4';
    config->pin_length=4U;
    config->enable_async=false;
    config->async_cancel_supported=true;
    config->async_delay_ms=0U;
    config->async_result=HHSM_OK;
    config->mechanism_flags=HHSM_MECHANISM_POLICY_DEFAULT;
}

static void hhsm_mock_normalize_config(const hhsm_mock_config_t *input,hhsm_mock_config_t *output)
{
    hhsm_mock_config_init(output);
    if(input!=NULL)
    {
        size_t copy_size=sizeof(*output);
        if((input->struct_size!=0U)&&((size_t)input->struct_size<copy_size))
        {
            copy_size=(size_t)input->struct_size;
        }
        memcpy(output,input,copy_size);
        output->struct_size=(uint32_t)sizeof(*output);
        if((input->struct_size!=0U) &&
                ((size_t)input->struct_size<=offsetof(hhsm_mock_config_t,reserved_mechanism)))
        {
            output->mechanism_flags=0U;
            output->reserved_mechanism=0U;
        }
    }
    if(output->slot_count==0U)
    {
        output->slot_count=1U;
    }
    if(output->max_sessions==0U)
    {
        output->max_sessions=HHSM_MOCK_MAX_SESSIONS;
    }
    if(output->session_timeout_ms==0U)
    {
        output->session_timeout_ms=HHSM_SOFT_SESSION_TIMEOUT_MS;
    }
    if(output->pin_length==0U)
    {
        output->pin[0]='1';
        output->pin[1]='2';
        output->pin[2]='3';
        output->pin[3]='4';
        output->pin_length=4U;
    }
}

hhsm_error_t hhsm_mock_provider_create(hhsm_context_t *context,const hhsm_mock_config_t *config,hhsm_provider_t **out_provider)
{
    if(out_provider==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_provider=NULL;
    if((!hhsm_context_valid(context)) || ((config!=NULL) && (!hhsm_struct_size_ok(config->struct_size,offsetof(hhsm_mock_config_t,mechanism_flags)))))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_services_t services;
    hhsm_error_t err=hhsm_context_copy_services(context,&services);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_mock_config_t effective;
    hhsm_mock_normalize_config(config,&effective);
    if((effective.slot_count==0U) || (effective.slot_count>HHSM_MOCK_MAX_SLOTS)
            || (effective.max_sessions==0U) || (effective.max_sessions>HHSM_MOCK_MAX_SESSIONS)
            || (effective.session_timeout_ms==0U)
            || (effective.pin_length==0U) || (effective.pin_length>HHSM_SOFT_PIN_MAX_LENGTH)
            || ((effective.mechanism_flags&~HHSM_MECHANISM_POLICY_MASK)!=0U))
    {
        hsecure_zero(&effective,sizeof(effective));
        return HHSM_ERR_INVALID_ARGUMENT;
    }

    hhsm_mock_state_t *state=(hhsm_mock_state_t *)services.alloc(sizeof(hhsm_mock_state_t),services.mem_usr);
    if(state==NULL)
    {
        hsecure_zero(&effective,sizeof(effective));
        return HHSM_ERR_NO_MEMORY;
    }
    memset(state,0,sizeof(*state));
    state->magic=HHSM_MOCK_MAGIC;
    memcpy(&state->services,&services,sizeof(state->services));
    memcpy(&state->config,&effective,sizeof(state->config));
    memcpy(state->pin,effective.pin,effective.pin_length);
    state->pin_length=effective.pin_length;
    hsecure_zero(state->config.pin,sizeof(state->config.pin));
    state->config.pin_length=0U;
    for(uint32_t i=0;i<effective.slot_count;i++)
    {
        state->token_initialized[i]=true;
        hhsm_copy_string(state->label[i],sizeof(state->label[i]),"Mock HSM");
    }
    hsecure_zero(&effective,sizeof(effective));

    err=hhsm_context_register_provider(context,"mock",&hhsm_mock_ops,state,out_provider);
    if(err!=HHSM_OK)
    {
        state->magic=0U;
        hsecure_zero(state,sizeof(*state));
        services.free(state,services.mem_usr);
    }
    return err;
}
