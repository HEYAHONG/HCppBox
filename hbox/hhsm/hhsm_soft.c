/***************************************************************
 * Name:      hhsm_soft.c
 * Purpose:   实现hhsm软件参考后端（令牌/角色/PIN/会话基础）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_internal.h"

typedef struct hhsm_soft_pin
{
    bool initialized;
    bool reserved_bool;
    uint32_t failures;
    uint64_t lock_until_ms;
    uint64_t next_attempt_ms;
    uint32_t iterations;
    uint32_t reserved_u32;
    uint8_t salt[HHSM_SOFT_PIN_SALT_LENGTH];
    uint8_t hash[HHSM_SOFT_PIN_HASH_LENGTH];
} hhsm_soft_pin_t;

typedef struct hhsm_soft_token
{
    bool initialized;
    hhsm_token_id_t token_id;
    char label[HHSM_LABEL_MAX];
    hhsm_soft_pin_t so_pin;
    hhsm_soft_pin_t user_pin;
    uint64_t next_object_id;
    void *extension_usr;
    uint64_t reserved[4];
} hhsm_soft_token_t;

typedef struct hhsm_soft_session
{
    bool in_use;
    hhsm_session_state_t state;
    hhsm_role_t role;
    uint32_t flags;
    hhsm_session_id_t session_id;
    hhsm_slot_id_t slot_id;
    hhsm_token_id_t token_id;
    uint64_t opened_ms;
    uint64_t last_activity_ms;
} hhsm_soft_session_t;

typedef struct hhsm_soft_state
{
    uint32_t magic;
    hhsm_services_t services;
    hhsm_soft_config_t config;
    hhsm_soft_token_t tokens[HHSM_SOFT_MAX_SLOTS];
    hhsm_soft_session_t sessions[HHSM_SOFT_MAX_SESSIONS];
    uint64_t next_session_id;
    uint32_t active_sessions;
    uint64_t operation_counter;
    bool reserved_bool;
} hhsm_soft_state_t;

static uint64_t hhsm_soft_capabilities(void)
{
    return HHSM_CAP_TOKEN_INIT|HHSM_CAP_TOKEN_UNINIT|HHSM_CAP_FACTORY_RESET
           |HHSM_CAP_SO_PIN|HHSM_CAP_USER_PIN|HHSM_CAP_USER_PIN_UNBLOCK
           |HHSM_CAP_SESSION_RO|HHSM_CAP_SESSION_RW|HHSM_CAP_PIN_LOCKOUT
           |HHSM_CAP_AUDIT;
}

static void hhsm_soft_lock(hhsm_soft_state_t *state)
{
    state->services.lock(state->services.lock_usr);
}

static void hhsm_soft_unlock(hhsm_soft_state_t *state)
{
    state->services.unlock(state->services.lock_usr);
}

static uint64_t hhsm_soft_now(const hhsm_soft_state_t *state)
{
    if((state==NULL) || (state->services.time_ms==NULL))
    {
        return 0U;
    }
    return state->services.time_ms(state->services.time_usr);
}

static void hhsm_soft_fill_salt(const hhsm_soft_state_t *state,uint8_t *salt,size_t length,
                                uint64_t now,hhsm_slot_id_t slot_id)
{
    if((salt==NULL) || (length==0U))
    {
        return;
    }
    memset(salt,0,length);
    bool ok=false;
    hgetrandom_ssize_t got=hgetrandom(salt,length,0);
    if(got==(hgetrandom_ssize_t)length)
    {
        ok=true;
    }
    if(!ok)
    {
        uint64_t mix=now^(uint64_t)slot_id;
        mix^=((uint64_t)(uintptr_t)state)*UINT64_C(0x9E3779B97F4A7C15);
        for(size_t i=0;i<length;i++)
        {
            mix=mix*UINT64_C(6364136223846793005)+UINT64_C(1442695040888963407);
            salt[i]=(uint8_t)(mix>>33);
        }
    }
}

static int hhsm_soft_pin_hash(const uint8_t *pin,size_t pin_length,
                              const uint8_t *salt,size_t salt_length,
                              uint32_t iterations,uint8_t *output,size_t output_length)
{
    if((pin==NULL) || (salt==NULL) || (output==NULL) || (pin_length==0U)
            || (iterations==0U) || (output_length==0U))
    {
        return -1;
    }
    return hpbkdf2(HPBKDF2_HASH_SHA256,pin,pin_length,salt,salt_length,iterations,output,output_length);
}

static hhsm_error_t hhsm_soft_pin_policy_error(const hhsm_soft_state_t *state,
        const uint8_t *pin,size_t pin_length)
{
    if(pin==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(pin_length==0U)
    {
        return HHSM_ERR_PIN_INVALID;
    }
    if(pin_length<(size_t)state->config.pin_min_length)
    {
        return HHSM_ERR_PIN_TOO_SHORT;
    }
    if(pin_length>(size_t)state->config.pin_max_length)
    {
        return HHSM_ERR_PIN_TOO_LONG;
    }
    return HHSM_OK;
}

static void hhsm_soft_pin_expire_locked(hhsm_soft_pin_t *pin,uint64_t now)
{
    if((pin->lock_until_ms!=0U) && (now>=pin->lock_until_ms))
    {
        pin->lock_until_ms=0U;
        pin->failures=0U;
        pin->next_attempt_ms=0U;
    }
    if((pin->next_attempt_ms!=0U) && (now>=pin->next_attempt_ms))
    {
        pin->next_attempt_ms=0U;
    }
}

static hhsm_error_t hhsm_soft_pin_install_locked(hhsm_soft_state_t *state,hhsm_soft_pin_t *pin,
        const uint8_t *pin_value,size_t pin_length,const uint8_t *salt,uint32_t iterations)
{
    uint8_t computed[HHSM_SOFT_PIN_HASH_LENGTH];
    memset(computed,0,sizeof(computed));
    int hash_result=hhsm_soft_pin_hash(pin_value,pin_length,salt,HHSM_SOFT_PIN_SALT_LENGTH,
                                       iterations,computed,sizeof(computed));
    if(hash_result!=0)
    {
        hsecure_zero(computed,sizeof(computed));
        return HHSM_ERR_INTERNAL;
    }
    memset(pin,0,sizeof(*pin));
    pin->initialized=true;
    pin->iterations=iterations;
    memcpy(pin->salt,salt,HHSM_SOFT_PIN_SALT_LENGTH);
    memcpy(pin->hash,computed,sizeof(computed));
    hsecure_zero(computed,sizeof(computed));
    (void)state;
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_pin_verify_locked(hhsm_soft_state_t *state,hhsm_soft_pin_t *pin,
        const uint8_t *pin_value,size_t pin_length,uint64_t now)
{
    if(pin==NULL)
    {
        return HHSM_ERR_INTERNAL;
    }
    if(!pin->initialized)
    {
        return HHSM_ERR_PIN_NOT_INITIALIZED;
    }
    if((pin_value==NULL) || (pin_length==0U)
            || (pin_length>(size_t)state->config.pin_max_length)
            || (pin_length>(size_t)HHSM_SOFT_PIN_MAX_LENGTH))
    {
        return HHSM_ERR_PIN_INVALID;
    }
    hhsm_soft_pin_expire_locked(pin,now);
    if(pin->lock_until_ms!=0U)
    {
        return HHSM_ERR_PIN_LOCKED;
    }
    if(pin->next_attempt_ms!=0U)
    {
        return HHSM_ERR_PIN_DELAY;
    }
    uint8_t computed[HHSM_SOFT_PIN_HASH_LENGTH];
    memset(computed,0,sizeof(computed));
    int hash_result=hhsm_soft_pin_hash(pin_value,pin_length,pin->salt,HHSM_SOFT_PIN_SALT_LENGTH,
                                       pin->iterations,computed,sizeof(computed));
    if(hash_result!=0)
    {
        hsecure_zero(computed,sizeof(computed));
        return HHSM_ERR_INTERNAL;
    }
    bool match=hhsm_constant_time_equal(computed,pin->hash,sizeof(computed));
    hsecure_zero(computed,sizeof(computed));
    if(match)
    {
        pin->failures=0U;
        pin->lock_until_ms=0U;
        pin->next_attempt_ms=0U;
        return HHSM_OK;
    }
    if(pin->failures<UINT32_MAX)
    {
        pin->failures++;
    }
    if(pin->failures>=state->config.pin_max_tries)
    {
        pin->lock_until_ms=hhsm_time_add_saturate(now,state->config.pin_lockout_ms);
        pin->next_attempt_ms=0U;
        return HHSM_ERR_PIN_LOCKED;
    }
    if(state->config.pin_failure_delay_ms>0U)
    {
        uint64_t delay=state->config.pin_failure_delay_ms;
        uint64_t factor=(uint64_t)pin->failures;
        if((factor!=0U) && (delay>(UINT64_MAX/factor)))
        {
            delay=UINT64_MAX;
        }
        else
        {
            delay*=factor;
        }
        pin->next_attempt_ms=hhsm_time_add_saturate(now,delay);
    }
    return HHSM_ERR_PIN_INCORRECT;
}

static uint32_t hhsm_soft_pin_retries_left(hhsm_soft_pin_t *pin,uint32_t max_tries,uint64_t now)
{
    if(pin==NULL)
    {
        return 0U;
    }
    hhsm_soft_pin_expire_locked(pin,now);
    if((!pin->initialized) || (pin->lock_until_ms!=0U))
    {
        return 0U;
    }
    if(pin->failures>=max_tries)
    {
        return 0U;
    }
    return max_tries-pin->failures;
}

static bool hhsm_soft_slot_valid(const hhsm_soft_state_t *state,hhsm_slot_id_t slot_id)
{
    return slot_id<(hhsm_slot_id_t)state->config.slot_count;
}

static hhsm_soft_session_t *hhsm_soft_session_in_range(hhsm_soft_state_t *state,void *session_usr)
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
    if((offset%sizeof(hhsm_soft_session_t))!=0U)
    {
        return NULL;
    }
    return (hhsm_soft_session_t *)session_usr;
}

static hhsm_soft_session_t *hhsm_soft_session_lookup_locked(hhsm_soft_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,bool *out_in_range)
{
    if(out_in_range!=NULL)
    {
        *out_in_range=false;
    }
    hhsm_soft_session_t *session=hhsm_soft_session_in_range(state,session_usr);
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

static bool hhsm_soft_session_expire_locked(hhsm_soft_state_t *state,hhsm_soft_session_t *session,uint64_t now)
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
    session->state=HHSM_SESSION_STATE_EXPIRED;
    session->role=HHSM_ROLE_PUBLIC;
    return true;
}

static hhsm_error_t hhsm_soft_session_require_locked(hhsm_soft_state_t *state,hhsm_soft_session_t *session,uint64_t now)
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
    if(hhsm_soft_session_expire_locked(state,session,now))
    {
        return HHSM_ERR_SESSION_EXPIRED;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_session_require_role_locked(hhsm_soft_state_t *state,hhsm_soft_session_t *session,
        hhsm_role_t role,uint64_t now)
{
    hhsm_error_t err=hhsm_soft_session_require_locked(state,session,now);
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

static void hhsm_soft_session_to_info(const hhsm_soft_session_t *session,hhsm_session_info_t *info)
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

static void hhsm_soft_close_sessions_for_slot_locked(hhsm_soft_state_t *state,hhsm_slot_id_t slot_id)
{
    for(size_t i=0;i<HHSM_SOFT_MAX_SESSIONS;i++)
    {
        hhsm_soft_session_t *session=&state->sessions[i];
        if((session->in_use) && (session->slot_id==slot_id))
        {
            if(state->active_sessions>0U)
            {
                state->active_sessions--;
            }
            hsecure_zero(session,sizeof(*session));
        }
    }
}

static hhsm_error_t hhsm_soft_get_info(void *usr,hhsm_provider_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    info->abi_version=HHSM_PROVIDER_ABI_VERSION;
    info->capabilities=hhsm_soft_capabilities();
    info->slot_count=state->config.slot_count;
    hhsm_copy_string(info->name,sizeof(info->name),"soft");
    hhsm_copy_string(info->manufacturer,sizeof(info->manufacturer),"HBox");
    hhsm_copy_string(info->model,sizeof(info->model),"Software HSM");
    hhsm_copy_string(info->version,sizeof(info->version),"1");
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_get_slot_list(void *usr,hhsm_slot_id_t *slots,size_t *count)
{
    if((usr==NULL) || (count==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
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

static hhsm_error_t hhsm_soft_get_slot_info(void *usr,hhsm_slot_id_t slot_id,hhsm_slot_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(!hhsm_soft_slot_valid(state,slot_id))
    {
        return HHSM_ERR_SLOT_NOT_FOUND;
    }
    hhsm_soft_lock(state);
    bool token_present=state->tokens[slot_id].initialized;
    hhsm_soft_unlock(state);
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    info->slot_id=slot_id;
    info->flags=token_present?HHSM_SLOT_FLAG_TOKEN_PRESENT:0U;
    hhsm_copy_string(info->description,sizeof(info->description),"Software HSM slot");
    hhsm_copy_string(info->manufacturer,sizeof(info->manufacturer),"HBox");
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_get_token_info(void *usr,hhsm_slot_id_t slot_id,hhsm_token_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_lock(state);
    hhsm_error_t err=HHSM_OK;
    if(!hhsm_soft_slot_valid(state,slot_id))
    {
        err=HHSM_ERR_SLOT_NOT_FOUND;
    }
    else if(!state->tokens[slot_id].initialized)
    {
        err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
    }
    else
    {
        hhsm_soft_token_t *token=&state->tokens[slot_id];
        hhsm_soft_pin_expire_locked(&token->user_pin,now);
        hhsm_soft_pin_expire_locked(&token->so_pin,now);
        memset(info,0,sizeof(*info));
        info->struct_size=(uint32_t)sizeof(*info);
        info->slot_id=slot_id;
        info->token_id=token->token_id;
        info->capabilities=hhsm_soft_capabilities();
        info->flags=HHSM_TOKEN_FLAG_INITIALIZED|HHSM_TOKEN_FLAG_LOGIN_REQUIRED;
        if(token->user_pin.initialized)
        {
            info->flags|=HHSM_TOKEN_FLAG_USER_PIN_INITIALIZED;
        }
        if(token->user_pin.lock_until_ms!=0U)
        {
            info->flags|=HHSM_TOKEN_FLAG_USER_PIN_LOCKED;
        }
        if(token->so_pin.lock_until_ms!=0U)
        {
            info->flags|=HHSM_TOKEN_FLAG_SO_PIN_LOCKED;
        }
        info->min_pin_length=state->config.pin_min_length;
        info->max_pin_length=state->config.pin_max_length;
        info->pin_max_tries=state->config.pin_max_tries;
        info->user_pin_retries_left=hhsm_soft_pin_retries_left(&token->user_pin,state->config.pin_max_tries,now);
        info->so_pin_retries_left=hhsm_soft_pin_retries_left(&token->so_pin,state->config.pin_max_tries,now);
        hhsm_copy_string(info->label,sizeof(info->label),token->label);
        hhsm_copy_string(info->manufacturer,sizeof(info->manufacturer),"HBox");
        hhsm_copy_string(info->model,sizeof(info->model),"Software HSM");
    }
    hhsm_soft_unlock(state);
    return err;
}

static hhsm_error_t hhsm_soft_open_session(void *usr,const hhsm_session_open_params_t *params,
        void **out_session_usr,hhsm_session_info_t *info)
{
    if((usr==NULL) || (params==NULL) || (out_session_usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if((params->flags&~HHSM_SESSION_FLAG_MASK)!=0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_soft_now(state);
    hhsm_error_t err=HHSM_OK;
    hhsm_soft_session_t *session=NULL;
    hhsm_slot_id_t slot_id=params->slot_id;
    hhsm_token_id_t token_id=0U;
    hhsm_session_id_t session_id=0U;
    hhsm_soft_lock(state);
    if(!hhsm_soft_slot_valid(state,slot_id))
    {
        err=HHSM_ERR_SLOT_NOT_FOUND;
    }
    else if(!state->tokens[slot_id].initialized)
    {
        err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
    }
    else if(state->active_sessions>=state->config.max_sessions)
    {
        err=HHSM_ERR_SESSION_LIMIT;
    }
    else
    {
        for(size_t i=0;i<HHSM_SOFT_MAX_SESSIONS;i++)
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
            token_id=state->tokens[slot_id].token_id;
            memset(session,0,sizeof(*session));
            session->in_use=true;
            session->state=HHSM_SESSION_STATE_OPEN;
            session->role=HHSM_ROLE_PUBLIC;
            session->flags=params->flags;
            session->session_id=session_id;
            session->slot_id=slot_id;
            session->token_id=token_id;
            session->opened_ms=now;
            session->last_activity_ms=now;
            state->active_sessions++;
            hhsm_soft_session_to_info(session,info);
            *out_session_usr=session;
        }
    }
    hhsm_soft_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_SESSION_OPEN,err,HHSM_ROLE_PUBLIC,
                    slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_soft_close_session(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_session_t *session=hhsm_soft_session_in_range(state,session_usr);
    if(session==NULL)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    bool emit_audit=false;
    hhsm_soft_lock(state);
    if((session->in_use) && (session->session_id==session_id))
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        role=session->role;
        emit_audit=true;
        if(state->active_sessions>0U)
        {
            state->active_sessions--;
        }
        hsecure_zero(session,sizeof(*session));
    }
    hhsm_soft_unlock(state);
    if(emit_audit)
    {
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_SESSION_CLOSE,HHSM_OK,role,
                        slot_id,token_id,session_id,0U,now);
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_get_session_info(void *usr,void *session_usr,hhsm_session_id_t session_id,
        hhsm_session_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    bool expired_now=false;
    hhsm_soft_session_t *session=NULL;
    hhsm_soft_lock(state);
    session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    hhsm_error_t err=HHSM_OK;
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        expired_now=hhsm_soft_session_expire_locked(state,session,now);
        if(!expired_now)
        {
            session->last_activity_ms=now;
        }
        hhsm_soft_session_to_info(session,info);
    }
    hhsm_soft_unlock(state);
    if(expired_now)
    {
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_SESSION_EXPIRED,HHSM_ERR_SESSION_EXPIRED,HHSM_ROLE_PUBLIC,
                        info->slot_id,info->token_id,session_id,0U,now);
    }
    return err;
}

static hhsm_error_t hhsm_soft_login(void *usr,void *session_usr,hhsm_session_id_t session_id,
        hhsm_role_t role,const uint8_t *pin,size_t pin_length)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        err=hhsm_soft_session_require_locked(state,session,now);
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
            else if((pin==NULL) || (pin_length==0U))
            {
                err=HHSM_ERR_PIN_INVALID;
            }
            else if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_soft_token_t *token=&state->tokens[slot_id];
                hhsm_soft_pin_t *credential=(role==HHSM_ROLE_SO)?&token->so_pin:&token->user_pin;
                err=hhsm_soft_pin_verify_locked(state,credential,pin,pin_length,now);
                if(err==HHSM_OK)
                {
                    session->state=HHSM_SESSION_STATE_LOGGED_IN;
                    session->role=role;
                    session->last_activity_ms=now;
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    if(err==HHSM_OK)
    {
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_SESSION_LOGIN,HHSM_OK,role,
                        slot_id,token_id,session_id,0U,now);
    }
    else
    {
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_AUTH_FAILURE,err,role,
                        slot_id,token_id,session_id,0U,now);
    }
    return err;
}

static hhsm_error_t hhsm_soft_logout(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t previous_role=HHSM_ROLE_PUBLIC;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        err=hhsm_soft_session_require_locked(state,session,now);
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
    hhsm_soft_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_SESSION_LOGOUT,err,previous_role,
                    slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_soft_token_init(void *usr,hhsm_slot_id_t slot_id,
        const uint8_t *so_pin,size_t so_pin_length,const char *label)
{
    if((usr==NULL) || (so_pin==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    uint8_t salt[HHSM_SOFT_PIN_SALT_LENGTH];
    hhsm_soft_fill_salt(state,salt,sizeof(salt),now,slot_id);
    const char *effective_label=(label==NULL)?"Software HSM":label;
    size_t label_length=hhsm_bounded_string_length(effective_label,HHSM_LABEL_MAX);
    hhsm_error_t err=HHSM_OK;
    hhsm_token_id_t token_id=0U;
    hhsm_soft_lock(state);
    if(!hhsm_soft_slot_valid(state,slot_id))
    {
        err=HHSM_ERR_SLOT_NOT_FOUND;
    }
    else if(state->tokens[slot_id].initialized)
    {
        err=HHSM_ERR_TOKEN_ALREADY_INITIALIZED;
    }
    else if(label_length>=HHSM_LABEL_MAX)
    {
        err=HHSM_ERR_INVALID_ARGUMENT;
    }
    else
    {
        err=hhsm_soft_pin_policy_error(state,so_pin,so_pin_length);
        if(err==HHSM_OK)
        {
            hhsm_soft_token_t *token=&state->tokens[slot_id];
            hsecure_zero(token,sizeof(*token));
            err=hhsm_soft_pin_install_locked(state,&token->so_pin,so_pin,so_pin_length,
                                              salt,state->config.pin_hash_iterations);
            if(err==HHSM_OK)
            {
                token->initialized=true;
                token->token_id=slot_id+1U;
                token->extension_usr=state->config.extension_usr;
                token_id=token->token_id;
                hhsm_copy_string(token->label,sizeof(token->label),effective_label);
            }
        }
    }
    hhsm_soft_unlock(state);
    hsecure_zero(salt,sizeof(salt));
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_TOKEN_INIT,err,HHSM_ROLE_SO,
                    slot_id,token_id,0U,0U,now);
    return err;
}

static hhsm_error_t hhsm_soft_token_wipe(void *usr,void *session_usr,hhsm_session_id_t session_id,
        bool factory_reset)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        err=hhsm_soft_session_require_role_locked(state,session,HHSM_ROLE_SO,now);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_soft_close_sessions_for_slot_locked(state,slot_id);
                hsecure_zero(&state->tokens[slot_id],sizeof(state->tokens[slot_id]));
            }
        }
    }
    hhsm_soft_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    factory_reset?HHSM_AUDIT_EVENT_TOKEN_FACTORY_RESET:HHSM_AUDIT_EVENT_TOKEN_UNINIT,
                    err,HHSM_ROLE_SO,slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_soft_token_uninit(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    return hhsm_soft_token_wipe(usr,session_usr,session_id,false);
}

static hhsm_error_t hhsm_soft_token_factory_reset(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    return hhsm_soft_token_wipe(usr,session_usr,session_id,true);
}

static hhsm_error_t hhsm_soft_so_pin_change(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const uint8_t *old_pin,size_t old_pin_length,const uint8_t *new_pin,size_t new_pin_length)
{
    if((usr==NULL) || (old_pin==NULL) || (new_pin==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    uint8_t salt[HHSM_SOFT_PIN_SALT_LENGTH];
    hhsm_soft_fill_salt(state,salt,sizeof(salt),now,0U);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        err=hhsm_soft_session_require_role_locked(state,session,HHSM_ROLE_SO,now);
        if(err==HHSM_OK)
        {
            err=hhsm_soft_pin_policy_error(state,new_pin,new_pin_length);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    err=hhsm_soft_pin_verify_locked(state,&token->so_pin,old_pin,old_pin_length,now);
                    if(err==HHSM_OK)
                    {
                        err=hhsm_soft_pin_install_locked(state,&token->so_pin,new_pin,new_pin_length,
                                                          salt,state->config.pin_hash_iterations);
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    hsecure_zero(salt,sizeof(salt));
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_SO_PIN_CHANGE,err,HHSM_ROLE_SO,
                    slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_soft_user_pin_set(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const uint8_t *user_pin,size_t user_pin_length)
{
    if((usr==NULL) || (user_pin==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    uint8_t salt[HHSM_SOFT_PIN_SALT_LENGTH];
    hhsm_soft_fill_salt(state,salt,sizeof(salt),now,0U);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        err=hhsm_soft_session_require_role_locked(state,session,HHSM_ROLE_SO,now);
        if(err==HHSM_OK)
        {
            err=hhsm_soft_pin_policy_error(state,user_pin,user_pin_length);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    err=hhsm_soft_pin_install_locked(state,&state->tokens[slot_id].user_pin,
                                                     user_pin,user_pin_length,salt,state->config.pin_hash_iterations);
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    hsecure_zero(salt,sizeof(salt));
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_USER_PIN_SET,err,HHSM_ROLE_SO,
                    slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_soft_user_pin_change(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const uint8_t *old_pin,size_t old_pin_length,const uint8_t *new_pin,size_t new_pin_length)
{
    if((usr==NULL) || (old_pin==NULL) || (new_pin==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    uint8_t salt[HHSM_SOFT_PIN_SALT_LENGTH];
    hhsm_soft_fill_salt(state,salt,sizeof(salt),now,0U);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        err=hhsm_soft_session_require_role_locked(state,session,HHSM_ROLE_USER,now);
        if(err==HHSM_OK)
        {
            err=hhsm_soft_pin_policy_error(state,new_pin,new_pin_length);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    err=hhsm_soft_pin_verify_locked(state,&token->user_pin,old_pin,old_pin_length,now);
                    if(err==HHSM_OK)
                    {
                        err=hhsm_soft_pin_install_locked(state,&token->user_pin,new_pin,new_pin_length,
                                                          salt,state->config.pin_hash_iterations);
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    hsecure_zero(salt,sizeof(salt));
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_USER_PIN_CHANGE,err,HHSM_ROLE_USER,
                    slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_soft_user_pin_unblock(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        err=hhsm_soft_session_require_role_locked(state,session,HHSM_ROLE_SO,now);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_soft_token_t *token=&state->tokens[slot_id];
                if(!token->user_pin.initialized)
                {
                    err=HHSM_ERR_PIN_NOT_INITIALIZED;
                }
                else
                {
                    token->user_pin.failures=0U;
                    token->user_pin.lock_until_ms=0U;
                    token->user_pin.next_attempt_ms=0U;
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_USER_PIN_UNBLOCK,err,HHSM_ROLE_SO,
                    slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_soft_has_mechanism(void *usr,hhsm_mechanism_t mechanism,bool *supported)
{
    (void)mechanism;
    if((usr==NULL) || (supported==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *supported=false;
    return HHSM_OK;
}

static void hhsm_soft_destroy(void *usr)
{
    if(usr==NULL)
    {
        return;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return;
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

static const hhsm_provider_ops_t hhsm_soft_ops=
{
    HHSM_PROVIDER_ABI_VERSION,
    (uint32_t)sizeof(hhsm_provider_ops_t),
    hhsm_soft_get_info,
    hhsm_soft_get_slot_list,
    hhsm_soft_get_slot_info,
    hhsm_soft_get_token_info,
    hhsm_soft_open_session,
    hhsm_soft_close_session,
    hhsm_soft_get_session_info,
    hhsm_soft_login,
    hhsm_soft_logout,
    hhsm_soft_token_init,
    hhsm_soft_token_uninit,
    hhsm_soft_token_factory_reset,
    hhsm_soft_so_pin_change,
    hhsm_soft_user_pin_set,
    hhsm_soft_user_pin_change,
    hhsm_soft_user_pin_unblock,
    hhsm_soft_has_mechanism,
    NULL,
    NULL,
    NULL,
    NULL,
    hhsm_soft_destroy
};

void hhsm_soft_config_init(hhsm_soft_config_t *config)
{
    if(config==NULL)
    {
        return;
    }
    memset(config,0,sizeof(*config));
    config->struct_size=(uint32_t)sizeof(*config);
    config->slot_count=1U;
    config->max_sessions=HHSM_SOFT_MAX_SESSIONS;
    config->pin_min_length=HHSM_SOFT_PIN_MIN_LENGTH;
    config->pin_max_length=HHSM_SOFT_PIN_MAX_LENGTH;
    config->pin_max_tries=HHSM_SOFT_PIN_MAX_TRIES;
    config->pin_hash_iterations=HHSM_SOFT_PIN_HASH_ITERATIONS;
    config->pin_lockout_ms=HHSM_SOFT_PIN_LOCKOUT_MS;
    config->pin_failure_delay_ms=HHSM_SOFT_PIN_FAILURE_DELAY_MS;
    config->session_timeout_ms=HHSM_SOFT_SESSION_TIMEOUT_MS;
}

static void hhsm_soft_normalize_config(const hhsm_soft_config_t *input,hhsm_soft_config_t *output)
{
    hhsm_soft_config_init(output);
    if(input!=NULL)
    {
        memcpy(output,input,sizeof(*output));
        output->struct_size=(uint32_t)sizeof(*output);
    }
    if(output->slot_count==0U)
    {
        output->slot_count=1U;
    }
    if(output->max_sessions==0U)
    {
        output->max_sessions=HHSM_SOFT_MAX_SESSIONS;
    }
    if(output->pin_min_length==0U)
    {
        output->pin_min_length=HHSM_SOFT_PIN_MIN_LENGTH;
    }
    if(output->pin_max_length==0U)
    {
        output->pin_max_length=HHSM_SOFT_PIN_MAX_LENGTH;
    }
    if(output->pin_max_tries==0U)
    {
        output->pin_max_tries=HHSM_SOFT_PIN_MAX_TRIES;
    }
    if(output->pin_hash_iterations==0U)
    {
        output->pin_hash_iterations=HHSM_SOFT_PIN_HASH_ITERATIONS;
    }
    if(output->pin_lockout_ms==0U)
    {
        output->pin_lockout_ms=HHSM_SOFT_PIN_LOCKOUT_MS;
    }
    if(output->session_timeout_ms==0U)
    {
        output->session_timeout_ms=HHSM_SOFT_SESSION_TIMEOUT_MS;
    }
}

hhsm_error_t hhsm_soft_provider_create(hhsm_context_t *context,const hhsm_soft_config_t *config,hhsm_provider_t **out_provider)
{
    if(out_provider==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_provider=NULL;
    if((!hhsm_context_valid(context)) || ((config!=NULL) && (!hhsm_struct_size_ok(config->struct_size,sizeof(hhsm_soft_config_t)))))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_services_t services;
    hhsm_error_t err=hhsm_context_copy_services(context,&services);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_soft_config_t effective;
    hhsm_soft_normalize_config(config,&effective);
    if((effective.slot_count==0U) || (effective.slot_count>HHSM_SOFT_MAX_SLOTS)
            || (effective.max_sessions==0U) || (effective.max_sessions>HHSM_SOFT_MAX_SESSIONS)
            || (effective.pin_min_length==0U) || (effective.pin_max_length<effective.pin_min_length)
            || (effective.pin_max_length>HHSM_SOFT_PIN_MAX_LENGTH)
            || (effective.pin_max_tries==0U) || (effective.pin_hash_iterations==0U)
            || (effective.pin_lockout_ms==0U) || (effective.session_timeout_ms==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }

    hhsm_soft_state_t *state=(hhsm_soft_state_t *)services.alloc(sizeof(hhsm_soft_state_t),services.mem_usr);
    if(state==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    memset(state,0,sizeof(*state));
    state->magic=HHSM_SOFT_MAGIC;
    memcpy(&state->services,&services,sizeof(state->services));
    memcpy(&state->config,&effective,sizeof(state->config));

    err=hhsm_context_register_provider(context,"soft",&hhsm_soft_ops,state,out_provider);
    if(err!=HHSM_OK)
    {
        state->magic=0U;
        hsecure_zero(state,sizeof(*state));
        services.free(state,services.mem_usr);
    }
    return err;
}
