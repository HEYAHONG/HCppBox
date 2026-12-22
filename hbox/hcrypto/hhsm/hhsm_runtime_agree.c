/***************************************************************
 * Name:      hhsm_runtime_agree.c
 * Purpose:   实现hhsm HPKE上下文公共运行时接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_internal.h"
#include "hhsm_mechanism_internal.h"

static bool hhsm_hpke_context_valid(const hhsm_hpke_context_t *context)
{
    return (context!=NULL)&&(context->magic==HHSM_HPKE_CONTEXT_MAGIC)&&(!context->closed);
}

static hhsm_error_t hhsm_hpke_context_error(const hhsm_hpke_context_t *context)
{
    if((context==NULL)||(context->magic!=HHSM_HPKE_CONTEXT_MAGIC))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(context->closed)
    {
        return hhsm_wrapper_cleanup_error(context->cleanup_reason);
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_hpke_wrapper_alloc(hhsm_session_call_t *call,hhsm_session_t *session,
        bool sender,void *backend_context,hhsm_hpke_context_t **out_context)
{
    if((call==NULL)||(out_context==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *out_context=NULL;
    hhsm_context_t *context=call->context;
    hhsm_provider_t *provider=call->provider;
    hhsm_hpke_context_t *wrapper=(hhsm_hpke_context_t *)context->services.alloc(
            sizeof(hhsm_hpke_context_t),context->services.mem_usr);
    if(wrapper==NULL) return HHSM_ERR_NO_MEMORY;
    memset(wrapper,0,sizeof(*wrapper));
    wrapper->magic=HHSM_HPKE_CONTEXT_MAGIC;
    wrapper->context=context;
    wrapper->provider=provider;
    wrapper->session=session;
    wrapper->backend_session=call->backend_session;
    wrapper->session_id=call->session_id;
    wrapper->backend_context=backend_context;
    wrapper->sender=sender;
    hhsm_context_lock(context);
    if((provider->magic!=HHSM_PROVIDER_MAGIC)||(!provider->registered)||provider->removing)
    {
        wrapper->magic=0U;
        wrapper->closed=true;
        hhsm_context_unlock(context);
        hhsm_secure_zero(wrapper,sizeof(*wrapper));
        context->services.free(wrapper,context->services.mem_usr);
        return HHSM_ERR_INVALID_HANDLE;
    }
    wrapper->next=provider->hpke_handles;
    provider->hpke_handles=wrapper;
    hhsm_context_unlock(context);
    *out_context=wrapper;
    return HHSM_OK;
}

static hhsm_error_t hhsm_hpke_check_object(hhsm_object_t *object,hhsm_session_call_t *call)
{
    if(object==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    if(!hhsm_object_valid(object)) return HHSM_ERR_INVALID_HANDLE;
    if((object->provider!=call->provider)||(object->session_id!=call->session_id)||
            (object->closed)||(object->destroyed))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    return HHSM_OK;
}

hhsm_error_t hhsm_hpke_sender_setup(hhsm_session_t *session,hhsm_object_t *recipient_public_key,
        hhsm_object_t *sender_private_key,const hhsm_hpke_params_t *params,
        uint8_t *enc,size_t enc_capacity,size_t *enc_length,
        hhsm_hpke_context_t **out_context)
{
    if(enc_length==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *enc_length=0U;
    if(out_context==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *out_context=NULL;
    if((session==NULL)||(recipient_public_key==NULL)||(params==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_hpke_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((enc==NULL)&&(enc_capacity>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(recipient_public_key,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(enc,enc_capacity,enc_length);
        return err;
    }
    if(sender_private_key!=NULL)
    {
        /* sender_private_key为可选参数，仅auth模式要求非空，具体模式由provider判定。 */
        err=hhsm_hpke_check_object(sender_private_key,&call);
        if(err!=HHSM_OK)
        {
            hhsm_session_admin_end(&call);
            hhsm_fail_output(enc,enc_capacity,enc_length);
            return err;
        }
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.hpke_sender_setup==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        uint64_t recipient_handle=recipient_public_key->backend_handle;
        uint64_t sender_handle=(sender_private_key!=NULL)?sender_private_key->backend_handle:0U;
        void *backend_context=NULL;
        err=provider->ops.hpke_sender_setup(provider->usr,call.backend_session,call.session_id,
                recipient_handle,sender_handle,params,enc,enc_capacity,enc_length,&backend_context);
        if((err==HHSM_OK)&&(backend_context==NULL))
        {
            err=HHSM_ERR_PROVIDER_FAILURE;
        }
        if(err!=HHSM_OK)
        {
            if((enc!=NULL)&&(enc_capacity>0U)) hsecure_zero(enc,enc_capacity);
            *enc_length=0U;
            if((backend_context!=NULL)&&(provider->ops.hpke_release!=NULL))
            {
                (void)provider->ops.hpke_release(provider->usr,backend_context);
            }
        }
        else
        {
            hhsm_hpke_context_t *context=NULL;
            err=hhsm_hpke_wrapper_alloc(&call,session,true,backend_context,&context);
            if(err!=HHSM_OK)
            {
                if(provider->ops.hpke_release!=NULL)
                {
                    (void)provider->ops.hpke_release(provider->usr,backend_context);
                }
                if((enc!=NULL)&&(enc_capacity>0U)) hsecure_zero(enc,enc_capacity);
                *enc_length=0U;
            }
            else
            {
                *out_context=context;
            }
        }
    }
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(enc,enc_capacity,enc_length);
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_hpke_receiver_setup(hhsm_session_t *session,hhsm_object_t *recipient_private_key,
        hhsm_object_t *sender_public_key,const hhsm_hpke_params_t *params,
        const uint8_t *enc,size_t enc_length,hhsm_hpke_context_t **out_context)
{
    if(out_context==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *out_context=NULL;
    if((session==NULL)||(recipient_private_key==NULL)||(params==NULL)||(enc==NULL)||(enc_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_hpke_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(recipient_private_key,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK) return err;
    if(sender_public_key!=NULL)
    {
        err=hhsm_hpke_check_object(sender_public_key,&call);
        if(err!=HHSM_OK)
        {
            hhsm_session_admin_end(&call);
            return err;
        }
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.hpke_receiver_setup==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        uint64_t recipient_handle=recipient_private_key->backend_handle;
        uint64_t sender_handle=(sender_public_key!=NULL)?sender_public_key->backend_handle:0U;
        void *backend_context=NULL;
        err=provider->ops.hpke_receiver_setup(provider->usr,call.backend_session,call.session_id,
                recipient_handle,sender_handle,params,enc,enc_length,&backend_context);
        if((err==HHSM_OK)&&(backend_context==NULL))
        {
            err=HHSM_ERR_PROVIDER_FAILURE;
        }
        if(err!=HHSM_OK)
        {
            if((backend_context!=NULL)&&(provider->ops.hpke_release!=NULL))
            {
                (void)provider->ops.hpke_release(provider->usr,backend_context);
            }
        }
        else
        {
            hhsm_hpke_context_t *context=NULL;
            err=hhsm_hpke_wrapper_alloc(&call,session,false,backend_context,&context);
            if(err!=HHSM_OK)
            {
                if(provider->ops.hpke_release!=NULL)
                {
                    (void)provider->ops.hpke_release(provider->usr,backend_context);
                }
            }
            else
            {
                *out_context=context;
            }
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_hpke_seal(hhsm_hpke_context_t *context,
        const uint8_t *aad,size_t aad_length,
        const uint8_t *plaintext,size_t plaintext_length,
        uint8_t *ciphertext,size_t ciphertext_capacity,size_t *ciphertext_length)
{
    if(ciphertext_length==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *ciphertext_length=0U;
    hhsm_error_t context_error=hhsm_hpke_context_error(context);
    if((context_error!=HHSM_OK)||(!context->sender))
    {
        hhsm_fail_output(ciphertext,ciphertext_capacity,ciphertext_length);
        return (context_error!=HHSM_OK)?context_error:HHSM_ERR_INVALID_HANDLE;
    }
    if((plaintext==NULL)&&(plaintext_length>0U))
    {
        hhsm_fail_output(ciphertext,ciphertext_capacity,ciphertext_length);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((aad==NULL)&&(aad_length>0U))
    {
        hhsm_fail_output(ciphertext,ciphertext_capacity,ciphertext_length);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((ciphertext==NULL)&&(ciphertext_capacity>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_session_admin_begin(context->session,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(ciphertext,ciphertext_capacity,ciphertext_length);
        return err;
    }
    if((call.provider!=context->provider)||(call.session_id!=context->session_id))
    {
        hhsm_session_admin_end(&call);
        hhsm_fail_output(ciphertext,ciphertext_capacity,ciphertext_length);
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.hpke_seal==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.hpke_seal(provider->usr,call.backend_session,call.session_id,
                context->backend_context,aad,aad_length,plaintext,plaintext_length,
                ciphertext,ciphertext_capacity,ciphertext_length);
    }
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(ciphertext,ciphertext_capacity,ciphertext_length);
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_hpke_open(hhsm_hpke_context_t *context,
        const uint8_t *aad,size_t aad_length,
        const uint8_t *ciphertext,size_t ciphertext_length,
        uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length)
{
    if(plaintext_length==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *plaintext_length=0U;
    hhsm_error_t context_error=hhsm_hpke_context_error(context);
    if((context_error!=HHSM_OK)||(context->sender))
    {
        hhsm_fail_output(plaintext,plaintext_capacity,plaintext_length);
        return (context_error!=HHSM_OK)?context_error:HHSM_ERR_INVALID_HANDLE;
    }
    if((ciphertext==NULL)||(ciphertext_length==0U))
    {
        hhsm_fail_output(plaintext,plaintext_capacity,plaintext_length);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((aad==NULL)&&(aad_length>0U))
    {
        hhsm_fail_output(plaintext,plaintext_capacity,plaintext_length);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((plaintext==NULL)&&(plaintext_capacity>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_session_admin_begin(context->session,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(plaintext,plaintext_capacity,plaintext_length);
        return err;
    }
    if((call.provider!=context->provider)||(call.session_id!=context->session_id))
    {
        hhsm_session_admin_end(&call);
        hhsm_fail_output(plaintext,plaintext_capacity,plaintext_length);
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.hpke_open==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.hpke_open(provider->usr,call.backend_session,call.session_id,
                context->backend_context,aad,aad_length,ciphertext,ciphertext_length,
                plaintext,plaintext_capacity,plaintext_length);
    }
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(plaintext,plaintext_capacity,plaintext_length);
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_hpke_export(hhsm_hpke_context_t *context,
        const uint8_t *exporter_context,size_t exporter_context_length,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    size_t requested=*output_length;
    if(requested==0U) requested=output_capacity;
    *output_length=0U;
    hhsm_error_t context_error=hhsm_hpke_context_error(context);
    if(context_error!=HHSM_OK)
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return context_error;
    }
    if(requested==0U)
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((output==NULL)||(output_capacity<requested))
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    if((exporter_context==NULL)&&(exporter_context_length>0U))
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_session_admin_begin(context->session,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return err;
    }
    if((call.provider!=context->provider)||(call.session_id!=context->session_id))
    {
        hhsm_session_admin_end(&call);
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.hpke_export==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        *output_length=requested;
        err=provider->ops.hpke_export(provider->usr,call.backend_session,call.session_id,
                context->backend_context,exporter_context,exporter_context_length,
                output,output_capacity,output_length);
    }
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(output,output_capacity,output_length);
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_hpke_close(hhsm_hpke_context_t *context)
{
    if(context==NULL) return HHSM_ERR_INVALID_HANDLE;
    if(context->magic!=HHSM_HPKE_CONTEXT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if(context->closed)
    {
        if(context->cleanup_reason!=HHSM_WRAPPER_CLEANUP_NONE)
        {
            context->cleanup_reason=HHSM_WRAPPER_CLEANUP_NONE;
            return HHSM_OK;
        }
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_error_t err=HHSM_OK;
    hhsm_provider_t *provider=context->provider;
    if(hhsm_provider_acquire(provider)==HHSM_OK)
    {
        if(provider->ops.hpke_release!=NULL)
        {
            err=provider->ops.hpke_release(provider->usr,context->backend_context);
        }
        hhsm_provider_release(provider);
    }
    context->backend_context=NULL;
    context->closed=true;
    return err;
}
