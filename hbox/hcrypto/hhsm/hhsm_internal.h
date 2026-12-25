/***************************************************************
 * Name:      hhsm_internal.h
 * Purpose:   声明hhsm内部类型与辅助函数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHSM_INTERNAL_H__
#define __HHSM_INTERNAL_H__
#include "hhsm.h"
#include "../hcrypto.h"
#include "../hcrypto/hsecurezero.h"

#define HHSM_CONTEXT_MAGIC      (0x48485343UL) /* "HHSC" */
#define HHSM_PROVIDER_MAGIC     (0x48485350UL) /* "HHSP" */
#define HHSM_SESSION_MAGIC      (0x48485353UL) /* "HHSS" */
#define HHSM_OPERATION_MAGIC    (0x4848534FUL) /* "HHSO" */
#define HHSM_SOFT_MAGIC         (0x48485346UL) /* "HHSF" */
#define HHSM_MOCK_MAGIC         (0x4848534DUL) /* "HHSM" */
#define HHSM_OBJECT_MAGIC       (0x4848534AUL) /* "HHSJ" */
#define HHSM_STATE_MAGIC        (0x48485354UL) /* "HHST" */
#define HHSM_MECHANISM_OPERATION_MAGIC (0x4848534DUL) /* "HHSM" */

typedef struct hhsm_services
{
    void *lock_usr;
    hhsm_lock_callback_t lock;
    hhsm_unlock_callback_t unlock;
    void *time_usr;
    hhsm_time_callback_t time_ms;
    hhsm_sleep_callback_t sleep_ms;
    void *mem_usr;
    hhsm_alloc_callback_t alloc;
    hhsm_free_callback_t free;
    void *audit_usr;
    hhsm_audit_callback_t audit;
} hhsm_services_t;

static inline bool hhsm_struct_size_ok(uint32_t size,size_t expected)
{
    return (size==0U) || ((size_t)size>=expected);
}

static inline void hhsm_copy_object_template_partial(hhsm_object_template_t *dst,const hhsm_object_template_t *src)
{
    memset(dst,0,sizeof(*dst));
    size_t copy_size=sizeof(*dst);
    if((src->struct_size!=0U) && ((size_t)src->struct_size<copy_size))
    {
        copy_size=(size_t)src->struct_size;
    }
    if(copy_size>0U)
    {
        memcpy(dst,src,copy_size);
    }
    if(src->struct_size!=0U)
    {
        if((size_t)src->struct_size<(offsetof(hhsm_object_template_t,material)+sizeof(src->material)))
        {
            dst->material=NULL;
        }
        if((size_t)src->struct_size<(offsetof(hhsm_object_template_t,parameters)+sizeof(src->parameters)))
        {
            dst->parameters=NULL;
        }
    }
    dst->struct_size=(uint32_t)sizeof(*dst);
}

static inline void hhsm_copy_string(char *dst,size_t capacity,const char *src)
{
    if((dst==NULL) || (capacity==0U))
    {
        return;
    }
    memset(dst,0,capacity);
    if(src==NULL)
    {
        return;
    }
    size_t i=0;
    while((i+1U)<capacity)
    {
        char ch=src[i];
        if(ch=='\0')
        {
            break;
        }
        dst[i]=ch;
        i++;
    }
}

static inline size_t hhsm_bounded_string_length(const char *text,size_t max_length)
{
    size_t length=0;
    if(text==NULL)
    {
        return 0;
    }
    while((length<max_length) && (text[length]!='\0'))
    {
        length++;
    }
    return length;
}

static inline void hhsm_fail_output(uint8_t *output,size_t capacity,size_t *output_length)
{
    if((output!=NULL) && (capacity>0U))
    {
        hsecure_zero(output,capacity);
    }
    if(output_length!=NULL)
    {
        *output_length=0U;
    }
}

static inline bool hhsm_constant_time_equal(const uint8_t *a,const uint8_t *b,size_t length)
{
    uint8_t difference=0;
    for(size_t i=0;i<length;i++)
    {
        difference=(uint8_t)(difference|(uint8_t)(a[i]^b[i]));
    }
    return difference==0U;
}

static inline uint64_t hhsm_time_add_saturate(uint64_t base,uint64_t delta)
{
    if((UINT64_MAX-base)<delta)
    {
        return UINT64_MAX;
    }
    return base+delta;
}

static inline void hhsm_audit_emit(hhsm_audit_callback_t callback,void *usr,
                                   uint32_t event_type,hhsm_error_t result,hhsm_role_t role,
                                   hhsm_slot_id_t slot_id,hhsm_token_id_t token_id,
                                   hhsm_session_id_t session_id,hhsm_object_id_t object_id,
                                   uint64_t time_ms)
{
    if(callback==NULL)
    {
        return;
    }
    hhsm_audit_event_t event;
    memset(&event,0,sizeof(event));
    event.struct_size=(uint32_t)sizeof(event);
    event.event=event_type;
    event.result=result;
    event.role=role;
    event.slot_id=slot_id;
    event.token_id=token_id;
    event.session_id=session_id;
    event.object_id=object_id;
    event.time_ms=time_ms;
    callback(usr,&event);
}

static hhsm_error_t hhsm_context_copy_services(hhsm_context_t *context,hhsm_services_t *out_services);

#endif // __HHSM_INTERNAL_H__
