/*
 * hbox 单元测试
 * htls 上下文锁定/解锁回调与多线程生命周期测试。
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

#define CHECK(cond) \
    do \
    { \
        if(!(cond)) \
        { \
            fprintf(stderr,"htls_lock_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
            return false; \
        } \
    } while(0)

static const char htls_lock_test_certificate_pem[]=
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
static const char htls_lock_test_private_key_pem[]=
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

static bool htls_lock_test_load_credentials(htls_credentials_t *credentials)
{
    return (credentials!=NULL)
           && htls_credentials_load_certificate_pem(credentials,(const uint8_t *)htls_lock_test_certificate_pem,sizeof(htls_lock_test_certificate_pem)-1)
           && htls_credentials_load_rsa_private_key_pem(credentials,(const uint8_t *)htls_lock_test_private_key_pem,sizeof(htls_lock_test_private_key_pem)-1);
}

struct MutexLockStats
{
    std::mutex mutex;
    std::atomic<long> locks{0};
    std::atomic<long> unlocks{0};
};

static void mutex_lock_callback(void *usr)
{
    MutexLockStats *stats=(MutexLockStats *)usr;
    stats->mutex.lock();
    stats->locks.fetch_add(1,std::memory_order_relaxed);
}

static void mutex_unlock_callback(void *usr)
{
    MutexLockStats *stats=(MutexLockStats *)usr;
    stats->unlocks.fetch_add(1,std::memory_order_relaxed);
    stats->mutex.unlock();
}

struct RecursiveLockStats
{
    std::recursive_mutex mutex;
    std::atomic<long> locks{0};
    std::atomic<long> unlocks{0};
    std::atomic<int> depth{0};
    std::atomic<int> max_depth{0};
};

static void recursive_lock_callback(void *usr)
{
    RecursiveLockStats *stats=(RecursiveLockStats *)usr;
    stats->mutex.lock();
    stats->locks.fetch_add(1,std::memory_order_relaxed);
    int depth=stats->depth.fetch_add(1,std::memory_order_relaxed)+1;
    int max_depth=stats->max_depth.load(std::memory_order_relaxed);
    while((depth>max_depth)
            && !stats->max_depth.compare_exchange_weak(max_depth,depth,std::memory_order_relaxed))
    {
    }
}

static void recursive_unlock_callback(void *usr)
{
    RecursiveLockStats *stats=(RecursiveLockStats *)usr;
    stats->depth.fetch_sub(1,std::memory_order_relaxed);
    stats->unlocks.fetch_add(1,std::memory_order_relaxed);
    stats->mutex.unlock();
}

static bool htls_lock_test_balanced(const RecursiveLockStats &stats)
{
    return (stats.locks.load()==stats.unlocks.load())
           && (stats.locks.load()>0)
           && (stats.depth.load()==0)
           && (stats.max_depth.load()==1);
}

static bool htls_lock_test_reentrant_balanced(const RecursiveLockStats &stats)
{
    return (stats.locks.load()==stats.unlocks.load())
           && (stats.locks.load()>0)
           && (stats.depth.load()==0)
           && (stats.max_depth.load()>1);
}

static void htls_lock_test_poll_backoff(void)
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

struct StreamLink
{
    std::vector<uint8_t> a_to_b;
    std::vector<uint8_t> b_to_a;
    std::atomic<bool> block_client{false};
    std::atomic<bool> block_server{false};
};

struct StreamEndpoint
{
    StreamLink *link;
    bool from_a;
};

static int htls_lock_test_stream_read(htls_net_t *net,uint8_t *buffer,size_t length)
{
    StreamEndpoint *endpoint=(StreamEndpoint *)htls_net_get_user(net);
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

static int htls_lock_test_stream_write(htls_net_t *net,const uint8_t *buffer,size_t length)
{
    StreamEndpoint *endpoint=(StreamEndpoint *)htls_net_get_user(net);
    if(endpoint==NULL)
    {
        return -1;
    }
    if(endpoint->from_a?endpoint->link->block_client.load():endpoint->link->block_server.load())
    {
        return 0;
    }
    std::vector<uint8_t> &queue=endpoint->from_a?endpoint->link->a_to_b:endpoint->link->b_to_a;
    queue.insert(queue.end(),buffer,buffer+length);
    return (int)length;
}

struct DatagramLink
{
    std::vector<std::vector<uint8_t> > a_to_b;
    std::vector<std::vector<uint8_t> > b_to_a;
    std::atomic<bool> block_client{false};
    std::atomic<bool> block_server{false};
};

struct DatagramEndpoint
{
    DatagramLink *link;
    bool from_a;
};

static int htls_lock_test_datagram_read(htls_net_t *net,uint8_t *buffer,size_t length)
{
    DatagramEndpoint *endpoint=(DatagramEndpoint *)htls_net_get_user(net);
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

static int htls_lock_test_datagram_write(htls_net_t *net,const uint8_t *buffer,size_t length)
{
    DatagramEndpoint *endpoint=(DatagramEndpoint *)htls_net_get_user(net);
    if(endpoint==NULL)
    {
        return -1;
    }
    if(endpoint->from_a?endpoint->link->block_client.load():endpoint->link->block_server.load())
    {
        return 0;
    }
    std::vector<std::vector<uint8_t> > &queue=endpoint->from_a?endpoint->link->a_to_b:endpoint->link->b_to_a;
    queue.push_back(std::vector<uint8_t>(buffer,buffer+length));
    return (int)length;
}

static bool htls_lock_test_fail_verify(htls_context_t *context,const uint8_t *certificate,size_t certificate_length,void *usr)
{
    (void)context;
    (void)certificate;
    (void)certificate_length;
    (void)usr;
    return false;
}

struct ReenterState
{
    int kind=0;
    htls_context_t *tls=NULL;
    htls_dtls_context_t *dtls=NULL;
    htls_quic_context_t *quic=NULL;
    std::atomic<long> calls{0};
    std::atomic<long> reentry_errors{0};
};

static bool htls_lock_test_reenter_verify(htls_context_t *context,const uint8_t *certificate,size_t certificate_length,void *usr)
{
    (void)context;
    (void)certificate;
    (void)certificate_length;
    ReenterState *state=(ReenterState *)usr;
    if(state==NULL)
    {
        return true;
    }
    state->calls.fetch_add(1,std::memory_order_relaxed);
    if(state->kind==0)
    {
        (void)htls_get_error(state->tls);
        (void)htls_get_version(state->tls);
        (void)htls_is_nonblocking(state->tls);
    }
    else if(state->kind==1)
    {
        (void)htls_dtls_get_version(state->dtls);
        (void)htls_dtls_is_connected(state->dtls);
    }
    else if(state->kind==2)
    {
        (void)htls_quic_get_state(state->quic);
        (void)htls_quic_is_connected(state->quic);
    }
    return true;
}

static void htls_lock_test_msg_callback(void *usr,bool write,uint8_t content_type,const uint8_t *data,size_t length)
{
    (void)write;
    (void)content_type;
    (void)data;
    (void)length;
    ReenterState *state=(ReenterState *)usr;
    if(state==NULL)
    {
        return;
    }
    state->calls.fetch_add(1,std::memory_order_relaxed);
    if(state->kind==0)
    {
        if((htls_get_error(state->tls)!=HTLS_ERROR_NONE) && (htls_get_version(state->tls)==0))
        {
            state->reentry_errors.fetch_add(1,std::memory_order_relaxed);
        }
        (void)htls_is_nonblocking(state->tls);
    }
    else if(state->kind==1)
    {
        (void)htls_dtls_get_version(state->dtls);
        (void)htls_dtls_is_connected(state->dtls);
    }
    else if(state->kind==2)
    {
        (void)htls_quic_get_state(state->quic);
        (void)htls_quic_is_connected(state->quic);
    }
}

struct TlsPairOptions
{
    uint16_t version=0;
    htls_lock_callback_t client_lock=NULL;
    htls_unlock_callback_t client_unlock=NULL;
    void *client_lock_usr=NULL;
    htls_lock_callback_t server_lock=NULL;
    htls_unlock_callback_t server_unlock=NULL;
    void *server_lock_usr=NULL;
    htls_verify_callback_t client_verify=NULL;
    void *client_verify_usr=NULL;
    htls_msg_callback_t client_msg=NULL;
    void *client_msg_usr=NULL;
    htls_msg_callback_t server_msg=NULL;
    void *server_msg_usr=NULL;
    htls_session_cache_t *client_cache=NULL;
    htls_session_cache_t *server_cache=NULL;
    const htls_certificate_store_t *server_store=NULL;
};

struct TlsPair
{
    StreamLink link;
    StreamEndpoint client_endpoint;
    StreamEndpoint server_endpoint;
    htls_credentials_t *credentials=NULL;
    htls_tls_config_t client_config;
    htls_tls_config_t server_config;
    htls_context_t *client=NULL;
    htls_context_t *server=NULL;
};

static void tls_pair_free(TlsPair &pair)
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

static bool tls_pair_create(TlsPair &pair,const TlsPairOptions &options)
{
    pair.link.a_to_b.clear();
    pair.link.b_to_a.clear();
    pair.link.block_client.store(false);
    pair.link.block_server.store(false);
    pair.credentials=NULL;
    pair.client=NULL;
    pair.server=NULL;
    pair.client_endpoint.link=&pair.link;
    pair.client_endpoint.from_a=true;
    pair.server_endpoint.link=&pair.link;
    pair.server_endpoint.from_a=false;

    pair.credentials=htls_credentials_create();
    bool ok=(pair.credentials!=NULL) && htls_lock_test_load_credentials(pair.credentials);
    if(!ok)
    {
        tls_pair_free(pair);
        return false;
    }

    htls_tls_config_init(&pair.server_config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
    htls_tls_config_set_io(&pair.server_config,htls_lock_test_stream_read,htls_lock_test_stream_write,&pair.server_endpoint);
    ok=htls_tls_config_set_credentials(&pair.server_config,pair.credentials);
    if(options.server_lock!=NULL)
    {
        htls_tls_config_set_lock(&pair.server_config,options.server_lock,options.server_unlock,options.server_lock_usr);
    }
    htls_tls_config_set_session_cache(&pair.server_config,options.server_cache);
    htls_tls_config_set_certificate_store(&pair.server_config,options.server_store);
    pair.server_config.msg_callback=options.server_msg;
    pair.server_config.msg_usr=options.server_msg_usr;
    if(options.version!=0)
    {
        htls_tls_config_set_min_tls_version(&pair.server_config,options.version);
        htls_tls_config_set_max_tls_version(&pair.server_config,options.version);
    }

    htls_tls_config_init(&pair.client_config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
    htls_tls_config_set_io(&pair.client_config,htls_lock_test_stream_read,htls_lock_test_stream_write,&pair.client_endpoint);
    if(ok)
    {
        htls_tls_config_set_verify(&pair.client_config,HTLS_VERIFY_PEER,pair.server_config.certificate,pair.server_config.certificate_length,"localhost",true);
    }
    htls_tls_config_set_verify_callback(&pair.client_config,options.client_verify,options.client_verify_usr);
    if(options.client_lock!=NULL)
    {
        htls_tls_config_set_lock(&pair.client_config,options.client_lock,options.client_unlock,options.client_lock_usr);
    }
    htls_tls_config_set_session_cache(&pair.client_config,options.client_cache);
    pair.client_config.msg_callback=options.client_msg;
    pair.client_config.msg_usr=options.client_msg_usr;
    if(options.version!=0)
    {
        htls_tls_config_set_min_tls_version(&pair.client_config,options.version);
        htls_tls_config_set_max_tls_version(&pair.client_config,options.version);
    }
    if(!ok)
    {
        tls_pair_free(pair);
        return false;
    }
    pair.client=htls_context_create(&pair.client_config);
    pair.server=htls_context_create(&pair.server_config);
    if((pair.client==NULL) || (pair.server==NULL))
    {
        tls_pair_free(pair);
        return false;
    }
    return true;
}

static bool tls_pair_connect(TlsPair &pair,size_t max_iterations=200000)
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
            htls_lock_test_poll_backoff();
        }
    }
    return ok && client_connected && server_connected;
}

static bool tls_pair_exchange(TlsPair &pair,const uint8_t *client_data,size_t length,uint8_t *server_output)
{
    size_t sent=0;
    size_t received=0;
    std::vector<uint8_t> scratch(length);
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
            htls_lock_test_poll_backoff();
        }
    }
    (void)scratch;
    return (sent==length) && (received==length) && (length==0 || memcmp(client_data,server_output,length)==0);
}

static bool tls_context_lock_test(void)
{
    static const uint8_t message[]={'l','o','c','k'};
    RecursiveLockStats client_stats;
    RecursiveLockStats server_stats;
    TlsPairOptions options;
    options.client_lock=recursive_lock_callback;
    options.client_unlock=recursive_unlock_callback;
    options.client_lock_usr=&client_stats;
    options.server_lock=recursive_lock_callback;
    options.server_unlock=recursive_unlock_callback;
    options.server_lock_usr=&server_stats;
    TlsPair pair;
    CHECK(tls_pair_create(pair,options));
    CHECK(client_stats.locks.load()==0);
    CHECK(server_stats.locks.load()==0);

    CHECK(tls_pair_connect(pair));
    CHECK(htls_lock_test_balanced(client_stats));
    CHECK(htls_lock_test_balanced(server_stats));

    long client_locks_before=client_stats.locks.load();
    long client_unlocks_before=client_stats.unlocks.load();
    uint8_t buffer[16];
    size_t read_length=1;
    CHECK(htls_read(pair.client,NULL,sizeof(buffer),&read_length)==HTLS_ERROR);
    CHECK(client_stats.locks.load()==client_locks_before+1);
    CHECK(client_stats.unlocks.load()==client_unlocks_before+1);
    CHECK(htls_lock_test_balanced(client_stats));

    uint8_t output[16];
    memset(output,0,sizeof(output));
    CHECK(tls_pair_exchange(pair,message,sizeof(message),output));
    CHECK(htls_lock_test_balanced(client_stats));
    CHECK(htls_lock_test_balanced(server_stats));

    long server_locks_before=server_stats.locks.load();
    read_length=0;
    CHECK(htls_read(pair.server,buffer,sizeof(buffer),&read_length)==HTLS_WANT_READ);
    CHECK(server_stats.locks.load()==server_locks_before+1);
    CHECK(htls_lock_test_balanced(server_stats));

    pair.link.block_client.store(true);
    size_t written=0;
    long write_locks_before=client_stats.locks.load();
    long write_unlocks_before=client_stats.unlocks.load();
    CHECK(htls_write(pair.client,message,sizeof(message),&written)==HTLS_WANT_WRITE);
    CHECK(client_stats.locks.load()==write_locks_before+1);
    CHECK(client_stats.unlocks.load()==write_unlocks_before+1);
    CHECK(htls_lock_test_balanced(client_stats));
    pair.link.block_client.store(false);

    CHECK(!htls_export_keying_material(pair.client,"label",NULL,0,buffer,sizeof(buffer)));
    CHECK(htls_lock_test_balanced(client_stats));
    long getter_locks_before=client_stats.locks.load();
    CHECK(htls_get_version(pair.client)==HTLS_VERSION_TLS12);
    CHECK(client_stats.locks.load()==getter_locks_before+1);
    getter_locks_before=client_stats.locks.load();
    CHECK(htls_get_error_history(pair.client,NULL,0)==0);
    CHECK(client_stats.locks.load()==getter_locks_before+1);
    CHECK(htls_lock_test_balanced(client_stats));

    /* fatal告警公共API在失败、重试与成功路径均成对加解锁。 */
    long fatal_locks_before=client_stats.locks.load();
    CHECK(htls_send_fatal_alert(pair.client,0)==HTLS_ERROR);
    CHECK(client_stats.locks.load()==fatal_locks_before+1);
    CHECK(htls_lock_test_balanced(client_stats));
    pair.link.block_client.store(true);
    fatal_locks_before=client_stats.locks.load();
    CHECK(htls_send_fatal_alert(pair.client,49)==HTLS_WANT_WRITE);
    CHECK(client_stats.locks.load()==fatal_locks_before+1);
    CHECK(htls_lock_test_balanced(client_stats));
    fatal_locks_before=client_stats.locks.load();
    CHECK(htls_send_fatal_alert(pair.client,80)==HTLS_ERROR);
    CHECK(client_stats.locks.load()==fatal_locks_before+1);
    CHECK(htls_lock_test_balanced(client_stats));
    pair.link.block_client.store(false);
    fatal_locks_before=client_stats.locks.load();
    CHECK(htls_send_fatal_alert(pair.client,49)==HTLS_OK);
    CHECK(client_stats.locks.load()==fatal_locks_before+1);
    CHECK(htls_lock_test_balanced(client_stats));

    tls_pair_free(pair);

    /* 回调失败路径仍需成对加解锁。 */
    RecursiveLockStats fail_stats;
    TlsPair fail_pair;
    TlsPairOptions fail_options;
    fail_options.client_lock=recursive_lock_callback;
    fail_options.client_unlock=recursive_unlock_callback;
    fail_options.client_lock_usr=&fail_stats;
    fail_options.client_verify=htls_lock_test_fail_verify;
    CHECK(tls_pair_create(fail_pair,fail_options));
    CHECK(!tls_pair_connect(fail_pair,20000));
    CHECK(htls_lock_test_balanced(fail_stats));
    tls_pair_free(fail_pair);
    CHECK(fail_stats.locks.load()==fail_stats.unlocks.load());

    /* TLS1.3 成功路径导出密钥材料。 */
    {
        RecursiveLockStats tls13_stats;
        TlsPair tls13_pair;
        TlsPairOptions tls13_options;
        tls13_options.version=HTLS_VERSION_TLS13;
        tls13_options.client_lock=recursive_lock_callback;
        tls13_options.client_unlock=recursive_unlock_callback;
        tls13_options.client_lock_usr=&tls13_stats;
        CHECK(tls_pair_create(tls13_pair,tls13_options));
        CHECK(tls_pair_connect(tls13_pair));
        CHECK(htls_get_version(tls13_pair.client)==HTLS_VERSION_TLS13);
        uint8_t exported[16];
        CHECK(htls_export_keying_material(tls13_pair.client,"label",NULL,0,exported,sizeof(exported)));
        CHECK(htls_lock_test_balanced(tls13_stats));
        tls_pair_free(tls13_pair);
        CHECK(tls13_stats.locks.load()==tls13_stats.unlocks.load());
    }

    /* 仅配置一个回调时不得半锁。 */
    RecursiveLockStats single_stats;
    TlsPair single_pair;
    TlsPairOptions single_options;
    single_options.client_lock=recursive_lock_callback;
    single_options.client_unlock=NULL;
    single_options.client_lock_usr=&single_stats;
    CHECK(tls_pair_create(single_pair,single_options));
    (void)htls_connect(single_pair.client);
    (void)htls_get_version(single_pair.client);
    CHECK(single_stats.locks.load()==0);
    CHECK(single_stats.unlocks.load()==0);
    tls_pair_free(single_pair);
    CHECK(single_stats.locks.load()==0);
    CHECK(single_stats.unlocks.load()==0);

    /* 默认NULL回调行为保持不变且无额外锁调用。 */
    TlsPair default_pair;
    TlsPairOptions default_options;
    CHECK(tls_pair_create(default_pair,default_options));
    uint8_t default_output[16];
    memset(default_output,0,sizeof(default_output));
    CHECK(tls_pair_connect(default_pair));
    CHECK(tls_pair_exchange(default_pair,message,sizeof(message),default_output));
    tls_pair_free(default_pair);

    /* 消息回调重入同一上下文由用户递归锁回调支持，htls不跳过加解锁。 */
    RecursiveLockStats reenter_stats;
    TlsPair reenter_pair;
    TlsPairOptions reenter_options;
    ReenterState reenter_state;
    reenter_state.kind=0;
    reenter_options.client_lock=recursive_lock_callback;
    reenter_options.client_unlock=recursive_unlock_callback;
    reenter_options.client_lock_usr=&reenter_stats;
    reenter_options.client_msg=htls_lock_test_msg_callback;
    reenter_options.client_msg_usr=&reenter_state;
    CHECK(tls_pair_create(reenter_pair,reenter_options));
    reenter_state.tls=reenter_pair.client;
    CHECK(tls_pair_connect(reenter_pair));
    CHECK(reenter_state.calls.load()>0);
    CHECK(reenter_state.reentry_errors.load()==0);
    CHECK(htls_lock_test_reentrant_balanced(reenter_stats));
    tls_pair_free(reenter_pair);
    CHECK(reenter_stats.locks.load()==reenter_stats.unlocks.load());
    return true;
}

struct DtlsPairOptions
{
    uint16_t version=HTLS_DTLS_VERSION_1_2;
    htls_lock_callback_t client_lock=NULL;
    htls_unlock_callback_t client_unlock=NULL;
    void *client_lock_usr=NULL;
    htls_lock_callback_t server_lock=NULL;
    htls_unlock_callback_t server_unlock=NULL;
    void *server_lock_usr=NULL;
    htls_verify_callback_t client_verify=NULL;
    void *client_verify_usr=NULL;
    htls_msg_callback_t client_msg=NULL;
    void *client_msg_usr=NULL;
};

struct DtlsPair
{
    DatagramLink link;
    DatagramEndpoint client_endpoint;
    DatagramEndpoint server_endpoint;
    htls_credentials_t *credentials=NULL;
    htls_dtls_config_t client_config;
    htls_dtls_config_t server_config;
    htls_dtls_context_t *client=NULL;
    htls_dtls_context_t *server=NULL;
};

static void dtls_pair_free(DtlsPair &pair)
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

static bool dtls_pair_create(DtlsPair &pair,const DtlsPairOptions &options)
{
    pair.link.a_to_b.clear();
    pair.link.b_to_a.clear();
    pair.link.block_client.store(false);
    pair.link.block_server.store(false);
    pair.credentials=NULL;
    pair.client=NULL;
    pair.server=NULL;
    pair.client_endpoint.link=&pair.link;
    pair.client_endpoint.from_a=true;
    pair.server_endpoint.link=&pair.link;
    pair.server_endpoint.from_a=false;

    pair.credentials=htls_credentials_create();
    bool ok=(pair.credentials!=NULL) && htls_lock_test_load_credentials(pair.credentials);
    if(!ok)
    {
        dtls_pair_free(pair);
        return false;
    }

    static const uint16_t suites12[]={HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256};
    static const uint16_t suites13[]={HTLS_CIPHER_AES_128_GCM_SHA256};
    const uint16_t *suites=(options.version==HTLS_DTLS_VERSION_1_3)?suites13:suites12;

    htls_dtls_config_init(&pair.server_config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
    htls_dtls_config_set_version(&pair.server_config,options.version);
    pair.server_config.tls.net.read_callback=htls_lock_test_datagram_read;
    pair.server_config.tls.net.write_callback=htls_lock_test_datagram_write;
    pair.server_config.tls.net.user=&pair.server_endpoint;
    ok=ok && htls_tls_config_set_credentials(&pair.server_config.tls,pair.credentials);
    pair.server_config.tls.cipher_suites=suites;
    pair.server_config.tls.cipher_suite_count=1;
    htls_dtls_config_set_retransmit(&pair.server_config,100,20);
    if(options.server_lock!=NULL)
    {
        htls_dtls_config_set_lock(&pair.server_config,options.server_lock,options.server_unlock,options.server_lock_usr);
    }

    htls_dtls_config_init(&pair.client_config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
    htls_dtls_config_set_version(&pair.client_config,options.version);
    pair.client_config.tls.net.read_callback=htls_lock_test_datagram_read;
    pair.client_config.tls.net.write_callback=htls_lock_test_datagram_write;
    pair.client_config.tls.net.user=&pair.client_endpoint;
    if(ok)
    {
        htls_tls_config_set_verify(&pair.client_config.tls,HTLS_VERIFY_PEER,pair.server_config.tls.certificate,pair.server_config.tls.certificate_length,"localhost",true);
    }
    htls_tls_config_set_verify_callback(&pair.client_config.tls,options.client_verify,options.client_verify_usr);
    pair.client_config.tls.cipher_suites=suites;
    pair.client_config.tls.cipher_suite_count=1;
    htls_dtls_config_set_retransmit(&pair.client_config,100,20);
    if(options.client_lock!=NULL)
    {
        htls_dtls_config_set_lock(&pair.client_config,options.client_lock,options.client_unlock,options.client_lock_usr);
    }
    pair.client_config.tls.msg_callback=options.client_msg;
    pair.client_config.tls.msg_usr=options.client_msg_usr;
    if(!ok)
    {
        dtls_pair_free(pair);
        return false;
    }
    pair.client=htls_dtls_context_create(&pair.client_config);
    pair.server=htls_dtls_context_create(&pair.server_config);
    if((pair.client==NULL) || (pair.server==NULL))
    {
        dtls_pair_free(pair);
        return false;
    }
    return true;
}

static bool dtls_pair_connect(DtlsPair &pair,size_t max_iterations=200000)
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
            htls_lock_test_poll_backoff();
        }
    }
    return ok && client_connected && server_connected;
}

static bool dtls_pair_exchange(DtlsPair &pair,const uint8_t *client_data,size_t length,uint8_t *server_output)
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
            htls_result_t result=htls_dtls_write(pair.client,client_data+sent,length-sent,&written);
            if(result==HTLS_OK)
            {
                if(written==0)
                {
                    result=HTLS_WANT_WRITE;
                }
                else
                {
                    sent+=written;
                    progressed=true;
                }
            }
            if((result!=HTLS_OK) && (result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
            {
                return false;
            }
        }
        if(received<length)
        {
            size_t read_length=0;
            htls_result_t result=htls_dtls_read(pair.server,server_output+received,length-received,&read_length);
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
            htls_lock_test_poll_backoff();
        }
    }
    return (sent==length) && (received==length) && (length==0 || memcmp(client_data,server_output,length)==0);
}

static bool dtls_context_lock_test(void)
{
    static const uint8_t message[]={'d','t','l','s'};
    RecursiveLockStats client_stats;
    RecursiveLockStats server_stats;
    DtlsPairOptions options;
    options.client_lock=recursive_lock_callback;
    options.client_unlock=recursive_unlock_callback;
    options.client_lock_usr=&client_stats;
    options.server_lock=recursive_lock_callback;
    options.server_unlock=recursive_unlock_callback;
    options.server_lock_usr=&server_stats;
    DtlsPair pair;
    CHECK(dtls_pair_create(pair,options));
    CHECK(dtls_pair_connect(pair));
    CHECK(htls_lock_test_balanced(client_stats));
    CHECK(htls_lock_test_balanced(server_stats));
    CHECK(htls_dtls_is_connected(pair.client));
    CHECK(htls_dtls_get_version(pair.client)==HTLS_VERSION_TLS12);
    CHECK(htls_lock_test_balanced(client_stats));

    long locks_before=client_stats.locks.load();
    uint8_t buffer[16];
    size_t read_length=1;
    CHECK(htls_dtls_read(pair.client,NULL,sizeof(buffer),&read_length)==HTLS_ERROR);
    CHECK(client_stats.locks.load()==locks_before+1);
    CHECK(htls_lock_test_balanced(client_stats));

    locks_before=server_stats.locks.load();
    read_length=0;
    CHECK(htls_dtls_read(pair.server,buffer,sizeof(buffer),&read_length)==HTLS_WANT_READ);
    CHECK(server_stats.locks.load()==locks_before+1);
    CHECK(htls_lock_test_balanced(server_stats));

    uint8_t output[16];
    memset(output,0,sizeof(output));
    CHECK(dtls_pair_exchange(pair,message,sizeof(message),output));
    CHECK(htls_lock_test_balanced(client_stats));
    CHECK(htls_lock_test_balanced(server_stats));

    pair.link.block_client.store(true);
    size_t written=0;
    long dtls_write_locks_before=client_stats.locks.load();
    long dtls_write_unlocks_before=client_stats.unlocks.load();
    CHECK(htls_dtls_write(pair.client,message,sizeof(message),&written)==HTLS_WANT_WRITE);
    CHECK(client_stats.locks.load()==dtls_write_locks_before+1);
    CHECK(client_stats.unlocks.load()==dtls_write_unlocks_before+1);
    CHECK(htls_lock_test_balanced(client_stats));
    pair.link.block_client.store(false);
    dtls_pair_free(pair);
    CHECK(client_stats.locks.load()==client_stats.unlocks.load());
    CHECK(server_stats.locks.load()==server_stats.unlocks.load());

    /* 回调失败路径。 */
    RecursiveLockStats fail_stats;
    DtlsPair fail_pair;
    DtlsPairOptions fail_options;
    fail_options.client_lock=recursive_lock_callback;
    fail_options.client_unlock=recursive_unlock_callback;
    fail_options.client_lock_usr=&fail_stats;
    fail_options.client_verify=htls_lock_test_fail_verify;
    CHECK(dtls_pair_create(fail_pair,fail_options));
    CHECK(!dtls_pair_connect(fail_pair,20000));
    CHECK(htls_lock_test_balanced(fail_stats));
    dtls_pair_free(fail_pair);
    CHECK(fail_stats.locks.load()==fail_stats.unlocks.load());

    /* DTLS1.3 路径。 */
    RecursiveLockStats dtls13_stats;
    DtlsPair dtls13_pair;
    DtlsPairOptions dtls13_options;
    dtls13_options.version=HTLS_DTLS_VERSION_1_3;
    dtls13_options.client_lock=recursive_lock_callback;
    dtls13_options.client_unlock=recursive_unlock_callback;
    dtls13_options.client_lock_usr=&dtls13_stats;
    CHECK(dtls_pair_create(dtls13_pair,dtls13_options));
    CHECK(dtls_pair_connect(dtls13_pair));
    CHECK(htls_dtls_get_version(dtls13_pair.client)==HTLS_VERSION_TLS13);
    CHECK(htls_lock_test_balanced(dtls13_stats));
    dtls_pair_free(dtls13_pair);
    CHECK(dtls13_stats.locks.load()==dtls13_stats.unlocks.load());

    /* 消息回调重入同一上下文由用户递归锁回调支持。 */
    RecursiveLockStats reenter_stats;
    DtlsPair reenter_pair;
    DtlsPairOptions reenter_options;
    ReenterState reenter_state;
    reenter_state.kind=1;
    reenter_options.client_lock=recursive_lock_callback;
    reenter_options.client_unlock=recursive_unlock_callback;
    reenter_options.client_lock_usr=&reenter_stats;
    reenter_options.client_msg=htls_lock_test_msg_callback;
    reenter_options.client_msg_usr=&reenter_state;
    CHECK(dtls_pair_create(reenter_pair,reenter_options));
    reenter_state.dtls=reenter_pair.client;
    CHECK(dtls_pair_connect(reenter_pair));
    CHECK(reenter_state.calls.load()>0);
    CHECK(htls_lock_test_reentrant_balanced(reenter_stats));
    dtls_pair_free(reenter_pair);
    CHECK(reenter_stats.locks.load()==reenter_stats.unlocks.load());

    /* 销毁清理：回调字段清空，销毁后公共查询不再触发回调。 */
    RecursiveLockStats deinit_stats;
    htls_dtls_config_t deinit_config;
    htls_dtls_config_init(&deinit_config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
    deinit_config.tls.net.read_callback=htls_lock_test_datagram_read;
    deinit_config.tls.net.write_callback=htls_lock_test_datagram_write;
    deinit_config.tls.verify_mode=HTLS_VERIFY_NONE;
    htls_dtls_config_set_lock(&deinit_config,recursive_lock_callback,recursive_unlock_callback,&deinit_stats);
    size_t context_size=htls_dtls_context_buffer_size(&deinit_config);
    CHECK(context_size>0);
    std::vector<uint64_t> storage((context_size+sizeof(uint64_t)-1)/sizeof(uint64_t));
    htls_dtls_context_t *deinit_context=htls_dtls_context_init(storage.data(),storage.size()*sizeof(uint64_t),&deinit_config);
    CHECK(deinit_context!=NULL);
    CHECK(deinit_stats.locks.load()==0);
    htls_dtls_context_deinit(deinit_context);
    CHECK(deinit_stats.locks.load()==1);
    CHECK(deinit_stats.locks.load()==deinit_stats.unlocks.load());
    long after_deinit_locks=deinit_stats.locks.load();
    long after_deinit_unlocks=deinit_stats.unlocks.load();
    CHECK(htls_dtls_get_version(deinit_context)==0);
    CHECK(!htls_dtls_is_connected(deinit_context));
    CHECK(deinit_stats.locks.load()==after_deinit_locks);
    CHECK(deinit_stats.unlocks.load()==after_deinit_unlocks);

    /* 仅配置一个回调时不得半锁。 */
    RecursiveLockStats single_stats;
    htls_dtls_config_t single_config;
    htls_dtls_config_init(&single_config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
    single_config.tls.net.read_callback=htls_lock_test_datagram_read;
    single_config.tls.net.write_callback=htls_lock_test_datagram_write;
    single_config.tls.verify_mode=HTLS_VERIFY_NONE;
    htls_dtls_config_set_lock(&single_config,recursive_lock_callback,NULL,&single_stats);
    htls_dtls_context_t *single_context=htls_dtls_context_create(&single_config);
    CHECK(single_context!=NULL);
    (void)htls_dtls_connect(single_context);
    (void)htls_dtls_get_version(single_context);
    CHECK(single_stats.locks.load()==0);
    htls_dtls_context_free(single_context);
    CHECK(single_stats.locks.load()==0);
    CHECK(single_stats.unlocks.load()==0);
    return true;
}

struct QuicPairOptions
{
    htls_lock_callback_t client_lock=NULL;
    htls_unlock_callback_t client_unlock=NULL;
    void *client_lock_usr=NULL;
    htls_lock_callback_t server_lock=NULL;
    htls_unlock_callback_t server_unlock=NULL;
    void *server_lock_usr=NULL;
    htls_verify_callback_t client_verify=NULL;
    void *client_verify_usr=NULL;
    htls_msg_callback_t client_msg=NULL;
    void *client_msg_usr=NULL;
};

struct QuicPair
{
    DatagramLink link;
    DatagramEndpoint client_endpoint;
    DatagramEndpoint server_endpoint;
    htls_credentials_t *credentials=NULL;
    htls_quic_config_t client_config;
    htls_quic_config_t server_config;
    htls_quic_context_t *client=NULL;
    htls_quic_context_t *server=NULL;
};

static void quic_pair_free(QuicPair &pair)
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

static bool quic_pair_create(QuicPair &pair,const QuicPairOptions &options)
{
    static const char *alpn_protocols[]={"hq-interop"};
    static const uint8_t client_cid[4]={0x11,0x22,0x33,0x44};
    static const uint8_t server_cid[4]={0x55,0x66,0x77,0x88};
    pair.link.a_to_b.clear();
    pair.link.b_to_a.clear();
    pair.link.block_client.store(false);
    pair.link.block_server.store(false);
    pair.credentials=NULL;
    pair.client=NULL;
    pair.server=NULL;
    pair.client_endpoint.link=&pair.link;
    pair.client_endpoint.from_a=true;
    pair.server_endpoint.link=&pair.link;
    pair.server_endpoint.from_a=false;
    pair.credentials=htls_credentials_create();
    bool ok=(pair.credentials!=NULL) && htls_lock_test_load_credentials(pair.credentials);
    if(!ok)
    {
        quic_pair_free(pair);
        return false;
    }

    htls_quic_config_init(&pair.server_config,HTLS_ROLE_SERVER);
    pair.server_config.idle_timeout_ms=0;
    ok=ok && htls_tls_config_set_credentials(&pair.server_config.tls,pair.credentials);
    htls_tls_config_set_alpn(&pair.server_config.tls,alpn_protocols,1);
    htls_quic_config_set_io(&pair.server_config,htls_lock_test_datagram_read,htls_lock_test_datagram_write,&pair.server_endpoint);
    htls_quic_config_set_initial_connection_id(&pair.server_config,server_cid,sizeof(server_cid),false);
    if(options.server_lock!=NULL)
    {
        htls_quic_config_set_lock(&pair.server_config,options.server_lock,options.server_unlock,options.server_lock_usr);
    }

    htls_quic_config_init(&pair.client_config,HTLS_ROLE_CLIENT);
    pair.client_config.idle_timeout_ms=0;
    if(ok)
    {
        pair.client_config.tls.trust_anchor=pair.server_config.tls.certificate;
        pair.client_config.tls.trust_anchor_length=pair.server_config.tls.certificate_length;
    }
    pair.client_config.tls.server_name="localhost";
    htls_tls_config_set_alpn(&pair.client_config.tls,alpn_protocols,1);
    htls_tls_config_set_verify_callback(&pair.client_config.tls,options.client_verify,options.client_verify_usr);
    htls_quic_config_set_io(&pair.client_config,htls_lock_test_datagram_read,htls_lock_test_datagram_write,&pair.client_endpoint);
    htls_quic_config_set_initial_connection_id(&pair.client_config,client_cid,sizeof(client_cid),false);
    htls_quic_config_set_initial_connection_id(&pair.client_config,server_cid,sizeof(server_cid),true);
    if(options.client_lock!=NULL)
    {
        htls_quic_config_set_lock(&pair.client_config,options.client_lock,options.client_unlock,options.client_lock_usr);
    }
    pair.client_config.tls.msg_callback=options.client_msg;
    pair.client_config.tls.msg_usr=options.client_msg_usr;
    if(!ok)
    {
        quic_pair_free(pair);
        return false;
    }
    pair.client=htls_quic_context_create(&pair.client_config);
    pair.server=htls_quic_context_create(&pair.server_config);
    if((pair.client==NULL) || (pair.server==NULL))
    {
        quic_pair_free(pair);
        return false;
    }
    return true;
}

static bool quic_pair_connect(QuicPair &pair,size_t max_iterations=200000)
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
            htls_lock_test_poll_backoff();
        }
    }
    return ok && client_connected && server_connected;
}

static bool quic_pair_exchange(QuicPair &pair,const uint8_t *client_data,size_t length,uint8_t *server_output)
{
    size_t written=0;
    htls_result_t result=htls_quic_write(pair.client,client_data,length,&written);
    if((result!=HTLS_OK) || (written!=length))
    {
        return false;
    }
    size_t received=0;
    std::chrono::steady_clock::time_point deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
    while((received<length) && (std::chrono::steady_clock::now()<deadline))
    {
        size_t read_length=0;
        result=htls_quic_read(pair.server,server_output+received,length-received,&read_length);
        if(result==HTLS_OK)
        {
            received+=read_length;
        }
        else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
        {
            return false;
        }
        if(received<length)
        {
            htls_lock_test_poll_backoff();
        }
    }
    return (received==length) && (length==0 || memcmp(client_data,server_output,length)==0);
}

static bool quic_context_lock_test(void)
{
    static const uint8_t message[]={'q','u','i','c'};
    RecursiveLockStats client_stats;
    RecursiveLockStats server_stats;
    QuicPairOptions options;
    options.client_lock=recursive_lock_callback;
    options.client_unlock=recursive_unlock_callback;
    options.client_lock_usr=&client_stats;
    options.server_lock=recursive_lock_callback;
    options.server_unlock=recursive_unlock_callback;
    options.server_lock_usr=&server_stats;
    QuicPair pair;
    CHECK(quic_pair_create(pair,options));
    CHECK(quic_pair_connect(pair));
    CHECK(htls_lock_test_balanced(client_stats));
    CHECK(htls_lock_test_balanced(server_stats));
    long quic_getter_locks_before=client_stats.locks.load();
    CHECK(htls_quic_is_connected(pair.client));
    CHECK(client_stats.locks.load()==quic_getter_locks_before+1);
    quic_getter_locks_before=client_stats.locks.load();
    CHECK(htls_quic_get_alpn(pair.client)!=NULL);
    CHECK(client_stats.locks.load()==quic_getter_locks_before+1);
    CHECK(strcmp(htls_quic_get_alpn(pair.client),"hq-interop")==0);
    CHECK(htls_lock_test_balanced(client_stats));

    long locks_before=client_stats.locks.load();
    uint8_t buffer[16];
    size_t read_length=1;
    CHECK(htls_quic_read(pair.client,NULL,sizeof(buffer),&read_length)==HTLS_ERROR);
    CHECK(client_stats.locks.load()==locks_before+1);
    CHECK(htls_lock_test_balanced(client_stats));

    uint8_t output[16];
    memset(output,0,sizeof(output));
    CHECK(quic_pair_exchange(pair,message,sizeof(message),output));
    CHECK(htls_lock_test_balanced(client_stats));
    CHECK(htls_lock_test_balanced(server_stats));

    locks_before=server_stats.locks.load();
    read_length=0;
    htls_result_t want_result=htls_quic_read(pair.server,buffer,sizeof(buffer),&read_length);
    CHECK((want_result==HTLS_WANT_READ) || (want_result==HTLS_OK));
    CHECK(server_stats.locks.load()==locks_before+1);
    CHECK(htls_lock_test_balanced(server_stats));

    pair.link.block_client.store(true);
    size_t written=0;
    long quic_write_locks_before=client_stats.locks.load();
    long quic_write_unlocks_before=client_stats.unlocks.load();
    CHECK(htls_quic_write(pair.client,message,sizeof(message),&written)==HTLS_WANT_WRITE);
    CHECK(client_stats.locks.load()==quic_write_locks_before+1);
    CHECK(client_stats.unlocks.load()==quic_write_unlocks_before+1);
    CHECK(htls_lock_test_balanced(client_stats));
    pair.link.block_client.store(false);
    quic_pair_free(pair);
    CHECK(client_stats.locks.load()==client_stats.unlocks.load());
    CHECK(server_stats.locks.load()==server_stats.unlocks.load());

    /* 回调失败路径。 */
    RecursiveLockStats fail_stats;
    QuicPair fail_pair;
    QuicPairOptions fail_options;
    fail_options.client_lock=recursive_lock_callback;
    fail_options.client_unlock=recursive_unlock_callback;
    fail_options.client_lock_usr=&fail_stats;
    fail_options.client_verify=htls_lock_test_fail_verify;
    CHECK(quic_pair_create(fail_pair,fail_options));
    CHECK(!quic_pair_connect(fail_pair,20000));
    CHECK(htls_lock_test_balanced(fail_stats));
    quic_pair_free(fail_pair);
    CHECK(fail_stats.locks.load()==fail_stats.unlocks.load());

    /* 验证回调重入同一上下文由用户递归锁回调支持。 */
    RecursiveLockStats reenter_stats;
    QuicPair reenter_pair;
    QuicPairOptions reenter_options;
    ReenterState reenter_state;
    reenter_state.kind=2;
    reenter_options.client_lock=recursive_lock_callback;
    reenter_options.client_unlock=recursive_unlock_callback;
    reenter_options.client_lock_usr=&reenter_stats;
    reenter_options.client_verify=htls_lock_test_reenter_verify;
    reenter_options.client_verify_usr=&reenter_state;
    CHECK(quic_pair_create(reenter_pair,reenter_options));
    reenter_state.quic=reenter_pair.client;
    CHECK(quic_pair_connect(reenter_pair));
    CHECK(reenter_state.calls.load()>0);
    CHECK(htls_lock_test_reentrant_balanced(reenter_stats));
    quic_pair_free(reenter_pair);
    CHECK(reenter_stats.locks.load()==reenter_stats.unlocks.load());

    /* WANT_READ / WANT_WRITE 返回路径与单上下文生命周期。 */
    RecursiveLockStats want_stats;
    htls_quic_config_t want_config;
    htls_quic_config_init(&want_config,HTLS_ROLE_CLIENT);
    htls_quic_config_set_nonblocking(&want_config,true);
    want_config.tls.verify_mode=HTLS_VERIFY_NONE;
    DatagramLink want_link;
    DatagramEndpoint want_endpoint={&want_link,true};
    htls_quic_config_set_io(&want_config,htls_lock_test_datagram_read,htls_lock_test_datagram_write,&want_endpoint);
    htls_quic_config_set_lock(&want_config,recursive_lock_callback,recursive_unlock_callback,&want_stats);
    size_t want_context_size=htls_quic_context_buffer_size(&want_config);
    CHECK(want_context_size>0);
    std::vector<uint64_t> want_storage((want_context_size+sizeof(uint64_t)-1)/sizeof(uint64_t));
    htls_quic_context_t *want_context=htls_quic_context_init(want_storage.data(),want_storage.size()*sizeof(uint64_t),&want_config);
    CHECK(want_context!=NULL);
    CHECK(want_stats.locks.load()==0);
    want_link.block_client.store(true);
    CHECK(htls_quic_connect(want_context)==HTLS_WANT_WRITE);
    CHECK(htls_lock_test_balanced(want_stats));
    want_link.block_client.store(false);
    CHECK(htls_quic_connect(want_context)==HTLS_WANT_READ);
    CHECK(htls_lock_test_balanced(want_stats));
    htls_quic_context_deinit(want_context);
    CHECK(want_stats.locks.load()==want_stats.unlocks.load());
    long after_deinit_locks=want_stats.locks.load();
    long after_deinit_unlocks=want_stats.unlocks.load();
    CHECK(htls_quic_get_state(want_context)==HTLS_QUIC_STATE_CLOSED);
    CHECK(!htls_quic_is_connected(want_context));
    CHECK(want_stats.locks.load()==after_deinit_locks);
    CHECK(want_stats.unlocks.load()==after_deinit_unlocks);

    /* 仅配置一个回调时不得半锁。 */
    RecursiveLockStats single_stats;
    htls_quic_config_t single_config;
    htls_quic_config_init(&single_config,HTLS_ROLE_CLIENT);
    single_config.tls.verify_mode=HTLS_VERIFY_NONE;
    DatagramLink single_link;
    DatagramEndpoint single_endpoint={&single_link,true};
    htls_quic_config_set_io(&single_config,htls_lock_test_datagram_read,htls_lock_test_datagram_write,&single_endpoint);
    htls_quic_config_set_lock(&single_config,NULL,recursive_unlock_callback,&single_stats);
    htls_quic_context_t *single_context=htls_quic_context_create(&single_config);
    CHECK(single_context!=NULL);
    (void)htls_quic_connect(single_context);
    (void)htls_quic_get_state(single_context);
    CHECK(single_stats.locks.load()==0);
    htls_quic_context_free(single_context);
    CHECK(single_stats.locks.load()==0);
    CHECK(single_stats.unlocks.load()==0);
    return true;
}

static htls_server_certificate_t htls_lock_test_server_entry(htls_credentials_t *credentials)
{
    htls_server_certificate_t entry;
    memset(&entry,0,sizeof(entry));
    htls_tls_config_t config;
    htls_tls_config_init(&config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
    if(!htls_tls_config_set_credentials(&config,credentials))
    {
        return entry;
    }
    entry.certificate=config.certificate;
    entry.certificate_length=config.certificate_length;
    entry.certificate_chain=config.certificate_chain;
    entry.certificate_chain_count=config.certificate_chain_count;
    entry.rsa_n=config.rsa_n;
    entry.rsa_n_length=config.rsa_n_length;
    entry.rsa_e=config.rsa_e;
    entry.rsa_e_length=config.rsa_e_length;
    entry.rsa_d=config.rsa_d;
    entry.rsa_d_length=config.rsa_d_length;
    entry.rsa_p=config.rsa_p;
    entry.rsa_p_length=config.rsa_p_length;
    entry.rsa_q=config.rsa_q;
    entry.rsa_q_length=config.rsa_q_length;
    entry.rsa_dp=config.rsa_dp;
    entry.rsa_dp_length=config.rsa_dp_length;
    entry.rsa_dq=config.rsa_dq;
    entry.rsa_dq_length=config.rsa_dq_length;
    entry.rsa_qinv=config.rsa_qinv;
    entry.rsa_qinv_length=config.rsa_qinv_length;
    return entry;
}

struct BioNetState
{
    size_t read_calls;
    size_t write_calls;
};

static int htls_lock_test_bio_read(htls_net_t *net,uint8_t *buffer,size_t length)
{
    (void)buffer;
    (void)length;
    BioNetState *state=(BioNetState *)htls_net_get_user(net);
    if(state!=NULL)
    {
        state->read_calls++;
    }
    return 0;
}

static int htls_lock_test_bio_write(htls_net_t *net,const uint8_t *buffer,size_t length)
{
    (void)buffer;
    BioNetState *state=(BioNetState *)htls_net_get_user(net);
    if(state!=NULL)
    {
        state->write_calls++;
    }
    return (int)length;
}

struct ConcurrentBioState
{
    std::atomic<long> writes{0};
};

static int htls_lock_test_concurrent_bio_read(htls_net_t *net,uint8_t *buffer,size_t length)
{
    (void)net;
    (void)buffer;
    (void)length;
    return 0;
}

static int htls_lock_test_concurrent_bio_write(htls_net_t *net,const uint8_t *buffer,size_t length)
{
    (void)buffer;
    ConcurrentBioState *state=(ConcurrentBioState *)htls_net_get_user(net);
    if(state!=NULL)
    {
        state->writes.fetch_add(1,std::memory_order_relaxed);
    }
    return (int)length;
}

static bool shared_context_lock_test(void)
{
    /* 会话缓存：锁配对、覆盖、单回调禁用与并发。 */
    RecursiveLockStats cache_stats;
    htls_session_cache_t *cache=htls_session_cache_create(4);
    CHECK(cache!=NULL);
    htls_session_cache_set_lock(cache,recursive_lock_callback,recursive_unlock_callback,&cache_stats);
    CHECK(cache_stats.locks.load()==0);
    long locks_before=cache_stats.locks.load();
    htls_session_cache_set_timeout(cache,60);
    CHECK(cache_stats.locks.load()==locks_before+1);
    CHECK(htls_lock_test_balanced(cache_stats));
    locks_before=cache_stats.locks.load();
    htls_session_cache_clear(cache);
    CHECK(cache_stats.locks.load()==locks_before+1);
    CHECK(htls_session_cache_count(cache)==0);
    CHECK(htls_lock_test_balanced(cache_stats));
    uint8_t session_id[4]={'i','d','0','1'};
    locks_before=cache_stats.locks.load();
    CHECK(!htls_session_cache_remove_by_id(cache,session_id,sizeof(session_id)));
    CHECK(cache_stats.locks.load()==locks_before+1);
    locks_before=cache_stats.locks.load();
    CHECK(!htls_session_cache_remove_by_host(cache,"localhost"));
    CHECK(cache_stats.locks.load()==locks_before+1);
    CHECK(htls_lock_test_balanced(cache_stats));

    long locks_before_disable=cache_stats.locks.load();
    htls_session_cache_set_lock(cache,recursive_lock_callback,NULL,&cache_stats);
    CHECK(cache_stats.locks.load()==locks_before_disable+1);
    CHECK(htls_lock_test_balanced(cache_stats));
    locks_before_disable=cache_stats.locks.load();
    htls_session_cache_clear(cache);
    (void)htls_session_cache_count(cache);
    CHECK(cache_stats.locks.load()==locks_before_disable);
    htls_session_cache_set_lock(cache,recursive_lock_callback,recursive_unlock_callback,&cache_stats);
    CHECK(cache_stats.locks.load()==locks_before_disable);
    locks_before_disable=cache_stats.locks.load();
    htls_session_cache_clear(cache);
    CHECK(cache_stats.locks.load()==locks_before_disable+1);
    CHECK(htls_lock_test_balanced(cache_stats));
    htls_session_cache_set_lock(cache,NULL,NULL,NULL);
    locks_before_disable=cache_stats.locks.load();
    htls_session_cache_clear(cache);
    CHECK(cache_stats.locks.load()==locks_before_disable);
    htls_session_cache_set_lock(cache,recursive_lock_callback,recursive_unlock_callback,&cache_stats);
    locks_before=cache_stats.locks.load();
    htls_session_cache_free(cache);
    CHECK(cache_stats.locks.load()==locks_before+1);
    CHECK(cache_stats.locks.load()==cache_stats.unlocks.load());

    /* 会话缓存多线程并发调用。 */
    {
        MutexLockStats stats;
        htls_session_cache_t *concurrent_cache=htls_session_cache_create(4);
        CHECK(concurrent_cache!=NULL);
        htls_session_cache_set_lock(concurrent_cache,mutex_lock_callback,mutex_unlock_callback,&stats);
        std::vector<std::thread> workers;
        for(int t=0; t<4; t++)
        {
            workers.emplace_back([&,t]()
            {
                for(int i=0; i<200; i++)
                {
                    htls_session_cache_set_timeout(concurrent_cache,(uint32_t)((i+t)%100));
                    (void)htls_session_cache_count(concurrent_cache);
                    uint8_t id[4]={'i','d','0',(uint8_t)(i&0xFF)};
                    (void)htls_session_cache_remove_by_id(concurrent_cache,id,sizeof(id));
                    (void)htls_session_cache_remove_by_host(concurrent_cache,"localhost");
                }
            });
        }
        for(size_t i=0; i<workers.size(); i++)
        {
            workers[i].join();
        }
        CHECK(stats.locks.load()==stats.unlocks.load());
        CHECK(stats.locks.load()>0);
        htls_session_cache_free(concurrent_cache);
        CHECK(stats.locks.load()==stats.unlocks.load());
    }

    /* 证书存储：锁配对、条目指针在扩容后保持稳定与并发。 */
    htls_credentials_t *credentials=htls_credentials_create();
    CHECK(credentials!=NULL);
    CHECK(htls_lock_test_load_credentials(credentials));
    htls_server_certificate_t entry=htls_lock_test_server_entry(credentials);
    CHECK(entry.certificate!=NULL);
    {
        RecursiveLockStats store_stats;
        htls_certificate_store_t *store=htls_certificate_store_create(2);
        CHECK(store!=NULL);
        htls_certificate_store_set_lock(store,recursive_lock_callback,recursive_unlock_callback,&store_stats);
        CHECK(store_stats.locks.load()==0);
        locks_before=store_stats.locks.load();
        CHECK(htls_certificate_store_add_ca(store,entry.certificate,entry.certificate_length));
        CHECK(store_stats.locks.load()==locks_before+1);
        CHECK(htls_lock_test_balanced(store_stats));
        CHECK(htls_certificate_store_add_server_certificate(store,&entry));
        CHECK(htls_lock_test_balanced(store_stats));
        const htls_server_certificate_t *selected=htls_certificate_store_select(store,NULL);
        CHECK(selected!=NULL);
        CHECK(selected->certificate==entry.certificate);
        CHECK(htls_lock_test_balanced(store_stats));
        CHECK(htls_certificate_store_build_chains(store));
        CHECK(htls_lock_test_balanced(store_stats));
        CHECK(htls_certificate_store_count(store)==1);
        for(size_t i=0; i<8; i++)
        {
            CHECK(htls_certificate_store_add_server_certificate(store,&entry));
        }
        CHECK(selected->certificate==entry.certificate);
        CHECK(selected->certificate_length==entry.certificate_length);
        CHECK(htls_certificate_store_reload_server_certificate(store,&entry));
        CHECK(htls_lock_test_balanced(store_stats));
        CHECK(htls_certificate_store_select_ex(store,"localhost",HTLS_CERTIFICATE_KEY_MASK_RSA)!=NULL);
        CHECK(htls_certificate_store_select_for_signature(store,"localhost",HTLS_CERTIFICATE_KEY_MASK_RSA,0)!=NULL);
        CHECK(htls_lock_test_balanced(store_stats));
        long store_locks_before=store_stats.locks.load();
        htls_certificate_store_free(store);
        CHECK(store_stats.locks.load()==store_locks_before+1);
        CHECK(store_stats.locks.load()==store_stats.unlocks.load());
    }
    {
        MutexLockStats store_stats;
        htls_certificate_store_t *store=htls_certificate_store_create(2);
        CHECK(store!=NULL);
        htls_certificate_store_set_lock(store,mutex_lock_callback,mutex_unlock_callback,&store_stats);
        CHECK(htls_certificate_store_add_server_certificate(store,&entry));
        CHECK(htls_certificate_store_build_chains(store));
        std::vector<std::thread> workers;
        for(int t=0; t<4; t++)
        {
            workers.emplace_back([&]()
            {
                for(int i=0; i<20; i++)
                {
                    (void)htls_certificate_store_add_server_certificate(store,&entry);
                    (void)htls_certificate_store_reload_server_certificate(store,&entry);
                    const htls_server_certificate_t *item=htls_certificate_store_select(store,"localhost");
                    if(item!=NULL)
                    {
                        volatile const uint8_t *certificate=item->certificate;
                        (void)certificate;
                    }
                    (void)htls_certificate_store_count(store);
                }
            });
        }
        for(size_t i=0; i<workers.size(); i++)
        {
            workers[i].join();
        }
        CHECK(htls_certificate_store_count(store)==1+4*20*2);
        CHECK(store_stats.locks.load()==store_stats.unlocks.load());
        CHECK(store_stats.locks.load()>0);
        htls_certificate_store_free(store);
        CHECK(store_stats.locks.load()==store_stats.unlocks.load());
    }

    /* 凭据对象：加载、配置设置与并发读取。 */
    {
        RecursiveLockStats credentials_stats;
        htls_credentials_t *locked_credentials=htls_credentials_create();
        CHECK(locked_credentials!=NULL);
        htls_credentials_set_lock(locked_credentials,recursive_lock_callback,recursive_unlock_callback,&credentials_stats);
        CHECK(credentials_stats.locks.load()==0);
        locks_before=credentials_stats.locks.load();
        CHECK(htls_credentials_load_certificate_pem(locked_credentials,(const uint8_t *)htls_lock_test_certificate_pem,sizeof(htls_lock_test_certificate_pem)-1));
        CHECK(credentials_stats.locks.load()==locks_before+1);
        CHECK(htls_lock_test_balanced(credentials_stats));
        locks_before=credentials_stats.locks.load();
        CHECK(htls_credentials_load_private_key_pem(locked_credentials,(const uint8_t *)htls_lock_test_private_key_pem,sizeof(htls_lock_test_private_key_pem)-1,NULL));
        CHECK(credentials_stats.locks.load()==locks_before+1);
        CHECK(htls_lock_test_balanced(credentials_stats));
        htls_tls_config_t credentials_config;
        htls_tls_config_init(&credentials_config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
        locks_before=credentials_stats.locks.load();
        CHECK(htls_tls_config_set_credentials(&credentials_config,locked_credentials));
        CHECK(credentials_stats.locks.load()==locks_before+1);
        CHECK(htls_lock_test_balanced(credentials_stats));
        locks_before=credentials_stats.locks.load();
        htls_credentials_free(locked_credentials);
        CHECK(credentials_stats.locks.load()==locks_before+1);
        CHECK(credentials_stats.locks.load()==credentials_stats.unlocks.load());
    }
    {
        MutexLockStats credentials_stats;
        htls_credentials_t *locked_credentials=htls_credentials_create();
        CHECK(locked_credentials!=NULL);
        htls_credentials_set_lock(locked_credentials,mutex_lock_callback,mutex_unlock_callback,&credentials_stats);
        CHECK(htls_lock_test_load_credentials(locked_credentials));
        std::vector<std::thread> workers;
        for(int t=0; t<4; t++)
        {
            workers.emplace_back([&]()
            {
                for(int i=0; i<50; i++)
                {
                    htls_tls_config_t config;
                    htls_tls_config_init(&config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
                    (void)htls_tls_config_set_credentials(&config,locked_credentials);
                }
            });
        }
        for(size_t i=0; i<workers.size(); i++)
        {
            workers[i].join();
        }
        CHECK(credentials_stats.locks.load()==credentials_stats.unlocks.load());
        CHECK(credentials_stats.locks.load()>0);
        htls_credentials_free(locked_credentials);
        CHECK(credentials_stats.locks.load()==credentials_stats.unlocks.load());
    }
    htls_credentials_free(credentials);

    /* BIO：锁配对与并发写入。 */
    {
        BioNetState bio_state;
        memset(&bio_state,0,sizeof(bio_state));
        htls_net_t net;
        htls_net_init(&net);
        htls_net_set_callbacks(&net,htls_lock_test_bio_read,htls_lock_test_bio_write,NULL,&bio_state);
        uint8_t buffer[8];
        htls_bio_t bio;
        htls_bio_init(&bio,&net,buffer,sizeof(buffer));
        RecursiveLockStats bio_stats;
        htls_bio_set_lock(&bio,recursive_lock_callback,recursive_unlock_callback,&bio_stats);
        CHECK(bio_stats.locks.load()==0);
        locks_before=bio_stats.locks.load();
        htls_bio_set_limits(&bio,2,3);
        CHECK(bio_stats.locks.load()==locks_before+1);
        CHECK(htls_lock_test_balanced(bio_stats));
        uint8_t data[4]={1,2,3,4};
        locks_before=bio_stats.locks.load();
        CHECK(htls_bio_write(&bio,data,sizeof(data))==3);
        CHECK(bio_stats.locks.load()==locks_before+1);
        htls_bio_reset_counters(&bio);
        CHECK(htls_lock_test_balanced(bio_stats));
        locks_before=bio_stats.locks.load();
        CHECK(htls_bio_read(&bio,data,sizeof(data))==0);
        CHECK(bio_stats.locks.load()==locks_before+1);
        CHECK(htls_lock_test_balanced(bio_stats));

        MutexLockStats concurrent_bio_stats;
        ConcurrentBioState concurrent_bio_state;
        htls_net_t concurrent_net;
        htls_net_init(&concurrent_net);
        htls_net_set_callbacks(&concurrent_net,htls_lock_test_concurrent_bio_read,htls_lock_test_concurrent_bio_write,NULL,&concurrent_bio_state);
        htls_bio_t concurrent_bio;
        htls_bio_init(&concurrent_bio,&concurrent_net,NULL,0);
        htls_bio_set_lock(&concurrent_bio,mutex_lock_callback,mutex_unlock_callback,&concurrent_bio_stats);
        std::vector<std::thread> workers;
        for(int t=0; t<4; t++)
        {
            workers.emplace_back([&]()
            {
                for(int i=0; i<100; i++)
                {
                    (void)htls_bio_write(&concurrent_bio,data,sizeof(data));
                }
            });
        }
        for(size_t i=0; i<workers.size(); i++)
        {
            workers[i].join();
        }
        CHECK(concurrent_bio.bytes_written==4*100*sizeof(data));
        CHECK(concurrent_bio_state.writes.load()==400);
        CHECK(concurrent_bio_stats.locks.load()==concurrent_bio_stats.unlocks.load());
        CHECK(concurrent_bio_stats.locks.load()>0);
    }

    /* TLS 上下文用户缓冲生命周期：销毁后回调字段清空且不再触发。 */
    {
        RecursiveLockStats lifecycle_stats;
        htls_tls_config_t config;
        htls_tls_config_init(&config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
        config.net.read_callback=htls_lock_test_stream_read;
        config.net.write_callback=htls_lock_test_stream_write;
        config.verify_mode=HTLS_VERIFY_NONE;
        htls_tls_config_set_lock(&config,recursive_lock_callback,recursive_unlock_callback,&lifecycle_stats);
        size_t context_size=htls_context_buffer_size(&config);
        CHECK(context_size>0);
        std::vector<uint64_t> storage((context_size+sizeof(uint64_t)-1)/sizeof(uint64_t));
        htls_context_t *context=htls_context_init(storage.data(),storage.size()*sizeof(uint64_t),&config);
        CHECK(context!=NULL);
        CHECK(lifecycle_stats.locks.load()==0);
        CHECK(!htls_is_nonblocking(context));
        CHECK(lifecycle_stats.locks.load()==1);
        CHECK(htls_lock_test_balanced(lifecycle_stats));
        htls_context_deinit(context);
        CHECK(lifecycle_stats.locks.load()==2);
        CHECK(lifecycle_stats.locks.load()==lifecycle_stats.unlocks.load());
        long locks_after_deinit=lifecycle_stats.locks.load();
        long unlocks_after_deinit=lifecycle_stats.unlocks.load();
        CHECK(!htls_is_ech_accepted(context));
        CHECK(htls_get_error(context)==HTLS_ERROR_NONE);
        CHECK(lifecycle_stats.locks.load()==locks_after_deinit);
        CHECK(lifecycle_stats.unlocks.load()==unlocks_after_deinit);
    }

    /* 上下文与会话缓存/证书存储共用同一递归锁回调时由用户回调处理嵌套。 */
    {
        htls_credentials_t *shared_credentials=htls_credentials_create();
        CHECK(shared_credentials!=NULL);
        CHECK(htls_lock_test_load_credentials(shared_credentials));
        htls_server_certificate_t shared_entry=htls_lock_test_server_entry(shared_credentials);
        CHECK(shared_entry.certificate!=NULL);
        RecursiveLockStats shared_stats;
        htls_certificate_store_t *shared_store=htls_certificate_store_create(2);
        htls_session_cache_t *shared_cache=htls_session_cache_create(4);
        CHECK((shared_store!=NULL) && (shared_cache!=NULL));
        htls_certificate_store_set_lock(shared_store,recursive_lock_callback,recursive_unlock_callback,&shared_stats);
        htls_session_cache_set_lock(shared_cache,recursive_lock_callback,recursive_unlock_callback,&shared_stats);
        CHECK(htls_certificate_store_add_server_certificate(shared_store,&shared_entry));
        CHECK(htls_certificate_store_build_chains(shared_store));
        TlsPairOptions shared_options;
        shared_options.version=HTLS_VERSION_TLS13;
        shared_options.client_lock=recursive_lock_callback;
        shared_options.client_unlock=recursive_unlock_callback;
        shared_options.client_lock_usr=&shared_stats;
        shared_options.server_lock=recursive_lock_callback;
        shared_options.server_unlock=recursive_unlock_callback;
        shared_options.server_lock_usr=&shared_stats;
        shared_options.client_cache=shared_cache;
        shared_options.server_cache=shared_cache;
        shared_options.server_store=shared_store;
        TlsPair shared_pair;
        CHECK(tls_pair_create(shared_pair,shared_options));
        CHECK(tls_pair_connect(shared_pair));
        CHECK(htls_lock_test_reentrant_balanced(shared_stats));
        tls_pair_free(shared_pair);
        htls_certificate_store_free(shared_store);
        htls_session_cache_free(shared_cache);
        htls_credentials_free(shared_credentials);
        CHECK(shared_stats.locks.load()==shared_stats.unlocks.load());
    }
    return true;
}

static bool multithread_context_lock_test(void)
{
    static const uint8_t message[]={'m','t','l','s'};
    MutexLockStats client_stats;
    MutexLockStats server_stats;
    TlsPairOptions options;
    options.client_lock=mutex_lock_callback;
    options.client_unlock=mutex_unlock_callback;
    options.client_lock_usr=&client_stats;
    options.server_lock=mutex_lock_callback;
    options.server_unlock=mutex_unlock_callback;
    options.server_lock_usr=&server_stats;
    TlsPair pair;
    CHECK(tls_pair_create(pair,options));
    std::atomic<bool> stop(false);
    std::atomic<long> worker_calls(0);
    std::vector<std::thread> workers;
    for(int t=0; t<2; t++)
    {
        workers.emplace_back([&,t]()
        {
            htls_context_t *context=(t==0)?pair.client:pair.server;
            while(!stop.load(std::memory_order_acquire))
            {
                (void)htls_get_version(context);
                (void)htls_get_error(context);
                (void)htls_is_nonblocking(context);
                (void)htls_get_server_name(context);
                (void)htls_is_session_reused(context);
                size_t length=0;
                (void)htls_read(context,NULL,1,&length);
                size_t written=0;
                (void)htls_write(context,NULL,1,&written);
                worker_calls.fetch_add(1,std::memory_order_relaxed);
            }
        });
    }
    bool connected=tls_pair_connect(pair);
    bool exchanged=false;
    if(connected)
    {
        uint8_t output[16];
        memset(output,0,sizeof(output));
        exchanged=tls_pair_exchange(pair,message,sizeof(message),output);
    }
    stop.store(true,std::memory_order_release);
    for(size_t i=0; i<workers.size(); i++)
    {
        workers[i].join();
    }
    CHECK(connected);
    CHECK(exchanged);
    CHECK(worker_calls.load()>0);
    CHECK(client_stats.locks.load()==client_stats.unlocks.load());
    CHECK(server_stats.locks.load()==server_stats.unlocks.load());
    CHECK(client_stats.locks.load()>0);
    CHECK(server_stats.locks.load()>0);
    tls_pair_free(pair);
    CHECK(client_stats.locks.load()==client_stats.unlocks.load());
    CHECK(server_stats.locks.load()==server_stats.unlocks.load());
    return true;
}

static bool multithread_dtls_quic_lock_test(void)
{
    static const uint8_t message[]={'m','t','d','q'};
    {
        MutexLockStats client_stats;
        MutexLockStats server_stats;
        DtlsPairOptions options;
        options.client_lock=mutex_lock_callback;
        options.client_unlock=mutex_unlock_callback;
        options.client_lock_usr=&client_stats;
        options.server_lock=mutex_lock_callback;
        options.server_unlock=mutex_unlock_callback;
        options.server_lock_usr=&server_stats;
        DtlsPair pair;
        CHECK(dtls_pair_create(pair,options));
        std::atomic<bool> stop(false);
        std::vector<std::thread> workers;
        for(int t=0; t<2; t++)
        {
            workers.emplace_back([&,t]()
            {
                htls_dtls_context_t *context=(t==0)?pair.client:pair.server;
                while(!stop.load(std::memory_order_acquire))
                {
                    (void)htls_dtls_get_version(context);
                    (void)htls_dtls_is_connected(context);
                    (void)htls_dtls_is_nonblocking(context);
                }
            });
        }
        bool connected=dtls_pair_connect(pair);
        bool exchanged=false;
        if(connected)
        {
            uint8_t output[16];
            memset(output,0,sizeof(output));
            exchanged=dtls_pair_exchange(pair,message,sizeof(message),output);
        }
        stop.store(true,std::memory_order_release);
        for(size_t i=0; i<workers.size(); i++)
        {
            workers[i].join();
        }
        CHECK(connected);
        CHECK(exchanged);
        CHECK(client_stats.locks.load()==client_stats.unlocks.load());
        CHECK(server_stats.locks.load()==server_stats.unlocks.load());
        CHECK(client_stats.locks.load()>0);
        CHECK(server_stats.locks.load()>0);
        dtls_pair_free(pair);
        CHECK(client_stats.locks.load()==client_stats.unlocks.load());
        CHECK(server_stats.locks.load()==server_stats.unlocks.load());
    }
    {
        MutexLockStats client_stats;
        MutexLockStats server_stats;
        QuicPairOptions options;
        options.client_lock=mutex_lock_callback;
        options.client_unlock=mutex_unlock_callback;
        options.client_lock_usr=&client_stats;
        options.server_lock=mutex_lock_callback;
        options.server_unlock=mutex_unlock_callback;
        options.server_lock_usr=&server_stats;
        QuicPair pair;
        CHECK(quic_pair_create(pair,options));
        std::atomic<bool> stop(false);
        std::vector<std::thread> workers;
        for(int t=0; t<2; t++)
        {
            workers.emplace_back([&,t]()
            {
                htls_quic_context_t *context=(t==0)?pair.client:pair.server;
                while(!stop.load(std::memory_order_acquire))
                {
                    (void)htls_quic_get_state(context);
                    (void)htls_quic_is_connected(context);
                    (void)htls_quic_is_nonblocking(context);
                    uint64_t send_limit=0;
                    uint64_t send_used=0;
                    uint64_t recv_limit=0;
                    uint64_t recv_used=0;
                    (void)htls_quic_get_flow_control(context,&send_limit,&send_used,&recv_limit,&recv_used);
                }
            });
        }
        bool connected=quic_pair_connect(pair);
        bool exchanged=false;
        if(connected)
        {
            uint8_t output[16];
            memset(output,0,sizeof(output));
            exchanged=quic_pair_exchange(pair,message,sizeof(message),output);
        }
        stop.store(true,std::memory_order_release);
        for(size_t i=0; i<workers.size(); i++)
        {
            workers[i].join();
        }
        CHECK(connected);
        CHECK(exchanged);
        CHECK(client_stats.locks.load()==client_stats.unlocks.load());
        CHECK(server_stats.locks.load()==server_stats.unlocks.load());
        CHECK(client_stats.locks.load()>0);
        CHECK(server_stats.locks.load()>0);
        quic_pair_free(pair);
        CHECK(client_stats.locks.load()==client_stats.unlocks.load());
        CHECK(server_stats.locks.load()==server_stats.unlocks.load());
    }
    return true;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    struct
    {
        const char *name;
        bool (*run)(void);
    } tests[]=
    {
        {"context lock callbacks",shared_context_lock_test},
        {"tls context lock callbacks",tls_context_lock_test},
        {"dtls context lock callbacks",dtls_context_lock_test},
        {"quic context lock callbacks",quic_context_lock_test},
        {"multithread tls lock callbacks",multithread_context_lock_test},
        {"multithread dtls quic lock callbacks",multithread_dtls_quic_lock_test},
    };
    bool ok=true;
    for(size_t i=0; i<sizeof(tests)/sizeof(tests[0]); i++)
    {
        bool result=tests[i].run();
        printf("htls_lock_test: %s = %s\r\n",tests[i].name,result?"ok":"failed");
        if(!result)
        {
            ok=false;
        }
    }
    return ok?0:1;
}
