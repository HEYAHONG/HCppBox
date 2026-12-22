/*
 * hbox 单元测试
 * htls 运维/审计/日志/遥测钩子：默认关闭符号/布局与启用事件/遥测/锁上下文/隔离/脱敏测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "hbox.h"
#if HTLS_ENABLE_OPS_HOOKS
#include "../../hnet/tls/htls_internal.h"
#endif

#define CHECK(cond) \
    do \
    { \
        if(!(cond)) \
        { \
            fprintf(stderr,"htls_ops_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
            return false; \
        } \
    } while(0)

#if HTLS_ENABLE_OPS_HOOKS

static const char htls_ops_test_certificate_pem[]=
"-----BEGIN CERTIFICATE-----\n"
"MIIC6zCCAdOgAwIBAgICEAAwDQYJKoZIhvcNAQELBQAwFDESMBAGA1UEAwwJbG9j\n"
"YWxob3N0MCAXDTIwMDEwMTAwMDAwMFoYDzIxMjAwMTAxMDAwMDAwWjAUMRIwEAYD\n"
"VQQDDAlsb2NhbGhvc3QwggEiMA0GCSqGSIb3DQEBAQUAA4IBDwAwggEKAoIBAQDo\n"
"mw/56RFtdsecTJa/wolsEhUrhcaACmv/TZ3DY4fABxAriNqDvbyxhDZgKh7VUMoN\n"
"vUC8h3jF/DfU95DMvS6+QBx/Mzc2/usq9KmZkRicFyvmdKm/rtM/MYxZJhH5kyEu\n"
"gr+e1lzOOmmNa7Hfc7c5ndvLes8dBkDzjMkwx4zraPmSg8P7IVi9LUYpaQLP5M1a\n"
"mbY2dvny8tmbscpp0kpUnSxF/3ALATizGOasVg4Hk6zBuZo8ZL4QJjKnqvS/Tl6s\n"
"aDP+XuG2XNKhJfeD5DZZW5MbQJEbl0H2kuQTKGnyt6nUzmZbJjb0FbSjI1dvqFBh\n"
"bTBdMqoT4VF2HnOoPsyRAgMBAAGjRTBDMBQGA1UdEQQNMAuCCWxvY2FsaG9zdDAM\n"
"BgNVHRMEBTADAQH/MB0GA1UdDgQWBBQ1IeM4QHzb+If5AaEtWEketaTTFTANBgkq\n"
"hkiG9w0BAQsFAAOCAQEAbqvUgpeqfDuHGs6+zG6RHmRfIewn7904WPnZdJbvX6we\n"
"mW98yY1TLonm93WuGbfSndcBDX7naUzzqSpVay0iMOeHkhXNbZXG5sqK9/sbwXWY\n"
"ASJkgvBiRA8wBFiFXkVGVCA30wwmTthzTI4w5kIIFhyhtn/0kycGdkkF2zEAzUOM\n"
"eQ4KM5I7LZDx4KHhhMypXQNUQpVhsIlgq8Cw62r+Xl4dXplEFRnc55TrwpW9WCwg\n"
"L9t1bBjW+e8YVR/zkQ2Adb4tCPnB3yMM93ULGoaJ/eHloZet6IesQUpKXQ0CObn+\n"
"p5b3cE/T81w5ptbIwX8GuFHn2djUuqwvNF3WolJZ5Q==\n"
"-----END CERTIFICATE-----\n";
static const char htls_ops_test_private_key_pem[]=
"-----BEGIN RSA PRIVATE KEY-----\n"
"MIIEowIBAAKCAQEA6JsP+ekRbXbHnEyWv8KJbBIVK4XGgApr/02dw2OHwAcQK4ja\n"
"g728sYQ2YCoe1VDKDb1AvId4xfw31PeQzL0uvkAcfzM3Nv7rKvSpmZEYnBcr5nSp\n"
"v67TPzGMWSYR+ZMhLoK/ntZczjppjWux33O3OZ3by3rPHQZA84zJMMeM62j5koPD\n"
"+yFYvS1GKWkCz+TNWpm2Nnb58vLZm7HKadJKVJ0sRf9wCwE4sxjmrFYOB5Oswbma\n"
"PGS+ECYyp6r0v05erGgz/l7htlzSoSX3g+Q2WVuTG0CRG5dB9pLkEyhp8rep1M5m\n"
"WyY29BW0oyNXb6hQYW0wXTKqE+FRdh5zqD7MkQIDAQABAoIBAFzMUClh5IQJWUVw\n"
"AMxsLishY7TDYBgBEGkAbCphcO0ZZEgaByN79OXVW2QuKbLs0k9863DLk1FZeGTM\n"
"h8ZGy3k3VqcgpayZMvUmOut7SZgsXmVIsdg5RSn2+IkweQdavWgy3YPe/ZOBFk9H\n"
"YeVF4xlncyLQ0gRAVHVV+4YsdnoL2nNCbEeU9EmoCzG/ToPjTM0uVaHHU0+M34CK\n"
"bTq3FXLQXF7wTiSS9wvKy4ClEt1qd0oDJqxBFl2ddPzYXPX6OXwCbRjqNTDmjwMX\n"
"i95oW7upHuMXWZ21NEJEET7xwbFP65kBPE/sW3qDQWrTIZ8aEV8Id4DfVY6C81kB\n"
"3O+JM+kCgYEA/pxID5JfKIu7uSEgN1qWxZsnGvKlKPtmflzR1SMWDS1Nacg0wTpF\n"
"4087l+TAEg03jTxhE5YjXNCDGFpSO4H26udFzYhYHjbix43L/KZ9P9FA512A1kgO\n"
"HLoEG5Tq1m0WrXo3h20TqRPd5hzW3NVGnW0M9LFRFTPAYrrG+N5v/yMCgYEA6eAJ\n"
"sig+Ajo2lIPODM/5DkOZCedwt2JFLxLVuAL1Lsf3jJuM3tKZz/LWNMyh6iw+Hbbx\n"
"jifBe0RColt4yCNxME58XsqM9d9atl2kNQthG0SYcWI9Ar3tqXY0eWPfdQ+cHtRO\n"
"FwWkn/EcQUvDAakDP66gC/SpGhN8+JADgtewursCgYBzVWnTG/PdEwcTQm0she2c\n"
"T770Fww3t0HjZbprePxJNcdGbrlu+i2kXUTadnWG99O9N6elzrHwHkf0JR3w9Ntb\n"
"5y2Yf/WioiwyRworRWOhH/HtnE57QqKZ4q1vrRJ/1WSbaqxyvTdVtLkkvtWZrUbS\n"
"kw52XUgkeY/haUgufdxvzwKBgCQoMteMSSnm/hEv32czr/l4kexqD48Kbk+8xbXR\n"
"Hz7AQ5FFax33yTfQ/zTifhXKCUBmzCmCE/OOtg6LvbyTXihtueSdw/UvNsMC7yQU\n"
"QksI69h7q5sE6f1M/QfXXPCoHSbXA8ujX7QqfofJwrg6/PmXcb7ncE1LvgJfoWtV\n"
"FUmJAoGBAN0OT7w73qH0ENjKyijrtZ/qO1s6G29y0wfpnl0SDEPh1ouA+D3GmZgL\n"
"nmMmdAxt/fjdADv5QycvZWbIhBKQYXNruXgvr5j4+e7AmFu2l/2PwmoAAmISyQgM\n"
"x0dH2YlfGKP3M1b9GRDppsnb+L/2OTbObB0W2Fd9IaXdvfHMQPfo\n"
"-----END RSA PRIVATE KEY-----\n";


static bool htls_ops_test_load_credentials(htls_credentials_t *credentials)
{
    return (credentials!=NULL)
           && htls_credentials_load_certificate_pem(credentials,(const uint8_t *)htls_ops_test_certificate_pem,sizeof(htls_ops_test_certificate_pem)-1)
           && htls_credentials_load_rsa_private_key_pem(credentials,(const uint8_t *)htls_ops_test_private_key_pem,sizeof(htls_ops_test_private_key_pem)-1);
}

static void htls_ops_test_poll_backoff(void)
{
    static thread_local unsigned counter=0;
    counter++;
    if((counter&0x0F)==0)
    {
        std::this_thread::sleep_for(std::chrono::microseconds(50));
    }
    else
    {
        std::this_thread::yield();
    }
}

struct OpsStreamLink
{
    std::vector<uint8_t> a_to_b;
    std::vector<uint8_t> b_to_a;
};

struct OpsStreamEndpoint
{
    OpsStreamLink *link;
    bool from_a;
};

static int htls_ops_test_stream_read(htls_net_t *net,uint8_t *buffer,size_t length)
{
    OpsStreamEndpoint *endpoint=(OpsStreamEndpoint *)htls_net_get_user(net);
    if(endpoint==NULL)
    {
        return -1;
    }
    std::vector<uint8_t> &queue=endpoint->from_a?endpoint->link->b_to_a:endpoint->link->a_to_b;
    if(queue.empty())
    {
        return 0;
    }
    size_t copy=length;
    if(copy>queue.size())
    {
        copy=queue.size();
    }
    if(copy>64)
    {
        copy=64;
    }
    if(copy>0)
    {
        memcpy(buffer,queue.data(),copy);
        queue.erase(queue.begin(),queue.begin()+(std::ptrdiff_t)copy);
    }
    return (int)copy;
}

static int htls_ops_test_stream_write(htls_net_t *net,const uint8_t *buffer,size_t length)
{
    OpsStreamEndpoint *endpoint=(OpsStreamEndpoint *)htls_net_get_user(net);
    if(endpoint==NULL)
    {
        return -1;
    }
    std::vector<uint8_t> &queue=endpoint->from_a?endpoint->link->a_to_b:endpoint->link->b_to_a;
    queue.insert(queue.end(),buffer,buffer+length);
    return (int)length;
}

struct OpsDatagramLink
{
    std::vector<std::vector<uint8_t> > a_to_b;
    std::vector<std::vector<uint8_t> > b_to_a;
};

struct OpsDatagramEndpoint
{
    OpsDatagramLink *link;
    bool from_a;
};

static int htls_ops_test_datagram_read(htls_net_t *net,uint8_t *buffer,size_t length)
{
    OpsDatagramEndpoint *endpoint=(OpsDatagramEndpoint *)htls_net_get_user(net);
    if(endpoint==NULL)
    {
        return -1;
    }
    std::vector<std::vector<uint8_t> > &queue=endpoint->from_a?endpoint->link->b_to_a:endpoint->link->a_to_b;
    if(queue.empty())
    {
        return 0;
    }
    std::vector<uint8_t> &packet=queue.front();
    if(packet.size()>length)
    {
        return -1;
    }
    if(!packet.empty())
    {
        memcpy(buffer,packet.data(),packet.size());
    }
    int read_length=(int)packet.size();
    queue.erase(queue.begin());
    return read_length;
}

static int htls_ops_test_datagram_write(htls_net_t *net,const uint8_t *buffer,size_t length)
{
    OpsDatagramEndpoint *endpoint=(OpsDatagramEndpoint *)htls_net_get_user(net);
    if(endpoint==NULL)
    {
        return -1;
    }
    std::vector<std::vector<uint8_t> > &queue=endpoint->from_a?endpoint->link->a_to_b:endpoint->link->b_to_a;
    queue.push_back(std::vector<uint8_t>(buffer,buffer+length));
    return (int)length;
}

struct OpsLockTracker
{
    std::recursive_mutex mutex;
    std::atomic<int> depth{0};
    std::atomic<int> max_depth{0};
    std::atomic<long> locks{0};
    std::atomic<long> unlocks{0};
};

static void htls_ops_test_lock_callback(void *usr)
{
    OpsLockTracker *tracker=(OpsLockTracker *)usr;
    if(tracker==NULL)
    {
        return;
    }
    tracker->mutex.lock();
    tracker->locks.fetch_add(1,std::memory_order_relaxed);
    int depth=tracker->depth.fetch_add(1,std::memory_order_relaxed)+1;
    int old=tracker->max_depth.load(std::memory_order_relaxed);
    while((depth>old) && !tracker->max_depth.compare_exchange_weak(old,depth,std::memory_order_relaxed))
    {
    }
}

static void htls_ops_test_unlock_callback(void *usr)
{
    OpsLockTracker *tracker=(OpsLockTracker *)usr;
    if(tracker==NULL)
    {
        return;
    }
    tracker->depth.fetch_sub(1,std::memory_order_relaxed);
    tracker->unlocks.fetch_add(1,std::memory_order_relaxed);
    tracker->mutex.unlock();
}

struct OpsCallbackGate
{
    std::atomic<bool> armed{false};
    std::atomic<int> target_event{-1};
    std::atomic<int> target_metric{-1};
    std::atomic<bool> entered{false};
    std::atomic<bool> release{false};

    void wait_released(void)
    {
        release.store(true,std::memory_order_release);
    }
};

struct OpsCollector
{
    std::mutex mutex;
    std::vector<htls_ops_event_t> events;
    struct LogRecord
    {
        htls_ops_log_level_t level;
        uint32_t event_code;
        std::string message;
        htls_ops_event_t event;
    };
    std::vector<LogRecord> logs;
    struct MetricRecord
    {
        htls_ops_metric_t metric;
        uint64_t delta;
        htls_ops_event_t event;
    };
    std::vector<MetricRecord> metrics;
    uint64_t totals[HTLS_OPS_METRIC_COUNT];
    OpsLockTracker *lock_tracker=NULL;
    std::atomic<int> bad_lock_depth{0};
    bool reentrant_query=false;
    htls_context_t *tls_context=NULL;
    htls_dtls_context_t *dtls_context=NULL;
    htls_quic_context_t *quic_context=NULL;
    htls_context_t *destroy_reenter_context=NULL;
    OpsCallbackGate *gate=NULL;
    std::atomic<bool> reenter_key_update{false};
    std::atomic<bool> reenter_key_update_done{false};
    std::atomic<int> reentry_attempts{0};
    std::atomic<int> reentry_errors{0};
    std::atomic<int> bad_event_fields{0};

    OpsCollector(void)
    {
        memset(totals,0,sizeof(totals));
    }

    void check_lock(void)
    {
        if(lock_tracker!=NULL)
        {
            if((lock_tracker->depth.load(std::memory_order_relaxed)!=0)
                    || (lock_tracker->locks.load(std::memory_order_relaxed)
                        !=lock_tracker->unlocks.load(std::memory_order_relaxed)))
            {
                bad_lock_depth.fetch_add(1,std::memory_order_relaxed);
            }
        }
    }

    void check_event(const htls_ops_event_t *event)
    {
        if((event==NULL) || (event->struct_size!=sizeof(htls_ops_event_t))
                || (event->abi_version!=HTLS_OPS_ABI_VERSION) || (event->type==HTLS_OPS_EVENT_NONE))
        {
            bad_event_fields.fetch_add(1,std::memory_order_relaxed);
        }
    }

    void maybe_query(const htls_ops_event_t *event)
    {
        if((event!=NULL) && (event->type==HTLS_OPS_EVENT_CONNECTION_DESTROY))
        {
            if(destroy_reenter_context!=NULL)
            {
                reentry_attempts.fetch_add(1,std::memory_order_relaxed);
                (void)htls_get_error(destroy_reenter_context);
            }
            return;
        }
        if(!reentrant_query)
        {
            return;
        }
        reentry_attempts.fetch_add(1,std::memory_order_relaxed);
        if(tls_context!=NULL)
        {
            (void)htls_get_error(tls_context);
            (void)htls_get_version(tls_context);
            (void)htls_is_nonblocking(tls_context);
        }
        if(dtls_context!=NULL)
        {
            (void)htls_dtls_get_version(dtls_context);
            (void)htls_dtls_is_connected(dtls_context);
            (void)htls_dtls_is_nonblocking(dtls_context);
        }
        if(quic_context!=NULL)
        {
            (void)htls_quic_get_state(quic_context);
            (void)htls_quic_is_connected(quic_context);
        }
    }

    void maybe_block_audit(uint16_t type)
    {
        if((gate==NULL) || !gate->armed.load(std::memory_order_acquire)
                || (gate->target_event.load(std::memory_order_relaxed)!=(int)type))
        {
            return;
        }
        if(!gate->armed.exchange(false,std::memory_order_acq_rel))
        {
            return;
        }
        gate->entered.store(true,std::memory_order_release);
        while(!gate->release.load(std::memory_order_acquire))
        {
            std::this_thread::yield();
        }
    }

    void maybe_block_telemetry(htls_ops_metric_t metric)
    {
        if((gate==NULL) || !gate->armed.load(std::memory_order_acquire)
                || (gate->target_metric.load(std::memory_order_relaxed)!=(int)metric))
        {
            return;
        }
        if(!gate->armed.exchange(false,std::memory_order_acq_rel))
        {
            return;
        }
        gate->entered.store(true,std::memory_order_release);
        while(!gate->release.load(std::memory_order_acquire))
        {
            std::this_thread::yield();
        }
    }

    void maybe_reenter_key_update(const htls_ops_event_t *event)
    {
        if((event==NULL) || (event->type!=HTLS_OPS_EVENT_KEY_UPDATE)
                || (tls_context==NULL) || !reenter_key_update.load(std::memory_order_acquire))
        {
            return;
        }
        if(!reenter_key_update_done.exchange(true,std::memory_order_acq_rel))
        {
            htls_result_t result=htls_key_update(tls_context,false);
            if(result==HTLS_ERROR)
            {
                reentry_errors.fetch_add(1,std::memory_order_relaxed);
            }
        }
    }

    size_t count_event(uint16_t type)
    {
        std::lock_guard<std::mutex> lock(mutex);
        size_t count=0;
        for(size_t i=0;i<events.size();i++)
        {
            if(events[i].type==type)
            {
                count++;
            }
        }
        return count;
    }

    size_t count_log_event(uint32_t event_code)
    {
        std::lock_guard<std::mutex> lock(mutex);
        size_t count=0;
        for(size_t i=0;i<logs.size();i++)
        {
            if(logs[i].event_code==event_code)
            {
                count++;
            }
        }
        return count;
    }

    bool last_event_of_type(uint16_t type,htls_ops_event_t *event)
    {
        std::lock_guard<std::mutex> lock(mutex);
        for(size_t i=events.size();i>0;i--)
        {
            if(events[i-1].type==type)
            {
                if(event!=NULL)
                {
                    *event=events[i-1];
                }
                return true;
            }
        }
        return false;
    }

    uint64_t metric_total(htls_ops_metric_t metric)
    {
        std::lock_guard<std::mutex> lock(mutex);
        return (metric<HTLS_OPS_METRIC_COUNT)?totals[metric]:0;
    }
};

#if HTLS_ENABLE_AUDIT_HOOK
static void htls_ops_test_audit_cb(void *user_data,const htls_ops_event_t *event)
{
    OpsCollector *collector=(OpsCollector *)user_data;
    if(collector==NULL)
    {
        return;
    }
    collector->check_lock();
    collector->check_event(event);
    collector->maybe_query(event);
    collector->maybe_reenter_key_update(event);
    if(event!=NULL)
    {
        collector->maybe_block_audit(event->type);
    }
    std::lock_guard<std::mutex> lock(collector->mutex);
    if(event!=NULL)
    {
        collector->events.push_back(*event);
    }
}
#endif

#if HTLS_ENABLE_LOG_HOOK
static void htls_ops_test_log_cb(void *user_data,htls_ops_log_level_t level,uint32_t event_code,const char *message,const htls_ops_event_t *event)
{
    OpsCollector *collector=(OpsCollector *)user_data;
    if(collector==NULL)
    {
        return;
    }
    collector->check_lock();
    collector->check_event(event);
    collector->maybe_query(event);
    if(event!=NULL)
    {
        collector->maybe_block_audit(event->type);
    }
    if((message==NULL) || (level<HTLS_OPS_LOG_DEBUG) || (level>HTLS_OPS_LOG_ERROR)
            || (strstr(message,"TOPSECRET")!=NULL) || (strstr(message,"PRIVATE KEY")!=NULL)
            || (strstr(message,"PIN")!=NULL) || (strstr(message,"ticket")!=NULL && strstr(message,"secret")!=NULL))
    {
        collector->bad_event_fields.fetch_add(1,std::memory_order_relaxed);
    }
    std::lock_guard<std::mutex> lock(collector->mutex);
    OpsCollector::LogRecord record;
    record.level=level;
    record.event_code=event_code;
    record.message=(message!=NULL)?message:"";
    if(event!=NULL)
    {
        record.event=*event;
    }
    else
    {
        memset(&record.event,0,sizeof(record.event));
    }
    collector->logs.push_back(record);
}
#endif

#if HTLS_ENABLE_TELEMETRY_HOOK
static void htls_ops_test_telemetry_cb(void *user_data,htls_ops_metric_t metric,uint64_t delta,const htls_ops_event_t *event)
{
    OpsCollector *collector=(OpsCollector *)user_data;
    if(collector==NULL)
    {
        return;
    }
    collector->check_lock();
    collector->maybe_query(event);
    if((metric>=HTLS_OPS_METRIC_COUNT) || (delta==0) || (event==NULL)
            || (event->struct_size!=sizeof(htls_ops_event_t)) || (event->abi_version!=HTLS_OPS_ABI_VERSION))
    {
        collector->bad_event_fields.fetch_add(1,std::memory_order_relaxed);
    }
    collector->maybe_block_telemetry(metric);
    std::lock_guard<std::mutex> lock(collector->mutex);
    if(metric<HTLS_OPS_METRIC_COUNT)
    {
        collector->totals[metric]+=delta;
    }
    OpsCollector::MetricRecord record;
    record.metric=metric;
    record.delta=delta;
    if(event!=NULL)
    {
        record.event=*event;
    }
    else
    {
        memset(&record.event,0,sizeof(record.event));
    }
    collector->metrics.push_back(record);
}
#endif

static htls_ops_hooks_t htls_ops_test_make_hooks(OpsCollector *collector)
{
    htls_ops_hooks_t hooks;
    htls_ops_hooks_init(&hooks);
#if HTLS_ENABLE_AUDIT_HOOK
    if(collector!=NULL)
    {
        hooks.audit_callback=htls_ops_test_audit_cb;
        hooks.audit_user_data=collector;
    }
#endif
#if HTLS_ENABLE_LOG_HOOK
    if(collector!=NULL)
    {
        hooks.log_callback=htls_ops_test_log_cb;
        hooks.log_user_data=collector;
    }
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    if(collector!=NULL)
    {
        hooks.telemetry_callback=htls_ops_test_telemetry_cb;
        hooks.telemetry_user_data=collector;
    }
#endif
    return hooks;
}

static bool htls_ops_test_fail_verify(htls_context_t *context,const uint8_t *certificate,size_t certificate_length,void *usr)
{
    (void)context;
    (void)certificate;
    (void)certificate_length;
    (void)usr;
    return false;
}

static bool htls_ops_test_allow_replay(htls_context_t *context,const uint8_t *ticket_nonce,size_t ticket_nonce_length,void *usr)
{
    (void)context;
    (void)ticket_nonce;
    (void)ticket_nonce_length;
    (void)usr;
    return true;
}

struct OpsTlsOptions
{
    uint16_t version=0;
    const htls_ops_hooks_t *client_hooks=NULL;
    const htls_ops_hooks_t *server_hooks=NULL;
    OpsLockTracker *client_lock=NULL;
    OpsLockTracker *server_lock=NULL;
    htls_verify_callback_t client_verify=NULL;
    void *client_verify_usr=NULL;
    const char *server_name="localhost";
    bool require_hostname=true;
    htls_session_cache_t *client_cache=NULL;
    htls_session_cache_t *server_cache=NULL;
    bool client_early_data=false;
    bool server_ticket=false;
    const uint8_t *server_ticket_key=NULL;
    size_t server_ticket_key_length=0;
    uint32_t server_max_early_data=0;
    htls_early_data_replay_check_t replay_check=NULL;
    void *replay_usr=NULL;
    bool client_ticket_request=true;
    bool client_certificate=false;
    bool server_require_client_certificate=false;
    bool client_pha=false;
    bool server_pha=false;
    const uint8_t *client_psk=NULL;
    size_t client_psk_length=0;
    const uint8_t *client_psk_identity=NULL;
    size_t client_psk_identity_length=0;
    const uint8_t *server_psk=NULL;
    size_t server_psk_length=0;
    const uint8_t *server_psk_identity=NULL;
    size_t server_psk_identity_length=0;
};

struct OpsTlsPair
{
    OpsStreamLink link;
    OpsStreamEndpoint client_endpoint;
    OpsStreamEndpoint server_endpoint;
    htls_credentials_t *credentials=NULL;
    htls_certificate_t client_anchor;
    htls_tls_config_t client_config;
    htls_tls_config_t server_config;
    htls_context_t *client=NULL;
    htls_context_t *server=NULL;
};

static void ops_tls_pair_free(OpsTlsPair &pair)
{
    if(pair.client!=NULL)
    {
        htls_context_free(pair.client);
        pair.client=NULL;
    }
    if(pair.server!=NULL)
    {
        htls_context_free(pair.server);
        pair.server=NULL;
    }
    if(pair.credentials!=NULL)
    {
        htls_credentials_free(pair.credentials);
        pair.credentials=NULL;
    }
}

static bool ops_tls_pair_create(OpsTlsPair &pair,const OpsTlsOptions &options)
{
    memset(&pair.client_config,0,sizeof(pair.client_config));
    memset(&pair.server_config,0,sizeof(pair.server_config));
    pair.link.a_to_b.clear();
    pair.link.b_to_a.clear();
    pair.credentials=NULL;
    pair.client=NULL;
    pair.server=NULL;
    pair.client_endpoint.link=&pair.link;
    pair.client_endpoint.from_a=true;
    pair.server_endpoint.link=&pair.link;
    pair.server_endpoint.from_a=false;
    pair.credentials=htls_credentials_create();
    bool ok=(pair.credentials!=NULL) && htls_ops_test_load_credentials(pair.credentials);
    if(!ok)
    {
        ops_tls_pair_free(pair);
        return false;
    }
    htls_tls_config_init(&pair.server_config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
    htls_tls_config_set_io(&pair.server_config,htls_ops_test_stream_read,htls_ops_test_stream_write,&pair.server_endpoint);
    ok=htls_tls_config_set_credentials(&pair.server_config,pair.credentials);
    pair.client_anchor.der=pair.server_config.certificate;
    pair.client_anchor.length=pair.server_config.certificate_length;
    if(options.server_require_client_certificate)
    {
        htls_tls_config_set_client_auth(&pair.server_config,true,true,&pair.client_anchor,1);
    }
    pair.server_config.flags.post_handshake_auth=options.server_pha;
    htls_tls_config_set_session_cache(&pair.server_config,options.server_cache);
    if(options.server_ticket)
    {
        htls_tls_config_set_session_ticket(&pair.server_config,true,options.server_ticket_key,options.server_ticket_key_length);
    }
    pair.server_config.max_early_data_size=options.server_max_early_data;
    htls_tls_config_set_early_data_replay_check(&pair.server_config,options.replay_check,options.replay_usr);
    if((options.server_psk!=NULL)&&(options.server_psk_length>0))
    {
        htls_tls_config_set_psk(&pair.server_config,options.server_psk,options.server_psk_length,
                                options.server_psk_identity,options.server_psk_identity_length);
    }
    if(options.server_lock!=NULL)
    {
        htls_tls_config_set_lock(&pair.server_config,htls_ops_test_lock_callback,htls_ops_test_unlock_callback,options.server_lock);
    }
    if(options.version!=0)
    {
        pair.server_config.min_version=options.version;
        pair.server_config.max_version=options.version;
    }
#if HTLS_ENABLE_OPS_HOOKS
    if(!htls_tls_config_set_ops_hooks(&pair.server_config,options.server_hooks))
    {
        ok=false;
    }
#endif
    htls_tls_config_init(&pair.client_config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
    htls_tls_config_set_io(&pair.client_config,htls_ops_test_stream_read,htls_ops_test_stream_write,&pair.client_endpoint);
    if(ok)
    {
        htls_tls_config_set_verify(&pair.client_config,HTLS_VERIFY_PEER,pair.server_config.certificate,pair.server_config.certificate_length,options.server_name,options.require_hostname);
        if(options.client_certificate)
        {
            ok=htls_tls_config_set_credentials(&pair.client_config,pair.credentials);
        }
    }
    pair.client_config.flags.post_handshake_auth=options.client_pha;
    htls_tls_config_set_verify_callback(&pair.client_config,options.client_verify,options.client_verify_usr);
    htls_tls_config_set_session_cache(&pair.client_config,options.client_cache);
    if(options.client_ticket_request)
    {
        htls_tls_config_set_session_ticket(&pair.client_config,true,NULL,0);
    }
    pair.client_config.flags.early_data=options.client_early_data;
    if((options.client_psk!=NULL)&&(options.client_psk_length>0))
    {
        htls_tls_config_set_psk(&pair.client_config,options.client_psk,options.client_psk_length,
                                options.client_psk_identity,options.client_psk_identity_length);
    }
    if(options.client_lock!=NULL)
    {
        htls_tls_config_set_lock(&pair.client_config,htls_ops_test_lock_callback,htls_ops_test_unlock_callback,options.client_lock);
    }
    if(options.version!=0)
    {
        pair.client_config.min_version=options.version;
        pair.client_config.max_version=options.version;
    }
#if HTLS_ENABLE_OPS_HOOKS
    if(!htls_tls_config_set_ops_hooks(&pair.client_config,options.client_hooks))
    {
        ok=false;
    }
#endif
    if(!ok)
    {
        ops_tls_pair_free(pair);
        return false;
    }
    pair.client=htls_context_create(&pair.client_config);
    pair.server=htls_context_create(&pair.server_config);
    if((pair.client==NULL) || (pair.server==NULL))
    {
        ops_tls_pair_free(pair);
        return false;
    }
    return true;
}

static bool ops_tls_pair_connect(OpsTlsPair &pair,size_t max_iterations=100000)
{
    bool client_connected=false;
    bool server_connected=false;
    bool ok=true;
    std::chrono::steady_clock::time_point deadline=std::chrono::steady_clock::now()+std::chrono::seconds(15);
    for(size_t i=0; ok && !(client_connected && server_connected) && (i<max_iterations)
            && (std::chrono::steady_clock::now()<deadline); i++)
    {
        htls_result_t result=htls_connect(pair.client);
        if(result==HTLS_OK)
        {
            client_connected=true;
        }
        else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
        {
            ok=false;
        }
        result=htls_connect(pair.server);
        if(result==HTLS_OK)
        {
            server_connected=true;
        }
        else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
        {
            ok=false;
        }
        if(ok && !(client_connected && server_connected))
        {
            htls_ops_test_poll_backoff();
        }
    }
    return ok && client_connected && server_connected;
}

static bool ops_tls_pair_exchange(OpsTlsPair &pair,const uint8_t *client_data,size_t length,uint8_t *server_output)
{
    size_t sent=0;
    size_t received=0;
    std::chrono::steady_clock::time_point deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
    while((sent<length || received<length) && (std::chrono::steady_clock::now()<deadline))
    {
        bool progressed=false;
        if(sent<length)
        {
            size_t written=0;
            htls_result_t result=htls_write(pair.client,client_data+sent,length-sent,&written);
            if(result==HTLS_OK)
            {
                sent+=written;
                progressed=true;
            }
            else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
            {
                return false;
            }
        }
        if(received<length)
        {
            size_t read_length=0;
            htls_result_t result=htls_read(pair.server,server_output+received,length-received,&read_length);
            if(result==HTLS_OK)
            {
                received+=read_length;
                progressed=(read_length>0);
            }
            else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
            {
                return false;
            }
        }
        if(!progressed)
        {
            htls_ops_test_poll_backoff();
        }
    }
    return (sent==length) && (received==length) && (length==0 || memcmp(client_data,server_output,length)==0);
}

struct OpsDtlsOptions
{
    uint16_t version=HTLS_DTLS_VERSION_1_2;
    const htls_ops_hooks_t *client_hooks=NULL;
    const htls_ops_hooks_t *server_hooks=NULL;
    OpsLockTracker *client_lock=NULL;
    OpsLockTracker *server_lock=NULL;
};

struct OpsDtlsPair
{
    OpsDatagramLink link;
    OpsDatagramEndpoint client_endpoint;
    OpsDatagramEndpoint server_endpoint;
    htls_credentials_t *credentials=NULL;
    htls_dtls_config_t client_config;
    htls_dtls_config_t server_config;
    htls_dtls_context_t *client=NULL;
    htls_dtls_context_t *server=NULL;
};

static void ops_dtls_pair_free(OpsDtlsPair &pair)
{
    if(pair.client!=NULL)
    {
        htls_dtls_context_free(pair.client);
        pair.client=NULL;
    }
    if(pair.server!=NULL)
    {
        htls_dtls_context_free(pair.server);
        pair.server=NULL;
    }
    if(pair.credentials!=NULL)
    {
        htls_credentials_free(pair.credentials);
        pair.credentials=NULL;
    }
}

static bool ops_dtls_pair_create(OpsDtlsPair &pair,const OpsDtlsOptions &options)
{
    memset(&pair.client_config,0,sizeof(pair.client_config));
    memset(&pair.server_config,0,sizeof(pair.server_config));
    pair.link.a_to_b.clear();
    pair.link.b_to_a.clear();
    pair.credentials=NULL;
    pair.client=NULL;
    pair.server=NULL;
    pair.client_endpoint.link=&pair.link;
    pair.client_endpoint.from_a=true;
    pair.server_endpoint.link=&pair.link;
    pair.server_endpoint.from_a=false;
    pair.credentials=htls_credentials_create();
    bool ok=(pair.credentials!=NULL) && htls_ops_test_load_credentials(pair.credentials);
    if(!ok)
    {
        ops_dtls_pair_free(pair);
        return false;
    }
    static const uint16_t suites12[]={HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256};
    static const uint16_t suites13[]={HTLS_CIPHER_AES_128_GCM_SHA256};
    const uint16_t *suites=(options.version==HTLS_DTLS_VERSION_1_3)?suites13:suites12;
    htls_dtls_config_init(&pair.server_config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
    htls_dtls_config_set_version(&pair.server_config,options.version);
    pair.server_config.tls.net.read_callback=htls_ops_test_datagram_read;
    pair.server_config.tls.net.write_callback=htls_ops_test_datagram_write;
    pair.server_config.tls.net.user=&pair.server_endpoint;
    ok=htls_tls_config_set_credentials(&pair.server_config.tls,pair.credentials);
    pair.server_config.tls.cipher_suites=suites;
    pair.server_config.tls.cipher_suite_count=1;
    htls_dtls_config_set_retransmit(&pair.server_config,100,20);
    if(options.server_lock!=NULL)
    {
        htls_dtls_config_set_lock(&pair.server_config,htls_ops_test_lock_callback,htls_ops_test_unlock_callback,options.server_lock);
    }
#if HTLS_ENABLE_OPS_HOOKS
    if(!htls_dtls_config_set_ops_hooks(&pair.server_config,options.server_hooks))
    {
        ok=false;
    }
#endif
    htls_dtls_config_init(&pair.client_config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
    htls_dtls_config_set_version(&pair.client_config,options.version);
    pair.client_config.tls.net.read_callback=htls_ops_test_datagram_read;
    pair.client_config.tls.net.write_callback=htls_ops_test_datagram_write;
    pair.client_config.tls.net.user=&pair.client_endpoint;
    if(ok)
    {
        htls_tls_config_set_verify(&pair.client_config.tls,HTLS_VERIFY_PEER,pair.server_config.tls.certificate,pair.server_config.tls.certificate_length,"localhost",true);
    }
    pair.client_config.tls.cipher_suites=suites;
    pair.client_config.tls.cipher_suite_count=1;
    htls_dtls_config_set_retransmit(&pair.client_config,100,20);
    if(options.client_lock!=NULL)
    {
        htls_dtls_config_set_lock(&pair.client_config,htls_ops_test_lock_callback,htls_ops_test_unlock_callback,options.client_lock);
    }
#if HTLS_ENABLE_OPS_HOOKS
    if(!htls_dtls_config_set_ops_hooks(&pair.client_config,options.client_hooks))
    {
        ok=false;
    }
#endif
    if(!ok)
    {
        ops_dtls_pair_free(pair);
        return false;
    }
    pair.client=htls_dtls_context_create(&pair.client_config);
    pair.server=htls_dtls_context_create(&pair.server_config);
    if((pair.client==NULL) || (pair.server==NULL))
    {
        ops_dtls_pair_free(pair);
        return false;
    }
    return true;
}

static bool ops_dtls_pair_connect(OpsDtlsPair &pair,size_t max_iterations=200000)
{
    bool client_connected=false;
    bool server_connected=false;
    bool ok=true;
    std::chrono::steady_clock::time_point deadline=std::chrono::steady_clock::now()+std::chrono::seconds(15);
    for(size_t i=0; ok && !(client_connected && server_connected) && (i<max_iterations)
            && (std::chrono::steady_clock::now()<deadline); i++)
    {
        htls_result_t result=htls_dtls_connect(pair.client);
        if(result==HTLS_OK)
        {
            client_connected=true;
        }
        else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
        {
            ok=false;
        }
        result=htls_dtls_connect(pair.server);
        if(result==HTLS_OK)
        {
            server_connected=true;
        }
        else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
        {
            ok=false;
        }
        if(ok && !(client_connected && server_connected))
        {
            if(((i&0x3F)==0x3F) && (htls_dtls_check_timers(pair.client)==HTLS_ERROR))
            {
                ok=false;
            }
            htls_ops_test_poll_backoff();
        }
    }
    return ok && client_connected && server_connected;
}

struct OpsQuicOptions
{
    const htls_ops_hooks_t *client_hooks=NULL;
    const htls_ops_hooks_t *server_hooks=NULL;
    OpsLockTracker *client_lock=NULL;
    OpsLockTracker *server_lock=NULL;
};

struct OpsQuicPair
{
    OpsDatagramLink link;
    OpsDatagramEndpoint client_endpoint;
    OpsDatagramEndpoint server_endpoint;
    htls_credentials_t *credentials=NULL;
    htls_quic_config_t client_config;
    htls_quic_config_t server_config;
    htls_quic_context_t *client=NULL;
    htls_quic_context_t *server=NULL;
};

static void ops_quic_pair_free(OpsQuicPair &pair)
{
    if(pair.client!=NULL)
    {
        htls_quic_context_free(pair.client);
        pair.client=NULL;
    }
    if(pair.server!=NULL)
    {
        htls_quic_context_free(pair.server);
        pair.server=NULL;
    }
    if(pair.credentials!=NULL)
    {
        htls_credentials_free(pair.credentials);
        pair.credentials=NULL;
    }
}

static bool ops_quic_pair_create(OpsQuicPair &pair,const OpsQuicOptions &options)
{
    static const char *alpn_protocols[]={"hq-interop"};
    static const uint8_t client_cid[4]={0x11,0x22,0x33,0x44};
    static const uint8_t server_cid[4]={0x55,0x66,0x77,0x88};
    memset(&pair.client_config,0,sizeof(pair.client_config));
    memset(&pair.server_config,0,sizeof(pair.server_config));
    pair.link.a_to_b.clear();
    pair.link.b_to_a.clear();
    pair.credentials=NULL;
    pair.client=NULL;
    pair.server=NULL;
    pair.client_endpoint.link=&pair.link;
    pair.client_endpoint.from_a=true;
    pair.server_endpoint.link=&pair.link;
    pair.server_endpoint.from_a=false;
    pair.credentials=htls_credentials_create();
    bool ok=(pair.credentials!=NULL) && htls_ops_test_load_credentials(pair.credentials);
    if(!ok)
    {
        ops_quic_pair_free(pair);
        return false;
    }
    htls_quic_config_init(&pair.server_config,HTLS_ROLE_SERVER);
    pair.server_config.idle_timeout_ms=0;
    ok=htls_tls_config_set_credentials(&pair.server_config.tls,pair.credentials);
    htls_tls_config_set_alpn(&pair.server_config.tls,alpn_protocols,1);
    htls_quic_config_set_io(&pair.server_config,htls_ops_test_datagram_read,htls_ops_test_datagram_write,&pair.server_endpoint);
    htls_quic_config_set_initial_connection_id(&pair.server_config,server_cid,sizeof(server_cid),false);
    if(options.server_lock!=NULL)
    {
        htls_quic_config_set_lock(&pair.server_config,htls_ops_test_lock_callback,htls_ops_test_unlock_callback,options.server_lock);
    }
#if HTLS_ENABLE_OPS_HOOKS
    if(!htls_quic_config_set_ops_hooks(&pair.server_config,options.server_hooks))
    {
        ok=false;
    }
#endif
    htls_quic_config_init(&pair.client_config,HTLS_ROLE_CLIENT);
    pair.client_config.idle_timeout_ms=0;
    if(ok)
    {
        pair.client_config.tls.trust_anchor=pair.server_config.tls.certificate;
        pair.client_config.tls.trust_anchor_length=pair.server_config.tls.certificate_length;
    }
    pair.client_config.tls.server_name="localhost";
    htls_tls_config_set_alpn(&pair.client_config.tls,alpn_protocols,1);
    htls_quic_config_set_io(&pair.client_config,htls_ops_test_datagram_read,htls_ops_test_datagram_write,&pair.client_endpoint);
    htls_quic_config_set_initial_connection_id(&pair.client_config,client_cid,sizeof(client_cid),false);
    htls_quic_config_set_initial_connection_id(&pair.client_config,server_cid,sizeof(server_cid),true);
    if(options.client_lock!=NULL)
    {
        htls_quic_config_set_lock(&pair.client_config,htls_ops_test_lock_callback,htls_ops_test_unlock_callback,options.client_lock);
    }
#if HTLS_ENABLE_OPS_HOOKS
    if(!htls_quic_config_set_ops_hooks(&pair.client_config,options.client_hooks))
    {
        ok=false;
    }
#endif
    if(!ok)
    {
        ops_quic_pair_free(pair);
        return false;
    }
    pair.client=htls_quic_context_create(&pair.client_config);
    pair.server=htls_quic_context_create(&pair.server_config);
    if((pair.client==NULL) || (pair.server==NULL))
    {
        ops_quic_pair_free(pair);
        return false;
    }
    return true;
}

static bool ops_quic_pair_connect(OpsQuicPair &pair,size_t max_iterations=200000)
{
    bool client_connected=false;
    bool server_connected=false;
    bool ok=true;
    std::chrono::steady_clock::time_point deadline=std::chrono::steady_clock::now()+std::chrono::seconds(15);
    for(size_t i=0; ok && !(client_connected && server_connected) && (i<max_iterations)
            && (std::chrono::steady_clock::now()<deadline); i++)
    {
        htls_result_t result=htls_quic_connect(pair.client);
        if(result==HTLS_OK)
        {
            client_connected=true;
        }
        else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
        {
            ok=false;
        }
        result=htls_quic_connect(pair.server);
        if(result==HTLS_OK)
        {
            server_connected=true;
        }
        else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
        {
            ok=false;
        }
        if(ok && !(client_connected && server_connected))
        {
            htls_ops_test_poll_backoff();
        }
    }
    return ok && client_connected && server_connected;
}

static bool htls_ops_test_api(void)
{
    htls_ops_hooks_t hooks;
    htls_ops_hooks_init(&hooks);
    CHECK(hooks.struct_size==sizeof(htls_ops_hooks_t));
    CHECK(hooks.abi_version==HTLS_OPS_ABI_VERSION);
    CHECK(hooks.reserved==0);
    CHECK(htls_ops_hooks_valid(NULL));
    CHECK(htls_ops_hooks_valid(&hooks));
    htls_ops_hooks_t invalid=hooks;
    invalid.abi_version=HTLS_OPS_ABI_VERSION+1;
    CHECK(!htls_ops_hooks_valid(&invalid));
    invalid=hooks;
    invalid.struct_size=0;
    CHECK(!htls_ops_hooks_valid(&invalid));
    invalid=hooks;
    invalid.reserved=1;
    CHECK(!htls_ops_hooks_valid(&invalid));

    htls_tls_config_t config;
    htls_tls_config_init(&config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
    CHECK(config.ops_hooks==NULL);
    CHECK(htls_tls_config_set_ops_hooks(&config,NULL));
    CHECK(config.ops_hooks==NULL);
    CHECK(!htls_tls_config_set_ops_hooks(&config,&invalid));
    CHECK(config.ops_hooks==NULL);
    CHECK(htls_tls_config_set_ops_hooks(&config,&hooks));
    CHECK(config.ops_hooks==&hooks);
    CHECK(htls_tls_config_set_ops_hooks(&config,NULL));
    CHECK(config.ops_hooks==NULL);
    htls_dtls_config_t dtls_config;
    htls_dtls_config_init(&dtls_config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
    CHECK(htls_dtls_config_set_ops_hooks(&dtls_config,&hooks));
    CHECK(dtls_config.tls.ops_hooks==&hooks);
    CHECK(htls_dtls_config_set_ops_hooks(&dtls_config,NULL));
    htls_quic_config_t quic_config;
    htls_quic_config_init(&quic_config,HTLS_ROLE_CLIENT);
    CHECK(htls_quic_config_set_ops_hooks(&quic_config,&hooks));
    CHECK(quic_config.tls.ops_hooks==&hooks);
    CHECK(htls_quic_config_set_ops_hooks(&quic_config,NULL));
    return true;
}

static bool htls_ops_test_tls12(void)
{
    OpsCollector client_collector;
    OpsCollector server_collector;
    OpsLockTracker client_lock;
    OpsLockTracker server_lock;
    client_collector.lock_tracker=&client_lock;
    server_collector.lock_tracker=&server_lock;
    client_collector.reentrant_query=true;
    htls_ops_hooks_t client_hooks=htls_ops_test_make_hooks(&client_collector);
    htls_ops_hooks_t server_hooks=htls_ops_test_make_hooks(&server_collector);
    OpsTlsOptions options;
    options.version=HTLS_VERSION_TLS12;
    options.client_hooks=&client_hooks;
    options.server_hooks=&server_hooks;
    options.client_lock=&client_lock;
    options.server_lock=&server_lock;
    OpsTlsPair pair;
    CHECK(ops_tls_pair_create(pair,options));
    client_collector.tls_context=pair.client;
    server_collector.tls_context=pair.server;
    CHECK(ops_tls_pair_connect(pair));
    uint8_t output[32];
    const uint8_t plaintext[]="TOPSECRET-PLAINTEXT-MARKER";
    CHECK(ops_tls_pair_exchange(pair,plaintext,sizeof(plaintext)-1,output));
    CHECK(htls_shutdown(pair.client)==HTLS_OK);
    uint8_t scratch[16];
    size_t read_length=0;
    for(size_t i=0;i<64;i++)
    {
        htls_result_t result=htls_read(pair.server,scratch,sizeof(scratch),&read_length);
        if((result==HTLS_CLOSED) || (result==HTLS_ERROR))
        {
            break;
        }
        htls_ops_test_poll_backoff();
    }
    htls_ops_test_poll_backoff();
    ops_tls_pair_free(pair);
    CHECK(client_collector.bad_lock_depth.load()==0);
    CHECK(server_collector.bad_lock_depth.load()==0);
    CHECK(client_collector.bad_event_fields.load()==0);
    CHECK(server_collector.bad_event_fields.load()==0);
#if HTLS_ENABLE_AUDIT_HOOK || HTLS_ENABLE_LOG_HOOK || HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(client_collector.reentry_attempts.load()>0);
#endif
    CHECK(client_collector.reentry_errors.load()==0);
    CHECK(client_lock.max_depth.load()<=1);
    CHECK(server_lock.max_depth.load()<=1);
    CHECK(client_lock.locks.load()==client_lock.unlocks.load());
    CHECK(server_lock.locks.load()==server_lock.unlocks.load());
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_HANDSHAKE_START)==1);
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_HANDSHAKE_COMPLETE)==1);
    CHECK(server_collector.count_event(HTLS_OPS_EVENT_HANDSHAKE_COMPLETE)==1);
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_ALERT_SENT)>=1);
    CHECK(server_collector.count_event(HTLS_OPS_EVENT_ALERT_RECEIVED)>=1);
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_CONNECTION_CLOSE)>=1);
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_CONNECTION_DESTROY)==1);
    CHECK(server_collector.count_event(HTLS_OPS_EVENT_CONNECTION_DESTROY)==1);
    htls_ops_event_t complete_event;
    CHECK(client_collector.last_event_of_type(HTLS_OPS_EVENT_HANDSHAKE_COMPLETE,&complete_event));
    CHECK(complete_event.protocol_version==HTLS_VERSION_TLS12);
    CHECK(complete_event.role==HTLS_ROLE_CLIENT);
    CHECK(complete_event.cipher_suite!=0);
    CHECK(complete_event.struct_size==sizeof(htls_ops_event_t));
    CHECK(complete_event.abi_version==HTLS_OPS_ABI_VERSION);
#endif
#if HTLS_ENABLE_LOG_HOOK
    CHECK(!client_collector.logs.empty());
    CHECK(!server_collector.logs.empty());
    for(size_t i=0;i<client_collector.logs.size();i++)
    {
        CHECK(!client_collector.logs[i].message.empty());
        CHECK(client_collector.logs[i].level>=HTLS_OPS_LOG_DEBUG);
        CHECK(client_collector.logs[i].level<=HTLS_OPS_LOG_ERROR);
    }
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_HANDSHAKE_ATTEMPTS)==1);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_HANDSHAKE_SUCCESS)==1);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_HANDSHAKE_FAILURE)==0);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_BYTES_SENT)>0);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_BYTES_RECEIVED)>0);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_RECORDS_SENT)>0);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_RECORDS_RECEIVED)>0);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_MESSAGES_SENT)>0);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_MESSAGES_RECEIVED)>0);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_ALERTS_SENT)>=1);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_CONNECTIONS_CLOSED)>=1);
#endif
    return true;
}

static bool htls_ops_test_tls13_and_failures(void)
{
    OpsCollector client_collector;
    OpsCollector server_collector;
    OpsLockTracker client_lock;
    OpsLockTracker server_lock;
    client_collector.lock_tracker=&client_lock;
    server_collector.lock_tracker=&server_lock;
    htls_ops_hooks_t client_hooks=htls_ops_test_make_hooks(&client_collector);
    htls_ops_hooks_t server_hooks=htls_ops_test_make_hooks(&server_collector);
    OpsTlsOptions options;
    options.version=HTLS_VERSION_TLS13;
    options.client_hooks=&client_hooks;
    options.server_hooks=&server_hooks;
    options.client_lock=&client_lock;
    options.server_lock=&server_lock;
    OpsTlsPair pair;
    CHECK(ops_tls_pair_create(pair,options));
    CHECK(ops_tls_pair_connect(pair));
    CHECK(htls_get_version(pair.client)==HTLS_VERSION_TLS13);
    uint8_t buffer[16];
    size_t read_length=0;
    htls_result_t update_result=htls_key_update(pair.client,true);
    CHECK(update_result!=HTLS_ERROR);
    for(size_t i=0;i<64;i++)
    {
        (void)htls_read(pair.server,buffer,sizeof(buffer),&read_length);
        (void)htls_read(pair.client,buffer,sizeof(buffer),&read_length);
        htls_ops_test_poll_backoff();
    }
    CHECK(htls_shutdown(pair.client)==HTLS_OK);
    ops_tls_pair_free(pair);
    CHECK(client_collector.bad_lock_depth.load()==0);
    CHECK(server_collector.bad_lock_depth.load()==0);
    CHECK(client_collector.bad_event_fields.load()==0);
    CHECK(server_collector.bad_event_fields.load()==0);
#if HTLS_ENABLE_AUDIT_HOOK
    htls_ops_event_t event;
    CHECK(client_collector.last_event_of_type(HTLS_OPS_EVENT_HANDSHAKE_COMPLETE,&event));
    CHECK(event.protocol_version==HTLS_VERSION_TLS13);
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_KEY_UPDATE)>=1);
    CHECK(server_collector.count_event(HTLS_OPS_EVENT_KEY_UPDATE)>=1);
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_HANDSHAKE_SUCCESS)==1);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_KEY_UPDATES)>=1);
#endif

    /* 验证失败：证书验证回调失败产生证书验证失败与握手失败事件。 */
    OpsCollector fail_collector;
    OpsLockTracker fail_lock;
    fail_collector.lock_tracker=&fail_lock;
    htls_ops_hooks_t fail_hooks=htls_ops_test_make_hooks(&fail_collector);
    OpsTlsOptions fail_options;
    fail_options.version=HTLS_VERSION_TLS13;
    fail_options.client_hooks=&fail_hooks;
    fail_options.client_lock=&fail_lock;
    fail_options.client_verify=htls_ops_test_fail_verify;
    OpsTlsPair fail_pair;
    CHECK(ops_tls_pair_create(fail_pair,fail_options));
    CHECK(!ops_tls_pair_connect(fail_pair,20000));
    ops_tls_pair_free(fail_pair);
    CHECK(fail_collector.bad_lock_depth.load()==0);
    CHECK(fail_collector.bad_event_fields.load()==0);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(fail_collector.count_event(HTLS_OPS_EVENT_CERTIFICATE_VERIFY_FAILURE)>=1);
    CHECK(fail_collector.count_event(HTLS_OPS_EVENT_HANDSHAKE_FAILURE)>=1);
    htls_ops_event_t fail_event;
    CHECK(fail_collector.last_event_of_type(HTLS_OPS_EVENT_CERTIFICATE_VERIFY_FAILURE,&fail_event));
    CHECK(fail_event.error_code==HTLS_ERROR_BAD_CERTIFICATE);
    CHECK(fail_event.reason_code==HTLS_OPS_REASON_VERIFY);
    CHECK(fail_collector.count_event(HTLS_OPS_EVENT_ERROR)>=1);
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(fail_collector.metric_total(HTLS_OPS_METRIC_HANDSHAKE_FAILURE)==1);
#endif

    /* 主机名不匹配原因。 */
    OpsCollector host_collector;
    htls_ops_hooks_t host_hooks=htls_ops_test_make_hooks(&host_collector);
    OpsTlsOptions host_options;
    host_options.version=HTLS_VERSION_TLS13;
    host_options.client_hooks=&host_hooks;
    host_options.server_name="wrong.example";
    host_options.require_hostname=true;
    OpsTlsPair host_pair;
    CHECK(ops_tls_pair_create(host_pair,host_options));
    CHECK(!ops_tls_pair_connect(host_pair,20000));
    ops_tls_pair_free(host_pair);
#if HTLS_ENABLE_AUDIT_HOOK
    htls_ops_event_t host_event;
    CHECK(host_collector.last_event_of_type(HTLS_OPS_EVENT_CERTIFICATE_VERIFY_FAILURE,&host_event));
    CHECK(host_event.error_code==HTLS_ERROR_HOSTNAME_MISMATCH);
    CHECK(host_event.reason_code==HTLS_OPS_REASON_HOSTNAME_MISMATCH);
#endif
    return true;
}

static bool htls_ops_test_mtls_pha(void)
{
    OpsCollector client_collector;
    OpsCollector server_collector;
    OpsLockTracker client_lock;
    OpsLockTracker server_lock;
    client_collector.lock_tracker=&client_lock;
    server_collector.lock_tracker=&server_lock;
    htls_ops_hooks_t client_hooks=htls_ops_test_make_hooks(&client_collector);
    htls_ops_hooks_t server_hooks=htls_ops_test_make_hooks(&server_collector);
    OpsTlsOptions options;
    options.version=HTLS_VERSION_TLS13;
    options.client_hooks=&client_hooks;
    options.server_hooks=&server_hooks;
    options.client_lock=&client_lock;
    options.server_lock=&server_lock;
    options.client_certificate=true;
    options.server_require_client_certificate=true;
    options.client_pha=true;
    options.server_pha=true;
    OpsTlsPair pair;
    CHECK(ops_tls_pair_create(pair,options));
    CHECK(ops_tls_pair_connect(pair));
    CHECK(htls_request_post_handshake_auth(pair.server));
    uint8_t scratch[8];
    std::chrono::steady_clock::time_point deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
    while(!htls_is_post_handshake_auth_complete(pair.server) && (std::chrono::steady_clock::now()<deadline))
    {
        size_t read_length=0;
        (void)htls_read(pair.client,scratch,sizeof(scratch),&read_length);
        (void)htls_read(pair.server,scratch,sizeof(scratch),&read_length);
        htls_ops_test_poll_backoff();
    }
    CHECK(htls_is_post_handshake_auth_complete(pair.server));
    ops_tls_pair_free(pair);
    CHECK(client_collector.bad_lock_depth.load()==0);
    CHECK(server_collector.bad_lock_depth.load()==0);
    CHECK(client_collector.bad_event_fields.load()==0);
    CHECK(server_collector.bad_event_fields.load()==0);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(server_collector.count_event(HTLS_OPS_EVENT_CLIENT_CERTIFICATE)>=1);
    CHECK(server_collector.count_event(HTLS_OPS_EVENT_POST_HANDSHAKE_AUTH)>=1);
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_POST_HANDSHAKE_AUTH)>=1);
#endif
    return true;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
static bool htls_ops_test_pha_failure_single_event(void)
{
    OpsCollector client_collector;
    OpsCollector server_collector;
    htls_ops_hooks_t client_hooks=htls_ops_test_make_hooks(&client_collector);
    htls_ops_hooks_t server_hooks=htls_ops_test_make_hooks(&server_collector);
    OpsTlsOptions options;
    options.version=HTLS_VERSION_TLS13;
    options.client_hooks=&client_hooks;
    options.server_hooks=&server_hooks;
    options.client_certificate=true;
    options.client_pha=true;
    options.server_pha=true;
    OpsTlsPair pair;
    CHECK(ops_tls_pair_create(pair,options));
    CHECK(ops_tls_pair_connect(pair));
    htls_internal_test_force_client_certificate_verify_scheme(pair.client,0x1234);
    CHECK(htls_request_post_handshake_auth(pair.server));
    bool failed=false;
    uint8_t scratch[8];
    std::chrono::steady_clock::time_point deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
    while(!failed && (std::chrono::steady_clock::now()<deadline))
    {
        size_t read_length=0;
        htls_result_t client_result=htls_read(pair.client,scratch,sizeof(scratch),&read_length);
        if((client_result!=HTLS_OK) && (client_result!=HTLS_WANT_READ) && (client_result!=HTLS_WANT_WRITE))
        {
            failed=true;
            break;
        }
        read_length=0;
        htls_result_t server_result=htls_read(pair.server,scratch,sizeof(scratch),&read_length);
        if((server_result!=HTLS_OK) && (server_result!=HTLS_WANT_READ) && (server_result!=HTLS_WANT_WRITE))
        {
            failed=true;
            break;
        }
        htls_ops_test_poll_backoff();
    }
    CHECK(failed);
    ops_tls_pair_free(pair);
    CHECK(client_collector.bad_lock_depth.load()==0);
    CHECK(client_collector.bad_event_fields.load()==0);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_POST_HANDSHAKE_AUTH)==1);
    htls_ops_event_t event;
    CHECK(client_collector.last_event_of_type(HTLS_OPS_EVENT_POST_HANDSHAKE_AUTH,&event));
    CHECK(event.severity==HTLS_OPS_LOG_ERROR);
    CHECK(event.value==0);
    CHECK(event.error_code!=0);
#endif
#if HTLS_ENABLE_LOG_HOOK
    CHECK(client_collector.count_log_event(HTLS_OPS_EVENT_POST_HANDSHAKE_AUTH)==1);
#endif
    return true;
}
#endif

static bool htls_ops_test_partial_and_null(void)
{
    /* 全NULL回调表：行为不变且无事件/遥测输出。 */
    htls_ops_hooks_t null_hooks;
    htls_ops_hooks_init(&null_hooks);
    OpsTlsOptions options;
    options.version=HTLS_VERSION_TLS12;
    options.client_hooks=&null_hooks;
    options.server_hooks=&null_hooks;
    OpsTlsPair pair;
    CHECK(ops_tls_pair_create(pair,options));
    CHECK(ops_tls_pair_connect(pair));
    ops_tls_pair_free(pair);

    /* 部分注册：仅审计回调（日志/遥测字段保持NULL）。 */
    OpsCollector audit_collector;
    htls_ops_hooks_t partial;
    htls_ops_hooks_init(&partial);
#if HTLS_ENABLE_AUDIT_HOOK
    partial.audit_callback=htls_ops_test_audit_cb;
    partial.audit_user_data=&audit_collector;
#endif
    OpsTlsOptions partial_options;
    partial_options.version=HTLS_VERSION_TLS12;
    partial_options.client_hooks=&partial;
    partial_options.server_hooks=&partial;
    OpsTlsPair partial_pair;
    CHECK(ops_tls_pair_create(partial_pair,partial_options));
    CHECK(ops_tls_pair_connect(partial_pair));
    ops_tls_pair_free(partial_pair);
    CHECK(audit_collector.bad_event_fields.load()==0);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(audit_collector.count_event(HTLS_OPS_EVENT_HANDSHAKE_COMPLETE)>=1);
#endif
#if !HTLS_ENABLE_LOG_HOOK && !HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(audit_collector.logs.empty());
    CHECK(audit_collector.metrics.empty());
#endif
    return true;
}

static bool htls_ops_test_dtls_and_timeout(void)
{
    const uint16_t versions[2]={HTLS_DTLS_VERSION_1_2,HTLS_DTLS_VERSION_1_3};
    for(size_t index=0; index<2; index++)
    {
        OpsCollector client_collector;
        OpsCollector server_collector;
        OpsLockTracker client_lock;
        OpsLockTracker server_lock;
        client_collector.lock_tracker=&client_lock;
        server_collector.lock_tracker=&server_lock;
        htls_ops_hooks_t client_hooks=htls_ops_test_make_hooks(&client_collector);
        htls_ops_hooks_t server_hooks=htls_ops_test_make_hooks(&server_collector);
        OpsDtlsOptions options;
        options.version=versions[index];
        options.client_hooks=&client_hooks;
        options.server_hooks=&server_hooks;
        options.client_lock=&client_lock;
        options.server_lock=&server_lock;
        OpsDtlsPair pair;
        CHECK(ops_dtls_pair_create(pair,options));
        CHECK(ops_dtls_pair_connect(pair));
        if(versions[index]==HTLS_DTLS_VERSION_1_3)
        {
            (void)htls_dtls13_request_connection_id(pair.client,1);
        }
        CHECK(htls_dtls_shutdown(pair.client)==HTLS_OK);
        ops_dtls_pair_free(pair);
        CHECK(client_collector.bad_lock_depth.load()==0);
        CHECK(server_collector.bad_lock_depth.load()==0);
        CHECK(client_collector.bad_event_fields.load()==0);
        CHECK(server_collector.bad_event_fields.load()==0);
        CHECK(client_lock.locks.load()==client_lock.unlocks.load());
        CHECK(server_lock.locks.load()==server_lock.unlocks.load());
#if HTLS_ENABLE_AUDIT_HOOK
        CHECK(client_collector.count_event(HTLS_OPS_EVENT_HANDSHAKE_START)==1);
        CHECK(client_collector.count_event(HTLS_OPS_EVENT_HANDSHAKE_COMPLETE)==1);
        CHECK(server_collector.count_event(HTLS_OPS_EVENT_HANDSHAKE_COMPLETE)==1);
        CHECK(client_collector.count_event(HTLS_OPS_EVENT_CONNECTION_DESTROY)==1);
        htls_ops_event_t complete_event;
        CHECK(client_collector.last_event_of_type(HTLS_OPS_EVENT_HANDSHAKE_COMPLETE,&complete_event));
        CHECK((complete_event.flags&HTLS_OPS_FLAG_DTLS)!=0);
        CHECK(complete_event.protocol_version==((versions[index]==HTLS_DTLS_VERSION_1_3)?HTLS_VERSION_TLS13:HTLS_VERSION_TLS12));
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
        CHECK(client_collector.metric_total(HTLS_OPS_METRIC_HANDSHAKE_SUCCESS)==1);
        CHECK(client_collector.metric_total(HTLS_OPS_METRIC_BYTES_SENT)>0);
        CHECK(client_collector.metric_total(HTLS_OPS_METRIC_RECORDS_RECEIVED)>0);
#endif
    }

    /* DTLS 重传超时事件。 */
    OpsCollector timeout_collector;
    htls_ops_hooks_t timeout_hooks=htls_ops_test_make_hooks(&timeout_collector);
    OpsDatagramLink empty_link;
    OpsDatagramEndpoint endpoint={&empty_link,true};
    htls_dtls_config_t config;
    htls_dtls_config_init(&config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
    config.tls.net.read_callback=htls_ops_test_datagram_read;
    config.tls.net.write_callback=htls_ops_test_datagram_write;
    config.tls.net.user=&endpoint;
    config.tls.verify_mode=HTLS_VERIFY_NONE;
    htls_dtls_config_set_version(&config,HTLS_DTLS_VERSION_1_2);
    htls_dtls_config_set_retransmit(&config,1,1);
    CHECK(htls_dtls_config_set_ops_hooks(&config,&timeout_hooks));
    htls_dtls_context_t *context=htls_dtls_context_create(&config);
    CHECK(context!=NULL);
    htls_result_t result=htls_dtls_connect(context);
    CHECK((result==HTLS_WANT_READ) || (result==HTLS_OK) || (result==HTLS_ERROR));
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    result=HTLS_OK;
    for(size_t i=0;i<4 && result!=HTLS_ERROR;i++)
    {
        result=htls_dtls_check_timers(context);
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }
    CHECK(result==HTLS_ERROR);
    htls_dtls_context_free(context);
    CHECK(timeout_collector.bad_lock_depth.load()==0);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(timeout_collector.count_event(HTLS_OPS_EVENT_TIMEOUT)>=1);
    CHECK(timeout_collector.count_event(HTLS_OPS_EVENT_HANDSHAKE_FAILURE)>=1);
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(timeout_collector.metric_total(HTLS_OPS_METRIC_TIMEOUTS)>=1);
#endif
    return true;
}

static bool htls_ops_test_quic(void)
{
    OpsCollector client_collector;
    OpsCollector server_collector;
    OpsLockTracker client_lock;
    OpsLockTracker server_lock;
    client_collector.lock_tracker=&client_lock;
    server_collector.lock_tracker=&server_lock;
    htls_ops_hooks_t client_hooks=htls_ops_test_make_hooks(&client_collector);
    htls_ops_hooks_t server_hooks=htls_ops_test_make_hooks(&server_collector);
    OpsQuicOptions options;
    options.client_hooks=&client_hooks;
    options.server_hooks=&server_hooks;
    options.client_lock=&client_lock;
    options.server_lock=&server_lock;
    OpsQuicPair pair;
    CHECK(ops_quic_pair_create(pair,options));
    client_collector.quic_context=pair.client;
    server_collector.quic_context=pair.server;
    client_collector.reentrant_query=true;
    CHECK(ops_quic_pair_connect(pair));
    const uint8_t plaintext[]="quic-ops";
    size_t written=0;
    CHECK(htls_quic_write(pair.client,plaintext,sizeof(plaintext)-1,&written)==HTLS_OK);
    CHECK(written==sizeof(plaintext)-1);
    uint8_t output[16];
    size_t received=0;
    std::chrono::steady_clock::time_point deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    while((received<(sizeof(plaintext)-1)) && (std::chrono::steady_clock::now()<deadline))
    {
        size_t read_length=0;
        htls_result_t result=htls_quic_read(pair.server,output+received,sizeof(output)-received,&read_length);
        if(result==HTLS_OK)
        {
            received+=read_length;
        }
        else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
        {
            return false;
        }
        if(received<(sizeof(plaintext)-1))
        {
            htls_ops_test_poll_backoff();
        }
    }
    CHECK(received==sizeof(plaintext)-1);
    CHECK(memcmp(output,plaintext,sizeof(plaintext)-1)==0);
    CHECK(htls_quic_shutdown(pair.client)==HTLS_OK);
    ops_quic_pair_free(pair);
    CHECK(client_collector.bad_lock_depth.load()==0);
    CHECK(server_collector.bad_lock_depth.load()==0);
    CHECK(client_collector.bad_event_fields.load()==0);
    CHECK(server_collector.bad_event_fields.load()==0);
#if HTLS_ENABLE_AUDIT_HOOK || HTLS_ENABLE_LOG_HOOK || HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(client_collector.reentry_attempts.load()>0);
#endif
    CHECK(client_collector.reentry_errors.load()==0);
    CHECK(client_lock.locks.load()==client_lock.unlocks.load());
    CHECK(server_lock.locks.load()==server_lock.unlocks.load());
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_HANDSHAKE_START)>=1);
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_HANDSHAKE_COMPLETE)>=1);
    CHECK(server_collector.count_event(HTLS_OPS_EVENT_HANDSHAKE_COMPLETE)>=1);
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_CONNECTION_CLOSE)>=1);
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_CONNECTION_DESTROY)==1);
    htls_ops_event_t complete_event;
    CHECK(client_collector.last_event_of_type(HTLS_OPS_EVENT_HANDSHAKE_COMPLETE,&complete_event));
    CHECK((complete_event.flags&HTLS_OPS_FLAG_QUIC)!=0);
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_HANDSHAKE_SUCCESS)==1);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_BYTES_SENT)>0);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_BYTES_RECEIVED)>0);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_RECORDS_SENT)>0);
#endif
    return true;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
static void htls_ops_test_append_u16(std::vector<uint8_t> &output,uint16_t value)
{
    output.push_back((uint8_t)(value>>8));
    output.push_back((uint8_t)value);
}

static std::vector<uint8_t> htls_ops_test_build_nst_body(uint32_t lifetime,uint8_t seed)
{
    std::vector<uint8_t> body;
    body.push_back((uint8_t)(lifetime>>24));
    body.push_back((uint8_t)(lifetime>>16));
    body.push_back((uint8_t)(lifetime>>8));
    body.push_back((uint8_t)lifetime);
    body.push_back(0x11);
    body.push_back(0x22);
    body.push_back(0x33);
    body.push_back(0x44);
    body.push_back(8);
    for(size_t i=0; i<8; i++)
    {
        body.push_back((uint8_t)(seed+i));
    }
    htls_ops_test_append_u16(body,16);
    for(size_t i=0; i<16; i++)
    {
        body.push_back((uint8_t)(seed+0x10+i));
    }
    htls_ops_test_append_u16(body,0);
    return body;
}

static std::vector<uint8_t> htls_ops_test_wrap_handshake(uint8_t type,const std::vector<uint8_t> &body)
{
    std::vector<uint8_t> message(4,0);
    message[0]=type;
    message[1]=(uint8_t)(body.size()>>16);
    message[2]=(uint8_t)(body.size()>>8);
    message[3]=(uint8_t)body.size();
    message.insert(message.end(),body.begin(),body.end());
    return message;
}

static bool htls_ops_test_ticket_received_semantics(void)
{
    /* TLS1.3：损坏NST不产生接收事件，合法NST仅成功存储时产生一次事件，缓存满失败不产生事件。 */
    OpsCollector tls_collector;
    htls_ops_hooks_t tls_hooks=htls_ops_test_make_hooks(&tls_collector);
    htls_session_cache_t *tls_cache=htls_session_cache_create(1);
    CHECK(tls_cache!=NULL);
    OpsStreamLink tls_link;
    OpsStreamEndpoint tls_endpoint={&tls_link,true};
    htls_tls_config_t tls_config;
    htls_tls_config_init(&tls_config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_FULL);
    htls_tls_config_set_io(&tls_config,htls_ops_test_stream_read,htls_ops_test_stream_write,&tls_endpoint);
    tls_config.verify_mode=HTLS_VERIFY_NONE;
    tls_config.min_version=HTLS_VERSION_TLS13;
    tls_config.max_version=HTLS_VERSION_TLS13;
    tls_config.server_name="localhost";
    htls_tls_config_set_session_cache(&tls_config,tls_cache);
    htls_tls_config_set_session_ticket(&tls_config,true,NULL,0);
    CHECK(htls_tls_config_set_ops_hooks(&tls_config,&tls_hooks));
    htls_context_t *tls_context=htls_context_create(&tls_config);
    CHECK(tls_context!=NULL);
    CHECK(tls_context->tls13_state!=NULL);
    CHECK(tls_context->tls13_state->psk_state!=NULL);
    tls_context->cipher_suite=HTLS_CIPHER_AES_128_GCM_SHA256;
    tls_context->prf_hash=HTLS_PRF_SHA256;
    tls_context->tls13_resumption_secret_length=32;
    memset(tls_context->tls13_resumption_secret,0x5a,32);
    tls_context->flags.tls13=true;
    tls_context->flags.read_encrypted=false;
    tls_context->htls_tls_state=HTLS_STATE_CONNECTED;
    tls_context->negotiated_version=HTLS_VERSION_TLS13;
    std::vector<uint8_t> corrupted=htls_ops_test_build_nst_body(3600,0x20);
    corrupted.resize(10);
    std::vector<uint8_t> corrupted_message=htls_ops_test_wrap_handshake(HTLS_HANDSHAKE_NEW_SESSION_TICKET,corrupted);
    CHECK(htls_internal_test_tls13_process_post_handshake(tls_context,corrupted_message.data(),corrupted_message.size()));
    (void)htls_get_error(tls_context);
    CHECK(htls_session_cache_count(tls_cache)==0);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(tls_collector.count_event(HTLS_OPS_EVENT_SESSION_TICKET_RECEIVED)==0);
#endif
    std::vector<uint8_t> valid_body=htls_ops_test_build_nst_body(3600,0x30);
    std::vector<uint8_t> valid_message=htls_ops_test_wrap_handshake(HTLS_HANDSHAKE_NEW_SESSION_TICKET,valid_body);
    CHECK(htls_internal_test_tls13_process_post_handshake(tls_context,valid_message.data(),valid_message.size()));
    (void)htls_get_error(tls_context);
    CHECK(htls_session_cache_count(tls_cache)==1);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(tls_collector.count_event(HTLS_OPS_EVENT_SESSION_TICKET_RECEIVED)==1);
#endif
    std::vector<uint8_t> full_body=htls_ops_test_build_nst_body(3600,0x70);
    std::vector<uint8_t> full_message=htls_ops_test_wrap_handshake(HTLS_HANDSHAKE_NEW_SESSION_TICKET,full_body);
    CHECK(htls_internal_test_tls13_process_post_handshake(tls_context,full_message.data(),full_message.size()));
    (void)htls_get_error(tls_context);
    CHECK(htls_session_cache_count(tls_cache)==1);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(tls_collector.count_event(HTLS_OPS_EVENT_SESSION_TICKET_RECEIVED)==2);
#endif
    corrupted=htls_ops_test_build_nst_body(3600,0x55);
    corrupted.resize(10);
    corrupted_message=htls_ops_test_wrap_handshake(HTLS_HANDSHAKE_NEW_SESSION_TICKET,corrupted);
    CHECK(htls_internal_test_tls13_process_post_handshake(tls_context,corrupted_message.data(),corrupted_message.size()));
    (void)htls_get_error(tls_context);
    CHECK(htls_session_cache_count(tls_cache)==1);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(tls_collector.count_event(HTLS_OPS_EVENT_SESSION_TICKET_RECEIVED)==2);
#endif
    htls_context_free(tls_context);
    htls_session_cache_free(tls_cache);
    CHECK(tls_collector.bad_event_fields.load()==0);

    /* QUIC：使用同一NST存储语义。 */
    OpsCollector quic_collector;
    htls_ops_hooks_t quic_hooks=htls_ops_test_make_hooks(&quic_collector);
    htls_session_cache_t *quic_cache=htls_session_cache_create(1);
    CHECK(quic_cache!=NULL);
    OpsDatagramLink quic_link;
    OpsDatagramEndpoint quic_endpoint={&quic_link,true};
    static const char *quic_alpn[]={"h3"};
    htls_quic_config_t quic_config;
    htls_quic_config_init(&quic_config,HTLS_ROLE_CLIENT);
    htls_quic_config_set_io(&quic_config,htls_ops_test_datagram_read,htls_ops_test_datagram_write,&quic_endpoint);
    quic_config.tls.verify_mode=HTLS_VERIFY_NONE;
    quic_config.tls.server_name="localhost";
    quic_config.tls.alpn_protocols=quic_alpn;
    quic_config.tls.alpn_protocol_count=1;
    htls_tls_config_set_session_cache(&quic_config.tls,quic_cache);
    CHECK(htls_quic_config_set_ops_hooks(&quic_config,&quic_hooks));
    htls_quic_context_t *quic_context=htls_quic_context_create(&quic_config);
    CHECK(quic_context!=NULL);
    uint8_t quic_secret[32];
    memset(quic_secret,0x6b,sizeof(quic_secret));
    CHECK(htls_internal_test_quic_prepare_nst_state(quic_context,HTLS_CIPHER_AES_128_GCM_SHA256,HTLS_PRF_SHA256,"h3",quic_secret,sizeof(quic_secret)));
    std::vector<uint8_t> quic_corrupted=htls_ops_test_build_nst_body(3600,0x21);
    quic_corrupted.resize(10);
    std::vector<uint8_t> quic_corrupted_message=htls_ops_test_wrap_handshake(HTLS_HANDSHAKE_NEW_SESSION_TICKET,quic_corrupted);
    CHECK(htls_internal_test_quic_handle_new_session_ticket(quic_context,quic_corrupted_message.data(),quic_corrupted_message.size()));
    (void)htls_quic_get_state(quic_context);
    CHECK(htls_session_cache_count(quic_cache)==0);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(quic_collector.count_event(HTLS_OPS_EVENT_SESSION_TICKET_RECEIVED)==0);
#endif
    std::vector<uint8_t> quic_valid_body=htls_ops_test_build_nst_body(3600,0x31);
    std::vector<uint8_t> quic_valid_message=htls_ops_test_wrap_handshake(HTLS_HANDSHAKE_NEW_SESSION_TICKET,quic_valid_body);
    CHECK(htls_internal_test_quic_handle_new_session_ticket(quic_context,quic_valid_message.data(),quic_valid_message.size()));
    (void)htls_quic_get_state(quic_context);
    CHECK(htls_session_cache_count(quic_cache)==1);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(quic_collector.count_event(HTLS_OPS_EVENT_SESSION_TICKET_RECEIVED)==1);
#endif
    std::vector<uint8_t> quic_full_body=htls_ops_test_build_nst_body(3600,0x71);
    std::vector<uint8_t> quic_full_message=htls_ops_test_wrap_handshake(HTLS_HANDSHAKE_NEW_SESSION_TICKET,quic_full_body);
    CHECK(htls_internal_test_quic_handle_new_session_ticket(quic_context,quic_full_message.data(),quic_full_message.size()));
    (void)htls_quic_get_state(quic_context);
    CHECK(htls_session_cache_count(quic_cache)==1);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(quic_collector.count_event(HTLS_OPS_EVENT_SESSION_TICKET_RECEIVED)==2);
#endif
    quic_corrupted=htls_ops_test_build_nst_body(3600,0x56);
    quic_corrupted.resize(10);
    quic_corrupted_message=htls_ops_test_wrap_handshake(HTLS_HANDSHAKE_NEW_SESSION_TICKET,quic_corrupted);
    CHECK(htls_internal_test_quic_handle_new_session_ticket(quic_context,quic_corrupted_message.data(),quic_corrupted_message.size()));
    (void)htls_quic_get_state(quic_context);
    CHECK(htls_session_cache_count(quic_cache)==1);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(quic_collector.count_event(HTLS_OPS_EVENT_SESSION_TICKET_RECEIVED)==2);
#endif
    htls_quic_context_free(quic_context);
    htls_session_cache_free(quic_cache);
    CHECK(quic_collector.bad_event_fields.load()==0);
    return true;
}
#endif

static bool htls_ops_test_resumption_rejected(void)
{
    static const uint8_t ticket_key_a[32]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32};
    static const uint8_t ticket_key_b[32]={32,31,30,29,28,27,26,25,24,23,22,21,20,19,18,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1};
    htls_session_cache_t *client_cache=htls_session_cache_create(4);
    CHECK(client_cache!=NULL);
    OpsCollector round1_server;
    htls_ops_hooks_t round1_hooks=htls_ops_test_make_hooks(&round1_server);
    OpsTlsOptions options;
    options.version=HTLS_VERSION_TLS13;
    options.server_hooks=&round1_hooks;
    options.client_cache=client_cache;
    options.server_ticket=true;
    options.server_ticket_key=ticket_key_a;
    options.server_ticket_key_length=sizeof(ticket_key_a);
    OpsTlsPair pair1;
    CHECK(ops_tls_pair_create(pair1,options));
    CHECK(ops_tls_pair_connect(pair1));
    uint8_t buffer[32];
    std::chrono::steady_clock::time_point deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
    while((htls_session_cache_count(client_cache)==0) && (std::chrono::steady_clock::now()<deadline))
    {
        size_t read_length=0;
        htls_result_t result=htls_read(pair1.client,buffer,sizeof(buffer),&read_length);
        if((result!=HTLS_OK) && (result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
        {
            break;
        }
        htls_ops_test_poll_backoff();
    }
    ops_tls_pair_free(pair1);
    CHECK(htls_session_cache_count(client_cache)>0);

    /* 服务端票据密钥不匹配：客户端offer被拒绝，服务端仅发一次恢复拒绝事件。 */
    OpsCollector reject_client;
    OpsCollector reject_server;
    htls_ops_hooks_t reject_client_hooks=htls_ops_test_make_hooks(&reject_client);
    htls_ops_hooks_t reject_server_hooks=htls_ops_test_make_hooks(&reject_server);
    OpsTlsOptions reject_options=options;
    reject_options.client_hooks=&reject_client_hooks;
    reject_options.server_hooks=&reject_server_hooks;
    reject_options.server_ticket_key=ticket_key_b;
    OpsTlsPair pair2;
    CHECK(ops_tls_pair_create(pair2,reject_options));
    CHECK(ops_tls_pair_connect(pair2));
    CHECK(!htls_is_session_reused(pair2.client));
    CHECK(!htls_is_session_reused(pair2.server));
    CHECK(pair2.client->tls13_psk_source==HTLS_TLS13_PSK_SOURCE_NONE);
    CHECK(pair2.server->tls13_psk_source==HTLS_TLS13_PSK_SOURCE_NONE);
    CHECK(ops_tls_pair_exchange(pair2,(const uint8_t *)"reject",6,buffer));
    ops_tls_pair_free(pair2);
    CHECK(reject_client.bad_event_fields.load()==0);
    CHECK(reject_server.bad_event_fields.load()==0);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(reject_client.count_event(HTLS_OPS_EVENT_SESSION_RESUMPTION_REJECTED)>=1);
    CHECK(reject_server.count_event(HTLS_OPS_EVENT_SESSION_RESUMPTION_REJECTED)==1);
    CHECK(reject_server.count_event(HTLS_OPS_EVENT_SESSION_RESUMED)==0);
    htls_ops_event_t reject_event;
    CHECK(reject_server.last_event_of_type(HTLS_OPS_EVENT_SESSION_RESUMPTION_REJECTED,&reject_event));
    CHECK(reject_event.severity==HTLS_OPS_LOG_WARN);
    CHECK(reject_event.reason_code==HTLS_OPS_REASON_POLICY);
#endif
#if HTLS_ENABLE_LOG_HOOK
    CHECK(reject_server.count_log_event(HTLS_OPS_EVENT_SESSION_RESUMPTION_REJECTED)==1);
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(reject_client.metric_total(HTLS_OPS_METRIC_SESSION_RESUMPTION_REJECTED)>=1);
    CHECK(reject_server.metric_total(HTLS_OPS_METRIC_SESSION_RESUMPTION_REJECTED)==1);
    CHECK(reject_server.metric_total(HTLS_OPS_METRIC_SESSION_RESUMED)==0);
#endif

    /* 服务端不再启用票据：客户端ticket offer仍记为恢复拒绝。 */
    OpsCollector disabled_server;
    htls_ops_hooks_t disabled_hooks=htls_ops_test_make_hooks(&disabled_server);
    OpsTlsOptions disabled_options=options;
    disabled_options.server_hooks=&disabled_hooks;
    disabled_options.server_ticket=false;
    disabled_options.server_ticket_key=NULL;
    disabled_options.server_ticket_key_length=0;
    OpsTlsPair pair3;
    CHECK(ops_tls_pair_create(pair3,disabled_options));
    CHECK(ops_tls_pair_connect(pair3));
    CHECK(!htls_is_session_reused(pair3.client));
    CHECK(!htls_is_session_reused(pair3.server));
    ops_tls_pair_free(pair3);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(disabled_server.count_event(HTLS_OPS_EVENT_SESSION_RESUMPTION_REJECTED)==1);
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(disabled_server.metric_total(HTLS_OPS_METRIC_SESSION_RESUMPTION_REJECTED)==1);
#endif
    htls_session_cache_free(client_cache);
    return true;
}

static bool htls_ops_test_resumption_early_data(void)
{
    htls_session_cache_t *client_cache=htls_session_cache_create(4);
    CHECK(client_cache!=NULL);
    static const uint8_t ticket_key[32]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32};
    OpsCollector round1_client;
    OpsCollector round1_server;
    htls_ops_hooks_t round1_client_hooks=htls_ops_test_make_hooks(&round1_client);
    htls_ops_hooks_t round1_server_hooks=htls_ops_test_make_hooks(&round1_server);
    OpsTlsOptions options;
    options.version=HTLS_VERSION_TLS13;
    options.client_hooks=&round1_client_hooks;
    options.server_hooks=&round1_server_hooks;
    options.client_cache=client_cache;
    options.client_early_data=true;
    options.server_ticket=true;
    options.server_ticket_key=ticket_key;
    options.server_ticket_key_length=sizeof(ticket_key);
    options.server_max_early_data=16384;
    options.replay_check=htls_ops_test_allow_replay;
    OpsTlsPair pair1;
    CHECK(ops_tls_pair_create(pair1,options));
    CHECK(ops_tls_pair_connect(pair1));
    CHECK(!htls_is_session_reused(pair1.client));
    CHECK(!htls_is_session_reused(pair1.server));
    uint8_t buffer[32];
    memset(buffer,0,sizeof(buffer));
    CHECK(ops_tls_pair_exchange(pair1,(const uint8_t *)"tls13",5,buffer));
    for(size_t i=0;i<32;i++)
    {
        size_t read_length=0;
        (void)htls_read(pair1.client,buffer,sizeof(buffer),&read_length);
        htls_ops_test_poll_backoff();
    }
    /* 读取服务端票据，驱动机端缓存更新。 */
    for(size_t i=0;i<200;i++)
    {
        size_t read_length=0;
        htls_result_t result=htls_read(pair1.client,buffer,sizeof(buffer),&read_length);
        if((result!=HTLS_OK) && (result!=HTLS_WANT_READ))
        {
            break;
        }
        htls_ops_test_poll_backoff();
    }
    ops_tls_pair_free(pair1);
    CHECK(htls_session_cache_count(client_cache)>0);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(round1_server.count_event(HTLS_OPS_EVENT_SESSION_TICKET_ISSUED)>=1);
    CHECK(round1_client.count_event(HTLS_OPS_EVENT_SESSION_TICKET_RECEIVED)>=1);
#endif

    OpsCollector round2_client;
    OpsCollector round2_server;
    htls_ops_hooks_t round2_client_hooks=htls_ops_test_make_hooks(&round2_client);
    htls_ops_hooks_t round2_server_hooks=htls_ops_test_make_hooks(&round2_server);
    OpsTlsOptions round2_options=options;
    round2_options.client_hooks=&round2_client_hooks;
    round2_options.server_hooks=&round2_server_hooks;
    OpsTlsPair pair2;
    CHECK(ops_tls_pair_create(pair2,round2_options));
    CHECK(ops_tls_pair_connect(pair2));
    CHECK(htls_is_session_reused(pair2.client));
    CHECK(htls_is_session_reused(pair2.server));
    CHECK(pair2.client->tls13_psk_source==HTLS_TLS13_PSK_SOURCE_RESUMPTION);
    CHECK(pair2.server->tls13_psk_source==HTLS_TLS13_PSK_SOURCE_RESUMPTION);
    CHECK(ops_tls_pair_exchange(pair2,(const uint8_t *)"resume",6,buffer));
    ops_tls_pair_free(pair2);
    CHECK(round2_client.bad_event_fields.load()==0);
    CHECK(round2_server.bad_event_fields.load()==0);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(round2_client.count_event(HTLS_OPS_EVENT_SESSION_RESUMED)>=1);
    CHECK(round2_server.count_event(HTLS_OPS_EVENT_SESSION_RESUMED)>=1);
    CHECK(round2_client.count_event(HTLS_OPS_EVENT_SESSION_RESUMPTION_REJECTED)==0);
    CHECK(round2_server.count_event(HTLS_OPS_EVENT_SESSION_RESUMPTION_REJECTED)==0);
    CHECK((round2_client.count_event(HTLS_OPS_EVENT_EARLY_DATA_ACCEPTED)+round2_client.count_event(HTLS_OPS_EVENT_EARLY_DATA_REJECTED))>=1);
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(round2_client.metric_total(HTLS_OPS_METRIC_SESSION_RESUMED)>=1);
    CHECK((round2_client.metric_total(HTLS_OPS_METRIC_EARLY_DATA_ACCEPTED)+round2_client.metric_total(HTLS_OPS_METRIC_EARLY_DATA_REJECTED))>=1);
#endif
    htls_session_cache_free(client_cache);
    return true;
}

static bool htls_ops_test_external_psk(void)
{
    static const uint8_t psk[]={0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,
                                0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff,0x10};
    static const uint8_t identity[]="ops-ext-psk";
    static const uint8_t wrong_identity[]="ops-other-psk";
    OpsCollector client_collector;
    OpsCollector server_collector;
    htls_ops_hooks_t client_hooks=htls_ops_test_make_hooks(&client_collector);
    htls_ops_hooks_t server_hooks=htls_ops_test_make_hooks(&server_collector);
    OpsTlsOptions options;
    options.version=HTLS_VERSION_TLS13;
    options.client_hooks=&client_hooks;
    options.server_hooks=&server_hooks;
    options.client_ticket_request=false;
    options.client_psk=psk;
    options.client_psk_length=sizeof(psk);
    options.client_psk_identity=identity;
    options.client_psk_identity_length=sizeof(identity)-1;
    options.server_psk=psk;
    options.server_psk_length=sizeof(psk);
    options.server_psk_identity=identity;
    options.server_psk_identity_length=sizeof(identity)-1;
    OpsTlsPair pair;
    CHECK(ops_tls_pair_create(pair,options));
    CHECK(ops_tls_pair_connect(pair));
    CHECK(!htls_is_session_reused(pair.client));
    CHECK(!htls_is_session_reused(pair.server));
    CHECK(pair.client->flags.tls13_psk_selected);
    CHECK(pair.server->flags.tls13_psk_selected);
    CHECK(pair.client->tls13_psk_source==HTLS_TLS13_PSK_SOURCE_EXTERNAL);
    CHECK(pair.server->tls13_psk_source==HTLS_TLS13_PSK_SOURCE_EXTERNAL);
    uint8_t buffer[16];
    CHECK(ops_tls_pair_exchange(pair,(const uint8_t *)"extpsk",6,buffer));
    ops_tls_pair_free(pair);
    CHECK(client_collector.bad_event_fields.load()==0);
    CHECK(server_collector.bad_event_fields.load()==0);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_SESSION_RESUMED)==0);
    CHECK(server_collector.count_event(HTLS_OPS_EVENT_SESSION_RESUMED)==0);
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_SESSION_RESUMPTION_REJECTED)==0);
    CHECK(server_collector.count_event(HTLS_OPS_EVENT_SESSION_RESUMPTION_REJECTED)==0);
    htls_ops_event_t event;
    CHECK(client_collector.last_event_of_type(HTLS_OPS_EVENT_HANDSHAKE_COMPLETE,&event));
    CHECK((event.flags&HTLS_OPS_FLAG_PSK)!=0);
    CHECK((event.flags&HTLS_OPS_FLAG_RESUMED)==0);
    CHECK(server_collector.last_event_of_type(HTLS_OPS_EVENT_HANDSHAKE_COMPLETE,&event));
    CHECK((event.flags&HTLS_OPS_FLAG_PSK)!=0);
    CHECK((event.flags&HTLS_OPS_FLAG_RESUMED)==0);
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_SESSION_RESUMED)==0);
    CHECK(server_collector.metric_total(HTLS_OPS_METRIC_SESSION_RESUMED)==0);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_SESSION_RESUMPTION_REJECTED)==0);
    CHECK(server_collector.metric_total(HTLS_OPS_METRIC_SESSION_RESUMPTION_REJECTED)==0);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_HANDSHAKE_SUCCESS)==1);
    CHECK(server_collector.metric_total(HTLS_OPS_METRIC_HANDSHAKE_SUCCESS)==1);
#endif
    /* 外部PSK被拒绝后回退完整握手，不应产生恢复成功/恢复被拒事件。 */
    OpsCollector reject_client_collector;
    OpsCollector reject_server_collector;
    htls_ops_hooks_t reject_client_hooks=htls_ops_test_make_hooks(&reject_client_collector);
    htls_ops_hooks_t reject_server_hooks=htls_ops_test_make_hooks(&reject_server_collector);
    OpsTlsOptions reject_options=options;
    reject_options.client_hooks=&reject_client_hooks;
    reject_options.server_hooks=&reject_server_hooks;
    reject_options.client_psk_identity=wrong_identity;
    reject_options.client_psk_identity_length=sizeof(wrong_identity)-1;
    OpsTlsPair reject_pair;
    CHECK(ops_tls_pair_create(reject_pair,reject_options));
    CHECK(ops_tls_pair_connect(reject_pair));
    CHECK(!htls_is_session_reused(reject_pair.client));
    CHECK(!htls_is_session_reused(reject_pair.server));
    CHECK(!reject_pair.client->flags.tls13_psk_selected);
    CHECK(!reject_pair.server->flags.tls13_psk_selected);
    CHECK(reject_pair.client->tls13_psk_source==HTLS_TLS13_PSK_SOURCE_NONE);
    CHECK(reject_pair.server->tls13_psk_source==HTLS_TLS13_PSK_SOURCE_NONE);
    CHECK(ops_tls_pair_exchange(reject_pair,(const uint8_t *)"full",4,buffer));
    ops_tls_pair_free(reject_pair);
#if HTLS_ENABLE_AUDIT_HOOK
    CHECK(reject_client_collector.count_event(HTLS_OPS_EVENT_SESSION_RESUMED)==0);
    CHECK(reject_server_collector.count_event(HTLS_OPS_EVENT_SESSION_RESUMED)==0);
    CHECK(reject_client_collector.count_event(HTLS_OPS_EVENT_SESSION_RESUMPTION_REJECTED)==0);
    CHECK(reject_server_collector.count_event(HTLS_OPS_EVENT_SESSION_RESUMPTION_REJECTED)==0);
    htls_ops_event_t reject_event;
    CHECK(reject_client_collector.last_event_of_type(HTLS_OPS_EVENT_HANDSHAKE_COMPLETE,&reject_event));
    CHECK((reject_event.flags&HTLS_OPS_FLAG_RESUMED)==0);
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(reject_client_collector.metric_total(HTLS_OPS_METRIC_SESSION_RESUMED)==0);
    CHECK(reject_server_collector.metric_total(HTLS_OPS_METRIC_SESSION_RESUMED)==0);
    CHECK(reject_client_collector.metric_total(HTLS_OPS_METRIC_SESSION_RESUMPTION_REJECTED)==0);
    CHECK(reject_server_collector.metric_total(HTLS_OPS_METRIC_SESSION_RESUMPTION_REJECTED)==0);
#endif
    return true;
}

static bool htls_ops_test_concurrency_isolation(void)
{
    const size_t thread_count=4;
    std::atomic<int> failures{0};
    std::vector<std::thread> threads;
    for(size_t i=0;i<thread_count;i++)
    {
        threads.emplace_back([i,&failures]()
        {
            OpsCollector collector;
            OpsLockTracker lock;
            collector.lock_tracker=&lock;
            htls_ops_hooks_t hooks=htls_ops_test_make_hooks(&collector);
            OpsTlsOptions options;
            options.version=(i%2==0)?HTLS_VERSION_TLS12:HTLS_VERSION_TLS13;
            options.client_hooks=&hooks;
            options.server_hooks=&hooks;
            options.client_lock=&lock;
            options.server_lock=&lock;
            OpsTlsPair pair;
            bool ok=ops_tls_pair_create(pair,options) && ops_tls_pair_connect(pair);
            uint8_t output[8];
            ok=ok && ops_tls_pair_exchange(pair,(const uint8_t *)"conc",4,output);
            ops_tls_pair_free(pair);
            ok=ok && (collector.bad_lock_depth.load()==0);
            ok=ok && (collector.bad_event_fields.load()==0);
            ok=ok && (lock.locks.load()==lock.unlocks.load());
#if HTLS_ENABLE_AUDIT_HOOK
            ok=ok && (collector.count_event(HTLS_OPS_EVENT_HANDSHAKE_COMPLETE)==2);
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
            ok=ok && (collector.metric_total(HTLS_OPS_METRIC_HANDSHAKE_ATTEMPTS)==2);
            ok=ok && (collector.metric_total(HTLS_OPS_METRIC_HANDSHAKE_SUCCESS)==2);
#endif
            if(!ok)
            {
                failures.fetch_add(1,std::memory_order_relaxed);
            }
        });
    }
    for(size_t i=0;i<threads.size();i++)
    {
        threads[i].join();
    }
    CHECK(failures.load()==0);
    return true;
}

#if HTLS_ENABLE_AUDIT_HOOK || HTLS_ENABLE_TELEMETRY_HOOK
static bool htls_ops_test_wait_flag(const std::atomic<bool> &flag,int seconds=10)
{
    std::chrono::steady_clock::time_point deadline=std::chrono::steady_clock::now()+std::chrono::seconds(seconds);
    while(!flag.load(std::memory_order_acquire) && (std::chrono::steady_clock::now()<deadline))
    {
        std::this_thread::yield();
    }
    return flag.load(std::memory_order_acquire);
}
#endif

#if HTLS_ENABLE_AUDIT_HOOK
static bool htls_ops_test_concurrent_tls13_key_update(void)
{
    OpsCollector client_collector;
    OpsLockTracker client_lock;
    OpsCallbackGate gate;
    client_collector.lock_tracker=&client_lock;
    client_collector.gate=&gate;
    htls_ops_hooks_t client_hooks=htls_ops_test_make_hooks(&client_collector);
    OpsTlsOptions options;
    options.version=HTLS_VERSION_TLS13;
    options.client_hooks=&client_hooks;
    options.client_lock=&client_lock;
    OpsTlsPair pair;
    CHECK(ops_tls_pair_create(pair,options));
    CHECK(ops_tls_pair_connect(pair));
    size_t base_events=client_collector.count_event(HTLS_OPS_EVENT_KEY_UPDATE);
    size_t base_logs=client_collector.count_log_event(HTLS_OPS_EVENT_KEY_UPDATE);
    uint64_t base_metrics=client_collector.metric_total(HTLS_OPS_METRIC_KEY_UPDATES);
    gate.target_event.store((int)HTLS_OPS_EVENT_KEY_UPDATE,std::memory_order_relaxed);
    gate.armed.store(true,std::memory_order_release);
    htls_result_t result_a=HTLS_ERROR;
    htls_result_t result_b=HTLS_ERROR;
    std::atomic<bool> b_done{false};
    std::thread thread_a([&]()
    {
        result_a=htls_key_update(pair.client,false);
    });
    std::thread thread_b([&]()
    {
        (void)htls_ops_test_wait_flag(gate.entered);
        if(gate.entered.load(std::memory_order_acquire))
        {
            result_b=htls_key_update(pair.client,false);
        }
        b_done.store(true,std::memory_order_release);
    });
    bool entered=htls_ops_test_wait_flag(gate.entered);
    bool b_finished=htls_ops_test_wait_flag(b_done);
    gate.wait_released();
    thread_a.join();
    thread_b.join();
    CHECK(entered);
    CHECK(b_finished);
    CHECK(result_a!=HTLS_ERROR);
    CHECK(result_b!=HTLS_ERROR);
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_KEY_UPDATE)==base_events+2);
#if HTLS_ENABLE_LOG_HOOK
    CHECK(client_collector.count_log_event(HTLS_OPS_EVENT_KEY_UPDATE)==base_logs+2);
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_KEY_UPDATES)==base_metrics+2);
#endif
    CHECK(client_collector.bad_lock_depth.load()==0);
    CHECK(client_collector.bad_event_fields.load()==0);
    CHECK(client_lock.max_depth.load()<=1);
    ops_tls_pair_free(pair);
    CHECK(client_collector.bad_lock_depth.load()==0);
    CHECK(client_lock.locks.load()==client_lock.unlocks.load());
    return true;
}
#endif

#if HTLS_ENABLE_TELEMETRY_HOOK
static bool htls_ops_test_concurrent_tls12_write(void)
{
    OpsCollector client_collector;
    OpsLockTracker client_lock;
    OpsCallbackGate gate;
    client_collector.lock_tracker=&client_lock;
    client_collector.gate=&gate;
    htls_ops_hooks_t client_hooks=htls_ops_test_make_hooks(&client_collector);
    OpsTlsOptions options;
    options.version=HTLS_VERSION_TLS12;
    options.client_hooks=&client_hooks;
    options.client_lock=&client_lock;
    OpsTlsPair pair;
    CHECK(ops_tls_pair_create(pair,options));
    CHECK(ops_tls_pair_connect(pair));
    uint64_t base_bytes=client_collector.metric_total(HTLS_OPS_METRIC_BYTES_SENT);
    uint64_t base_records=client_collector.metric_total(HTLS_OPS_METRIC_RECORDS_SENT);
    const uint8_t plaintext[]="concurrent-tls12";
    const size_t plaintext_length=sizeof(plaintext)-1;
    gate.target_metric.store((int)HTLS_OPS_METRIC_BYTES_SENT,std::memory_order_relaxed);
    gate.armed.store(true,std::memory_order_release);
    htls_result_t result_a=HTLS_ERROR;
    htls_result_t result_b=HTLS_ERROR;
    size_t written_a=0;
    size_t written_b=0;
    std::atomic<bool> b_done{false};
    std::thread thread_a([&]()
    {
        result_a=htls_write(pair.client,plaintext,plaintext_length,&written_a);
    });
    std::thread thread_b([&]()
    {
        (void)htls_ops_test_wait_flag(gate.entered);
        if(gate.entered.load(std::memory_order_acquire))
        {
            result_b=htls_write(pair.client,plaintext,plaintext_length,&written_b);
        }
        b_done.store(true,std::memory_order_release);
    });
    bool entered=htls_ops_test_wait_flag(gate.entered);
    bool b_finished=htls_ops_test_wait_flag(b_done);
    gate.wait_released();
    thread_a.join();
    thread_b.join();
    CHECK(entered);
    CHECK(b_finished);
    CHECK(result_a==HTLS_OK);
    CHECK(result_b==HTLS_OK);
    CHECK(written_a==plaintext_length);
    CHECK(written_b==plaintext_length);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_BYTES_SENT)==base_bytes+written_a+written_b);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_RECORDS_SENT)==base_records+2);
    CHECK(client_collector.bad_lock_depth.load()==0);
    CHECK(client_collector.bad_event_fields.load()==0);
    CHECK(client_lock.max_depth.load()<=1);
    ops_tls_pair_free(pair);
    CHECK(client_collector.bad_lock_depth.load()==0);
    CHECK(client_lock.locks.load()==client_lock.unlocks.load());
    return true;
}

static bool htls_ops_test_concurrent_dtls_write(void)
{
    const uint16_t versions[2]={HTLS_DTLS_VERSION_1_2,HTLS_DTLS_VERSION_1_3};
    for(size_t index=0; index<2; index++)
    {
        OpsCollector client_collector;
        OpsLockTracker client_lock;
        OpsCallbackGate gate;
        client_collector.lock_tracker=&client_lock;
        client_collector.gate=&gate;
        htls_ops_hooks_t client_hooks=htls_ops_test_make_hooks(&client_collector);
        OpsDtlsOptions options;
        options.version=versions[index];
        options.client_hooks=&client_hooks;
        options.client_lock=&client_lock;
        OpsDtlsPair pair;
        CHECK(ops_dtls_pair_create(pair,options));
        CHECK(ops_dtls_pair_connect(pair));
        uint64_t base_bytes=client_collector.metric_total(HTLS_OPS_METRIC_BYTES_SENT);
        uint64_t base_records=client_collector.metric_total(HTLS_OPS_METRIC_RECORDS_SENT);
        const uint8_t plaintext[]="concurrent-dtls";
        const size_t plaintext_length=sizeof(plaintext)-1;
        gate.target_metric.store((int)HTLS_OPS_METRIC_BYTES_SENT,std::memory_order_relaxed);
        gate.armed.store(true,std::memory_order_release);
        htls_result_t result_a=HTLS_ERROR;
        htls_result_t result_b=HTLS_ERROR;
        size_t written_a=0;
        size_t written_b=0;
        std::atomic<bool> b_done{false};
        std::thread thread_a([&]()
        {
            result_a=htls_dtls_write(pair.client,plaintext,plaintext_length,&written_a);
        });
        std::thread thread_b([&]()
        {
            (void)htls_ops_test_wait_flag(gate.entered);
            if(gate.entered.load(std::memory_order_acquire))
            {
                result_b=htls_dtls_write(pair.client,plaintext,plaintext_length,&written_b);
            }
            b_done.store(true,std::memory_order_release);
        });
        bool entered=htls_ops_test_wait_flag(gate.entered);
        bool b_finished=htls_ops_test_wait_flag(b_done);
        gate.wait_released();
        thread_a.join();
        thread_b.join();
        CHECK(entered);
        CHECK(b_finished);
        CHECK(result_a==HTLS_OK);
        CHECK(result_b==HTLS_OK);
        CHECK(written_a==plaintext_length);
        CHECK(written_b==plaintext_length);
        CHECK(client_collector.metric_total(HTLS_OPS_METRIC_BYTES_SENT)==base_bytes+written_a+written_b);
        CHECK(client_collector.metric_total(HTLS_OPS_METRIC_RECORDS_SENT)==base_records+2);
        CHECK(client_collector.bad_lock_depth.load()==0);
        CHECK(client_collector.bad_event_fields.load()==0);
        CHECK(client_lock.max_depth.load()<=1);
        ops_dtls_pair_free(pair);
        CHECK(client_collector.bad_lock_depth.load()==0);
        CHECK(client_lock.locks.load()==client_lock.unlocks.load());
    }
    return true;
}

static bool htls_ops_test_concurrent_quic_write(void)
{
    OpsCollector client_collector;
    OpsLockTracker client_lock;
    OpsCallbackGate gate;
    client_collector.lock_tracker=&client_lock;
    client_collector.gate=&gate;
    htls_ops_hooks_t client_hooks=htls_ops_test_make_hooks(&client_collector);
    OpsQuicOptions options;
    options.client_hooks=&client_hooks;
    options.client_lock=&client_lock;
    OpsQuicPair pair;
    CHECK(ops_quic_pair_create(pair,options));
    CHECK(ops_quic_pair_connect(pair));
    uint64_t base_bytes=client_collector.metric_total(HTLS_OPS_METRIC_BYTES_SENT);
    uint64_t base_records=client_collector.metric_total(HTLS_OPS_METRIC_RECORDS_SENT);
    size_t base_datagrams=pair.link.a_to_b.size();
    const uint8_t plaintext[]="concurrent-quic";
    const size_t plaintext_length=sizeof(plaintext)-1;
    gate.target_metric.store((int)HTLS_OPS_METRIC_BYTES_SENT,std::memory_order_relaxed);
    gate.armed.store(true,std::memory_order_release);
    htls_result_t result_a=HTLS_ERROR;
    htls_result_t result_b=HTLS_ERROR;
    size_t written_a=0;
    size_t written_b=0;
    std::atomic<bool> b_done{false};
    std::thread thread_a([&]()
    {
        result_a=htls_quic_write(pair.client,plaintext,plaintext_length,&written_a);
    });
    std::thread thread_b([&]()
    {
        (void)htls_ops_test_wait_flag(gate.entered);
        if(gate.entered.load(std::memory_order_acquire))
        {
            result_b=htls_quic_write(pair.client,plaintext,plaintext_length,&written_b);
        }
        b_done.store(true,std::memory_order_release);
    });
    bool entered=htls_ops_test_wait_flag(gate.entered);
    bool b_finished=htls_ops_test_wait_flag(b_done);
    gate.wait_released();
    thread_a.join();
    thread_b.join();
    CHECK(entered);
    CHECK(b_finished);
    CHECK(result_a==HTLS_OK);
    CHECK(result_b==HTLS_OK);
    CHECK(written_a==plaintext_length);
    CHECK(written_b==plaintext_length);
    uint64_t datagram_bytes=0;
    for(size_t i=base_datagrams; i<pair.link.a_to_b.size(); i++)
    {
        datagram_bytes+=(uint64_t)pair.link.a_to_b[i].size();
    }
    CHECK(datagram_bytes>0);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_BYTES_SENT)==base_bytes+datagram_bytes);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_RECORDS_SENT)==base_records+2);
    CHECK(client_collector.bad_lock_depth.load()==0);
    CHECK(client_collector.bad_event_fields.load()==0);
    CHECK(client_lock.max_depth.load()<=1);
    ops_quic_pair_free(pair);
    CHECK(client_collector.bad_lock_depth.load()==0);
    CHECK(client_lock.locks.load()==client_lock.unlocks.load());
    return true;
}
#endif

#if HTLS_ENABLE_AUDIT_HOOK
static bool htls_ops_test_reentrant_event(void)
{
    OpsCollector client_collector;
    OpsLockTracker client_lock;
    client_collector.lock_tracker=&client_lock;
    htls_ops_hooks_t client_hooks=htls_ops_test_make_hooks(&client_collector);
    OpsTlsOptions options;
    options.version=HTLS_VERSION_TLS13;
    options.client_hooks=&client_hooks;
    options.client_lock=&client_lock;
    OpsTlsPair pair;
    CHECK(ops_tls_pair_create(pair,options));
    CHECK(ops_tls_pair_connect(pair));
    client_collector.tls_context=pair.client;
    size_t base_events=client_collector.count_event(HTLS_OPS_EVENT_KEY_UPDATE);
    uint64_t base_metrics=client_collector.metric_total(HTLS_OPS_METRIC_KEY_UPDATES);
    client_collector.reenter_key_update.store(true,std::memory_order_release);
    CHECK(htls_key_update(pair.client,false)!=HTLS_ERROR);
    CHECK(client_collector.reenter_key_update_done.load(std::memory_order_acquire));
    CHECK(client_collector.reentry_errors.load()==0);
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_KEY_UPDATE)==base_events+2);
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_KEY_UPDATES)==base_metrics+2);
#endif
    CHECK(client_collector.bad_lock_depth.load()==0);
    CHECK(client_collector.bad_event_fields.load()==0);
    CHECK(client_lock.max_depth.load()<=1);
    ops_tls_pair_free(pair);
    CHECK(client_collector.bad_lock_depth.load()==0);
    CHECK(client_lock.locks.load()==client_lock.unlocks.load());
    return true;
}

static bool htls_ops_test_event_queue_full(void)
{
    OpsCollector client_collector;
    OpsLockTracker client_lock;
    client_collector.lock_tracker=&client_lock;
    htls_ops_hooks_t client_hooks=htls_ops_test_make_hooks(&client_collector);
    OpsTlsOptions options;
    options.version=HTLS_VERSION_TLS13;
    options.client_hooks=&client_hooks;
    options.client_lock=&client_lock;
    OpsTlsPair pair;
    CHECK(ops_tls_pair_create(pair,options));
    CHECK(ops_tls_pair_connect(pair));
    htls_context_t *context=pair.client;
    CHECK(context->ops_pending_count==0);
    size_t base_error=client_collector.count_event(HTLS_OPS_EVENT_ERROR);
    size_t base_key=client_collector.count_event(HTLS_OPS_EVENT_KEY_UPDATE);
    uint64_t base_metric=client_collector.metric_total(HTLS_OPS_METRIC_KEY_UPDATES);
    uint16_t base_dropped=context->ops_pending_dropped;
    for(uint16_t i=0; i<HTLS_OPS_EVENT_QUEUE_CAPACITY; i++)
    {
        htls_ops_event_t *event=&context->ops_pending[i];
        memset(event,0,sizeof(*event));
        event->struct_size=(uint32_t)sizeof(*event);
        event->abi_version=(uint16_t)HTLS_OPS_ABI_VERSION;
        event->type=HTLS_OPS_EVENT_ERROR;
        event->event_code=HTLS_OPS_EVENT_ERROR;
        event->timestamp_us=(uint64_t)i+1;
        event->value=(uint64_t)i;
    }
    context->ops_pending_count=(uint16_t)HTLS_OPS_EVENT_QUEUE_CAPACITY;
    CHECK(htls_key_update(context,false)!=HTLS_ERROR);
    CHECK(context->ops_pending_count==0);
    CHECK(context->ops_pending_dropped==(uint16_t)(base_dropped+1));
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_ERROR)==base_error+HTLS_OPS_EVENT_QUEUE_CAPACITY);
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_KEY_UPDATE)==base_key);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_KEY_UPDATES)==base_metric+1);
    CHECK(htls_key_update(context,false)!=HTLS_ERROR);
    CHECK(client_collector.count_event(HTLS_OPS_EVENT_KEY_UPDATE)==base_key+1);
    CHECK(client_collector.metric_total(HTLS_OPS_METRIC_KEY_UPDATES)==base_metric+2);
    CHECK(client_collector.bad_lock_depth.load()==0);
    CHECK(client_collector.bad_event_fields.load()==0);
    CHECK(client_lock.locks.load()==client_lock.unlocks.load());
    ops_tls_pair_free(pair);
    CHECK(client_collector.bad_lock_depth.load()==0);
    CHECK(client_lock.locks.load()==client_lock.unlocks.load());
    return true;
}

static bool htls_ops_test_destroy_concurrency(void)
{
    OpsCollector victim_collector;
    OpsCollector peer_collector;
    OpsLockTracker shared_lock;
    OpsCallbackGate gate;
    victim_collector.lock_tracker=&shared_lock;
    victim_collector.gate=&gate;
    peer_collector.lock_tracker=&shared_lock;
    htls_ops_hooks_t victim_hooks=htls_ops_test_make_hooks(&victim_collector);
    htls_ops_hooks_t peer_hooks=htls_ops_test_make_hooks(&peer_collector);
    OpsTlsOptions victim_options;
    victim_options.version=HTLS_VERSION_TLS13;
    victim_options.client_hooks=&victim_hooks;
    victim_options.client_lock=&shared_lock;
    OpsTlsPair victim;
    CHECK(ops_tls_pair_create(victim,victim_options));
    CHECK(ops_tls_pair_connect(victim));
    OpsTlsOptions peer_options;
    peer_options.version=HTLS_VERSION_TLS13;
    peer_options.client_hooks=&peer_hooks;
    peer_options.client_lock=&shared_lock;
    OpsTlsPair peer;
    CHECK(ops_tls_pair_create(peer,peer_options));
    CHECK(ops_tls_pair_connect(peer));
    victim_collector.destroy_reenter_context=peer.client;
    gate.target_event.store((int)HTLS_OPS_EVENT_CONNECTION_DESTROY,std::memory_order_relaxed);
    gate.armed.store(true,std::memory_order_release);
    htls_context_t *victim_context=victim.client;
    victim.client=NULL;
    std::atomic<bool> free_done{false};
    std::thread free_thread([&]()
    {
        htls_context_free(victim_context);
        free_done.store(true,std::memory_order_release);
    });
    bool entered=htls_ops_test_wait_flag(gate.entered);
    uint16_t peer_version=0;
    if(entered)
    {
        peer_version=htls_get_version(peer.client);
    }
    gate.wait_released();
    bool finished=htls_ops_test_wait_flag(free_done);
    free_thread.join();
    CHECK(entered);
    CHECK(finished);
    CHECK(peer_version==HTLS_VERSION_TLS13);
    CHECK(victim_collector.count_event(HTLS_OPS_EVENT_CONNECTION_DESTROY)==1);
    CHECK(victim_collector.reentry_attempts.load()>0);
    CHECK(victim_collector.reentry_errors.load()==0);
    CHECK(victim_collector.bad_lock_depth.load()==0);
    CHECK(victim_collector.bad_event_fields.load()==0);
    CHECK(shared_lock.max_depth.load()<=1);
    CHECK(shared_lock.locks.load()==shared_lock.unlocks.load());
    ops_tls_pair_free(victim);
    ops_tls_pair_free(peer);
    CHECK(victim_collector.bad_lock_depth.load()==0);
    CHECK(peer_collector.bad_lock_depth.load()==0);
    CHECK(shared_lock.locks.load()==shared_lock.unlocks.load());
    return true;
}
#endif

#if HTLS_ENABLE_OPS_HOOKS
static bool htls_ops_test_partial_callbacks_concurrent(void)
{
    /* 仅遥测回调：事件队列不累积，并发写仍按调用次数汇总指标。 */
#if HTLS_ENABLE_TELEMETRY_HOOK
    OpsCollector collector;
    OpsLockTracker lock;
    collector.lock_tracker=&lock;
    htls_ops_hooks_t hooks;
    htls_ops_hooks_init(&hooks);
    hooks.telemetry_callback=htls_ops_test_telemetry_cb;
    hooks.telemetry_user_data=&collector;
    OpsTlsOptions options;
    options.version=HTLS_VERSION_TLS12;
    options.client_hooks=&hooks;
    options.client_lock=&lock;
    OpsTlsPair pair;
    CHECK(ops_tls_pair_create(pair,options));
    CHECK(ops_tls_pair_connect(pair));
    uint64_t base_bytes=collector.metric_total(HTLS_OPS_METRIC_BYTES_SENT);
    const uint8_t plaintext[]="telemetry-only";
    const size_t plaintext_length=sizeof(plaintext)-1;
    size_t total_written=0;
    for(size_t i=0; i<4; i++)
    {
        size_t written=0;
        CHECK(htls_write(pair.client,plaintext,plaintext_length,&written)==HTLS_OK);
        total_written+=written;
    }
    CHECK(collector.metric_total(HTLS_OPS_METRIC_BYTES_SENT)==base_bytes+total_written);
    CHECK(collector.events.empty());
    CHECK(collector.logs.empty());
    CHECK(collector.bad_lock_depth.load()==0);
    CHECK(collector.bad_event_fields.load()==0);
    ops_tls_pair_free(pair);
    CHECK(lock.locks.load()==lock.unlocks.load());
#endif
    /* 未注册任何回调：操作正常完成且无锁/字段错误。 */
    htls_ops_hooks_t empty_hooks;
    htls_ops_hooks_init(&empty_hooks);
    OpsLockTracker empty_lock;
    OpsTlsOptions empty_options;
    empty_options.version=HTLS_VERSION_TLS12;
    empty_options.client_hooks=&empty_hooks;
    empty_options.client_lock=&empty_lock;
    OpsTlsPair empty_pair;
    CHECK(ops_tls_pair_create(empty_pair,empty_options));
    CHECK(ops_tls_pair_connect(empty_pair));
    size_t written=0;
    CHECK(htls_write(empty_pair.client,(const uint8_t *)"none",4,&written)==HTLS_OK);
    ops_tls_pair_free(empty_pair);
    CHECK(empty_lock.locks.load()==empty_lock.unlocks.load());
    return true;
}
#endif

#endif // HTLS_ENABLE_OPS_HOOKS

int htls_ops_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
#if HTLS_ENABLE_OPS_HOOKS
    if(!htls_ops_test_api())
    {
        return 1;
    }
    if(!htls_ops_test_tls12())
    {
        return 1;
    }
    if(!htls_ops_test_tls13_and_failures())
    {
        return 1;
    }
    if(!htls_ops_test_mtls_pha())
    {
        return 1;
    }
#if HTLS_ENABLE_INTERNAL_TEST_API
    if(!htls_ops_test_pha_failure_single_event())
    {
        return 1;
    }
#endif
    if(!htls_ops_test_partial_and_null())
    {
        return 1;
    }
    if(!htls_ops_test_dtls_and_timeout())
    {
        return 1;
    }
    if(!htls_ops_test_quic())
    {
        return 1;
    }
#if HTLS_ENABLE_INTERNAL_TEST_API
    if(!htls_ops_test_ticket_received_semantics())
    {
        return 1;
    }
#endif
    if(!htls_ops_test_resumption_rejected())
    {
        return 1;
    }
    if(!htls_ops_test_resumption_early_data())
    {
        return 1;
    }
    if(!htls_ops_test_external_psk())
    {
        return 1;
    }
    if(!htls_ops_test_concurrency_isolation())
    {
        return 1;
    }
    if(!htls_ops_test_partial_callbacks_concurrent())
    {
        return 1;
    }
#if HTLS_ENABLE_AUDIT_HOOK
    if(!htls_ops_test_concurrent_tls13_key_update())
    {
        return 1;
    }
    if(!htls_ops_test_reentrant_event())
    {
        return 1;
    }
    if(!htls_ops_test_event_queue_full())
    {
        return 1;
    }
    if(!htls_ops_test_destroy_concurrency())
    {
        return 1;
    }
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    if(!htls_ops_test_concurrent_tls12_write())
    {
        return 1;
    }
    if(!htls_ops_test_concurrent_dtls_write())
    {
        return 1;
    }
    if(!htls_ops_test_concurrent_quic_write())
    {
        return 1;
    }
#endif
    return 0;
#else
    if(hruntime_symbol_find("htls_ops_hooks_init")!=NULL
            || hruntime_symbol_find("htls_ops_hooks_valid")!=NULL
            || hruntime_symbol_find("htls_tls_config_set_ops_hooks")!=NULL
            || hruntime_symbol_find("htls_dtls_config_set_ops_hooks")!=NULL
            || hruntime_symbol_find("htls_quic_config_set_ops_hooks")!=NULL)
    {
        fprintf(stderr,"htls_ops_test: disabled build exported ops symbols\r\n");
        return 1;
    }
    return 0;
#endif
}

int main(int argc,const char *argv[])
{
    return htls_ops_test(argc,argv);
}
