#ifndef HTLS_TEST_NGTCP2_H
#define HTLS_TEST_NGTCP2_H
/*
 * Minimal libngtcp2 interop harness used by htls_test.
 * Only compiled when HTLS_HAVE_NGTCP2 is defined.
 */
#if defined(HTLS_HAVE_NGTCP2)

#include <ngtcp2/ngtcp2.h>
#include <ngtcp2/ngtcp2_crypto.h>
#include <ngtcp2/ngtcp2_crypto_ossl.h>

#include <openssl/ssl.h>
#include <openssl/err.h>
#include <openssl/rand.h>
#include <openssl/x509.h>

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <time.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include <string>
#include <vector>

namespace htls_test_ngtcp2
{

static inline uint64_t timestamp_ns(void)
{
    struct timespec tp;
    if(clock_gettime(CLOCK_MONOTONIC,&tp)!=0)
    {
        return 0;
    }
    return (uint64_t)tp.tv_sec*1000000000ULL+(uint64_t)tp.tv_nsec;
}

static inline void log_printf(void *user_data,const char *fmt,...)
{
    (void)user_data;
    va_list ap;
    va_start(ap,fmt);
    vfprintf(stderr,fmt,ap);
    va_end(ap);
    fprintf(stderr,"\n");
}

struct Endpoint
{
    bool server=false;
    int fd=-1;
    struct sockaddr_storage local_addr;
    socklen_t local_addrlen=0;
    struct sockaddr_storage remote_addr;
    socklen_t remote_addrlen=0;
    SSL_CTX *ssl_ctx=NULL;
    SSL *ssl=NULL;
    ngtcp2_conn *conn=NULL;
    ngtcp2_crypto_ossl_ctx *ossl_ctx=NULL;
    ngtcp2_crypto_conn_ref conn_ref;
    bool handshake_done=false;
    bool can_open_stream=false;
    bool connected=false;
    int64_t stream_id=-1;
    bool stream_fin=false;
    std::vector<uint8_t> send_buf;
    size_t send_offset=0;
    std::vector<uint8_t> recv_buf;
    std::string alpn;
    std::string error;
    ngtcp2_ccerr last_error;
    uint64_t started_ns=0;
};

static inline Endpoint *endpoint_from_ref(ngtcp2_crypto_conn_ref *ref)
{
    return (Endpoint *)ref->user_data;
}

static ngtcp2_conn *get_conn(ngtcp2_crypto_conn_ref *ref)
{
    Endpoint *endpoint=endpoint_from_ref(ref);
    return endpoint!=NULL?endpoint->conn:NULL;
}

static void rand_cb(uint8_t *dest,size_t destlen,const ngtcp2_rand_ctx *rand_ctx)
{
    (void)rand_ctx;
    if(RAND_bytes(dest,(int)destlen)!=1)
    {
        memset(dest,0,destlen);
    }
}

static int get_new_connection_id_cb(ngtcp2_conn *conn,ngtcp2_cid *cid,uint8_t *token,size_t cidlen,void *user_data)
{
    (void)conn;
    (void)user_data;
    if((RAND_bytes(cid->data,(int)cidlen)!=1)
            || (RAND_bytes(token,NGTCP2_STATELESS_RESET_TOKENLEN)!=1))
    {
        return NGTCP2_ERR_CALLBACK_FAILURE;
    }
    cid->datalen=cidlen;
    return 0;
}

static int handshake_completed_cb(ngtcp2_conn *conn,void *user_data)
{
    (void)conn;
    Endpoint *endpoint=(Endpoint *)user_data;
    endpoint->handshake_done=true;
    return 0;
}

static int extend_max_local_streams_bidi_cb(ngtcp2_conn *conn,uint64_t max_streams,void *user_data)
{
    (void)conn;
    (void)max_streams;
    Endpoint *endpoint=(Endpoint *)user_data;
    endpoint->can_open_stream=true;
    return 0;
}

static int recv_stream_data_cb(ngtcp2_conn *conn,uint32_t flags,int64_t stream_id,uint64_t offset,const uint8_t *data,size_t datalen,void *user_data,void *stream_user_data)
{
    (void)conn;
    (void)stream_id;
    (void)offset;
    (void)stream_user_data;
    Endpoint *endpoint=(Endpoint *)user_data;
    if(datalen>0)
    {
        endpoint->recv_buf.insert(endpoint->recv_buf.end(),data,data+datalen);
    }
    if((flags&NGTCP2_STREAM_DATA_FLAG_FIN)!=0)
    {
        endpoint->stream_fin=true;
    }
    return 0;
}

static ngtcp2_callbacks make_callbacks(void)
{
    ngtcp2_callbacks callbacks;
    memset(&callbacks,0,sizeof(callbacks));
    callbacks.client_initial=ngtcp2_crypto_client_initial_cb;
    callbacks.recv_client_initial=ngtcp2_crypto_recv_client_initial_cb;
    callbacks.recv_crypto_data=ngtcp2_crypto_recv_crypto_data_cb;
    callbacks.handshake_completed=handshake_completed_cb;
    callbacks.encrypt=ngtcp2_crypto_encrypt_cb;
    callbacks.decrypt=ngtcp2_crypto_decrypt_cb;
    callbacks.hp_mask=ngtcp2_crypto_hp_mask_cb;
    callbacks.recv_retry=ngtcp2_crypto_recv_retry_cb;
    callbacks.recv_stream_data=recv_stream_data_cb;
    callbacks.extend_max_local_streams_bidi=extend_max_local_streams_bidi_cb;
    callbacks.rand=rand_cb;
    callbacks.get_new_connection_id=get_new_connection_id_cb;
    callbacks.update_key=ngtcp2_crypto_update_key_cb;
    callbacks.delete_crypto_aead_ctx=ngtcp2_crypto_delete_crypto_aead_ctx_cb;
    callbacks.delete_crypto_cipher_ctx=ngtcp2_crypto_delete_crypto_cipher_ctx_cb;
    callbacks.get_path_challenge_data=ngtcp2_crypto_get_path_challenge_data_cb;
    callbacks.version_negotiation=ngtcp2_crypto_version_negotiation_cb;
    return callbacks;
}

static bool fill_addresses(Endpoint *endpoint)
{
    endpoint->local_addrlen=sizeof(endpoint->local_addr);
    endpoint->remote_addrlen=sizeof(endpoint->remote_addr);
    if((getsockname(endpoint->fd,(struct sockaddr *)&endpoint->local_addr,&endpoint->local_addrlen)!=0)
            || (getpeername(endpoint->fd,(struct sockaddr *)&endpoint->remote_addr,&endpoint->remote_addrlen)!=0))
    {
        endpoint->error="getsockname/getpeername failed";
        return false;
    }
    return true;
}

static bool ssl_common_init(Endpoint *endpoint,bool server,const char *alpn,X509 *certificate,EVP_PKEY *private_key)
{
    endpoint->server=server;
    endpoint->conn_ref.get_conn=get_conn;
    endpoint->conn_ref.user_data=endpoint;
    endpoint->ssl_ctx=SSL_CTX_new(server?TLS_server_method():TLS_client_method());
    if(endpoint->ssl_ctx==NULL)
    {
        endpoint->error="SSL_CTX_new failed";
        return false;
    }
    SSL_CTX_set_min_proto_version(endpoint->ssl_ctx,TLS1_3_VERSION);
    SSL_CTX_set_max_proto_version(endpoint->ssl_ctx,TLS1_3_VERSION);
    SSL_CTX_set_verify(endpoint->ssl_ctx,SSL_VERIFY_NONE,NULL);
    if(server && ((certificate==NULL) || (private_key==NULL)
            || (SSL_CTX_use_certificate(endpoint->ssl_ctx,certificate)!=1)
            || (SSL_CTX_use_PrivateKey(endpoint->ssl_ctx,private_key)!=1)))
    {
        endpoint->error="server certificate/key load failed";
        return false;
    }
    endpoint->ssl=SSL_new(endpoint->ssl_ctx);
    if(endpoint->ssl==NULL)
    {
        endpoint->error="SSL_new failed";
        return false;
    }
    SSL_set_app_data(endpoint->ssl,&endpoint->conn_ref);
    if(server)
    {
        SSL_set_accept_state(endpoint->ssl);
        if(ngtcp2_crypto_ossl_configure_server_session(endpoint->ssl)!=0)
        {
            endpoint->error="ngtcp2_crypto_ossl_configure_server_session failed";
            return false;
        }
    }
    else
    {
        SSL_set_connect_state(endpoint->ssl);
        if(ngtcp2_crypto_ossl_configure_client_session(endpoint->ssl)!=0)
        {
            endpoint->error="ngtcp2_crypto_ossl_configure_client_session failed";
            return false;
        }
        if(alpn!=NULL)
        {
            unsigned char proto[256];
            size_t len=strlen(alpn);
            if(len<=255)
            {
                proto[0]=(unsigned char)len;
                memcpy(proto+1,alpn,len);
                SSL_set_alpn_protos(endpoint->ssl,proto,(unsigned int)(len+1));
                SSL_set_tlsext_host_name(endpoint->ssl,"localhost");
            }
        }
    }
    if(ngtcp2_crypto_ossl_ctx_new(&endpoint->ossl_ctx,endpoint->ssl)!=0)
    {
        endpoint->error="ngtcp2_crypto_ossl_ctx_new failed";
        return false;
    }
    endpoint->started_ns=timestamp_ns();
    return true;
}

static bool client_init(Endpoint *endpoint,int fd,const char *alpn)
{
    *endpoint=Endpoint();
    endpoint->fd=fd;
    ngtcp2_ccerr_default(&endpoint->last_error);
    if(!fill_addresses(endpoint)) return false;
    if(ngtcp2_crypto_ossl_init()!=0)
    {
        endpoint->error="ngtcp2_crypto_ossl_init failed";
        return false;
    }
    if(!ssl_common_init(endpoint,false,alpn,NULL,NULL)) return false;

    ngtcp2_cid dcid,scid;
    dcid.datalen=NGTCP2_MIN_INITIAL_DCIDLEN;
    scid.datalen=8;
    if((RAND_bytes(dcid.data,(int)dcid.datalen)!=1) || (RAND_bytes(scid.data,(int)scid.datalen)!=1))
    {
        endpoint->error="RAND_bytes failed";
        return false;
    }
    ngtcp2_path path;
    memset(&path,0,sizeof(path));
    path.local.addr=(struct sockaddr *)&endpoint->local_addr;
    path.local.addrlen=endpoint->local_addrlen;
    path.remote.addr=(struct sockaddr *)&endpoint->remote_addr;
    path.remote.addrlen=endpoint->remote_addrlen;

    ngtcp2_settings settings;
    ngtcp2_settings_default(&settings);
    settings.initial_ts=timestamp_ns();
    if(getenv("HTLS_NGTCP2_DEBUG")!=NULL)
    {
        settings.log_printf=log_printf;
    }
    ngtcp2_transport_params params;
    ngtcp2_transport_params_default(&params);
    params.initial_max_streams_bidi=4;
    params.initial_max_streams_uni=4;
    params.initial_max_stream_data_bidi_local=64*1024;
    params.initial_max_stream_data_bidi_remote=64*1024;
    params.initial_max_stream_data_uni=64*1024;
    params.initial_max_data=1024*1024;
    ngtcp2_callbacks callbacks=make_callbacks();
    int rv=ngtcp2_conn_client_new(&endpoint->conn,&dcid,&scid,&path,NGTCP2_PROTO_VER_V1,&callbacks,&settings,&params,NULL,endpoint);
    if(rv!=0)
    {
        endpoint->error=std::string("ngtcp2_conn_client_new: ")+ngtcp2_strerror(rv);
        return false;
    }
    ngtcp2_conn_set_tls_native_handle(endpoint->conn,endpoint->ossl_ctx);
    return true;
}

static bool server_init(Endpoint *endpoint,int fd,const char *alpn,X509 *certificate,EVP_PKEY *private_key)
{
    *endpoint=Endpoint();
    endpoint->fd=fd;
    ngtcp2_ccerr_default(&endpoint->last_error);
    if(!fill_addresses(endpoint)) return false;
    if(ngtcp2_crypto_ossl_init()!=0)
    {
        endpoint->error="ngtcp2_crypto_ossl_init failed";
        return false;
    }
    if(!ssl_common_init(endpoint,true,alpn,certificate,private_key)) return false;
    if(alpn!=NULL)
    {
        static char alpn_copy[256];
        snprintf(alpn_copy,sizeof(alpn_copy),"%s",alpn);
        SSL_CTX_set_alpn_select_cb(endpoint->ssl_ctx,
            [](SSL *ssl,const unsigned char **out,unsigned char *outlen,const unsigned char *in,unsigned int inlen,void *arg)->int
            {
                (void)ssl;
                const char *want=(const char *)arg;
                size_t want_len=strlen(want);
                for(unsigned int i=0; i<inlen; )
                {
                    unsigned int len=in[i];
                    if((i+1+len)>inlen) break;
                    if((len==want_len) && (memcmp(in+i+1,want,len)==0))
                    {
                        *out=in+i+1;
                        *outlen=(unsigned char)len;
                        return SSL_TLSEXT_ERR_OK;
                    }
                    i+=1+len;
                }
                return SSL_TLSEXT_ERR_NOACK;
            },alpn_copy);
    }
    return true;
}

static void read_available(Endpoint *endpoint)
{
    uint8_t buf[65536];
    for(;;)
    {
        ssize_t nread=recv(endpoint->fd,buf,sizeof(buf),MSG_DONTWAIT);
        if(nread<0)
        {
            if((errno==EAGAIN) || (errno==EWOULDBLOCK) || (errno==EINTR))
            {
                break;
            }
            endpoint->error=std::string("recv: ")+strerror(errno);
            break;
        }
        if(nread==0)
        {
            break;
        }
        if(endpoint->conn==NULL)
        {
            if(!endpoint->server)
            {
                continue;
            }
            ngtcp2_pkt_hd hd;
            int accept_rv=ngtcp2_accept(&hd,buf,(size_t)nread);
            if(accept_rv!=0)
            {
                continue;
            }
            ngtcp2_cid dcid=hd.scid;
            ngtcp2_cid scid;
            scid.datalen=8;
            if(RAND_bytes(scid.data,(int)scid.datalen)!=1)
            {
                endpoint->error="RAND_bytes failed";
                return;
            }
            ngtcp2_path path;
            memset(&path,0,sizeof(path));
            path.local.addr=(struct sockaddr *)&endpoint->local_addr;
            path.local.addrlen=endpoint->local_addrlen;
            path.remote.addr=(struct sockaddr *)&endpoint->remote_addr;
            path.remote.addrlen=endpoint->remote_addrlen;
            ngtcp2_settings settings;
            ngtcp2_settings_default(&settings);
            settings.initial_ts=timestamp_ns();
            if(getenv("HTLS_NGTCP2_DEBUG")!=NULL)
            {
                settings.log_printf=log_printf;
            }
            ngtcp2_transport_params params;
            ngtcp2_transport_params_default(&params);
            params.initial_max_streams_bidi=4;
            params.initial_max_streams_uni=4;
            params.initial_max_stream_data_bidi_local=64*1024;
            params.initial_max_stream_data_bidi_remote=64*1024;
            params.initial_max_stream_data_uni=64*1024;
            params.initial_max_data=1024*1024;
            params.original_dcid=hd.dcid;
            params.original_dcid_present=1;
            ngtcp2_callbacks callbacks=make_callbacks();
            int rv=ngtcp2_conn_server_new(&endpoint->conn,&dcid,&scid,&path,hd.version,&callbacks,&settings,&params,NULL,endpoint);
            if(rv!=0)
            {
                endpoint->error=std::string("ngtcp2_conn_server_new: ")+ngtcp2_strerror(rv);
                return;
            }
            ngtcp2_conn_set_tls_native_handle(endpoint->conn,endpoint->ossl_ctx);
        }
        ngtcp2_path path;
        memset(&path,0,sizeof(path));
        path.local.addr=(struct sockaddr *)&endpoint->local_addr;
        path.local.addrlen=endpoint->local_addrlen;
        path.remote.addr=(struct sockaddr *)&endpoint->remote_addr;
        path.remote.addrlen=endpoint->remote_addrlen;
        ngtcp2_pkt_info pi;
        memset(&pi,0,sizeof(pi));
        int rv=ngtcp2_conn_read_pkt(endpoint->conn,&path,&pi,buf,(size_t)nread,timestamp_ns());
        if(rv!=0)
        {
            unsigned long ossl_err=ERR_peek_error();
            char ossl_buf[256]={0};
            if(ossl_err!=0) ERR_error_string_n(ossl_err,ossl_buf,sizeof(ossl_buf));
            endpoint->error=std::string("ngtcp2_conn_read_pkt: ")+ngtcp2_strerror(rv)+" tls_alert="+std::to_string(ngtcp2_conn_get_tls_alert(endpoint->conn))+" ossl="+ossl_buf;
            if(ossl_err!=0) ERR_clear_error();
            return;
        }
    }
}

static bool write_available(Endpoint *endpoint)
{
    if(endpoint->conn==NULL) return true;
    for(;;)
    {
        uint8_t buf[1452];
        ngtcp2_path_storage ps;
        ngtcp2_path_storage_zero(&ps);
        ngtcp2_pkt_info pi;
        memset(&pi,0,sizeof(pi));
        ngtcp2_vec datav;
        ngtcp2_ssize wdatalen=0;
        int64_t stream_id=-1;
        uint32_t flags=NGTCP2_WRITE_STREAM_FLAG_MORE;
        size_t datavcnt=0;
        if((endpoint->send_offset<endpoint->send_buf.size()) && (endpoint->stream_id>=0))
        {
            datav.base=endpoint->send_buf.data()+endpoint->send_offset;
            datav.len=endpoint->send_buf.size()-endpoint->send_offset;
            datavcnt=1;
            stream_id=endpoint->stream_id;
            if(endpoint->send_offset+datav.len==endpoint->send_buf.size())
            {
                flags|=NGTCP2_WRITE_STREAM_FLAG_FIN;
            }
        }
        ngtcp2_ssize nwrite=ngtcp2_conn_writev_stream(endpoint->conn,&ps.path,&pi,buf,sizeof(buf),&wdatalen,flags,stream_id,datavcnt?&datav:NULL,datavcnt,timestamp_ns());
        if(nwrite<0)
        {
            if(nwrite==NGTCP2_ERR_WRITE_MORE)
            {
                if(wdatalen>0) endpoint->send_offset+=(size_t)wdatalen;
                continue;
            }
            unsigned long ossl_err=ERR_peek_error();
            char ossl_buf[256]={0};
            if(ossl_err!=0) ERR_error_string_n(ossl_err,ossl_buf,sizeof(ossl_buf));
            endpoint->error=std::string("ngtcp2_conn_writev_stream: ")+ngtcp2_strerror((int)nwrite)+" tls_alert="+std::to_string(ngtcp2_conn_get_tls_alert(endpoint->conn))+" ossl="+ossl_buf;
            if(ossl_err!=0) ERR_clear_error();
            if(getenv("HTLS_NGTCP2_DEBUG")!=NULL) fprintf(stderr,"ngtcp2 write error: %s\n",endpoint->error.c_str());
            return false;
        }
        if(nwrite==0)
        {
            return true;
        }
        if(wdatalen>0)
        {
            endpoint->send_offset+=(size_t)wdatalen;
        }
        ssize_t nsend=send(endpoint->fd,buf,(size_t)nwrite,0);
        if(nsend!=(ssize_t)nwrite)
        {
            endpoint->error=std::string("send: ")+strerror(errno);
            return false;
        }
    }
}

static void handle_expiry(Endpoint *endpoint)
{
    if(endpoint->conn==NULL) return;
    uint64_t now=timestamp_ns();
    uint64_t expiry=ngtcp2_conn_get_expiry(endpoint->conn);
    if((expiry!=UINT64_MAX) && (now>=expiry))
    {
        int rv=ngtcp2_conn_handle_expiry(endpoint->conn,now);
        if(rv!=0)
        {
            endpoint->error=std::string("ngtcp2_conn_handle_expiry: ")+ngtcp2_strerror(rv);
        }
    }
}

static bool alpn_selected(Endpoint *endpoint,std::string *alpn)
{
    if((endpoint==NULL) || (endpoint->ssl==NULL)) return false;
    const unsigned char *proto=NULL;
    unsigned int proto_len=0;
    SSL_get0_alpn_selected(endpoint->ssl,&proto,&proto_len);
    if((proto==NULL) || (proto_len==0)) return false;
    alpn->assign((const char *)proto,proto_len);
    return true;
}

static bool initiate_key_update(Endpoint *endpoint)
{
    if((endpoint==NULL) || (endpoint->conn==NULL))
    {
        return false;
    }
    return ngtcp2_conn_initiate_key_update(endpoint->conn,timestamp_ns())==0;
}

static bool remote_transport_parameters(Endpoint *endpoint,ngtcp2_transport_params *params)
{
    if((endpoint==NULL) || (endpoint->conn==NULL) || (params==NULL)) return false;
    const ngtcp2_transport_params *remote=ngtcp2_conn_get_remote_transport_params(endpoint->conn);
    if(remote==NULL) return false;
    *params=*remote;
    return true;
}

static bool open_bidi_stream(Endpoint *endpoint,int64_t *stream_id)
{
    if((endpoint==NULL) || (endpoint->conn==NULL)) return false;
    int64_t id=-1;
    int rv=ngtcp2_conn_open_bidi_stream(endpoint->conn,&id,NULL);
    if(rv!=0)
    {
        endpoint->error=std::string("ngtcp2_conn_open_bidi_stream: ")+ngtcp2_strerror(rv);
        return false;
    }
    endpoint->stream_id=id;
    if(stream_id!=NULL) *stream_id=id;
    return true;
}

static void close_endpoint(Endpoint *endpoint)
{
    if(endpoint==NULL) return;
    if(endpoint->conn!=NULL)
    {
        ngtcp2_conn_del(endpoint->conn);
        endpoint->conn=NULL;
    }
    if(endpoint->ssl!=NULL)
    {
        SSL_set_app_data(endpoint->ssl,NULL);
        SSL_free(endpoint->ssl);
        endpoint->ssl=NULL;
    }
    if(endpoint->ossl_ctx!=NULL)
    {
        ngtcp2_crypto_ossl_ctx_del(endpoint->ossl_ctx);
        endpoint->ossl_ctx=NULL;
    }
    if(endpoint->ssl_ctx!=NULL)
    {
        SSL_CTX_free(endpoint->ssl_ctx);
        endpoint->ssl_ctx=NULL;
    }
}

} // namespace htls_test_ngtcp2

#endif // HTLS_HAVE_NGTCP2
#endif // HTLS_TEST_NGTCP2_H
