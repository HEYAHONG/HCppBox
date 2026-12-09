#include "htls_test_wolfssl.h"

#define USE_CERT_BUFFERS_2048
#include <wolfssl/options.h>
#include <wolfssl/ssl.h>
#include <wolfssl/wolfcrypt/ecc.h>
#include <wolfssl/certs_test.h>

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <sys/socket.h>
#include <unistd.h>

struct htls_wolfssl_dtls13
{
    WOLFSSL_CTX *ctx;
    WOLFSSL *ssl;
    int fd;
    int server;
    char error[256];
    char alpn[64];
};

const uint8_t *htls_wolfssl_test_cert_der(size_t *length)
{
    if(length!=NULL)
    {
        *length=sizeof_server_cert_der_2048;
    }
    return server_cert_der_2048;
}

static void set_error(htls_wolfssl_dtls13_t *context,const char *prefix,int error)
{
    if(context==NULL)
    {
        return;
    }
    if(error!=0)
    {
        snprintf(context->error,sizeof(context->error),"%s (error=%d)",prefix,error);
    }
    else
    {
        snprintf(context->error,sizeof(context->error),"%s",prefix);
    }
}

static int htls_wolfssl_initialized=0;

htls_wolfssl_dtls13_t *htls_wolfssl_dtls13_new(int fd,int server,const uint8_t *ca_der,size_t ca_length,const char *server_name)
{
    if(!htls_wolfssl_initialized)
    {
        if(wolfSSL_Init()!=WOLFSSL_SUCCESS)
        {
            return NULL;
        }
        htls_wolfssl_initialized=1;
    }
    htls_wolfssl_dtls13_t *context=(htls_wolfssl_dtls13_t *)malloc(sizeof(*context));
    if(context==NULL)
    {
        return NULL;
    }
    memset(context,0,sizeof(*context));
    context->fd=fd;
    context->server=server;
    const WOLFSSL_METHOD *method=server?wolfDTLSv1_3_server_method():wolfDTLSv1_3_client_method();
    context->ctx=wolfSSL_CTX_new((WOLFSSL_METHOD *)method);
    if(context->ctx==NULL)
    {
        set_error(context,"wolfSSL_CTX_new failed",0);
        free(context);
        return NULL;
    }
    wolfSSL_CTX_SetMinVersion(context->ctx,WOLFSSL_DTLSV1_3);
    if(wolfSSL_CTX_set_cipher_list(context->ctx,"TLS13-AES128-GCM-SHA256")!=WOLFSSL_SUCCESS)
    {
        (void)wolfSSL_CTX_set_cipher_list(context->ctx,"TLS_AES_128_GCM_SHA256");
    }
    (void)wolfSSL_CTX_set1_groups_list(context->ctx,"P-256");
    if(server)
    {
        if((wolfSSL_CTX_use_certificate_buffer(context->ctx,server_cert_der_2048,sizeof_server_cert_der_2048,WOLFSSL_FILETYPE_ASN1)!=WOLFSSL_SUCCESS)
                || (wolfSSL_CTX_use_PrivateKey_buffer(context->ctx,server_key_der_2048,sizeof_server_key_der_2048,WOLFSSL_FILETYPE_ASN1)!=WOLFSSL_SUCCESS))
        {
            set_error(context,"wolfSSL server certificate/key load failed",0);
            wolfSSL_CTX_free(context->ctx);
            free(context);
            return NULL;
        }
    }
    else
    {
        if(ca_der!=NULL)
        {
            if(wolfSSL_CTX_load_verify_buffer(context->ctx,ca_der,(long)ca_length,WOLFSSL_FILETYPE_ASN1)!=WOLFSSL_SUCCESS)
            {
                set_error(context,"wolfSSL client trust anchor load failed",0);
                wolfSSL_CTX_free(context->ctx);
                free(context);
                return NULL;
            }
            wolfSSL_CTX_set_verify(context->ctx,WOLFSSL_VERIFY_PEER,NULL);
        }
    }
    context->ssl=wolfSSL_new(context->ctx);
    if(context->ssl==NULL)
    {
        set_error(context,"wolfSSL_new failed",0);
        wolfSSL_CTX_free(context->ctx);
        free(context);
        return NULL;
    }
    wolfSSL_set_fd(context->ssl,fd);
    wolfSSL_dtls_set_using_nonblock(context->ssl,1);
    if((!server) && (server_name!=NULL))
    {
        wolfSSL_UseSNI(context->ssl,WOLFSSL_SNI_HOST_NAME,server_name,(unsigned short)strlen(server_name));
    }
    return context;
}

int htls_wolfssl_dtls13_step(htls_wolfssl_dtls13_t *context,int *connected)
{
    if((context==NULL) || (context->ssl==NULL))
    {
        return -1;
    }
    if(connected!=NULL)
    {
        *connected=0;
    }
    int result=context->server?wolfSSL_accept(context->ssl):wolfSSL_connect(context->ssl);
    if(result==WOLFSSL_SUCCESS)
    {
        if(connected!=NULL)
        {
            *connected=1;
        }
        return 0;
    }
    int error=wolfSSL_get_error(context->ssl,result);
    if((error==WOLFSSL_ERROR_WANT_READ) || (error==WOLFSSL_ERROR_WANT_WRITE))
    {
        return 1;
    }
    set_error(context,"wolfSSL handshake failed",error);
    return -1;
}

int htls_wolfssl_dtls13_write(htls_wolfssl_dtls13_t *context,const uint8_t *data,size_t length,size_t *written)
{
    if((context==NULL) || (context->ssl==NULL) || (written==NULL))
    {
        return -1;
    }
    *written=0;
    int result=wolfSSL_write(context->ssl,data,(int)length);
    if(result>0)
    {
        *written=(size_t)result;
        return 0;
    }
    int error=wolfSSL_get_error(context->ssl,result);
    if((error==WOLFSSL_ERROR_WANT_READ) || (error==WOLFSSL_ERROR_WANT_WRITE))
    {
        return 1;
    }
    set_error(context,"wolfSSL_write failed",error);
    return -1;
}

int htls_wolfssl_dtls13_read(htls_wolfssl_dtls13_t *context,uint8_t *data,size_t length,size_t *read_length)
{
    if((context==NULL) || (context->ssl==NULL) || (read_length==NULL))
    {
        return -1;
    }
    *read_length=0;
    int result=wolfSSL_read(context->ssl,data,(int)length);
    if(result>0)
    {
        *read_length=(size_t)result;
        return 0;
    }
    int error=wolfSSL_get_error(context->ssl,result);
    if((error==WOLFSSL_ERROR_WANT_READ) || (error==WOLFSSL_ERROR_WANT_WRITE))
    {
        return 1;
    }
    set_error(context,"wolfSSL_read failed",error);
    return -1;
}

const char *htls_wolfssl_dtls13_error(htls_wolfssl_dtls13_t *context)
{
    return (context!=NULL)?context->error:"context is null";
}

void htls_wolfssl_dtls13_free(htls_wolfssl_dtls13_t *context)
{
    if(context==NULL)
    {
        return;
    }
    if(context->ssl!=NULL)
    {
        wolfSSL_free(context->ssl);
    }
    if(context->ctx!=NULL)
    {
        wolfSSL_CTX_free(context->ctx);
    }
    free(context);
    /*
     * wolfSSL 的 ECC 定点缓存为线程局部，需在创建它的线程内释放，
     * 否则内存检查会把该缓存报告为泄漏。
     */
    wc_ecc_fp_free();
}

void htls_wolfssl_dtls13_deinit(void)
{
    if(htls_wolfssl_initialized)
    {
        wolfSSL_Cleanup();
        htls_wolfssl_initialized=0;
    }
}
