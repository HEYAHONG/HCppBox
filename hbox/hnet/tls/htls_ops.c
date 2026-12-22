/***************************************************************
 * Name:      htls_ops.c
 * Purpose:   实现htls运维/审计/日志/遥测钩子
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls_tls.c包含,不单独编译。 */
#include "htls_internal.h"

#if HTLS_ENABLE_OPS_HOOKS

void htls_ops_hooks_init(htls_ops_hooks_t *hooks)
{
    if(hooks==NULL)
    {
        return;
    }
    memset(hooks,0,sizeof(*hooks));
    hooks->struct_size=sizeof(*hooks);
    hooks->abi_version=HTLS_OPS_ABI_VERSION;
}

bool htls_ops_hooks_valid(const htls_ops_hooks_t *hooks)
{
    if(hooks==NULL)
    {
        return true;
    }
    return (hooks->struct_size==sizeof(htls_ops_hooks_t))
           && (hooks->abi_version==HTLS_OPS_ABI_VERSION)
           && (hooks->reserved==0);
}

#if HTLS_ENABLE_LOG_HOOK
static const char *htls_ops_log_message(uint32_t event_code)
{
    switch(event_code)
    {
    case HTLS_OPS_EVENT_HANDSHAKE_START:
        return "handshake start";
    case HTLS_OPS_EVENT_HANDSHAKE_COMPLETE:
        return "handshake complete";
    case HTLS_OPS_EVENT_HANDSHAKE_FAILURE:
        return "handshake failure";
    case HTLS_OPS_EVENT_ALERT_SENT:
        return "alert sent";
    case HTLS_OPS_EVENT_ALERT_RECEIVED:
        return "alert received";
    case HTLS_OPS_EVENT_CERTIFICATE_VERIFY_FAILURE:
        return "certificate verification failure";
    case HTLS_OPS_EVENT_CLIENT_CERTIFICATE:
        return "client certificate result";
    case HTLS_OPS_EVENT_POST_HANDSHAKE_AUTH:
        return "post handshake auth result";
    case HTLS_OPS_EVENT_SESSION_RESUMED:
        return "session resumed";
    case HTLS_OPS_EVENT_SESSION_RESUMPTION_REJECTED:
        return "session resumption rejected";
    case HTLS_OPS_EVENT_SESSION_TICKET_ISSUED:
        return "session ticket issued";
    case HTLS_OPS_EVENT_SESSION_TICKET_RECEIVED:
        return "session ticket received";
    case HTLS_OPS_EVENT_EARLY_DATA_ACCEPTED:
        return "early data accepted";
    case HTLS_OPS_EVENT_EARLY_DATA_REJECTED:
        return "early data rejected";
    case HTLS_OPS_EVENT_KEY_UPDATE:
        return "key update";
    case HTLS_OPS_EVENT_CONNECTION_CLOSE:
        return "connection close";
    case HTLS_OPS_EVENT_CONNECTION_DESTROY:
        return "connection destroy";
    case HTLS_OPS_EVENT_ERROR:
        return "error queue event";
    case HTLS_OPS_EVENT_HSM_ERROR:
        return "hsm error";
    case HTLS_OPS_EVENT_TIMEOUT:
        return "timeout";
    case HTLS_OPS_EVENT_METRIC:
        return "metric";
    default:
        break;
    }
    return "tls event";
}
#endif

static void htls_ops_make_event(htls_context_t *context,htls_ops_event_t *event,uint16_t type,uint8_t severity,uint32_t error_code,uint32_t reason_code,uint64_t value)
{
    if((context==NULL) || (event==NULL))
    {
        return;
    }
    memset(event,0,sizeof(*event));
    event->struct_size=(uint32_t)sizeof(*event);
    event->abi_version=(uint16_t)HTLS_OPS_ABI_VERSION;
    event->type=type;
    event->timestamp_us=htls_internal_monotonic_now_us();
    event->protocol_version=context->negotiated_version;
    if(event->protocol_version==0)
    {
        if(context->max_version!=0)
        {
            event->protocol_version=context->max_version;
        }
        else if(context->min_version!=0)
        {
            event->protocol_version=context->min_version;
        }
        else if(context->flags.quic)
        {
            event->protocol_version=HTLS_VERSION_TLS13;
        }
    }
    event->role=(uint8_t)context->htls_tls_role;
    event->severity=severity;
    event->error_code=error_code;
    event->reason_code=reason_code;
    event->event_code=type;
    event->cipher_suite=context->cipher_suite;
    event->value=value;
    if(context->flags.resuming
            || (context->flags.tls13 && context->flags.tls13_psk_selected
                && (context->tls13_psk_source==HTLS_TLS13_PSK_SOURCE_RESUMPTION)))
    {
        event->flags|=HTLS_OPS_FLAG_RESUMED;
    }
    if(context->flags.tls13_psk_selected || context->flags.tls13_psk_offered)
    {
        event->flags|=HTLS_OPS_FLAG_PSK;
    }
    if(context->flags.tls13_psk_ke)
    {
        event->flags|=HTLS_OPS_FLAG_PSK_KE;
    }
    if(context->flags.tls13_early_data_offered || ((context->ops_flags&HTLS_OPS_STATE_EARLY_OFFERED)!=0))
    {
        event->flags|=HTLS_OPS_FLAG_EARLY_DATA_OFFERED;
    }
    if(context->flags.tls13_early_data_accepted)
    {
        event->flags|=HTLS_OPS_FLAG_EARLY_DATA_ACCEPTED;
    }
    if(context->flags.renegotiating)
    {
        event->flags|=HTLS_OPS_FLAG_RENEGOTIATION;
    }
    if(context->flags.tls13_pha_offered || context->flags.tls13_pha_pending || context->flags.tls13_pha_complete)
    {
        event->flags|=HTLS_OPS_FLAG_POST_HANDSHAKE_AUTH;
    }
    if(context->flags.dtls)
    {
        event->flags|=HTLS_OPS_FLAG_DTLS;
    }
    if(context->flags.quic)
    {
        event->flags|=HTLS_OPS_FLAG_QUIC;
    }
    if(context->flags.hsm_pending)
    {
        event->flags|=HTLS_OPS_FLAG_HSM_PENDING;
    }
    if(((context->ops_flags&HTLS_OPS_STATE_HANDSHAKE_STARTED)!=0) && (context->ops_handshake_start_us!=0))
    {
        uint64_t now=htls_internal_monotonic_now_us();
        if(now>=context->ops_handshake_start_us)
        {
            event->duration_us=now-context->ops_handshake_start_us;
        }
    }
}

static void htls_ops_dispatch_event(const htls_ops_hooks_t *hooks,const htls_ops_event_t *event)
{
    if((hooks==NULL) || (event==NULL) || !htls_ops_hooks_valid(hooks))
    {
        return;
    }
#if HTLS_ENABLE_AUDIT_HOOK
    if(hooks->audit_callback!=NULL)
    {
        hooks->audit_callback(hooks->audit_user_data,event);
    }
#endif
#if HTLS_ENABLE_LOG_HOOK
    if(hooks->log_callback!=NULL)
    {
        hooks->log_callback(hooks->log_user_data,(htls_ops_log_level_t)event->severity,event->event_code,htls_ops_log_message(event->event_code),event);
    }
#endif
}

static htls_ops_event_t *htls_ops_event_reserve(htls_context_t *context)
{
    if(context==NULL)
    {
        return NULL;
    }
    const htls_ops_hooks_t *hooks=context->htls_tls_config.ops_hooks;
    if((hooks==NULL) || !htls_ops_hooks_valid(hooks))
    {
        return NULL;
    }
    bool want_audit=false;
    bool want_log=false;
#if HTLS_ENABLE_AUDIT_HOOK
    want_audit=(hooks->audit_callback!=NULL);
#endif
#if HTLS_ENABLE_LOG_HOOK
    want_log=(hooks->log_callback!=NULL);
#endif
    if(!want_audit && !want_log)
    {
        return NULL;
    }
    if(context->ops_pending_count>=HTLS_OPS_EVENT_QUEUE_CAPACITY)
    {
        if(context->ops_pending_dropped<UINT16_MAX)
        {
            context->ops_pending_dropped++;
        }
        return NULL;
    }
    htls_ops_event_t *event=&context->ops_pending[context->ops_pending_count];
    context->ops_pending_count++;
    return event;
}

static void htls_ops_event_emit(htls_context_t *context,uint16_t type,uint8_t severity,uint32_t error_code,uint32_t reason_code,uint64_t value)
{
    htls_ops_event_t *event=htls_ops_event_reserve(context);
    if(event==NULL)
    {
        return;
    }
    htls_ops_make_event(context,event,type,severity,error_code,reason_code,value);
}

static void htls_ops_metric_add(htls_context_t *context,htls_ops_metric_t metric,uint64_t delta)
{
#if HTLS_ENABLE_TELEMETRY_HOOK
    if((context==NULL) || (metric>=HTLS_OPS_METRIC_COUNT) || (delta==0))
    {
        return;
    }
    const htls_ops_hooks_t *hooks=context->htls_tls_config.ops_hooks;
    if((hooks==NULL) || !htls_ops_hooks_valid(hooks) || (hooks->telemetry_callback==NULL))
    {
        return;
    }
    if((UINT64_MAX-context->ops_metrics[metric])<delta)
    {
        context->ops_metrics[metric]=UINT64_MAX;
        return;
    }
    context->ops_metrics[metric]+=delta;
#else
    (void)context;
    (void)metric;
    (void)delta;
#endif
}

static void htls_ops_snapshot_take(htls_context_t *context,htls_ops_dispatch_snapshot_t *snapshot)
{
    if(snapshot==NULL)
    {
        return;
    }
    memset(&snapshot->hooks,0,sizeof(snapshot->hooks));
#if HTLS_ENABLE_AUDIT_HOOK || HTLS_ENABLE_LOG_HOOK
    snapshot->event_count=0;
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    snapshot->metrics_valid=false;
    memset(snapshot->metrics,0,sizeof(snapshot->metrics));
#endif
    if(context==NULL)
    {
        return;
    }
    const htls_ops_hooks_t *hooks=context->htls_tls_config.ops_hooks;
    if((hooks==NULL) || !htls_ops_hooks_valid(hooks))
    {
        return;
    }
    bool any_callback=false;
#if HTLS_ENABLE_AUDIT_HOOK
    any_callback=any_callback || (hooks->audit_callback!=NULL);
#endif
#if HTLS_ENABLE_LOG_HOOK
    any_callback=any_callback || (hooks->log_callback!=NULL);
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    any_callback=any_callback || (hooks->telemetry_callback!=NULL);
#endif
    if(!any_callback)
    {
        return;
    }
    snapshot->hooks=*hooks;
#if HTLS_ENABLE_AUDIT_HOOK || HTLS_ENABLE_LOG_HOOK
    uint16_t count=context->ops_pending_count;
    if(count>HTLS_OPS_EVENT_QUEUE_CAPACITY)
    {
        count=(uint16_t)HTLS_OPS_EVENT_QUEUE_CAPACITY;
    }
    snapshot->event_count=count;
    if(count>0)
    {
        memcpy(snapshot->events,context->ops_pending,(size_t)count*sizeof(htls_ops_event_t));
    }
#endif
    context->ops_pending_count=0;
#if HTLS_ENABLE_TELEMETRY_HOOK
    if(hooks->telemetry_callback!=NULL)
    {
        bool any_metric=false;
        for(uint32_t metric=0; metric<(uint32_t)HTLS_OPS_METRIC_COUNT; metric++)
        {
            uint64_t delta=context->ops_metrics[metric];
            if(delta==0)
            {
                continue;
            }
            snapshot->metrics[metric]=delta;
            any_metric=true;
        }
        if(any_metric)
        {
            htls_ops_make_event(context,&snapshot->metric_template,HTLS_OPS_EVENT_METRIC,
                                HTLS_OPS_LOG_DEBUG,0,0,0);
            snapshot->metrics_valid=true;
        }
    }
#endif
    memset(context->ops_metrics,0,sizeof(context->ops_metrics));
}

static void htls_ops_snapshot_dispatch(const htls_ops_dispatch_snapshot_t *snapshot)
{
    if((snapshot==NULL) || !htls_ops_hooks_valid(&snapshot->hooks))
    {
        return;
    }
#if HTLS_ENABLE_AUDIT_HOOK || HTLS_ENABLE_LOG_HOOK
    for(uint16_t i=0; (i<snapshot->event_count) && (i<HTLS_OPS_EVENT_QUEUE_CAPACITY); i++)
    {
        htls_ops_dispatch_event(&snapshot->hooks,&snapshot->events[i]);
    }
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    if(snapshot->metrics_valid && (snapshot->hooks.telemetry_callback!=NULL))
    {
        htls_ops_telemetry_callback_t callback=snapshot->hooks.telemetry_callback;
        void *user_data=snapshot->hooks.telemetry_user_data;
        for(uint32_t metric=0; metric<(uint32_t)HTLS_OPS_METRIC_COUNT; metric++)
        {
            uint64_t delta=snapshot->metrics[metric];
            if(delta==0)
            {
                continue;
            }
            htls_ops_event_t event=snapshot->metric_template;
            event.value=delta;
            callback(user_data,(htls_ops_metric_t)metric,delta,&event);
        }
    }
#endif
}

static void htls_ops_emit_handshake_start(htls_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    if((context->ops_flags&HTLS_OPS_STATE_HANDSHAKE_STARTED)!=0)
    {
        if(!context->flags.renegotiating || ((context->ops_flags&HTLS_OPS_STATE_HANDSHAKE_COMPLETE)==0))
        {
            return;
        }
        context->ops_flags&=~(HTLS_OPS_STATE_HANDSHAKE_STARTED|HTLS_OPS_STATE_HANDSHAKE_COMPLETE
                              |HTLS_OPS_STATE_HANDSHAKE_FAILED|HTLS_OPS_STATE_DECISIONS_EMITTED
                              |HTLS_OPS_STATE_RESUME_OFFERED|HTLS_OPS_STATE_EARLY_OFFERED);
    }
    context->ops_flags|=HTLS_OPS_STATE_HANDSHAKE_STARTED;
    context->ops_flags&=~(HTLS_OPS_STATE_HANDSHAKE_COMPLETE|HTLS_OPS_STATE_HANDSHAKE_FAILED
                          |HTLS_OPS_STATE_DECISIONS_EMITTED);
    context->ops_handshake_start_us=htls_internal_monotonic_now_us();
    if(context->flags.resume_requested || context->flags.tls13_resume_requested
            || ((context->ticket_state!=NULL) && (context->ticket_state->htls_tls_length>0))
            || (context->session_id_length>0))
    {
        context->ops_flags|=HTLS_OPS_STATE_RESUME_OFFERED;
    }
    htls_ops_metric_add(context,HTLS_OPS_METRIC_HANDSHAKE_ATTEMPTS,1);
    htls_ops_event_emit(context,HTLS_OPS_EVENT_HANDSHAKE_START,
                        (context->flags.renegotiating)?HTLS_OPS_LOG_NOTICE:HTLS_OPS_LOG_INFO,
                        0,0,0);
}

static void htls_ops_emit_handshake_complete(htls_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    if(((context->ops_flags&HTLS_OPS_STATE_HANDSHAKE_STARTED)==0)
            || ((context->ops_flags&HTLS_OPS_STATE_HANDSHAKE_COMPLETE)!=0)
            || ((context->ops_flags&HTLS_OPS_STATE_HANDSHAKE_FAILED)!=0))
    {
        return;
    }
    context->ops_flags|=HTLS_OPS_STATE_HANDSHAKE_COMPLETE;
    htls_ops_metric_add(context,HTLS_OPS_METRIC_HANDSHAKE_SUCCESS,1);
    htls_ops_event_emit(context,HTLS_OPS_EVENT_HANDSHAKE_COMPLETE,HTLS_OPS_LOG_NOTICE,0,0,0);
    if((context->ops_flags&HTLS_OPS_STATE_DECISIONS_EMITTED)!=0)
    {
        return;
    }
    context->ops_flags|=HTLS_OPS_STATE_DECISIONS_EMITTED;
    bool resumed=context->flags.resuming
                 || (context->flags.tls13 && context->flags.tls13_psk_selected
                     && (context->tls13_psk_source==HTLS_TLS13_PSK_SOURCE_RESUMPTION));
    if(resumed)
    {
        htls_ops_metric_add(context,HTLS_OPS_METRIC_SESSION_RESUMED,1);
        htls_ops_event_emit(context,HTLS_OPS_EVENT_SESSION_RESUMED,HTLS_OPS_LOG_NOTICE,0,0,0);
    }
    else if((context->ops_flags&HTLS_OPS_STATE_RESUME_OFFERED)!=0)
    {
        htls_ops_metric_add(context,HTLS_OPS_METRIC_SESSION_RESUMPTION_REJECTED,1);
        htls_ops_event_emit(context,HTLS_OPS_EVENT_SESSION_RESUMPTION_REJECTED,HTLS_OPS_LOG_WARN,0,HTLS_OPS_REASON_POLICY,0);
    }
    bool early_offered=((context->ops_flags&HTLS_OPS_STATE_EARLY_OFFERED)!=0)
                       || context->flags.tls13_early_data_offered;
    if(early_offered)
    {
        if(context->flags.tls13_early_data_accepted)
        {
            htls_ops_metric_add(context,HTLS_OPS_METRIC_EARLY_DATA_ACCEPTED,1);
            htls_ops_event_emit(context,HTLS_OPS_EVENT_EARLY_DATA_ACCEPTED,HTLS_OPS_LOG_NOTICE,0,0,0);
        }
        else
        {
            htls_ops_metric_add(context,HTLS_OPS_METRIC_EARLY_DATA_REJECTED,1);
            htls_ops_event_emit(context,HTLS_OPS_EVENT_EARLY_DATA_REJECTED,HTLS_OPS_LOG_WARN,0,HTLS_OPS_REASON_POLICY,0);
        }
    }
}

static void htls_ops_emit_handshake_failure(htls_context_t *context,uint32_t error_code)
{
    if(context==NULL)
    {
        return;
    }
    if(((context->ops_flags&HTLS_OPS_STATE_HANDSHAKE_FAILED)!=0)
            || ((context->ops_flags&HTLS_OPS_STATE_HANDSHAKE_COMPLETE)!=0))
    {
        return;
    }
    if((context->ops_flags&HTLS_OPS_STATE_HANDSHAKE_STARTED)==0)
    {
        context->ops_flags|=HTLS_OPS_STATE_HANDSHAKE_STARTED;
        context->ops_handshake_start_us=htls_internal_monotonic_now_us();
        htls_ops_metric_add(context,HTLS_OPS_METRIC_HANDSHAKE_ATTEMPTS,1);
    }
    context->ops_flags|=HTLS_OPS_STATE_HANDSHAKE_FAILED;
    htls_ops_metric_add(context,HTLS_OPS_METRIC_HANDSHAKE_FAILURE,1);
    htls_ops_event_emit(context,HTLS_OPS_EVENT_HANDSHAKE_FAILURE,HTLS_OPS_LOG_ERROR,error_code,0,0);
}

static void htls_ops_emit_alert_sent(htls_context_t *context,uint8_t level,uint8_t description)
{
    if(context==NULL)
    {
        return;
    }
    htls_ops_metric_add(context,HTLS_OPS_METRIC_ALERTS_SENT,1);
    htls_ops_event_t *event=htls_ops_event_reserve(context);
    if(event==NULL)
    {
        return;
    }
    htls_ops_make_event(context,event,HTLS_OPS_EVENT_ALERT_SENT,(level==2)?HTLS_OPS_LOG_WARN:HTLS_OPS_LOG_INFO,
                        description,description,0);
    event->alert_level=level;
    event->alert_description=description;
    if(level==2)
    {
        event->flags|=HTLS_OPS_FLAG_ALERT_FATAL;
    }
}

static void htls_ops_emit_alert_received(htls_context_t *context,uint8_t level,uint8_t description)
{
    if(context==NULL)
    {
        return;
    }
    htls_ops_metric_add(context,HTLS_OPS_METRIC_ALERTS_RECEIVED,1);
    htls_ops_event_t *event=htls_ops_event_reserve(context);
    if(event==NULL)
    {
        return;
    }
    htls_ops_make_event(context,event,HTLS_OPS_EVENT_ALERT_RECEIVED,(level==2)?HTLS_OPS_LOG_WARN:HTLS_OPS_LOG_INFO,
                        description,description,0);
    event->alert_level=level;
    event->alert_description=description;
    if(level==2)
    {
        event->flags|=HTLS_OPS_FLAG_ALERT_FATAL;
    }
}

static void htls_ops_emit_cert_verify_failure(htls_context_t *context,uint32_t error_code,uint32_t reason)
{
    htls_ops_event_emit(context,HTLS_OPS_EVENT_CERTIFICATE_VERIFY_FAILURE,HTLS_OPS_LOG_ERROR,error_code,reason,0);
}

static void htls_ops_emit_client_certificate(htls_context_t *context,bool success,uint32_t error_code)
{
    htls_ops_event_t *event=htls_ops_event_reserve(context);
    if(event==NULL)
    {
        return;
    }
    htls_ops_make_event(context,event,HTLS_OPS_EVENT_CLIENT_CERTIFICATE,
                        success?HTLS_OPS_LOG_INFO:HTLS_OPS_LOG_ERROR,
                        success?0:error_code,0,success?1:0);
    event->flags|=HTLS_OPS_FLAG_CLIENT_CERTIFICATE;
}

static void htls_ops_emit_pha(htls_context_t *context,bool success,uint32_t error_code)
{
    htls_ops_event_emit(context,HTLS_OPS_EVENT_POST_HANDSHAKE_AUTH,success?HTLS_OPS_LOG_NOTICE:HTLS_OPS_LOG_ERROR,
                        success?0:error_code,0,success?1:0);
}

static void htls_ops_emit_ticket_issued(htls_context_t *context)
{
    htls_ops_event_emit(context,HTLS_OPS_EVENT_SESSION_TICKET_ISSUED,HTLS_OPS_LOG_INFO,0,0,0);
}

static void htls_ops_emit_ticket_received(htls_context_t *context)
{
    htls_ops_event_emit(context,HTLS_OPS_EVENT_SESSION_TICKET_RECEIVED,HTLS_OPS_LOG_INFO,0,0,0);
}

static void htls_ops_note_resume_offered(htls_context_t *context)
{
    if(context!=NULL)
    {
        context->ops_flags|=HTLS_OPS_STATE_RESUME_OFFERED;
    }
}

static void htls_ops_note_early_data_offered(htls_context_t *context)
{
    if(context!=NULL)
    {
        context->ops_flags|=HTLS_OPS_STATE_EARLY_OFFERED;
    }
}

static void htls_ops_emit_key_update(htls_context_t *context,bool received,bool request_update)
{
    if(context==NULL)
    {
        return;
    }
    htls_ops_metric_add(context,HTLS_OPS_METRIC_KEY_UPDATES,1);
    htls_ops_event_t *event=htls_ops_event_reserve(context);
    if(event==NULL)
    {
        return;
    }
    htls_ops_make_event(context,event,HTLS_OPS_EVENT_KEY_UPDATE,HTLS_OPS_LOG_INFO,0,
                        received?HTLS_OPS_REASON_PEER:HTLS_OPS_REASON_LOCAL,received?0:1);
    if(request_update)
    {
        event->flags|=HTLS_OPS_FLAG_REQUEST_UPDATE;
    }
}

static void htls_ops_emit_connection_close(htls_context_t *context,uint32_t reason,uint32_t error_code)
{
    if(context==NULL)
    {
        return;
    }
    if((context->ops_flags&HTLS_OPS_STATE_CLOSE_EMITTED)!=0)
    {
        return;
    }
    context->ops_flags|=HTLS_OPS_STATE_CLOSE_EMITTED;
    htls_ops_metric_add(context,HTLS_OPS_METRIC_CONNECTIONS_CLOSED,1);
    htls_ops_event_emit(context,HTLS_OPS_EVENT_CONNECTION_CLOSE,
                        (reason==HTLS_OPS_REASON_LOCAL || reason==HTLS_OPS_REASON_SHUTDOWN)?HTLS_OPS_LOG_INFO:HTLS_OPS_LOG_WARN,
                        error_code,reason,0);
}

static void htls_ops_emit_timeout(htls_context_t *context,uint32_t reason,uint32_t error_code)
{
    if(context==NULL)
    {
        return;
    }
    htls_ops_metric_add(context,HTLS_OPS_METRIC_TIMEOUTS,1);
    htls_ops_event_emit(context,HTLS_OPS_EVENT_TIMEOUT,HTLS_OPS_LOG_WARN,error_code,reason,0);
}

static void htls_ops_emit_hsm_error(htls_context_t *context,uint32_t hsm_error,bool pending)
{
    if(context==NULL)
    {
        return;
    }
    htls_ops_metric_add(context,HTLS_OPS_METRIC_HSM_ERRORS,1);
    htls_ops_event_t *event=htls_ops_event_reserve(context);
    if(event==NULL)
    {
        return;
    }
    htls_ops_make_event(context,event,HTLS_OPS_EVENT_HSM_ERROR,HTLS_OPS_LOG_ERROR,
                        hsm_error,HTLS_OPS_REASON_HSM,hsm_error);
    if(pending)
    {
        event->flags|=HTLS_OPS_FLAG_HSM_PENDING;
    }
}

static void htls_ops_capture_destroy(htls_context_t *context,htls_ops_destroy_capture_t *capture)
{
    if(capture==NULL)
    {
        return;
    }
    memset(capture,0,sizeof(*capture));
    if(context==NULL)
    {
        return;
    }
    const htls_ops_hooks_t *hooks=context->htls_tls_config.ops_hooks;
    if((hooks!=NULL) && htls_ops_hooks_valid(hooks))
    {
        capture->hooks=*hooks;
    }
    htls_ops_make_event(context,&capture->event,HTLS_OPS_EVENT_CONNECTION_DESTROY,
                        HTLS_OPS_LOG_INFO,0,HTLS_OPS_REASON_LOCAL,0);
    context->ops_flags|=HTLS_OPS_STATE_DESTROY_EMITTED;
}

static void htls_ops_dispatch_destroy(const htls_ops_destroy_capture_t *capture)
{
    if(capture==NULL)
    {
        return;
    }
    htls_ops_dispatch_event(&capture->hooks,&capture->event);
}

#endif // HTLS_ENABLE_OPS_HOOKS
