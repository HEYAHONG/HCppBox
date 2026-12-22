/***************************************************************
 * Name:      hhsm_runtime_object.c
 * Purpose:   实现hhsm对象/原子状态/备份公共运行时接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_internal.h"
#include "hhsm_mechanism_internal.h"

void hhsm_object_template_init(hhsm_object_template_t *params)
{
    if(params==NULL)
    {
        return;
    }
    memset(params,0,sizeof(*params));
    params->struct_size=(uint32_t)sizeof(*params);
}

void hhsm_object_update_params_init(hhsm_object_update_params_t *params)
{
    if(params==NULL)
    {
        return;
    }
    memset(params,0,sizeof(*params));
    params->struct_size=(uint32_t)sizeof(*params);
}

void hhsm_object_copy_params_init(hhsm_object_copy_params_t *params)
{
    if(params==NULL)
    {
        return;
    }
    memset(params,0,sizeof(*params));
    params->struct_size=(uint32_t)sizeof(*params);
}

void hhsm_object_rotate_params_init(hhsm_object_rotate_params_t *params)
{
    if(params==NULL)
    {
        return;
    }
    memset(params,0,sizeof(*params));
    params->struct_size=(uint32_t)sizeof(*params);
}

void hhsm_object_find_params_init(hhsm_object_find_params_t *params)
{
    if(params==NULL)
    {
        return;
    }
    memset(params,0,sizeof(*params));
    params->struct_size=(uint32_t)sizeof(*params);
}

void hhsm_object_operation_request_init(hhsm_object_operation_request_t *request)
{
    if(request==NULL)
    {
        return;
    }
    memset(request,0,sizeof(*request));
    request->struct_size=(uint32_t)sizeof(*request);
}

static bool hhsm_object_valid(const hhsm_object_t *object)
{
    return (object!=NULL) && (object->magic==HHSM_OBJECT_MAGIC) &&
           (!object->closed) && (!object->destroyed);
}

static hhsm_error_t hhsm_object_handle_error(const hhsm_object_t *object)
{
    if((object==NULL)||(object->magic!=HHSM_OBJECT_MAGIC))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(object->closed)
    {
        return hhsm_wrapper_cleanup_error(object->cleanup_reason);
    }
    if(object->destroyed)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    return HHSM_OK;
}

static bool hhsm_state_valid(const hhsm_atomic_state_t *state)
{
    return (state!=NULL) && (state->magic==HHSM_STATE_MAGIC) && (!state->closed);
}

static hhsm_error_t hhsm_state_handle_error(const hhsm_atomic_state_t *state)
{
    if((state==NULL)||(state->magic!=HHSM_STATE_MAGIC))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(state->closed)
    {
        return hhsm_wrapper_cleanup_error(state->cleanup_reason);
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_object_call_begin(hhsm_object_t *object,hhsm_permission_t permission,hhsm_session_call_t *call)
{
    if(object==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t object_error=hhsm_object_handle_error(object);
    if(object_error!=HHSM_OK)
    {
        return object_error;
    }
    hhsm_error_t err=hhsm_session_admin_begin(object->session,permission,call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if((call->provider!=object->provider) || (call->session_id!=object->session_id))
    {
        hhsm_session_admin_end(call);
        return HHSM_ERR_INVALID_HANDLE;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_state_call_begin(hhsm_atomic_state_t *state,hhsm_permission_t permission,hhsm_session_call_t *call)
{
    if(state==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t state_error=hhsm_state_handle_error(state);
    if(state_error!=HHSM_OK)
    {
        return state_error;
    }
    hhsm_error_t err=hhsm_session_admin_begin(state->session,permission,call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if((call->provider!=state->provider) || (call->session_id!=state->session_id))
    {
        hhsm_session_admin_end(call);
        return HHSM_ERR_INVALID_HANDLE;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_object_wrapper_alloc(hhsm_session_call_t *call,hhsm_session_t *session,
        hhsm_slot_id_t slot_id,uint64_t backend_handle,hhsm_object_id_t object_id,hhsm_object_t **out_object)
{
    if(out_object==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_object=NULL;
    hhsm_context_t *context=call->context;
    hhsm_object_t *object=(hhsm_object_t *)context->services.alloc(sizeof(hhsm_object_t),context->services.mem_usr);
    if(object==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    memset(object,0,sizeof(*object));
    object->magic=HHSM_OBJECT_MAGIC;
    object->context=context;
    object->provider=call->provider;
    object->session=session;
    object->backend_session=call->backend_session;
    object->session_id=call->session_id;
    object->slot_id=slot_id;
    object->object_id=object_id;
    object->backend_handle=backend_handle;
    hhsm_context_lock(context);
    hhsm_provider_t *provider=call->provider;
    hhsm_error_t err=HHSM_OK;
    if((provider==NULL) || (provider->magic!=HHSM_PROVIDER_MAGIC) ||
            (!provider->registered) || provider->removing)
    {
        err=HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        object->next=provider->object_handles;
        provider->object_handles=object;
    }
    hhsm_context_unlock(context);
    if(err!=HHSM_OK)
    {
        object->magic=0U;
        hhsm_secure_zero(object,sizeof(*object));
        context->services.free(object,context->services.mem_usr);
        return err;
    }
    *out_object=object;
    return HHSM_OK;
}

static hhsm_error_t hhsm_state_wrapper_alloc(hhsm_session_call_t *call,hhsm_session_t *session,
        hhsm_object_id_t object_id,hhsm_object_class_t object_class,uint64_t backend_handle,
        hhsm_atomic_state_t **out_state)
{
    if(out_state==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_state=NULL;
    hhsm_context_t *context=call->context;
    hhsm_atomic_state_t *state=(hhsm_atomic_state_t *)context->services.alloc(sizeof(hhsm_atomic_state_t),context->services.mem_usr);
    if(state==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    memset(state,0,sizeof(*state));
    state->magic=HHSM_STATE_MAGIC;
    state->context=context;
    state->provider=call->provider;
    state->session=session;
    state->backend_session=call->backend_session;
    state->session_id=call->session_id;
    state->object_id=object_id;
    state->object_class=object_class;
    state->backend_handle=backend_handle;
    hhsm_context_lock(context);
    hhsm_provider_t *provider=call->provider;
    hhsm_error_t err=HHSM_OK;
    if((provider==NULL) || (provider->magic!=HHSM_PROVIDER_MAGIC) ||
            (!provider->registered) || provider->removing)
    {
        err=HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        state->next=provider->state_handles;
        provider->state_handles=state;
    }
    hhsm_context_unlock(context);
    if(err!=HHSM_OK)
    {
        state->magic=0U;
        hhsm_secure_zero(state,sizeof(*state));
        context->services.free(state,context->services.mem_usr);
        return err;
    }
    *out_state=state;
    return HHSM_OK;
}

static hhsm_error_t hhsm_object_create_common(hhsm_session_t *session,const hhsm_object_template_t *params,
        bool import_mode,bool generate_mode,hhsm_object_t **out_object)
{
    if(out_object==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_object=NULL;
    if((session==NULL) || (params==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_struct_size_ok(params->struct_size,offsetof(hhsm_object_template_t,parameters)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->material==NULL) && (params->material_length!=0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(generate_mode && (params->material!=NULL) && (params->material_length!=0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_object_template_t local;
    memset(&local,0,sizeof(local));
    size_t copy_size=sizeof(local);
    if(params->struct_size!=0U)
    {
        if((size_t)params->struct_size<copy_size)
        {
            copy_size=params->struct_size;
        }
    }
    memcpy(&local,params,copy_size);
    local.struct_size=(uint32_t)sizeof(local);
    if(import_mode)
    {
        local.create_flags|=HHSM_OBJECT_CREATE_FLAG_IMPORT;
    }
    if(generate_mode)
    {
        local.create_flags|=HHSM_OBJECT_CREATE_FLAG_GENERATE;
    }
    if(import_mode && (local.material==NULL || local.material_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }

    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_session_admin_begin(session,HHSM_PERM_OBJECT_WRITE,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    hhsm_error_t (*callback)(void *,void *,hhsm_session_id_t,const hhsm_object_template_t *,uint64_t *,hhsm_object_attributes_t *)=
        generate_mode?provider->ops.object_generate:provider->ops.object_create;
    if(callback==NULL)
    {
        hhsm_session_admin_end(&call);
        return HHSM_ERR_NOT_SUPPORTED;
    }
    uint64_t backend_handle=0U;
    hhsm_object_attributes_t attributes;
    memset(&attributes,0,sizeof(attributes));
    err=callback(provider->usr,call.backend_session,call.session_id,&local,&backend_handle,&attributes);
    if((err==HHSM_OK) && ((backend_handle==0U) || (attributes.object_id==0U)))
    {
        if((backend_handle!=0U) && (provider->ops.object_release!=NULL))
        {
            (void)provider->ops.object_release(provider->usr,backend_handle);
        }
        err=HHSM_ERR_PROVIDER_FAILURE;
    }
    if(err!=HHSM_OK)
    {
        hhsm_session_admin_end(&call);
        return err;
    }
    hhsm_slot_id_t slot_id=session->slot_id;
    hhsm_object_t *object=NULL;
    err=hhsm_object_wrapper_alloc(&call,session,slot_id,backend_handle,attributes.object_id,&object);
    if(err!=HHSM_OK)
    {
        if(provider->ops.object_release!=NULL)
        {
            (void)provider->ops.object_release(provider->usr,backend_handle);
        }
        hhsm_session_admin_end(&call);
        return err;
    }
    hhsm_session_admin_end(&call);
    *out_object=object;
    return HHSM_OK;
}

hhsm_error_t hhsm_object_create(hhsm_session_t *session,const hhsm_object_template_t *params,hhsm_object_t **out_object)
{
    if((params!=NULL) && ((params->create_flags&HHSM_OBJECT_CREATE_FLAG_GENERATE)!=0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    return hhsm_object_create_common(session,params,false,false,out_object);
}

hhsm_error_t hhsm_object_import(hhsm_session_t *session,const hhsm_object_template_t *params,hhsm_object_t **out_object)
{
    if((params!=NULL) && ((params->create_flags&HHSM_OBJECT_CREATE_FLAG_GENERATE)!=0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    return hhsm_object_create_common(session,params,true,false,out_object);
}

hhsm_error_t hhsm_object_generate(hhsm_session_t *session,const hhsm_object_template_t *params,hhsm_object_t **out_object)
{
    return hhsm_object_create_common(session,params,false,true,out_object);
}

hhsm_error_t hhsm_object_open(hhsm_session_t *session,hhsm_object_id_t object_id,hhsm_object_t **out_object)
{
    if(out_object==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_object=NULL;
    if((session==NULL) || (object_id==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_session_admin_begin(session,HHSM_PERM_OBJECT_READ,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_open==NULL)
    {
        hhsm_session_admin_end(&call);
        return HHSM_ERR_NOT_SUPPORTED;
    }
    uint64_t backend_handle=0U;
    hhsm_object_attributes_t attributes;
    memset(&attributes,0,sizeof(attributes));
    err=provider->ops.object_open(provider->usr,call.backend_session,call.session_id,object_id,
                                  &backend_handle,&attributes);
    if((err==HHSM_OK) && ((backend_handle==0U) || (attributes.object_id==0U)))
    {
        if((backend_handle!=0U) && (provider->ops.object_release!=NULL))
        {
            (void)provider->ops.object_release(provider->usr,backend_handle);
        }
        err=HHSM_ERR_PROVIDER_FAILURE;
    }
    if(err!=HHSM_OK)
    {
        hhsm_session_admin_end(&call);
        return err;
    }
    hhsm_object_t *object=NULL;
    err=hhsm_object_wrapper_alloc(&call,session,session->slot_id,backend_handle,attributes.object_id,&object);
    if(err!=HHSM_OK)
    {
        if(provider->ops.object_release!=NULL)
        {
            (void)provider->ops.object_release(provider->usr,backend_handle);
        }
        hhsm_session_admin_end(&call);
        return err;
    }
    hhsm_session_admin_end(&call);
    *out_object=object;
    return HHSM_OK;
}

hhsm_error_t hhsm_object_close(hhsm_object_t *object)
{
    if(object==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(object->magic!=HHSM_OBJECT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(object->closed)
    {
        if(object->cleanup_reason!=HHSM_WRAPPER_CLEANUP_NONE)
        {
            object->cleanup_reason=HHSM_WRAPPER_CLEANUP_NONE;
            return HHSM_OK;
        }
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_provider_t *provider=object->provider;
    hhsm_error_t err=HHSM_OK;
    if(!object->destroyed)
    {
        if(hhsm_provider_acquire(provider)!=HHSM_OK)
        {
            err=HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            if(provider->ops.object_release!=NULL)
            {
                err=provider->ops.object_release(provider->usr,object->backend_handle);
                if((err==HHSM_ERR_SESSION_CLOSED) || (err==HHSM_ERR_INVALID_HANDLE))
                {
                    err=HHSM_OK;
                }
            }
            hhsm_provider_release(provider);
        }
    }
    object->closed=true;
    object->backend_handle=0U;
    return err;
}

hhsm_error_t hhsm_object_get_attributes(hhsm_object_t *object,hhsm_object_attributes_t *attributes)
{
    if(attributes==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(object,HHSM_PERM_OBJECT_READ,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_get_attributes==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        memset(attributes,0,sizeof(*attributes));
        err=provider->ops.object_get_attributes(provider->usr,call.backend_session,call.session_id,
                                                object->backend_handle,attributes);
        if(err==HHSM_OK)
        {
            attributes->struct_size=(uint32_t)sizeof(*attributes);
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_object_update_attributes(hhsm_object_t *object,const hhsm_object_update_params_t *params,
        hhsm_object_attributes_t *attributes)
{
    if((params==NULL) || (attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_object_update_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(object,HHSM_PERM_OBJECT_WRITE,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_update_attributes==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        memset(attributes,0,sizeof(*attributes));
        err=provider->ops.object_update_attributes(provider->usr,call.backend_session,call.session_id,
                object->backend_handle,params,attributes);
        if(err==HHSM_OK)
        {
            attributes->struct_size=(uint32_t)sizeof(*attributes);
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_object_find(hhsm_session_t *session,const hhsm_object_find_params_t *filter,
                              hhsm_object_id_t *object_ids,size_t *count)
{
    if((session==NULL) || (filter==NULL) || (count==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_struct_size_ok(filter->struct_size,sizeof(hhsm_object_find_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((filter->match_flags & ~HHSM_OBJECT_FIND_MATCH_MASK)!=0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_session_admin_begin(session,HHSM_PERM_OBJECT_READ,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_find==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.object_find(provider->usr,call.backend_session,call.session_id,filter,object_ids,count);
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_object_enumerate(hhsm_session_t *session,hhsm_object_class_t object_class,
                                   hhsm_object_id_t *object_ids,size_t *count)
{
    if((session==NULL) || (count==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_object_find_params_t filter;
    hhsm_object_find_params_init(&filter);
    if(object_class!=HHSM_OBJECT_CLASS_NONE)
    {
        filter.match_flags=HHSM_OBJECT_FIND_MATCH_CLASS;
        filter.object_class=object_class;
    }
    return hhsm_object_find(session,&filter,object_ids,count);
}

hhsm_error_t hhsm_object_destroy(hhsm_object_t *object)
{
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(object,HHSM_PERM_OBJECT_WRITE,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_destroy==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.object_destroy(provider->usr,call.backend_session,call.session_id,object->backend_handle);
        if(err==HHSM_OK)
        {
            object->destroyed=true;
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_object_copy(hhsm_object_t *object,const hhsm_object_copy_params_t *params,hhsm_object_t **out_object)
{
    if(out_object==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_object=NULL;
    hhsm_object_copy_params_t local;
    hhsm_object_copy_params_init(&local);
    if(params!=NULL)
    {
        if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_object_copy_params_t)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        size_t copy_size=sizeof(local);
        if((params->struct_size!=0U) && ((size_t)params->struct_size<copy_size))
        {
            copy_size=params->struct_size;
        }
        memcpy(&local,params,copy_size);
        local.struct_size=(uint32_t)sizeof(local);
    }
    if((local.flags & ~HHSM_OBJECT_COPY_FLAG_MASK)!=0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(object,HHSM_PERM_OBJECT_WRITE,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_copy==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        uint64_t backend_handle=0U;
        hhsm_object_attributes_t attributes;
        memset(&attributes,0,sizeof(attributes));
        err=provider->ops.object_copy(provider->usr,call.backend_session,call.session_id,
                                      object->backend_handle,&local,&backend_handle,&attributes);
        if((err==HHSM_OK) && ((backend_handle==0U) || (attributes.object_id==0U)))
        {
            if((backend_handle!=0U) && (provider->ops.object_release!=NULL))
            {
                (void)provider->ops.object_release(provider->usr,backend_handle);
            }
            err=HHSM_ERR_PROVIDER_FAILURE;
        }
        if(err==HHSM_OK)
        {
            hhsm_object_t *new_object=NULL;
            err=hhsm_object_wrapper_alloc(&call,object->session,object->slot_id,backend_handle,
                                          attributes.object_id,&new_object);
            if(err!=HHSM_OK)
            {
                if(provider->ops.object_release!=NULL)
                {
                    (void)provider->ops.object_release(provider->usr,backend_handle);
                }
            }
            else
            {
                *out_object=new_object;
            }
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_object_rotate(hhsm_object_t *object,const hhsm_object_rotate_params_t *params,
                                hhsm_object_attributes_t *attributes)
{
    if((params==NULL) || (attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_object_rotate_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->new_material==NULL) || (params->new_material_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(object,HHSM_PERM_OBJECT_WRITE,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_rotate==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        memset(attributes,0,sizeof(*attributes));
        err=provider->ops.object_rotate(provider->usr,call.backend_session,call.session_id,
                                        object->backend_handle,params,attributes);
        if(err==HHSM_OK)
        {
            attributes->struct_size=(uint32_t)sizeof(*attributes);
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_object_export(hhsm_object_t *object,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *output_length=0U;
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(object,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_export==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.object_export(provider->usr,call.backend_session,call.session_id,
                                        object->backend_handle,output,output_capacity,output_length);
    }
    hhsm_session_admin_end(&call);
    if((err!=HHSM_OK) && (err!=HHSM_ERR_BUFFER_TOO_SMALL))
    {
        if((output!=NULL) && (output_capacity>0U)) hsecure_zero(output,output_capacity);
        *output_length=0U;
    }
    return err;
}

hhsm_error_t hhsm_object_wrap_key(hhsm_object_t *wrapping_key,hhsm_object_t *target,
                                  uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *output_length=0U;
    if((wrapping_key==NULL) || (target==NULL))
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t key_error=hhsm_object_handle_error(wrapping_key);
    if(key_error==HHSM_OK)
    {
        key_error=hhsm_object_handle_error(target);
    }
    if(key_error!=HHSM_OK)
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return key_error;
    }
    if((wrapping_key->provider!=target->provider) || (wrapping_key->session!=target->session))
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(wrapping_key,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_wrap==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.object_wrap(provider->usr,call.backend_session,call.session_id,
                                      wrapping_key->backend_handle,target->backend_handle,
                                      output,output_capacity,output_length);
    }
    hhsm_session_admin_end(&call);
    if((err!=HHSM_OK) && (err!=HHSM_ERR_BUFFER_TOO_SMALL))
    {
        if((output!=NULL) && (output_capacity>0U)) hsecure_zero(output,output_capacity);
        *output_length=0U;
    }
    return err;
}

hhsm_error_t hhsm_object_unwrap_key(hhsm_object_t *wrapping_key,const hhsm_object_template_t *params,
                                    const uint8_t *wrapped,size_t wrapped_length,hhsm_object_t **out_object)
{
    if(out_object==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_object=NULL;
    if((wrapping_key==NULL) || (wrapped==NULL) || (wrapped_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_object_template_t local;
    hhsm_object_template_init(&local);
    if(params!=NULL)
    {
        if(!hhsm_struct_size_ok(params->struct_size,offsetof(hhsm_object_template_t,parameters)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        size_t copy_size=sizeof(local);
        if((params->struct_size!=0U) && ((size_t)params->struct_size<copy_size))
        {
            copy_size=params->struct_size;
        }
        memcpy(&local,params,copy_size);
        local.struct_size=(uint32_t)sizeof(local);
        local.material=NULL;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(wrapping_key,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_unwrap==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        uint64_t backend_handle=0U;
        hhsm_object_attributes_t attributes;
        memset(&attributes,0,sizeof(attributes));
        err=provider->ops.object_unwrap(provider->usr,call.backend_session,call.session_id,
                                        wrapping_key->backend_handle,&local,wrapped,wrapped_length,
                                        &backend_handle,&attributes);
        if((err==HHSM_OK) && ((backend_handle==0U) || (attributes.object_id==0U)))
        {
            if((backend_handle!=0U) && (provider->ops.object_release!=NULL))
            {
                (void)provider->ops.object_release(provider->usr,backend_handle);
            }
            err=HHSM_ERR_PROVIDER_FAILURE;
        }
        if(err==HHSM_OK)
        {
            hhsm_object_t *new_object=NULL;
            err=hhsm_object_wrapper_alloc(&call,wrapping_key->session,wrapping_key->slot_id,
                                          backend_handle,attributes.object_id,&new_object);
            if(err!=HHSM_OK)
            {
                if(provider->ops.object_release!=NULL)
                {
                    (void)provider->ops.object_release(provider->usr,backend_handle);
                }
            }
            else
            {
                *out_object=new_object;
            }
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_object_wrap_key_ex(hhsm_object_t *wrapping_key,hhsm_object_t *target,
        const hhsm_mechanism_params_t *mechanism_params,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=0U;
    if((wrapping_key==NULL)||(target==NULL))
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t key_error=hhsm_object_handle_error(wrapping_key);
    if(key_error==HHSM_OK)
    {
        key_error=hhsm_object_handle_error(target);
    }
    if(key_error!=HHSM_OK)
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return key_error;
    }
    if((wrapping_key->provider!=target->provider)||(wrapping_key->session!=target->session))
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((mechanism_params!=NULL)&&
            (!hhsm_struct_size_ok(mechanism_params->struct_size,sizeof(hhsm_mechanism_params_t))))
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(wrapping_key,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_wrap_ex==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.object_wrap_ex(provider->usr,call.backend_session,call.session_id,
                wrapping_key->backend_handle,target->backend_handle,mechanism_params,
                output,output_capacity,output_length);
        if(err!=HHSM_OK)
        {
            if((output!=NULL)&&(output_capacity>0U)) hsecure_zero(output,output_capacity);
            if(err!=HHSM_ERR_BUFFER_TOO_SMALL) *output_length=0U;
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_object_unwrap_key_ex(hhsm_object_t *wrapping_key,
        const hhsm_mechanism_params_t *mechanism_params,
        const hhsm_object_template_t *params,const uint8_t *wrapped,size_t wrapped_length,
        hhsm_object_t **out_object)
{
    if(out_object==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *out_object=NULL;
    if((wrapping_key==NULL)||(wrapped==NULL)||(wrapped_length==0U)) return HHSM_ERR_INVALID_ARGUMENT;
    if((mechanism_params!=NULL)&&
            (!hhsm_struct_size_ok(mechanism_params->struct_size,sizeof(hhsm_mechanism_params_t))))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_object_template_t local;
    hhsm_object_template_init(&local);
    if(params!=NULL)
    {
        if(!hhsm_struct_size_ok(params->struct_size,offsetof(hhsm_object_template_t,parameters)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        size_t copy_size=sizeof(local);
        if((params->struct_size!=0U)&&((size_t)params->struct_size<copy_size))
        {
            copy_size=params->struct_size;
        }
        memcpy(&local,params,copy_size);
        local.struct_size=(uint32_t)sizeof(local);
        local.material=NULL;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(wrapping_key,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK) return err;
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_unwrap_ex==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        uint64_t backend_handle=0U;
        hhsm_object_attributes_t attributes;
        memset(&attributes,0,sizeof(attributes));
        err=provider->ops.object_unwrap_ex(provider->usr,call.backend_session,call.session_id,
                wrapping_key->backend_handle,mechanism_params,&local,wrapped,wrapped_length,
                &backend_handle,&attributes);
        if((err==HHSM_OK)&&((backend_handle==0U)||(attributes.object_id==0U)))
        {
            if((backend_handle!=0U)&&(provider->ops.object_release!=NULL))
            {
                (void)provider->ops.object_release(provider->usr,backend_handle);
            }
            err=HHSM_ERR_PROVIDER_FAILURE;
        }
        if(err==HHSM_OK)
        {
            hhsm_object_t *new_object=NULL;
            err=hhsm_object_wrapper_alloc(&call,wrapping_key->session,wrapping_key->slot_id,
                    backend_handle,attributes.object_id,&new_object);
            if(err!=HHSM_OK)
            {
                if(provider->ops.object_release!=NULL)
                {
                    (void)provider->ops.object_release(provider->usr,backend_handle);
                }
            }
            else
            {
                *out_object=new_object;
            }
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_object_derive_key(hhsm_object_t *key,
        const hhsm_object_operation_request_t *request,
        const hhsm_object_template_t *derived_template,
        hhsm_object_t **out_object)
{
    if(out_object==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *out_object=NULL;
    if((key==NULL)||(request==NULL)||(derived_template==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    if(!hhsm_struct_size_ok(request->struct_size,offsetof(hhsm_object_operation_request_t,parameters)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_struct_size_ok(derived_template->struct_size,sizeof(hhsm_object_template_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(key,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK) return err;
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_derive==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        uint64_t backend_handle=0U;
        hhsm_object_attributes_t attributes;
        memset(&attributes,0,sizeof(attributes));
        err=provider->ops.object_derive(provider->usr,call.backend_session,call.session_id,
                key->backend_handle,request,derived_template,&backend_handle,&attributes);
        if((err==HHSM_OK)&&((backend_handle==0U)||(attributes.object_id==0U)))
        {
            if((backend_handle!=0U)&&(provider->ops.object_release!=NULL))
            {
                (void)provider->ops.object_release(provider->usr,backend_handle);
            }
            err=HHSM_ERR_PROVIDER_FAILURE;
        }
        if(err==HHSM_OK)
        {
            hhsm_object_t *new_object=NULL;
            err=hhsm_object_wrapper_alloc(&call,key->session,key->slot_id,
                    backend_handle,attributes.object_id,&new_object);
            if(err!=HHSM_OK)
            {
                if(provider->ops.object_release!=NULL)
                {
                    (void)provider->ops.object_release(provider->usr,backend_handle);
                }
            }
            else
            {
                *out_object=new_object;
            }
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

static void hhsm_runtime_effective_request_mechanism(const hhsm_object_operation_request_t *request,
        hhsm_mechanism_t *out_mechanism,hhsm_operation_kind_t *out_kind)
{
    hhsm_mechanism_t mechanism=request->mechanism;
    hhsm_operation_kind_t kind=request->kind;
    bool has_parameters=(request->struct_size==0U)||
            ((size_t)request->struct_size>=offsetof(hhsm_object_operation_request_t,parameters)+sizeof(request->parameters));
    if(has_parameters && (request->parameters!=NULL))
    {
        if(request->parameters->mechanism!=HHSM_MECH_NONE) mechanism=request->parameters->mechanism;
        if(request->parameters->kind!=HHSM_OPERATION_KIND_NONE) kind=request->parameters->kind;
    }
    *out_mechanism=mechanism;
    *out_kind=kind;
}

hhsm_error_t hhsm_object_check_operation(hhsm_object_t *object,hhsm_operation_kind_t kind,hhsm_mechanism_t mechanism)
{
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(object,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_policy_check==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.object_policy_check(provider->usr,call.backend_session,call.session_id,
                                              object->backend_handle,kind,mechanism);
        if((err==HHSM_OK)&&(kind==HHSM_OPERATION_KIND_SIGN)&&hhsm_mech_stateful_handles(mechanism)&&
                (provider->ops.object_stateful_sign==NULL))
        {
            err=HHSM_ERR_NOT_SUPPORTED;
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

static hhsm_error_t hhsm_object_use_internal(hhsm_object_t *object,const hhsm_object_operation_request_t *request,
        bool require_stateful)
{
    if(request==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_struct_size_ok(request->struct_size,offsetof(hhsm_object_operation_request_t,parameters)) ||
            (request->kind==HHSM_OPERATION_KIND_NONE) ||
            ((request->input==NULL) && (request->input_length!=0U)) ||
            ((request->output==NULL) && (request->output_capacity!=0U)))
    {
        if((request->output!=NULL) && (request->output_capacity>0U))
        {
            hsecure_zero(request->output,request->output_capacity);
        }
        if(request->output_length!=NULL)
        {
            *request->output_length=0U;
        }
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(object,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        if((request->output!=NULL)&&(request->output_capacity>0U))
        {
            hsecure_zero(request->output,request->output_capacity);
        }
        if(request->output_length!=NULL)
        {
            *request->output_length=0U;
        }
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    hhsm_mechanism_t effective_mechanism=HHSM_MECH_NONE;
    hhsm_operation_kind_t effective_kind=HHSM_OPERATION_KIND_NONE;
    hhsm_runtime_effective_request_mechanism(request,&effective_mechanism,&effective_kind);
    bool stateful_request=(effective_kind==HHSM_OPERATION_KIND_SIGN)&&hhsm_mech_stateful_handles(effective_mechanism);
    if(require_stateful && !stateful_request)
    {
        if((request->output!=NULL)&&(request->output_capacity>0U))
        {
            hsecure_zero(request->output,request->output_capacity);
        }
        if(request->output_length!=NULL) *request->output_length=0U;
        hhsm_session_admin_end(&call);
        return HHSM_ERR_NOT_SUPPORTED;
    }
    if(stateful_request)
    {
        if(provider->ops.object_stateful_sign==NULL)
        {
            err=HHSM_ERR_NOT_SUPPORTED;
        }
        else
        {
            err=provider->ops.object_stateful_sign(provider->usr,call.backend_session,call.session_id,
                    object->backend_handle,request);
        }
    }
    else if(provider->ops.object_use==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.object_use(provider->usr,call.backend_session,call.session_id,
                                     object->backend_handle,request);
    }
    if(err!=HHSM_OK)
    {
        if((request->output!=NULL)&&(request->output_capacity>0U))
        {
            hsecure_zero(request->output,request->output_capacity);
        }
        if(request->output_length!=NULL)
        {
            *request->output_length=0U;
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_object_use(hhsm_object_t *object,const hhsm_object_operation_request_t *request)
{
    return hhsm_object_use_internal(object,request,false);
}

hhsm_error_t hhsm_object_stateful_sign(hhsm_object_t *object,
        const hhsm_object_operation_request_t *request)
{
    return hhsm_object_use_internal(object,request,true);
}

hhsm_error_t hhsm_object_stateful_signature_info(hhsm_object_t *object,
        hhsm_stateful_signature_info_t *info)
{
    if(info==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(object,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK) return err;
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_stateful_info==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.object_stateful_info(provider->usr,call.backend_session,call.session_id,
                object->backend_handle,info);
        if(err==HHSM_OK)
        {
            info->struct_size=(uint32_t)sizeof(*info);
        }
        else
        {
            memset(info,0,sizeof(*info));
            info->struct_size=(uint32_t)sizeof(*info);
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_atomic_state_open(hhsm_object_t *object,hhsm_atomic_state_t **out_state)
{
    if(out_state==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_state=NULL;
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(object,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.state_open==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        hhsm_object_class_t object_class=HHSM_OBJECT_CLASS_NONE;
        if(provider->ops.object_get_attributes!=NULL)
        {
            hhsm_object_attributes_t attributes;
            memset(&attributes,0,sizeof(attributes));
            err=provider->ops.object_get_attributes(provider->usr,call.backend_session,call.session_id,
                    object->backend_handle,&attributes);
            if(err==HHSM_OK)
            {
                object_class=attributes.object_class;
            }
        }
        if((err==HHSM_OK)&&hhsm_object_class_is_key(object_class))
        {
            err=HHSM_ERR_POLICY;
        }
        if(err==HHSM_OK)
        {
            err=provider->ops.state_open(provider->usr,call.backend_session,call.session_id,object->backend_handle);
            if(err==HHSM_OK)
            {
                hhsm_atomic_state_t *state=NULL;
                err=hhsm_state_wrapper_alloc(&call,object->session,object->object_id,object_class,
                                             object->backend_handle,&state);
                if(err!=HHSM_OK)
                {
                    if(provider->ops.state_release!=NULL)
                    {
                        (void)provider->ops.state_release(provider->usr,object->backend_handle);
                    }
                }
                else
                {
                    *out_state=state;
                }
            }
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_atomic_state_get_info(hhsm_atomic_state_t *state,hhsm_atomic_state_info_t *info)
{
    if(info==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_state_call_begin(state,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(hhsm_object_class_is_key(state->object_class))
    {
        err=HHSM_ERR_POLICY;
    }
    else if(provider->ops.state_read==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        size_t length=0U;
        uint64_t generation=0U;
        err=provider->ops.state_read(provider->usr,call.backend_session,call.session_id,
                                     state->backend_handle,NULL,&length,&generation);
        if(err==HHSM_OK)
        {
            memset(info,0,sizeof(*info));
            info->struct_size=(uint32_t)sizeof(*info);
            info->object_id=state->object_id;
            info->generation=generation;
            info->length=(uint32_t)length;
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_atomic_state_read(hhsm_atomic_state_t *state,uint8_t *data,size_t *length,uint64_t *generation)
{
    if(length==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t capacity=*length;
    if(generation!=NULL)
    {
        *generation=0U;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_state_call_begin(state,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        if((data!=NULL)&&(capacity>0U)) hsecure_zero(data,capacity);
        *length=0U;
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(hhsm_object_class_is_key(state->object_class))
    {
        err=HHSM_ERR_POLICY;
    }
    else if(provider->ops.state_read==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.state_read(provider->usr,call.backend_session,call.session_id,
                                     state->backend_handle,data,length,generation);
    }
    hhsm_session_admin_end(&call);
    if((err!=HHSM_OK)&&(err!=HHSM_ERR_BUFFER_TOO_SMALL))
    {
        if((data!=NULL)&&(capacity>0U)) hsecure_zero(data,capacity);
        *length=0U;
        if(generation!=NULL)
        {
            *generation=0U;
        }
    }
    return err;
}

hhsm_error_t hhsm_atomic_state_compare_and_swap(hhsm_atomic_state_t *state,uint64_t expected_generation,
        const uint8_t *data,size_t length,uint64_t *new_generation)
{
    if((data==NULL) && (length>0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_state_call_begin(state,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(hhsm_object_class_is_key(state->object_class))
    {
        err=HHSM_ERR_POLICY;
    }
    else if(provider->ops.state_compare_and_swap==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        uint64_t local_generation=0U;
        uint64_t *generation_target=(new_generation!=NULL)?new_generation:&local_generation;
        err=provider->ops.state_compare_and_swap(provider->usr,call.backend_session,call.session_id,
                state->backend_handle,expected_generation,data,length,generation_target);
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_atomic_state_close(hhsm_atomic_state_t *state)
{
    if(state==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(state->magic!=HHSM_STATE_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(state->closed)
    {
        if(state->cleanup_reason!=HHSM_WRAPPER_CLEANUP_NONE)
        {
            state->cleanup_reason=HHSM_WRAPPER_CLEANUP_NONE;
            return HHSM_OK;
        }
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_provider_t *provider=state->provider;
    hhsm_error_t err=HHSM_OK;
    if(hhsm_provider_acquire(provider)!=HHSM_OK)
    {
        err=HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        if(provider->ops.state_release!=NULL)
        {
            err=provider->ops.state_release(provider->usr,state->backend_handle);
            if((err==HHSM_ERR_SESSION_CLOSED) || (err==HHSM_ERR_INVALID_HANDLE))
            {
                err=HHSM_OK;
            }
        }
        hhsm_provider_release(provider);
    }
    state->closed=true;
    state->backend_handle=0U;
    return err;
}

static hhsm_error_t hhsm_backup_params_validate(const hhsm_backup_params_t *params)
{
    if(params==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_backup_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->flags & ~HHSM_BACKUP_FLAG_MASK)!=0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->passphrase==NULL) || (params->passphrase_length==0U) ||
            (params->passphrase_length>HHSM_SOFT_PERSIST_PASSPHRASE_MAX))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->kdf_iterations!=0U) &&
            (params->kdf_iterations>HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    return HHSM_OK;
}

hhsm_error_t hhsm_session_backup_export(hhsm_session_t *session,hhsm_slot_id_t slot_id,
                                        const hhsm_backup_params_t *params,
                                        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *output_length=0U;
    if((session==NULL) || (params==NULL))
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=hhsm_backup_params_validate(params);
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return err;
    }
    hhsm_session_call_t call;
    err=hhsm_session_admin_begin(session,HHSM_PERM_BACKUP,&call);
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.session_backup_export==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.session_backup_export(provider->usr,call.backend_session,call.session_id,
                slot_id,params,output,output_capacity,output_length);
    }
    hhsm_session_admin_end(&call);
    if((err!=HHSM_OK) && (err!=HHSM_ERR_BUFFER_TOO_SMALL))
    {
        hhsm_fail_output(output,output_capacity,output_length);
    }
    return err;
}

hhsm_error_t hhsm_session_backup_restore(hhsm_session_t *session,hhsm_slot_id_t slot_id,
                                         const hhsm_backup_params_t *params,
                                         const uint8_t *input,size_t input_length)
{
    if((session==NULL) || (params==NULL) || (input==NULL) || (input_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=hhsm_backup_params_validate(params);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_session_call_t call;
    err=hhsm_session_admin_begin(session,HHSM_PERM_BACKUP,&call);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.session_backup_restore==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.session_backup_restore(provider->usr,call.backend_session,call.session_id,
                slot_id,params,input,input_length);
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_backup_export(hhsm_provider_t *provider,hhsm_slot_id_t slot_id,
                                const hhsm_backup_params_t *params,
                                uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *output_length=0U;
    if((provider==NULL) || (params==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    (void)slot_id;
    hhsm_fail_output(output,output_capacity,output_length);
    return HHSM_ERR_ACCESS_DENIED;
}

hhsm_error_t hhsm_backup_restore(hhsm_provider_t *provider,hhsm_slot_id_t slot_id,
                                 const hhsm_backup_params_t *params,
                                 const uint8_t *input,size_t input_length)
{
    if((provider==NULL) || (params==NULL) || (input==NULL) || (input_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    (void)slot_id;
    return HHSM_ERR_ACCESS_DENIED;
}
