/*
 * hbox 单元测试
 * htls与OpenSSL的TLS 1.2互操作测试(套接字)。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#include <chrono>
#include <thread>
#include <vector>
#include <atomic>
#include <mutex>
#include <functional>
#include <string>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef SOCKET htls_test_socket_t;
typedef int htls_test_socklen_t;
#define HTLS_TEST_INVALID_SOCKET INVALID_SOCKET
#else
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <signal.h>
typedef int htls_test_socket_t;
typedef socklen_t htls_test_socklen_t;
#define HTLS_TEST_INVALID_SOCKET (-1)
#endif

#include <openssl/ssl.h>
#include <openssl/evp.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>
#include <openssl/core_names.h>
#include <openssl/bn.h>
#include <openssl/rsa.h>
#include <openssl/err.h>
#include <openssl/pem.h>

#include "hbox.h"

static bool htls_test_socket_init(void)
{
#if defined(_WIN32)
    WSADATA data;
    return WSAStartup(MAKEWORD(2,2),&data)==0;
#else
    return true;
#endif
}

static void htls_test_socket_deinit(void)
{
#if defined(_WIN32)
    WSACleanup();
#endif
}

static bool htls_test_socket_is_would_block(void)
{
#if defined(_WIN32)
    int error=WSAGetLastError();
    return (error==WSAEWOULDBLOCK) || (error==WSAEINPROGRESS);
#else
    return (errno==EAGAIN) || (errno==EWOULDBLOCK) || (errno==EINPROGRESS);
#endif
}

static void htls_test_socket_close(htls_test_socket_t fd)
{
    if(fd==HTLS_TEST_INVALID_SOCKET)
    {
        return;
    }
#if defined(_WIN32)
    closesocket(fd);
#else
    close(fd);
#endif
}

static void htls_test_socket_shutdown_both(htls_test_socket_t fd)
{
    if(fd==HTLS_TEST_INVALID_SOCKET)
    {
        return;
    }
#if defined(_WIN32)
    shutdown(fd,SD_BOTH);
#else
    shutdown(fd,SHUT_RDWR);
#endif
}

static bool htls_test_socket_pair(htls_test_socket_t sockets[2])
{
    sockets[0]=HTLS_TEST_INVALID_SOCKET;
    sockets[1]=HTLS_TEST_INVALID_SOCKET;
#if defined(_WIN32)
    htls_test_socket_t listener=INVALID_SOCKET;
    htls_test_socket_t client=INVALID_SOCKET;
    htls_test_socket_t server=INVALID_SOCKET;
    struct sockaddr_in address;
    memset(&address,0,sizeof(address));
    address.sin_family=AF_INET;
    address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    address.sin_port=0;
    listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(listener==INVALID_SOCKET)
    {
        return false;
    }
    if(bind(listener,(const struct sockaddr *)&address,sizeof(address))!=0)
    {
        closesocket(listener);
        return false;
    }
    if(listen(listener,1)!=0)
    {
        closesocket(listener);
        return false;
    }
    htls_test_socklen_t address_length=sizeof(address);
    if(getsockname(listener,(struct sockaddr *)&address,&address_length)!=0)
    {
        closesocket(listener);
        return false;
    }
    client=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(client==INVALID_SOCKET)
    {
        closesocket(listener);
        return false;
    }
    if(connect(client,(const struct sockaddr *)&address,sizeof(address))!=0)
    {
        closesocket(client);
        closesocket(listener);
        return false;
    }
    server=accept(listener,NULL,NULL);
    closesocket(listener);
    if(server==INVALID_SOCKET)
    {
        closesocket(client);
        return false;
    }
    sockets[0]=client;
    sockets[1]=server;
    return true;
#else
    int pair[2]= {-1,-1};
    if(socketpair(AF_UNIX,SOCK_STREAM,0,pair)!=0)
    {
        return false;
    }
    sockets[0]=pair[0];
    sockets[1]=pair[1];
    return true;
#endif
}

static void htls_test_set_nonblocking(htls_test_socket_t fd)
{
#if defined(_WIN32)
    u_long mode=1;
    ioctlsocket(fd,FIONBIO,&mode);
#else
    int flags=fcntl(fd,F_GETFL,0);
    if(flags>=0)
    {
        fcntl(fd,F_SETFL,flags|O_NONBLOCK);
    }
#endif
}

static int htls_test_socket_send(htls_test_socket_t fd,const uint8_t *buffer,size_t length)
{
#if defined(_WIN32)
    return send(fd,(const char *)buffer,(int)length,0);
#else
    return (int)send(fd,buffer,length,MSG_NOSIGNAL);
#endif
}

static bool htls_test_ssl_set_fd(SSL *ssl,htls_test_socket_t fd)
{
    return SSL_set_fd(ssl,(int)fd)==1;
}

typedef struct
{
    std::vector<uint8_t> certificate;
    std::vector<uint8_t> private_key;
    EVP_PKEY *private_key_obj;
    X509 *x509;
    htls_ec_curve_t curve;
}   htls_test_ec_certificate_t;

typedef struct
{
    std::vector<uint8_t> certificate;
    std::vector<uint8_t> rsa_n;
    std::vector<uint8_t> rsa_e;
    std::vector<uint8_t> rsa_d;
    std::vector<uint8_t> rsa_p;
    std::vector<uint8_t> rsa_q;
    std::vector<uint8_t> rsa_dp;
    std::vector<uint8_t> rsa_dq;
    std::vector<uint8_t> rsa_qinv;
    EVP_PKEY *private_key;
    X509 *x509;

    std::vector<uint8_t> ec_certificate;
    std::vector<uint8_t> ec_private_key;
    EVP_PKEY *ec_private_key_obj;
    X509 *ec_x509;

    std::vector<uint8_t> chain_leaf_certificate;
    std::vector<uint8_t> chain_intermediate_certificate;
    std::vector<uint8_t> chain_root_certificate;

    std::vector<uint8_t> ed25519_certificate;
    std::vector<uint8_t> ed25519_private_key;
    EVP_PKEY *ed25519_private_key_obj;
    X509 *ed25519_x509;

    std::vector<uint8_t> ed448_certificate;
    std::vector<uint8_t> ed448_private_key;
    EVP_PKEY *ed448_private_key_obj;
    X509 *ed448_x509;

    std::vector<uint8_t> pss_certificate;
    std::vector<uint8_t> pss_n;
    std::vector<uint8_t> pss_e;
    std::vector<uint8_t> pss_d;
    EVP_PKEY *pss_private_key_obj;
    X509 *pss_x509;

    std::vector<uint8_t> pss_sha384_certificate;
    std::vector<uint8_t> pss_sha384_n;
    std::vector<uint8_t> pss_sha384_e;
    std::vector<uint8_t> pss_sha384_d;
    EVP_PKEY *pss_sha384_private_key_obj;
    X509 *pss_sha384_x509;

    htls_test_ec_certificate_t extra_ec[4];
}   htls_test_certificate_t;

#define HTLS_TEST_SET_RSA_CRT(cfg,cert) \
    do { \
        (cfg).rsa_p=(cert).rsa_p.data(); \
        (cfg).rsa_p_length=(cert).rsa_p.size(); \
        (cfg).rsa_q=(cert).rsa_q.data(); \
        (cfg).rsa_q_length=(cert).rsa_q.size(); \
        (cfg).rsa_dp=(cert).rsa_dp.data(); \
        (cfg).rsa_dp_length=(cert).rsa_dp.size(); \
        (cfg).rsa_dq=(cert).rsa_dq.data(); \
        (cfg).rsa_dq_length=(cert).rsa_dq.size(); \
        (cfg).rsa_qinv=(cert).rsa_qinv.data(); \
        (cfg).rsa_qinv_length=(cert).rsa_qinv.size(); \
    } while(0)

static std::vector<uint8_t> htls_test_bn_to_vector(const BIGNUM *value)
{
    std::vector<uint8_t> result;
    if(value==NULL)
    {
        return result;
    }
    int length=BN_num_bytes(value);
    if(length<=0)
    {
        return result;
    }
    result.resize((size_t)length);
    BN_bn2bin(value,result.data());
    return result;
}

static bool htls_test_certificate_generate(htls_test_certificate_t *certificate)
{
    EVP_PKEY_CTX *key_context=EVP_PKEY_CTX_new_id(EVP_PKEY_RSA,NULL);
    if(key_context==NULL)
    {
        return false;
    }
    EVP_PKEY *private_key=NULL;
    bool ok=(EVP_PKEY_keygen_init(key_context)>0)
            && (EVP_PKEY_CTX_set_rsa_keygen_bits(key_context,2048)>0)
            && (EVP_PKEY_keygen(key_context,&private_key)>0);
    EVP_PKEY_CTX_free(key_context);
    if(!ok)
    {
        return false;
    }

    X509 *x509=X509_new();
    if(x509==NULL)
    {
        EVP_PKEY_free(private_key);
        return false;
    }
    X509_set_version(x509,2);
    ASN1_INTEGER_set(X509_get_serialNumber(x509),1);
    X509_gmtime_adj(X509_getm_notBefore(x509),-3600);
    X509_gmtime_adj(X509_getm_notAfter(x509),24*3600);
    X509_set_pubkey(x509,private_key);
    X509_NAME *name=X509_get_subject_name(x509);
    X509_NAME_add_entry_by_txt(name,"CN",MBSTRING_ASC,(const unsigned char *)"localhost",-1,-1,0);
    X509_set_issuer_name(x509,name);

    X509V3_CTX extension_context;
    X509V3_set_ctx_nodb(&extension_context);
    X509V3_set_ctx(&extension_context,x509,x509,NULL,NULL,0);
    X509_EXTENSION *extension=X509V3_EXT_conf_nid(NULL,&extension_context,NID_subject_alt_name,"DNS:localhost");
    if(extension!=NULL)
    {
        X509_add_ext(x509,extension,-1);
        X509_EXTENSION_free(extension);
    }
    if(X509_sign(x509,private_key,EVP_sha256())<=0)
    {
        X509_free(x509);
        EVP_PKEY_free(private_key);
        return false;
    }

    int der_length=i2d_X509(x509,NULL);
    if(der_length<=0)
    {
        X509_free(x509);
        EVP_PKEY_free(private_key);
        return false;
    }
    certificate->certificate.resize((size_t)der_length);
    unsigned char *der_pointer=certificate->certificate.data();
    i2d_X509(x509,&der_pointer);

    BIGNUM *n=NULL;
    BIGNUM *e=NULL;
    BIGNUM *d=NULL;
    BIGNUM *p=NULL;
    BIGNUM *q=NULL;
    BIGNUM *dp=NULL;
    BIGNUM *dq=NULL;
    BIGNUM *qinv=NULL;
    ok=(EVP_PKEY_get_bn_param(private_key,OSSL_PKEY_PARAM_RSA_N,&n)>0)
       && (EVP_PKEY_get_bn_param(private_key,OSSL_PKEY_PARAM_RSA_E,&e)>0)
       && (EVP_PKEY_get_bn_param(private_key,OSSL_PKEY_PARAM_RSA_D,&d)>0)
       && (EVP_PKEY_get_bn_param(private_key,OSSL_PKEY_PARAM_RSA_FACTOR1,&p)>0)
       && (EVP_PKEY_get_bn_param(private_key,OSSL_PKEY_PARAM_RSA_FACTOR2,&q)>0)
       && (EVP_PKEY_get_bn_param(private_key,OSSL_PKEY_PARAM_RSA_EXPONENT1,&dp)>0)
       && (EVP_PKEY_get_bn_param(private_key,OSSL_PKEY_PARAM_RSA_EXPONENT2,&dq)>0)
       && (EVP_PKEY_get_bn_param(private_key,OSSL_PKEY_PARAM_RSA_COEFFICIENT1,&qinv)>0);
    if(ok)
    {
        certificate->rsa_n=htls_test_bn_to_vector(n);
        certificate->rsa_e=htls_test_bn_to_vector(e);
        certificate->rsa_d=htls_test_bn_to_vector(d);
        certificate->rsa_p=htls_test_bn_to_vector(p);
        certificate->rsa_q=htls_test_bn_to_vector(q);
        certificate->rsa_dp=htls_test_bn_to_vector(dp);
        certificate->rsa_dq=htls_test_bn_to_vector(dq);
        certificate->rsa_qinv=htls_test_bn_to_vector(qinv);
    }
    BN_free(n);
    BN_free(e);
    BN_free(d);
    BN_free(p);
    BN_free(q);
    BN_free(dp);
    BN_free(dq);
    BN_free(qinv);
    if(!ok)
    {
        X509_free(x509);
        EVP_PKEY_free(private_key);
        return false;
    }

    certificate->private_key=private_key;
    certificate->x509=x509;
    return true;
}

static bool htls_test_ec_certificate_generate(htls_test_certificate_t *certificate)
{
    EVP_PKEY_CTX *key_context=EVP_PKEY_CTX_new_id(EVP_PKEY_EC,NULL);
    if(key_context==NULL)
    {
        return false;
    }
    EVP_PKEY *private_key=NULL;
    bool ok=(EVP_PKEY_keygen_init(key_context)>0)
            && (EVP_PKEY_CTX_set_ec_paramgen_curve_nid(key_context,NID_X9_62_prime256v1)>0)
            && (EVP_PKEY_keygen(key_context,&private_key)>0);
    EVP_PKEY_CTX_free(key_context);
    if(!ok)
    {
        return false;
    }

    X509 *x509=X509_new();
    if(x509==NULL)
    {
        EVP_PKEY_free(private_key);
        return false;
    }
    X509_set_version(x509,2);
    ASN1_INTEGER_set(X509_get_serialNumber(x509),2);
    X509_gmtime_adj(X509_getm_notBefore(x509),-3600);
    X509_gmtime_adj(X509_getm_notAfter(x509),24*3600);
    X509_set_pubkey(x509,private_key);
    X509_NAME *name=X509_get_subject_name(x509);
    X509_NAME_add_entry_by_txt(name,"CN",MBSTRING_ASC,(const unsigned char *)"localhost",-1,-1,0);
    X509_set_issuer_name(x509,name);

    X509V3_CTX extension_context;
    X509V3_set_ctx_nodb(&extension_context);
    X509V3_set_ctx(&extension_context,x509,x509,NULL,NULL,0);
    X509_EXTENSION *extension=X509V3_EXT_conf_nid(NULL,&extension_context,NID_subject_alt_name,"DNS:localhost");
    if(extension!=NULL)
    {
        X509_add_ext(x509,extension,-1);
        X509_EXTENSION_free(extension);
    }
    if(X509_sign(x509,private_key,EVP_sha256())<=0)
    {
        X509_free(x509);
        EVP_PKEY_free(private_key);
        return false;
    }

    int der_length=i2d_X509(x509,NULL);
    if(der_length<=0)
    {
        X509_free(x509);
        EVP_PKEY_free(private_key);
        return false;
    }
    certificate->ec_certificate.resize((size_t)der_length);
    unsigned char *der_pointer=certificate->ec_certificate.data();
    i2d_X509(x509,&der_pointer);

    BIGNUM *private_value=NULL;
    ok=(EVP_PKEY_get_bn_param(private_key,OSSL_PKEY_PARAM_PRIV_KEY,&private_value)>0);
    if(ok)
    {
        certificate->ec_private_key.resize(32);
        ok=(BN_bn2binpad(private_value,certificate->ec_private_key.data(),32)==32);
    }
    BN_free(private_value);
    if(!ok)
    {
        X509_free(x509);
        EVP_PKEY_free(private_key);
        return false;
    }

    certificate->ec_private_key_obj=private_key;
    certificate->ec_x509=x509;
    return true;
}

static bool htls_test_eddsa_certificate_generate(htls_test_certificate_t *certificate,int algorithm)
{
    int key_type=(algorithm==0)?EVP_PKEY_ED25519:EVP_PKEY_ED448;
    EVP_PKEY_CTX *key_context=EVP_PKEY_CTX_new_id(key_type,NULL);
    if(key_context==NULL)
    {
        return false;
    }
    EVP_PKEY *private_key=NULL;
    bool ok=(EVP_PKEY_keygen_init(key_context)>0)
            && (EVP_PKEY_keygen(key_context,&private_key)>0);
    EVP_PKEY_CTX_free(key_context);
    if(!ok)
    {
        return false;
    }

    X509 *x509=X509_new();
    if(x509==NULL)
    {
        EVP_PKEY_free(private_key);
        return false;
    }
    X509_set_version(x509,2);
    ASN1_INTEGER_set(X509_get_serialNumber(x509),(algorithm==0)?3:4);
    X509_gmtime_adj(X509_getm_notBefore(x509),-3600);
    X509_gmtime_adj(X509_getm_notAfter(x509),24*3600);
    X509_set_pubkey(x509,private_key);
    X509_NAME *name=X509_get_subject_name(x509);
    X509_NAME_add_entry_by_txt(name,"CN",MBSTRING_ASC,(const unsigned char *)"localhost",-1,-1,0);
    X509_set_issuer_name(x509,name);

    X509V3_CTX extension_context;
    X509V3_set_ctx_nodb(&extension_context);
    X509V3_set_ctx(&extension_context,x509,x509,NULL,NULL,0);
    X509_EXTENSION *extension=X509V3_EXT_conf_nid(NULL,&extension_context,NID_subject_alt_name,"DNS:localhost");
    if(extension!=NULL)
    {
        X509_add_ext(x509,extension,-1);
        X509_EXTENSION_free(extension);
    }
    if(X509_sign(x509,private_key,NULL)<=0)
    {
        X509_free(x509);
        EVP_PKEY_free(private_key);
        return false;
    }

    int der_length=i2d_X509(x509,NULL);
    if(der_length<=0)
    {
        X509_free(x509);
        EVP_PKEY_free(private_key);
        return false;
    }
    std::vector<uint8_t> *certificate_der=(algorithm==0)?&certificate->ed25519_certificate:&certificate->ed448_certificate;
    certificate_der->resize((size_t)der_length);
    unsigned char *der_pointer=certificate_der->data();
    i2d_X509(x509,&der_pointer);

    size_t raw_length=0;
    ok=(EVP_PKEY_get_raw_private_key(private_key,NULL,&raw_length)>0);
    std::vector<uint8_t> *private_key_bytes=(algorithm==0)?&certificate->ed25519_private_key:&certificate->ed448_private_key;
    if(ok)
    {
        private_key_bytes->resize(raw_length);
        ok=(EVP_PKEY_get_raw_private_key(private_key,private_key_bytes->data(),&raw_length)>0);
    }
    if(!ok)
    {
        X509_free(x509);
        EVP_PKEY_free(private_key);
        return false;
    }

    if(algorithm==0)
    {
        certificate->ed25519_private_key_obj=private_key;
        certificate->ed25519_x509=x509;
    }
    else
    {
        certificate->ed448_private_key_obj=private_key;
        certificate->ed448_x509=x509;
    }
    return true;
}

static bool htls_test_pss_certificate_generate(htls_test_certificate_t *certificate,bool sha384)
{
    EVP_PKEY_CTX *key_context=EVP_PKEY_CTX_new_id(EVP_PKEY_RSA_PSS,NULL);
    if(key_context==NULL)
    {
        return false;
    }
    bool ok=(EVP_PKEY_keygen_init(key_context)>0)
            && (EVP_PKEY_CTX_set_rsa_keygen_bits(key_context,2048)>0);
    if(ok && sha384)
    {
        ok=(EVP_PKEY_CTX_set_rsa_pss_keygen_md(key_context,EVP_sha384())>0)
           && (EVP_PKEY_CTX_set_rsa_pss_keygen_saltlen(key_context,48)>0);
    }
    EVP_PKEY *private_key=NULL;
    ok=ok && (EVP_PKEY_keygen(key_context,&private_key)>0);
    EVP_PKEY_CTX_free(key_context);
    if(!ok)
    {
        return false;
    }

    X509 *x509=X509_new();
    if(x509==NULL)
    {
        EVP_PKEY_free(private_key);
        return false;
    }
    X509_set_version(x509,2);
    ASN1_INTEGER_set(X509_get_serialNumber(x509),sha384?6:5);
    X509_gmtime_adj(X509_getm_notBefore(x509),-3600);
    X509_gmtime_adj(X509_getm_notAfter(x509),24*3600);
    X509_set_pubkey(x509,private_key);
    X509_NAME *name=X509_get_subject_name(x509);
    X509_NAME_add_entry_by_txt(name,"CN",MBSTRING_ASC,(const unsigned char *)"localhost",-1,-1,0);
    X509_set_issuer_name(x509,name);

    X509V3_CTX extension_context;
    X509V3_set_ctx_nodb(&extension_context);
    X509V3_set_ctx(&extension_context,x509,x509,NULL,NULL,0);
    X509_EXTENSION *extension=X509V3_EXT_conf_nid(NULL,&extension_context,NID_subject_alt_name,"DNS:localhost");
    if(extension!=NULL)
    {
        X509_add_ext(x509,extension,-1);
        X509_EXTENSION_free(extension);
    }
    if(X509_sign(x509,private_key,sha384?EVP_sha384():EVP_sha256())<=0)
    {
        X509_free(x509);
        EVP_PKEY_free(private_key);
        return false;
    }

    int der_length=i2d_X509(x509,NULL);
    if(der_length<=0)
    {
        X509_free(x509);
        EVP_PKEY_free(private_key);
        return false;
    }
    std::vector<uint8_t> *certificate_der=sha384?&certificate->pss_sha384_certificate:&certificate->pss_certificate;
    certificate_der->resize((size_t)der_length);
    unsigned char *der_pointer=certificate_der->data();
    i2d_X509(x509,&der_pointer);

    BIGNUM *n=NULL;
    BIGNUM *e=NULL;
    BIGNUM *d=NULL;
    ok=(EVP_PKEY_get_bn_param(private_key,OSSL_PKEY_PARAM_RSA_N,&n)>0)
       && (EVP_PKEY_get_bn_param(private_key,OSSL_PKEY_PARAM_RSA_E,&e)>0)
       && (EVP_PKEY_get_bn_param(private_key,OSSL_PKEY_PARAM_RSA_D,&d)>0);
    if(ok)
    {
        if(sha384)
        {
            certificate->pss_sha384_n=htls_test_bn_to_vector(n);
            certificate->pss_sha384_e=htls_test_bn_to_vector(e);
            certificate->pss_sha384_d=htls_test_bn_to_vector(d);
        }
        else
        {
            certificate->pss_n=htls_test_bn_to_vector(n);
            certificate->pss_e=htls_test_bn_to_vector(e);
            certificate->pss_d=htls_test_bn_to_vector(d);
        }
    }
    BN_free(n);
    BN_free(e);
    BN_free(d);
    if(!ok)
    {
        X509_free(x509);
        EVP_PKEY_free(private_key);
        return false;
    }

    if(sha384)
    {
        certificate->pss_sha384_private_key_obj=private_key;
        certificate->pss_sha384_x509=x509;
    }
    else
    {
        certificate->pss_private_key_obj=private_key;
        certificate->pss_x509=x509;
    }
    return true;
}

static bool htls_test_extra_ec_certificate_generate(htls_test_ec_certificate_t *certificate,int curve_nid,htls_ec_curve_t curve,long serial,size_t field_bytes,const char *server_name="localhost")
{
    EVP_PKEY_CTX *key_context=EVP_PKEY_CTX_new_id(EVP_PKEY_EC,NULL);
    if(key_context==NULL)
    {
        return false;
    }
    EVP_PKEY *private_key=NULL;
    bool ok=(EVP_PKEY_keygen_init(key_context)>0)
            && (EVP_PKEY_CTX_set_ec_paramgen_curve_nid(key_context,curve_nid)>0)
            && (EVP_PKEY_keygen(key_context,&private_key)>0);
    EVP_PKEY_CTX_free(key_context);
    if(!ok)
    {
        return false;
    }

    X509 *x509=X509_new();
    if(x509==NULL)
    {
        EVP_PKEY_free(private_key);
        return false;
    }
    X509_set_version(x509,2);
    ASN1_INTEGER_set(X509_get_serialNumber(x509),serial);
    X509_gmtime_adj(X509_getm_notBefore(x509),-3600);
    X509_gmtime_adj(X509_getm_notAfter(x509),24*3600);
    X509_set_pubkey(x509,private_key);
    X509_NAME *name=X509_get_subject_name(x509);
    X509_NAME_add_entry_by_txt(name,"CN",MBSTRING_ASC,(const unsigned char *)server_name,-1,-1,0);
    X509_set_issuer_name(x509,name);

    X509V3_CTX extension_context;
    X509V3_set_ctx_nodb(&extension_context);
    X509V3_set_ctx(&extension_context,x509,x509,NULL,NULL,0);
    char san_value[256];
    snprintf(san_value,sizeof(san_value),"DNS:%s",server_name);
    X509_EXTENSION *extension=X509V3_EXT_conf_nid(NULL,&extension_context,NID_subject_alt_name,san_value);
    if(extension!=NULL)
    {
        X509_add_ext(x509,extension,-1);
        X509_EXTENSION_free(extension);
    }
    if(X509_sign(x509,private_key,EVP_sha256())<=0)
    {
        X509_free(x509);
        EVP_PKEY_free(private_key);
        return false;
    }

    int der_length=i2d_X509(x509,NULL);
    if(der_length<=0)
    {
        X509_free(x509);
        EVP_PKEY_free(private_key);
        return false;
    }
    certificate->certificate.resize((size_t)der_length);
    unsigned char *der_pointer=certificate->certificate.data();
    i2d_X509(x509,&der_pointer);

    BIGNUM *private_value=NULL;
    ok=(EVP_PKEY_get_bn_param(private_key,OSSL_PKEY_PARAM_PRIV_KEY,&private_value)>0);
    if(ok)
    {
        certificate->private_key.resize(field_bytes);
        ok=(BN_bn2binpad(private_value,certificate->private_key.data(),(int)field_bytes)==(int)field_bytes);
    }
    BN_free(private_value);
    if(!ok)
    {
        X509_free(x509);
        EVP_PKEY_free(private_key);
        return false;
    }

    certificate->private_key_obj=private_key;
    certificate->x509=x509;
    certificate->curve=curve;
    return true;
}

static X509 *htls_test_make_certificate(EVP_PKEY *subject_key,const char *subject_cn,X509 *issuer_certificate,EVP_PKEY *issuer_key,long serial,bool is_ca,bool add_san)
{
    X509 *x509=X509_new();
    if(x509==NULL)
    {
        return NULL;
    }
    X509_set_version(x509,2);
    ASN1_INTEGER_set(X509_get_serialNumber(x509),serial);
    X509_gmtime_adj(X509_getm_notBefore(x509),-3600);
    X509_gmtime_adj(X509_getm_notAfter(x509),24*3600);
    X509_set_pubkey(x509,subject_key);
    X509_NAME *name=X509_get_subject_name(x509);
    X509_NAME_add_entry_by_txt(name,"CN",MBSTRING_ASC,(const unsigned char *)subject_cn,-1,-1,0);
    if(issuer_certificate!=NULL)
    {
        X509_set_issuer_name(x509,X509_get_subject_name(issuer_certificate));
    }
    else
    {
        X509_set_issuer_name(x509,name);
    }

    X509V3_CTX extension_context;
    X509V3_set_ctx_nodb(&extension_context);
    X509V3_set_ctx(&extension_context,x509,issuer_certificate,NULL,NULL,0);
    X509_EXTENSION *extension=X509V3_EXT_conf_nid(NULL,&extension_context,NID_basic_constraints,is_ca?"critical,CA:TRUE":"critical,CA:FALSE");
    if(extension!=NULL)
    {
        X509_add_ext(x509,extension,-1);
        X509_EXTENSION_free(extension);
    }
    if(is_ca)
    {
        extension=X509V3_EXT_conf_nid(NULL,&extension_context,NID_key_usage,"critical,keyCertSign,cRLSign");
        if(extension!=NULL)
        {
            X509_add_ext(x509,extension,-1);
            X509_EXTENSION_free(extension);
        }
    }
    if(add_san)
    {
        extension=X509V3_EXT_conf_nid(NULL,&extension_context,NID_subject_alt_name,"DNS:localhost");
        if(extension!=NULL)
        {
            X509_add_ext(x509,extension,-1);
            X509_EXTENSION_free(extension);
        }
        extension=X509V3_EXT_conf_nid(NULL,&extension_context,NID_crl_distribution_points,"URI:http://crl.example/test.crl");
        if(extension!=NULL)
        {
            X509_add_ext(x509,extension,-1);
            X509_EXTENSION_free(extension);
        }
        extension=X509V3_EXT_conf_nid(NULL,&extension_context,NID_info_access,"OCSP;URI:http://ocsp.example/");
        if(extension!=NULL)
        {
            X509_add_ext(x509,extension,-1);
            X509_EXTENSION_free(extension);
        }
    }
    if(X509_sign(x509,issuer_key,EVP_sha256())<=0)
    {
        X509_free(x509);
        return NULL;
    }
    return x509;
}

static bool htls_test_chain_generate(htls_test_certificate_t *certificate)
{
    EVP_PKEY_CTX *key_context=EVP_PKEY_CTX_new_id(EVP_PKEY_RSA,NULL);
    if(key_context==NULL)
    {
        return false;
    }
    EVP_PKEY *root_key=NULL;
    EVP_PKEY *intermediate_key=NULL;
    bool ok=(EVP_PKEY_keygen_init(key_context)>0)
            && (EVP_PKEY_CTX_set_rsa_keygen_bits(key_context,2048)>0)
            && (EVP_PKEY_keygen(key_context,&root_key)>0)
            && (EVP_PKEY_keygen_init(key_context)>0)
            && (EVP_PKEY_CTX_set_rsa_keygen_bits(key_context,2048)>0)
            && (EVP_PKEY_keygen(key_context,&intermediate_key)>0);
    EVP_PKEY_CTX_free(key_context);
    if(!ok)
    {
        EVP_PKEY_free(root_key);
        EVP_PKEY_free(intermediate_key);
        return false;
    }

    X509 *root_certificate=htls_test_make_certificate(root_key,"Test Root CA",NULL,root_key,10,true,false);
    X509 *intermediate_certificate=htls_test_make_certificate(intermediate_key,"Test Intermediate CA",root_certificate,root_key,11,true,false);
    X509 *leaf_certificate=htls_test_make_certificate(certificate->private_key,"localhost",intermediate_certificate,intermediate_key,12,false,true);
    ok=(root_certificate!=NULL) && (intermediate_certificate!=NULL) && (leaf_certificate!=NULL);
    if(ok)
    {
        for(int i=0; i<3; i++)
        {
            X509 *x509=(i==0)?leaf_certificate:((i==1)?intermediate_certificate:root_certificate);
            int der_length=i2d_X509(x509,NULL);
            if(der_length<=0)
            {
                ok=false;
                break;
            }
            std::vector<uint8_t> *target=(i==0)?&certificate->chain_leaf_certificate:((i==1)?&certificate->chain_intermediate_certificate:&certificate->chain_root_certificate);
            target->resize((size_t)der_length);
            unsigned char *der_pointer=target->data();
            i2d_X509(x509,&der_pointer);
        }
    }
    X509_free(leaf_certificate);
    X509_free(intermediate_certificate);
    X509_free(root_certificate);
    EVP_PKEY_free(intermediate_key);
    EVP_PKEY_free(root_key);
    return ok;
}

static void htls_test_certificate_free(htls_test_certificate_t *certificate)
{
    if(certificate->x509!=NULL)
    {
        X509_free(certificate->x509);
        certificate->x509=NULL;
    }
    if(certificate->private_key!=NULL)
    {
        EVP_PKEY_free(certificate->private_key);
        certificate->private_key=NULL;
    }
    if(certificate->ec_x509!=NULL)
    {
        X509_free(certificate->ec_x509);
        certificate->ec_x509=NULL;
    }
    if(certificate->ec_private_key_obj!=NULL)
    {
        EVP_PKEY_free(certificate->ec_private_key_obj);
        certificate->ec_private_key_obj=NULL;
    }
    if(certificate->ed25519_x509!=NULL)
    {
        X509_free(certificate->ed25519_x509);
        certificate->ed25519_x509=NULL;
    }
    if(certificate->ed25519_private_key_obj!=NULL)
    {
        EVP_PKEY_free(certificate->ed25519_private_key_obj);
        certificate->ed25519_private_key_obj=NULL;
    }
    if(certificate->ed448_x509!=NULL)
    {
        X509_free(certificate->ed448_x509);
        certificate->ed448_x509=NULL;
    }
    if(certificate->ed448_private_key_obj!=NULL)
    {
        EVP_PKEY_free(certificate->ed448_private_key_obj);
        certificate->ed448_private_key_obj=NULL;
    }
    if(certificate->pss_x509!=NULL)
    {
        X509_free(certificate->pss_x509);
        certificate->pss_x509=NULL;
    }
    if(certificate->pss_private_key_obj!=NULL)
    {
        EVP_PKEY_free(certificate->pss_private_key_obj);
        certificate->pss_private_key_obj=NULL;
    }
    if(certificate->pss_sha384_x509!=NULL)
    {
        X509_free(certificate->pss_sha384_x509);
        certificate->pss_sha384_x509=NULL;
    }
    if(certificate->pss_sha384_private_key_obj!=NULL)
    {
        EVP_PKEY_free(certificate->pss_sha384_private_key_obj);
        certificate->pss_sha384_private_key_obj=NULL;
    }
    for(size_t i=0; i<(sizeof(certificate->extra_ec)/sizeof(certificate->extra_ec[0])); i++)
    {
        if(certificate->extra_ec[i].x509!=NULL)
        {
            X509_free(certificate->extra_ec[i].x509);
            certificate->extra_ec[i].x509=NULL;
        }
        if(certificate->extra_ec[i].private_key_obj!=NULL)
        {
            EVP_PKEY_free(certificate->extra_ec[i].private_key_obj);
            certificate->extra_ec[i].private_key_obj=NULL;
        }
    }
}

typedef struct
{
    htls_test_socket_t fd;
}   htls_test_io_t;

static int htls_test_io_read(htls_context_t *context,uint8_t *buffer,size_t length)
{
    htls_test_io_t *io=(htls_test_io_t *)htls_context_get_io_usr(context);
    int result=(int)recv(io->fd,(char *)buffer,(int)length,0);
    if(result>0)
    {
        return result;
    }
    if(result==0)
    {
        return -1;
    }
    if(htls_test_socket_is_would_block())
    {
        return 0;
    }
    return -1;
}

static int htls_test_io_write(htls_context_t *context,const uint8_t *buffer,size_t length)
{
    htls_test_io_t *io=(htls_test_io_t *)htls_context_get_io_usr(context);
    int result=htls_test_socket_send(io->fd,buffer,length);
    if(result>0)
    {
        return result;
    }
    if(htls_test_socket_is_would_block())
    {
        return 0;
    }
    return -1;
}

static bool htls_test_drive_connect(htls_context_t *context)
{
    for(int i=0; i<30000; i++)
    {
        htls_result_t result=htls_connect(context);
        if(result==HTLS_OK)
        {
            return true;
        }
        if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
        {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return false;
}

static bool htls_test_write_all(htls_context_t *context,const uint8_t *buffer,size_t length)
{
    size_t offset=0;
    for(int i=0; (i<30000) && (offset<length); i++)
    {
        size_t written=0;
        htls_result_t result=htls_write(context,buffer+offset,length-offset,&written);
        offset+=written;
        if(offset>=length)
        {
            return true;
        }
        if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE) && (result!=HTLS_OK))
        {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return offset>=length;
}

static bool htls_test_read_all(htls_context_t *context,uint8_t *buffer,size_t length)
{
    size_t offset=0;
    for(int i=0; (i<30000) && (offset<length); i++)
    {
        size_t read_length=0;
        htls_result_t result=htls_read(context,buffer+offset,length-offset,&read_length);
        offset+=read_length;
        if(offset>=length)
        {
            return true;
        }
        if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE) && (result!=HTLS_OK) && (result!=HTLS_CLOSED))
        {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return offset>=length;
}

static SSL_CTX *htls_test_make_ssl_context(const htls_test_certificate_t *certificate,bool server,bool ecdsa,const char *cipher,bool client_auth,bool ecdsa_client_auth,const std::vector<uint8_t> *client_ca,const char *groups,const char *sigalgs=NULL,bool no_etm=false)
{
    SSL_CTX *context=server?SSL_CTX_new(TLS_server_method()):SSL_CTX_new(TLS_client_method());
    if(context==NULL)
    {
        return NULL;
    }
    SSL_CTX_set_min_proto_version(context,TLS1_2_VERSION);
    SSL_CTX_set_max_proto_version(context,TLS1_2_VERSION);
    SSL_CTX_set_security_level(context,0);
    if(SSL_CTX_set_cipher_list(context,cipher)!=1)
    {
        SSL_CTX_free(context);
        return NULL;
    }
    if((groups!=NULL) && (SSL_CTX_set1_groups_list(context,groups)!=1))
    {
        SSL_CTX_free(context);
        return NULL;
    }
    if((sigalgs!=NULL) && (SSL_CTX_set1_sigalgs_list(context,sigalgs)!=1))
    {
        SSL_CTX_free(context);
        return NULL;
    }
    if(no_etm)
    {
        SSL_CTX_set_options(context,SSL_OP_NO_ENCRYPT_THEN_MAC);
    }
    if(server)
    {
        X509 *x509=ecdsa?certificate->ec_x509:certificate->x509;
        EVP_PKEY *private_key=ecdsa?certificate->ec_private_key_obj:certificate->private_key;
        if((SSL_CTX_use_certificate(context,x509)!=1)
                || (SSL_CTX_use_PrivateKey(context,private_key)!=1)
                || (SSL_CTX_check_private_key(context)!=1))
        {
            SSL_CTX_free(context);
            return NULL;
        }
        if(client_ca!=NULL)
        {
            const unsigned char *der=client_ca->data();
            X509 *ca=d2i_X509(NULL,&der,(long)client_ca->size());
            if(ca==NULL)
            {
                SSL_CTX_free(context);
                return NULL;
            }
            X509_STORE_add_cert(SSL_CTX_get_cert_store(context),ca);
            X509_free(ca);
            SSL_CTX_set_verify(context,SSL_VERIFY_PEER|SSL_VERIFY_FAIL_IF_NO_PEER_CERT,NULL);
        }
    }
    else
    {
        SSL_CTX_set_verify(context,SSL_VERIFY_NONE,NULL);
        if(client_auth)
        {
            if(ecdsa_client_auth)
            {
                if((SSL_CTX_use_certificate(context,certificate->ec_x509)!=1)
                        || (SSL_CTX_use_PrivateKey(context,certificate->ec_private_key_obj)!=1)
                        || (SSL_CTX_check_private_key(context)!=1))
                {
                    SSL_CTX_free(context);
                    return NULL;
                }
            }
            else
            {
                const unsigned char *leaf_der=certificate->chain_leaf_certificate.data();
                X509 *leaf=d2i_X509(NULL,&leaf_der,(long)certificate->chain_leaf_certificate.size());
                const unsigned char *intermediate_der=certificate->chain_intermediate_certificate.data();
                X509 *intermediate=d2i_X509(NULL,&intermediate_der,(long)certificate->chain_intermediate_certificate.size());
                if((leaf==NULL) || (intermediate==NULL)
                        || (SSL_CTX_use_certificate(context,leaf)!=1)
                        || (SSL_CTX_use_PrivateKey(context,certificate->private_key)!=1)
                        || (SSL_CTX_check_private_key(context)!=1))
                {
                    X509_free(leaf);
                    X509_free(intermediate);
                    SSL_CTX_free(context);
                    return NULL;
                }
                SSL_CTX_add_extra_chain_cert(context,intermediate);
                X509_free(leaf);
            }
        }
    }
    return context;
}

typedef struct
{
    htls_test_socket_t fd;
    SSL_CTX *context;
    bool ok;
}   htls_test_openssl_args_t;

static void htls_test_openssl_server_thread(htls_test_openssl_args_t *args)
{
    SSL *ssl=SSL_new(args->context);
    if(ssl==NULL)
    {
        return;
    }
    if(!htls_test_ssl_set_fd(ssl,args->fd))
    {
        SSL_free(ssl);
        return;
    }
    if(SSL_accept(ssl)!=1)
    {
        SSL_free(ssl);
        return;
    }
    uint8_t buffer[16];
    int length=SSL_read(ssl,buffer,sizeof(buffer));
    bool ok=(length==4) && (memcmp(buffer,"ping",4)==0);
    if(ok)
    {
        ok=(SSL_write(ssl,"pong",4)==4);
    }
    if(ok)
    {
        SSL_shutdown(ssl);
    }
    SSL_free(ssl);
    args->ok=ok;
}

static void htls_test_openssl_client_thread(htls_test_openssl_args_t *args)
{
    SSL *ssl=SSL_new(args->context);
    if(ssl==NULL)
    {
        return;
    }
    if(!htls_test_ssl_set_fd(ssl,args->fd))
    {
        SSL_free(ssl);
        return;
    }
    if(SSL_connect(ssl)!=1)
    {
        ERR_print_errors_fp(stderr);
        SSL_free(ssl);
        return;
    }
    bool ok=(SSL_write(ssl,"ping",4)==4);
    uint8_t buffer[16];
    int length=ok?SSL_read(ssl,buffer,sizeof(buffer)):0;
    ok=ok && (length==4) && (memcmp(buffer,"pong",4)==0);
    if(ok)
    {
        SSL_shutdown(ssl);
    }
    SSL_free(ssl);
    args->ok=ok;
}

static bool htls_test_client_against_openssl(const htls_test_certificate_t *certificate,bool ecdsa,const char *cipher,bool client_auth,bool ecdsa_client_auth,const std::vector<uint8_t> *client_ca,const char *groups,const char *sigalgs=NULL,bool no_etm=false,htls_etm_mode_t etm_mode=HTLS_ETM_REQUIRE)
{
    htls_test_socket_t sockets[2]= {HTLS_TEST_INVALID_SOCKET,HTLS_TEST_INVALID_SOCKET};
    if(!htls_test_socket_pair(sockets))
    {
        return false;
    }
    htls_test_set_nonblocking(sockets[0]);

    SSL_CTX *ssl_context=htls_test_make_ssl_context(certificate,true,ecdsa,cipher,false,false,client_auth?client_ca:NULL,groups,sigalgs,no_etm);
    if(ssl_context==NULL)
    {
        htls_test_socket_close(sockets[0]);
        htls_test_socket_close(sockets[1]);
        return false;
    }

    htls_test_openssl_args_t args;
    memset(&args,0,sizeof(args));
    args.fd=sockets[1];
    args.context=ssl_context;
    std::thread server_thread(htls_test_openssl_server_thread,&args);

    htls_test_io_t io;
    io.fd=sockets[0];
    htls_config_t config;
    memset(&config,0,sizeof(config));
    config.role=HTLS_ROLE_CLIENT;
    config.trust_anchor=ecdsa?certificate->ec_certificate.data():certificate->certificate.data();
    config.trust_anchor_length=ecdsa?certificate->ec_certificate.size():certificate->certificate.size();
    config.server_name="localhost";
    htls_certificate_t client_chain[2];
    if(client_auth)
    {
        client_chain[0].der=certificate->chain_leaf_certificate.data();
        client_chain[0].length=certificate->chain_leaf_certificate.size();
        client_chain[1].der=certificate->chain_intermediate_certificate.data();
        client_chain[1].length=certificate->chain_intermediate_certificate.size();
        if(ecdsa_client_auth)
        {
            client_chain[0].der=certificate->ec_certificate.data();
            client_chain[0].length=certificate->ec_certificate.size();
            config.certificate=certificate->ec_certificate.data();
            config.certificate_length=certificate->ec_certificate.size();
            config.certificate_chain=client_chain;
            config.certificate_chain_count=1;
            config.ec_curve=HTLS_EC_CURVE_P256;
            config.ec_private_key=certificate->ec_private_key.data();
            config.ec_private_key_length=certificate->ec_private_key.size();
        }
        else
        {
            config.certificate=certificate->chain_leaf_certificate.data();
            config.certificate_length=certificate->chain_leaf_certificate.size();
            config.certificate_chain=client_chain;
            config.certificate_chain_count=2;
            config.rsa_n=certificate->rsa_n.data();
            config.rsa_n_length=certificate->rsa_n.size();
            config.rsa_e=certificate->rsa_e.data();
            config.rsa_e_length=certificate->rsa_e.size();
            config.rsa_d=certificate->rsa_d.data();
            config.rsa_d_length=certificate->rsa_d.size();
            HTLS_TEST_SET_RSA_CRT(config,*certificate);
        }
    }
    htls_config_set_encrypt_then_mac(&config,etm_mode);
    config.read_callback=htls_test_io_read;
    config.write_callback=htls_test_io_write;
    config.io_usr=&io;

    bool ok=false;
    htls_context_t *context=htls_context_create(&config);
    if(context!=NULL)
    {
        ok=htls_test_drive_connect(context);
        ok=ok && htls_test_write_all(context,(const uint8_t *)"ping",4);
        uint8_t buffer[16];
        ok=ok && htls_test_read_all(context,buffer,4) && (memcmp(buffer,"pong",4)==0);
        htls_shutdown(context);
        htls_context_free(context);
    }

    htls_test_socket_shutdown_both(sockets[0]);
    server_thread.join();
    ok=ok && args.ok;
    SSL_CTX_free(ssl_context);
    htls_test_socket_close(sockets[0]);
    htls_test_socket_close(sockets[1]);
    return ok;
}

typedef struct
{
    std::vector<uint8_t> a_to_b;
    std::vector<uint8_t> b_to_a;
    bool corrupt_client_record;
}   htls_test_memory_link_t;

typedef struct
{
    htls_test_memory_link_t *link;
    bool from_a;
}   htls_test_memory_endpoint_t;

typedef struct
{
    htls_test_memory_link_t link;
    htls_test_memory_endpoint_t client_endpoint;
    htls_test_memory_endpoint_t server_endpoint;
    htls_certificate_t server_chain[2];
    htls_context_t *client;
    htls_context_t *server;
}   htls_test_memory_session_t;

static int htls_test_memory_read(htls_context_t *context,uint8_t *buffer,size_t length)
{
    htls_test_memory_endpoint_t *endpoint=(htls_test_memory_endpoint_t *)htls_context_get_io_usr(context);
    std::vector<uint8_t> &queue=endpoint->from_a?endpoint->link->b_to_a:endpoint->link->a_to_b;
    if(queue.empty())
    {
        return 0;
    }
    size_t read_length=length;
    if(read_length>17)
    {
        read_length=17;
    }
    if(read_length>queue.size())
    {
        read_length=queue.size();
    }
    memcpy(buffer,queue.data(),read_length);
    queue.erase(queue.begin(),queue.begin()+(std::ptrdiff_t)read_length);
    return (int)read_length;
}

static int htls_test_memory_write(htls_context_t *context,const uint8_t *buffer,size_t length)
{
    htls_test_memory_endpoint_t *endpoint=(htls_test_memory_endpoint_t *)htls_context_get_io_usr(context);
    std::vector<uint8_t> &queue=endpoint->from_a?endpoint->link->a_to_b:endpoint->link->b_to_a;
    if(queue.size()>4096)
    {
        return 0;
    }
    size_t write_length=length;
    if(write_length>23)
    {
        write_length=23;
    }
    queue.insert(queue.end(),buffer,buffer+write_length);
    if(endpoint->from_a && endpoint->link->corrupt_client_record && (write_length>0))
    {
        queue[queue.size()-1]^=0x01;
        endpoint->link->corrupt_client_record=false;
    }
    return (int)write_length;
}

static bool htls_test_memory_session_init(htls_test_memory_session_t *session,const htls_test_certificate_t *certificate,const char *server_name,htls_verify_mode_t verify_mode,bool require_hostname,const uint16_t *cipher_suites,size_t cipher_suite_count,size_t max_record_size=0,size_t max_handshake_size=0,htls_revocation_mode_t revocation_mode=HTLS_REVOCATION_NONE,htls_revocation_fetch_callback_t revocation_fetch_callback=NULL,void *revocation_fetch_usr=NULL)
{
    *session=htls_test_memory_session_t();
    session->client_endpoint.link=&session->link;
    session->client_endpoint.from_a=true;
    session->server_endpoint.link=&session->link;
    session->server_endpoint.from_a=false;

    bool use_chain=!certificate->chain_leaf_certificate.empty()
                   && !certificate->chain_intermediate_certificate.empty()
                   && !certificate->chain_root_certificate.empty();

    htls_config_t client_config;
    memset(&client_config,0,sizeof(client_config));
    client_config.role=HTLS_ROLE_CLIENT;
    if(use_chain)
    {
        client_config.trust_anchor=certificate->chain_root_certificate.data();
        client_config.trust_anchor_length=certificate->chain_root_certificate.size();
    }
    else
    {
        client_config.trust_anchor=certificate->certificate.data();
        client_config.trust_anchor_length=certificate->certificate.size();
    }
    client_config.server_name=server_name;
    client_config.verify_mode=verify_mode;
    client_config.require_hostname=require_hostname;
    client_config.cipher_suites=cipher_suites;
    client_config.cipher_suite_count=cipher_suite_count;
    client_config.read_callback=htls_test_memory_read;
    client_config.write_callback=htls_test_memory_write;
    client_config.io_usr=&session->client_endpoint;
    if((max_record_size!=0) || (max_handshake_size!=0))
    {
        htls_config_set_buffer_sizes(&client_config,(uint16_t)max_record_size,(uint16_t)max_handshake_size);
    }
    if(revocation_mode!=HTLS_REVOCATION_NONE)
    {
        client_config.revocation_mode=revocation_mode;
        client_config.revocation_soft_fail=true;
        client_config.revocation_fetch_callback=revocation_fetch_callback;
        client_config.revocation_fetch_usr=revocation_fetch_usr;
    }

    htls_config_t server_config;
    memset(&server_config,0,sizeof(server_config));
    server_config.role=HTLS_ROLE_SERVER;
    if(use_chain)
    {
        session->server_chain[0].der=certificate->chain_leaf_certificate.data();
        session->server_chain[0].length=certificate->chain_leaf_certificate.size();
        session->server_chain[1].der=certificate->chain_intermediate_certificate.data();
        session->server_chain[1].length=certificate->chain_intermediate_certificate.size();
        server_config.certificate=certificate->chain_leaf_certificate.data();
        server_config.certificate_length=certificate->chain_leaf_certificate.size();
        server_config.certificate_chain=session->server_chain;
        server_config.certificate_chain_count=2;
    }
    else
    {
        server_config.certificate=certificate->certificate.data();
        server_config.certificate_length=certificate->certificate.size();
    }
    server_config.rsa_n=certificate->rsa_n.data();
    server_config.rsa_n_length=certificate->rsa_n.size();
    server_config.rsa_e=certificate->rsa_e.data();
    server_config.rsa_e_length=certificate->rsa_e.size();
    server_config.rsa_d=certificate->rsa_d.data();
    server_config.rsa_d_length=certificate->rsa_d.size();
            HTLS_TEST_SET_RSA_CRT(server_config,*certificate);
    server_config.cipher_suites=cipher_suites;
    server_config.cipher_suite_count=cipher_suite_count;
    server_config.read_callback=htls_test_memory_read;
    server_config.write_callback=htls_test_memory_write;
    server_config.io_usr=&session->server_endpoint;
    if((max_record_size!=0) || (max_handshake_size!=0))
    {
        htls_config_set_buffer_sizes(&server_config,(uint16_t)max_record_size,(uint16_t)max_handshake_size);
    }

    session->client=htls_context_create(&client_config);
    session->server=htls_context_create(&server_config);
    return (session->client!=NULL) && (session->server!=NULL);
}

static void htls_test_memory_session_free(htls_test_memory_session_t *session)
{
    if(session->client!=NULL)
    {
        htls_shutdown(session->client);
        htls_context_free(session->client);
        session->client=NULL;
    }
    if(session->server!=NULL)
    {
        htls_shutdown(session->server);
        htls_context_free(session->server);
        session->server=NULL;
    }
}

static bool htls_test_memory_session_connect(htls_test_memory_session_t *session)
{
    bool client_connected=false;
    bool server_connected=false;
    bool ok=true;
    for(int i=0; (i<200000) && ok && !(client_connected && server_connected); i++)
    {
        htls_result_t result=htls_connect(session->client);
        if(result==HTLS_OK)
        {
            client_connected=true;
        }
        else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
        {
            ok=false;
        }
        result=htls_connect(session->server);
        if(result==HTLS_OK)
        {
            server_connected=true;
        }
        else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
        {
            ok=false;
        }
    }
    return ok && client_connected && server_connected;
}

static std::atomic<int> htls_test_revocation_fetch_count(0);

static bool htls_test_revocation_fetch(htls_context_t *context,const uint8_t *uri,size_t uri_length,uint8_t **data,size_t *data_length,void *usr)
{
    (void)context;
    (void)uri;
    (void)uri_length;
    (void)usr;
    htls_test_revocation_fetch_count++;
    if(data!=NULL) *data=NULL;
    if(data_length!=NULL) *data_length=0;
    return false;
}

static bool htls_test_memory_revocation_fetch(const htls_test_certificate_t *certificate)
{
    htls_test_revocation_fetch_count=0;
    htls_test_memory_session_t session;
    bool ok=htls_test_memory_session_init(&session,certificate,"localhost",HTLS_VERIFY_DEFAULT,false,NULL,0,0,0,HTLS_REVOCATION_CRL_OR_OCSP,htls_test_revocation_fetch,NULL);
    ok=ok && htls_test_memory_session_connect(&session);
    ok=ok && (htls_test_revocation_fetch_count.load()>0);
    htls_test_memory_session_free(&session);
    return ok;
}

static bool htls_test_memory_certificate_store(const htls_test_certificate_t *certificate)
{
    htls_certificate_store_t *store=htls_certificate_store_create(2);
    if(store==NULL)
    {
        return false;
    }
    htls_server_certificate_t rsa_entry;
    memset(&rsa_entry,0,sizeof(rsa_entry));
    rsa_entry.certificate=certificate->certificate.data();
    rsa_entry.certificate_length=certificate->certificate.size();
    rsa_entry.rsa_n=certificate->rsa_n.data();
    rsa_entry.rsa_n_length=certificate->rsa_n.size();
    rsa_entry.rsa_e=certificate->rsa_e.data();
    rsa_entry.rsa_e_length=certificate->rsa_e.size();
    rsa_entry.rsa_d=certificate->rsa_d.data();
    rsa_entry.rsa_d_length=certificate->rsa_d.size();
    rsa_entry.rsa_p=certificate->rsa_p.data();
    rsa_entry.rsa_p_length=certificate->rsa_p.size();
    rsa_entry.rsa_q=certificate->rsa_q.data();
    rsa_entry.rsa_q_length=certificate->rsa_q.size();
    rsa_entry.rsa_dp=certificate->rsa_dp.data();
    rsa_entry.rsa_dp_length=certificate->rsa_dp.size();
    rsa_entry.rsa_dq=certificate->rsa_dq.data();
    rsa_entry.rsa_dq_length=certificate->rsa_dq.size();
    rsa_entry.rsa_qinv=certificate->rsa_qinv.data();
    rsa_entry.rsa_qinv_length=certificate->rsa_qinv.size();
    bool ok=htls_certificate_store_add_server_certificate(store,&rsa_entry);

    const htls_test_ec_certificate_t *ec=&certificate->extra_ec[3];
    htls_server_certificate_t ec_entry;
    memset(&ec_entry,0,sizeof(ec_entry));
    ec_entry.server_name="other.example";
    ec_entry.certificate=ec->certificate.data();
    ec_entry.certificate_length=ec->certificate.size();
    ec_entry.ec_curve=ec->curve;
    ec_entry.ec_private_key=ec->private_key.data();
    ec_entry.ec_private_key_length=ec->private_key.size();
    ok=ok && htls_certificate_store_add_server_certificate(store,&ec_entry);
    htls_server_certificate_t wildcard_entry=ec_entry;
    wildcard_entry.server_name="*.wild.example";
    ok=ok && htls_certificate_store_add_server_certificate(store,&wildcard_entry);
    ok=ok && htls_certificate_store_build_chains(store);
    ok=ok && (htls_certificate_store_count(store)==3);

    const htls_server_certificate_t *selected=htls_certificate_store_select(store,NULL);
    ok=ok && (selected!=NULL) && (selected->server_name==NULL);
    selected=htls_certificate_store_select(store,"other.example");
    ok=ok && (selected!=NULL) && (selected->server_name!=NULL)
       && (strcmp(selected->server_name,"other.example")==0);
    selected=htls_certificate_store_select(store,"OTHER.EXAMPLE");
    ok=ok && (selected!=NULL) && (selected->server_name!=NULL)
       && (strcmp(selected->server_name,"other.example")==0);
    selected=htls_certificate_store_select(store,"a.wild.example");
    ok=ok && (selected!=NULL) && (selected->server_name!=NULL)
       && (strcmp(selected->server_name,"*.wild.example")==0);
    selected=htls_certificate_store_select(store,"a.b.wild.example");
    ok=ok && (selected!=NULL) && (selected->server_name==NULL);
    selected=htls_certificate_store_select(store,"localhost");
    ok=ok && (selected!=NULL) && (selected->server_name==NULL);

    selected=htls_certificate_store_select_ex(store,"other.example",HTLS_CERTIFICATE_KEY_MASK_EC);
    ok=ok && (selected!=NULL) && (selected->server_name!=NULL)
       && (strcmp(selected->server_name,"other.example")==0);
    selected=htls_certificate_store_select_ex(store,"other.example",HTLS_CERTIFICATE_KEY_MASK_RSA);
    ok=ok && (selected==NULL);

    if(ok)
    {
        htls_test_memory_session_t session;
        session=htls_test_memory_session_t();
        session.client_endpoint.link=&session.link;
        session.client_endpoint.from_a=true;
        session.server_endpoint.link=&session.link;
        session.server_endpoint.from_a=false;

        htls_config_t client_config;
        memset(&client_config,0,sizeof(client_config));
        client_config.role=HTLS_ROLE_CLIENT;
        client_config.trust_anchor=ec->certificate.data();
        client_config.trust_anchor_length=ec->certificate.size();
        client_config.server_name="other.example";
        client_config.read_callback=htls_test_memory_read;
        client_config.write_callback=htls_test_memory_write;
        client_config.io_usr=&session.client_endpoint;

        htls_config_t server_config;
        memset(&server_config,0,sizeof(server_config));
        server_config.role=HTLS_ROLE_SERVER;
        htls_config_set_certificate_store(&server_config,store);
        server_config.read_callback=htls_test_memory_read;
        server_config.write_callback=htls_test_memory_write;
        server_config.io_usr=&session.server_endpoint;

        session.client=htls_context_create(&client_config);
        session.server=htls_context_create(&server_config);
        ok=(session.client!=NULL) && (session.server!=NULL);
        ok=ok && htls_test_memory_session_connect(&session);
        if(ok)
        {
            ok=htls_test_write_all(session.client,(const uint8_t *)"sni",3);
            uint8_t buffer[4];
            ok=ok && htls_test_read_all(session.server,buffer,3) && (memcmp(buffer,"sni",3)==0);
        }
        htls_test_memory_session_free(&session);
    }

    if(ok)
    {
        htls_test_memory_session_t session;
        session=htls_test_memory_session_t();
        session.client_endpoint.link=&session.link;
        session.client_endpoint.from_a=true;
        session.server_endpoint.link=&session.link;
        session.server_endpoint.from_a=false;

        htls_config_t client_config;
        memset(&client_config,0,sizeof(client_config));
        client_config.role=HTLS_ROLE_CLIENT;
        client_config.trust_anchor=certificate->certificate.data();
        client_config.trust_anchor_length=certificate->certificate.size();
        client_config.server_name="localhost";
        client_config.read_callback=htls_test_memory_read;
        client_config.write_callback=htls_test_memory_write;
        client_config.io_usr=&session.client_endpoint;

        htls_config_t server_config;
        memset(&server_config,0,sizeof(server_config));
        server_config.role=HTLS_ROLE_SERVER;
        htls_config_set_certificate_store(&server_config,store);
        server_config.read_callback=htls_test_memory_read;
        server_config.write_callback=htls_test_memory_write;
        server_config.io_usr=&session.server_endpoint;

        session.client=htls_context_create(&client_config);
        session.server=htls_context_create(&server_config);
        ok=(session.client!=NULL) && (session.server!=NULL);
        ok=ok && htls_test_memory_session_connect(&session);
        if(ok)
        {
            ok=htls_test_write_all(session.client,(const uint8_t *)"def",3);
            uint8_t buffer[4];
            ok=ok && htls_test_read_all(session.server,buffer,3) && (memcmp(buffer,"def",3)==0);
        }
        htls_test_memory_session_free(&session);
    }

    htls_certificate_store_free(store);

    if(ok && !certificate->chain_leaf_certificate.empty())
    {
        htls_certificate_store_t *chain_store=htls_certificate_store_create(1);
        ok=chain_store!=NULL;
        ok=ok && htls_certificate_store_add_ca(chain_store,
                certificate->chain_intermediate_certificate.data(),
                certificate->chain_intermediate_certificate.size());
        htls_server_certificate_t chain_entry;
        memset(&chain_entry,0,sizeof(chain_entry));
        chain_entry.certificate=certificate->chain_leaf_certificate.data();
        chain_entry.certificate_length=certificate->chain_leaf_certificate.size();
        chain_entry.rsa_n=certificate->rsa_n.data();
        chain_entry.rsa_n_length=certificate->rsa_n.size();
        chain_entry.rsa_e=certificate->rsa_e.data();
        chain_entry.rsa_e_length=certificate->rsa_e.size();
        chain_entry.rsa_d=certificate->rsa_d.data();
        chain_entry.rsa_d_length=certificate->rsa_d.size();
        chain_entry.rsa_p=certificate->rsa_p.data();
        chain_entry.rsa_p_length=certificate->rsa_p.size();
        chain_entry.rsa_q=certificate->rsa_q.data();
        chain_entry.rsa_q_length=certificate->rsa_q.size();
        chain_entry.rsa_dp=certificate->rsa_dp.data();
        chain_entry.rsa_dp_length=certificate->rsa_dp.size();
        chain_entry.rsa_dq=certificate->rsa_dq.data();
        chain_entry.rsa_dq_length=certificate->rsa_dq.size();
        chain_entry.rsa_qinv=certificate->rsa_qinv.data();
        chain_entry.rsa_qinv_length=certificate->rsa_qinv.size();
        ok=ok && htls_certificate_store_add_server_certificate(chain_store,&chain_entry);
        ok=ok && htls_certificate_store_build_chains(chain_store);
        if(ok)
        {
            htls_test_memory_session_t session;
            session=htls_test_memory_session_t();
            session.client_endpoint.link=&session.link;
            session.client_endpoint.from_a=true;
            session.server_endpoint.link=&session.link;
            session.server_endpoint.from_a=false;

            htls_config_t client_config;
            memset(&client_config,0,sizeof(client_config));
            client_config.role=HTLS_ROLE_CLIENT;
            client_config.trust_anchor=certificate->chain_root_certificate.data();
            client_config.trust_anchor_length=certificate->chain_root_certificate.size();
            client_config.server_name="localhost";
            client_config.read_callback=htls_test_memory_read;
            client_config.write_callback=htls_test_memory_write;
            client_config.io_usr=&session.client_endpoint;

            htls_config_t server_config;
            memset(&server_config,0,sizeof(server_config));
            server_config.role=HTLS_ROLE_SERVER;
            htls_config_set_certificate_store(&server_config,chain_store);
            server_config.read_callback=htls_test_memory_read;
            server_config.write_callback=htls_test_memory_write;
            server_config.io_usr=&session.server_endpoint;

            session.client=htls_context_create(&client_config);
            session.server=htls_context_create(&server_config);
            ok=(session.client!=NULL) && (session.server!=NULL);
            ok=ok && htls_test_memory_session_connect(&session);
            if(ok)
            {
                ok=htls_test_write_all(session.client,(const uint8_t *)"chain",5);
                uint8_t buffer[6];
                ok=ok && htls_test_read_all(session.server,buffer,5) && (memcmp(buffer,"chain",5)==0);
            }
            htls_test_memory_session_free(&session);
        }
        htls_certificate_store_free(chain_store);
    }
    return ok;
}

static htls_result_t htls_test_memory_drive_client_error(htls_context_t *client,htls_context_t *server)
{
    htls_result_t client_result=HTLS_WANT_READ;
    for(int i=0; i<200000; i++)
    {
        client_result=htls_connect(client);
        if((client_result==HTLS_OK) || (client_result==HTLS_ERROR))
        {
            break;
        }
        htls_result_t server_result=htls_connect(server);
        if(server_result==HTLS_ERROR)
        {
            break;
        }
    }
    return client_result;
}

static bool htls_test_memory_chain_too_long(const htls_test_certificate_t *certificate)
{
    htls_test_memory_session_t session;
    session=htls_test_memory_session_t();
    session.client_endpoint.link=&session.link;
    session.client_endpoint.from_a=true;
    session.server_endpoint.link=&session.link;
    session.server_endpoint.from_a=false;

    htls_certificate_t chain[9];
    for(size_t i=0; i<9; i++)
    {
        chain[i].der=certificate->certificate.data();
        chain[i].length=certificate->certificate.size();
    }

    htls_config_t client_config;
    memset(&client_config,0,sizeof(client_config));
    client_config.role=HTLS_ROLE_CLIENT;
    client_config.trust_anchor=certificate->certificate.data();
    client_config.trust_anchor_length=certificate->certificate.size();
    client_config.server_name="localhost";
    client_config.read_callback=htls_test_memory_read;
    client_config.write_callback=htls_test_memory_write;
    client_config.io_usr=&session.client_endpoint;

    htls_config_t server_config;
    memset(&server_config,0,sizeof(server_config));
    server_config.role=HTLS_ROLE_SERVER;
    server_config.certificate=certificate->certificate.data();
    server_config.certificate_length=certificate->certificate.size();
    server_config.certificate_chain=chain;
    server_config.certificate_chain_count=9;
    server_config.rsa_n=certificate->rsa_n.data();
    server_config.rsa_n_length=certificate->rsa_n.size();
    server_config.rsa_e=certificate->rsa_e.data();
    server_config.rsa_e_length=certificate->rsa_e.size();
    server_config.rsa_d=certificate->rsa_d.data();
    server_config.rsa_d_length=certificate->rsa_d.size();
            HTLS_TEST_SET_RSA_CRT(server_config,*certificate);
    server_config.read_callback=htls_test_memory_read;
    server_config.write_callback=htls_test_memory_write;
    server_config.io_usr=&session.server_endpoint;

    session.client=htls_context_create(&client_config);
    session.server=htls_context_create(&server_config);
    bool ok=(session.client!=NULL) && (session.server!=NULL);
    htls_result_t result=ok?htls_test_memory_drive_client_error(session.client,session.server):HTLS_ERROR;
    ok=ok && (result==HTLS_ERROR)
       && (htls_get_error(session.client)==HTLS_ERROR_CERTIFICATE_CHAIN_TOO_LONG);
    htls_test_memory_session_free(&session);
    return ok;
}

static bool htls_test_memory_handshake_too_large(const htls_test_certificate_t *certificate)
{
    htls_test_memory_session_t session;
    session=htls_test_memory_session_t();
    session.client_endpoint.link=&session.link;
    session.client_endpoint.from_a=true;
    session.server_endpoint.link=&session.link;
    session.server_endpoint.from_a=false;

    htls_config_t client_config;
    memset(&client_config,0,sizeof(client_config));
    client_config.role=HTLS_ROLE_CLIENT;
    client_config.trust_anchor=certificate->certificate.data();
    client_config.trust_anchor_length=certificate->certificate.size();
    client_config.server_name="localhost";
    htls_config_set_buffer_sizes(&client_config,512,512);
    client_config.read_callback=htls_test_memory_read;
    client_config.write_callback=htls_test_memory_write;
    client_config.io_usr=&session.client_endpoint;

    htls_config_t server_config;
    memset(&server_config,0,sizeof(server_config));
    server_config.role=HTLS_ROLE_SERVER;
    server_config.certificate=certificate->certificate.data();
    server_config.certificate_length=certificate->certificate.size();
    server_config.rsa_n=certificate->rsa_n.data();
    server_config.rsa_n_length=certificate->rsa_n.size();
    server_config.rsa_e=certificate->rsa_e.data();
    server_config.rsa_e_length=certificate->rsa_e.size();
    server_config.rsa_d=certificate->rsa_d.data();
    server_config.rsa_d_length=certificate->rsa_d.size();
            HTLS_TEST_SET_RSA_CRT(server_config,*certificate);
    server_config.read_callback=htls_test_memory_read;
    server_config.write_callback=htls_test_memory_write;
    server_config.io_usr=&session.server_endpoint;

    session.client=htls_context_create(&client_config);
    session.server=htls_context_create(&server_config);
    bool ok=(session.client!=NULL) && (session.server!=NULL);
    htls_result_t result=ok?htls_test_memory_drive_client_error(session.client,session.server):HTLS_ERROR;
    ok=ok && (result==HTLS_ERROR)
       && (htls_get_error(session.client)==HTLS_ERROR_HANDSHAKE_TOO_LARGE);
    htls_test_memory_session_free(&session);
    return ok;
}

static bool htls_test_memory_record_too_large(const htls_test_certificate_t *certificate)
{
    htls_test_memory_session_t session;
    session=htls_test_memory_session_t();
    session.client_endpoint.link=&session.link;
    session.client_endpoint.from_a=true;
    session.server_endpoint.link=&session.link;
    session.server_endpoint.from_a=false;

    htls_config_t client_config;
    memset(&client_config,0,sizeof(client_config));
    client_config.role=HTLS_ROLE_CLIENT;
    client_config.read_callback=htls_test_memory_read;
    client_config.write_callback=htls_test_memory_write;
    client_config.io_usr=&session.client_endpoint;

    htls_config_t server_config;
    memset(&server_config,0,sizeof(server_config));
    server_config.role=HTLS_ROLE_SERVER;
    server_config.certificate=certificate->certificate.data();
    server_config.certificate_length=certificate->certificate.size();
    server_config.rsa_n=certificate->rsa_n.data();
    server_config.rsa_n_length=certificate->rsa_n.size();
    server_config.rsa_e=certificate->rsa_e.data();
    server_config.rsa_e_length=certificate->rsa_e.size();
    server_config.rsa_d=certificate->rsa_d.data();
    server_config.rsa_d_length=certificate->rsa_d.size();
            HTLS_TEST_SET_RSA_CRT(server_config,*certificate);
    server_config.read_callback=htls_test_memory_read;
    server_config.write_callback=htls_test_memory_write;
    server_config.io_usr=&session.server_endpoint;

    session.client=htls_context_create(&client_config);
    session.server=htls_context_create(&server_config);
    bool ok=(session.client!=NULL) && (session.server!=NULL);
    if(ok)
    {
        static const size_t oversized_record_length=16384+1;
        session.link.a_to_b.resize(5+oversized_record_length,0);
        session.link.a_to_b[0]=22;
        session.link.a_to_b[1]=0x03;
        session.link.a_to_b[2]=0x03;
        session.link.a_to_b[3]=(uint8_t)(oversized_record_length>>8);
        session.link.a_to_b[4]=(uint8_t)oversized_record_length;
        htls_result_t result=htls_connect(session.server);
        ok=(result==HTLS_ERROR)
           && (htls_get_error(session.server)==HTLS_ERROR_RECORD_TOO_LARGE);
    }
    htls_test_memory_session_free(&session);
    return ok;
}

static bool htls_test_memory_hostname_optional(const htls_test_certificate_t *certificate)
{
    htls_test_memory_session_t session;
    bool ok=htls_test_memory_session_init(&session,certificate,"other.example",HTLS_VERIFY_DEFAULT,false,NULL,0);
    ok=ok && htls_test_memory_session_connect(&session);
    if(ok)
    {
        uint8_t buffer[8];
        ok=htls_test_write_all(session.client,(const uint8_t *)"ping",4);
        ok=ok && htls_test_read_all(session.server,buffer,4) && (memcmp(buffer,"ping",4)==0);
    }
    htls_test_memory_session_free(&session);
    return ok;
}

static bool htls_test_memory_cipher_setter_order(const htls_test_certificate_t *certificate)
{
    static const uint16_t suites[]= {HTLS_CIPHER_RSA_AES128_SHA};
    htls_test_memory_session_t session;
    session=htls_test_memory_session_t();
    session.client_endpoint.link=&session.link;
    session.client_endpoint.from_a=true;
    session.server_endpoint.link=&session.link;
    session.server_endpoint.from_a=false;

    htls_config_t client_config;
    htls_config_init(&client_config,HTLS_ROLE_CLIENT);
    htls_config_set_io(&client_config,htls_test_memory_read,htls_test_memory_write,&session.client_endpoint);
    htls_config_set_verify(&client_config,HTLS_VERIFY_PEER,certificate->certificate.data(),certificate->certificate.size(),"localhost",true);
    htls_config_set_cipher_suite(&client_config,HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256);
    htls_config_set_cipher_suites(&client_config,suites,sizeof(suites)/sizeof(suites[0]));

    htls_config_t server_config;
    htls_config_init(&server_config,HTLS_ROLE_SERVER);
    htls_config_set_io(&server_config,htls_test_memory_read,htls_test_memory_write,&session.server_endpoint);
    htls_config_set_certificate(&server_config,certificate->certificate.data(),certificate->certificate.size(),NULL,0);
    htls_config_set_rsa_private_key(&server_config,
                                    certificate->rsa_n.data(),certificate->rsa_n.size(),
                                    certificate->rsa_e.data(),certificate->rsa_e.size(),
                                    certificate->rsa_d.data(),certificate->rsa_d.size());
    htls_config_set_cipher_suite(&server_config,HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256);
    htls_config_set_cipher_suites(&server_config,suites,sizeof(suites)/sizeof(suites[0]));

    session.client=htls_context_create(&client_config);
    session.server=htls_context_create(&server_config);
    bool ok=(session.client!=NULL) && (session.server!=NULL);
    ok=ok && htls_test_memory_session_connect(&session);
    if(ok)
    {
        ok=(htls_get_cipher_suite(session.client)==HTLS_CIPHER_RSA_AES128_SHA)
           && (htls_get_cipher_suite(session.server)==HTLS_CIPHER_RSA_AES128_SHA);
        uint8_t buffer[8];
        ok=ok && htls_test_write_all(session.client,(const uint8_t *)"ping",4);
        ok=ok && htls_test_read_all(session.server,buffer,4) && (memcmp(buffer,"ping",4)==0);
    }
    htls_test_memory_session_free(&session);
    return ok;
}

static bool htls_test_memory_pair(const htls_test_certificate_t *certificate)
{
    htls_test_memory_session_t session;
    bool ok=htls_test_memory_session_init(&session,certificate,"localhost",HTLS_VERIFY_DEFAULT,false,NULL,0);
    ok=ok && htls_test_memory_session_connect(&session);
    if(ok)
    {
        ok=htls_test_write_all(session.client,(const uint8_t *)"hello",5);
        uint8_t buffer[8];
        ok=ok && htls_test_read_all(session.server,buffer,5) && (memcmp(buffer,"hello",5)==0);
        ok=ok && htls_test_write_all(session.server,(const uint8_t *)"world",5);
        ok=ok && htls_test_read_all(session.client,buffer,5) && (memcmp(buffer,"world",5)==0);
    }
    htls_test_memory_session_free(&session);
    return ok;
}

static bool htls_test_memory_record_size_limit(const htls_test_certificate_t *certificate)
{
    htls_test_memory_session_t session;
    bool ok=htls_test_memory_session_init(&session,certificate,"localhost",HTLS_VERIFY_DEFAULT,false,NULL,0,1024,4096);
    ok=ok && htls_test_memory_session_connect(&session);
    if(ok)
    {
        std::vector<uint8_t> outgoing(3000);
        std::vector<uint8_t> incoming(3000);
        for(size_t i=0; i<outgoing.size(); i++)
        {
            outgoing[i]=(uint8_t)(i*37+11);
        }
        ok=htls_test_write_all(session.client,outgoing.data(),outgoing.size());
        ok=ok && htls_test_read_all(session.server,incoming.data(),incoming.size())
                && (memcmp(outgoing.data(),incoming.data(),outgoing.size())==0);
    }
    htls_test_memory_session_free(&session);
    return ok;
}

static bool htls_test_memory_hostname_mismatch(const htls_test_certificate_t *certificate)
{
    htls_test_memory_session_t session;
    if(!htls_test_memory_session_init(&session,certificate,"wrong.example",HTLS_VERIFY_PEER,true,NULL,0))
    {
        htls_test_memory_session_free(&session);
        return false;
    }
    bool ok=false;
    for(int i=0; i<200000; i++)
    {
        htls_result_t result=htls_connect(session.client);
        if(result==HTLS_ERROR)
        {
            ok=(htls_get_error(session.client)==HTLS_ERROR_HOSTNAME_MISMATCH);
            break;
        }
        if((result!=HTLS_OK) && (result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE))
        {
            break;
        }
        (void)htls_connect(session.server);
    }
    htls_test_memory_session_free(&session);
    return ok;
}

static bool htls_test_memory_bad_mac(const htls_test_certificate_t *certificate)
{
    htls_test_memory_session_t session;
    bool ok=htls_test_memory_session_init(&session,certificate,"localhost",HTLS_VERIFY_DEFAULT,false,NULL,0);
    ok=ok && htls_test_memory_session_connect(&session);
    if(ok)
    {
        session.link.corrupt_client_record=true;
        ok=htls_test_write_all(session.client,(const uint8_t *)"hello",5);
        uint8_t buffer[8];
        size_t read_length=0;
        htls_result_t result=htls_read(session.server,buffer,sizeof(buffer),&read_length);
        ok=ok && (result==HTLS_ERROR) && (htls_get_error(session.server)==HTLS_ERROR_DECRYPT);
    }
    htls_test_memory_session_free(&session);
    return ok;
}

typedef struct
{
    uint8_t data[64];
    size_t length;
}   htls_test_ocsp_capture_t;

static void htls_test_ocsp_response_callback(htls_context_t *context,const uint8_t *response,size_t response_length,void *usr)
{
    (void)context;
    htls_test_ocsp_capture_t *capture=(htls_test_ocsp_capture_t *)usr;
    capture->length=response_length;
    if(capture->length>sizeof(capture->data))
    {
        capture->length=sizeof(capture->data);
    }
    memcpy(capture->data,response,capture->length);
}

static bool htls_test_memory_client_auth_ecdsa(const htls_test_certificate_t *certificate,bool require_ca_match=false)
{
    htls_test_memory_session_t session;
    session=htls_test_memory_session_t();
    session.client_endpoint.link=&session.link;
    session.client_endpoint.from_a=true;
    session.server_endpoint.link=&session.link;
    session.server_endpoint.from_a=false;

    htls_certificate_t client_chain;
    client_chain.der=certificate->ec_certificate.data();
    client_chain.length=certificate->ec_certificate.size();
    htls_certificate_t client_trust_anchor;
    client_trust_anchor.der=certificate->ec_certificate.data();
    client_trust_anchor.length=certificate->ec_certificate.size();

    htls_config_t client_config;
    memset(&client_config,0,sizeof(client_config));
    client_config.role=HTLS_ROLE_CLIENT;
    client_config.trust_anchor=certificate->certificate.data();
    client_config.trust_anchor_length=certificate->certificate.size();
    client_config.server_name="localhost";
    client_config.certificate=certificate->ec_certificate.data();
    client_config.certificate_length=certificate->ec_certificate.size();
    client_config.certificate_chain=&client_chain;
    client_config.certificate_chain_count=1;
    client_config.ec_curve=HTLS_EC_CURVE_P256;
    client_config.ec_private_key=certificate->ec_private_key.data();
    client_config.ec_private_key_length=certificate->ec_private_key.size();
    client_config.read_callback=htls_test_memory_read;
    client_config.write_callback=htls_test_memory_write;
    client_config.io_usr=&session.client_endpoint;

    htls_config_t server_config;
    memset(&server_config,0,sizeof(server_config));
    server_config.role=HTLS_ROLE_SERVER;
    server_config.certificate=certificate->certificate.data();
    server_config.certificate_length=certificate->certificate.size();
    server_config.rsa_n=certificate->rsa_n.data();
    server_config.rsa_n_length=certificate->rsa_n.size();
    server_config.rsa_e=certificate->rsa_e.data();
    server_config.rsa_e_length=certificate->rsa_e.size();
    server_config.rsa_d=certificate->rsa_d.data();
    server_config.rsa_d_length=certificate->rsa_d.size();
            HTLS_TEST_SET_RSA_CRT(server_config,*certificate);
    server_config.request_client_certificate=true;
    server_config.require_client_certificate=true;
    server_config.require_client_ca_match=require_ca_match;
    server_config.client_trust_anchors=&client_trust_anchor;
    server_config.client_trust_anchor_count=1;
    server_config.read_callback=htls_test_memory_read;
    server_config.write_callback=htls_test_memory_write;
    server_config.io_usr=&session.server_endpoint;

    session.client=htls_context_create(&client_config);
    session.server=htls_context_create(&server_config);
    bool ok=(session.client!=NULL) && (session.server!=NULL);
    ok=ok && htls_test_memory_session_connect(&session);
    if(ok)
    {
        uint8_t buffer[8];
        ok=htls_test_write_all(session.client,(const uint8_t *)"ping",4);
        ok=ok && htls_test_read_all(session.server,buffer,4) && (memcmp(buffer,"ping",4)==0);
        ok=ok && htls_test_write_all(session.server,(const uint8_t *)"pong",4);
        ok=ok && htls_test_read_all(session.client,buffer,4) && (memcmp(buffer,"pong",4)==0);
    }
    htls_test_memory_session_free(&session);
    return ok;
}

typedef struct
{
    char server_name[256];
}   htls_test_sni_capture_t;

static bool htls_test_sni_callback(htls_context_t *context,const char *server_name,void *usr)
{
    (void)context;
    htls_test_sni_capture_t *capture=(htls_test_sni_capture_t *)usr;
    snprintf(capture->server_name,sizeof(capture->server_name),"%s",server_name);
    return true;
}

static bool htls_test_memory_alpn_sni(const htls_test_certificate_t *certificate)
{
    static const char *alpn_protocols[]={"h2","http/1.1"};
    htls_test_memory_session_t session;
    session=htls_test_memory_session_t();
    session.client_endpoint.link=&session.link;
    session.client_endpoint.from_a=true;
    session.server_endpoint.link=&session.link;
    session.server_endpoint.from_a=false;
    htls_test_sni_capture_t capture;
    memset(&capture,0,sizeof(capture));

    htls_config_t client_config;
    memset(&client_config,0,sizeof(client_config));
    client_config.role=HTLS_ROLE_CLIENT;
    client_config.trust_anchor=certificate->certificate.data();
    client_config.trust_anchor_length=certificate->certificate.size();
    client_config.server_name="localhost";
    client_config.alpn_protocols=alpn_protocols;
    client_config.alpn_protocol_count=sizeof(alpn_protocols)/sizeof(alpn_protocols[0]);
    client_config.read_callback=htls_test_memory_read;
    client_config.write_callback=htls_test_memory_write;
    client_config.io_usr=&session.client_endpoint;

    htls_config_t server_config;
    memset(&server_config,0,sizeof(server_config));
    server_config.role=HTLS_ROLE_SERVER;
    server_config.certificate=certificate->certificate.data();
    server_config.certificate_length=certificate->certificate.size();
    server_config.rsa_n=certificate->rsa_n.data();
    server_config.rsa_n_length=certificate->rsa_n.size();
    server_config.rsa_e=certificate->rsa_e.data();
    server_config.rsa_e_length=certificate->rsa_e.size();
    server_config.rsa_d=certificate->rsa_d.data();
    server_config.rsa_d_length=certificate->rsa_d.size();
            HTLS_TEST_SET_RSA_CRT(server_config,*certificate);
    server_config.alpn_protocols=alpn_protocols;
    server_config.alpn_protocol_count=sizeof(alpn_protocols)/sizeof(alpn_protocols[0]);
    server_config.sni_callback=htls_test_sni_callback;
    server_config.sni_usr=&capture;
    server_config.read_callback=htls_test_memory_read;
    server_config.write_callback=htls_test_memory_write;
    server_config.io_usr=&session.server_endpoint;

    session.client=htls_context_create(&client_config);
    session.server=htls_context_create(&server_config);
    bool ok=(session.client!=NULL) && (session.server!=NULL);
    ok=ok && htls_test_memory_session_connect(&session);
    if(ok)
    {
        const char *client_alpn=htls_get_alpn_protocol(session.client);
        const char *server_alpn=htls_get_alpn_protocol(session.server);
        const char *server_name=htls_get_server_name(session.server);
        ok=(client_alpn!=NULL) && (strcmp(client_alpn,"h2")==0)
           && (server_alpn!=NULL) && (strcmp(server_alpn,"h2")==0)
           && (server_name!=NULL) && (strcmp(server_name,"localhost")==0)
           && (strcmp(capture.server_name,"localhost")==0);
        uint8_t buffer[8];
        ok=ok && htls_test_write_all(session.client,(const uint8_t *)"ping",4);
        ok=ok && htls_test_read_all(session.server,buffer,4) && (memcmp(buffer,"ping",4)==0);
    }
    htls_test_memory_session_free(&session);
    return ok;
}

static bool htls_test_memory_ocsp_stapling(const htls_test_certificate_t *certificate)
{
    static const uint8_t ocsp_response[]= {0x30,0x03,0x0a,0x01,0x00};
    htls_test_memory_session_t session;
    session=htls_test_memory_session_t();
    session.client_endpoint.link=&session.link;
    session.client_endpoint.from_a=true;
    session.server_endpoint.link=&session.link;
    session.server_endpoint.from_a=false;

    htls_test_ocsp_capture_t capture;
    memset(&capture,0,sizeof(capture));

    htls_config_t client_config;
    memset(&client_config,0,sizeof(client_config));
    client_config.role=HTLS_ROLE_CLIENT;
    client_config.trust_anchor=certificate->certificate.data();
    client_config.trust_anchor_length=certificate->certificate.size();
    client_config.server_name="localhost";
    client_config.request_ocsp_stapling=true;
    client_config.ocsp_response_callback=htls_test_ocsp_response_callback;
    client_config.ocsp_response_usr=&capture;
    client_config.read_callback=htls_test_memory_read;
    client_config.write_callback=htls_test_memory_write;
    client_config.io_usr=&session.client_endpoint;

    htls_config_t server_config;
    memset(&server_config,0,sizeof(server_config));
    server_config.role=HTLS_ROLE_SERVER;
    server_config.certificate=certificate->certificate.data();
    server_config.certificate_length=certificate->certificate.size();
    server_config.rsa_n=certificate->rsa_n.data();
    server_config.rsa_n_length=certificate->rsa_n.size();
    server_config.rsa_e=certificate->rsa_e.data();
    server_config.rsa_e_length=certificate->rsa_e.size();
    server_config.rsa_d=certificate->rsa_d.data();
    server_config.rsa_d_length=certificate->rsa_d.size();
            HTLS_TEST_SET_RSA_CRT(server_config,*certificate);
    server_config.ocsp_response=ocsp_response;
    server_config.ocsp_response_length=sizeof(ocsp_response);
    server_config.read_callback=htls_test_memory_read;
    server_config.write_callback=htls_test_memory_write;
    server_config.io_usr=&session.server_endpoint;

    session.client=htls_context_create(&client_config);
    session.server=htls_context_create(&server_config);
    bool ok=(session.client!=NULL) && (session.server!=NULL);
    ok=ok && htls_test_memory_session_connect(&session);
    ok=ok && (capture.length==sizeof(ocsp_response)) && (memcmp(capture.data,ocsp_response,sizeof(ocsp_response))==0);
    if(ok)
    {
        uint8_t buffer[8];
        ok=htls_test_write_all(session.client,(const uint8_t *)"ping",4);
        ok=ok && htls_test_read_all(session.server,buffer,4) && (memcmp(buffer,"ping",4)==0);
    }
    htls_test_memory_session_free(&session);
    return ok;
}

static std::mutex htls_test_session_cache_mutex;
static std::atomic<int> htls_test_session_cache_lock_count(0);

static void htls_test_session_cache_lock(void *usr)
{
    ((std::mutex *)usr)->lock();
    htls_test_session_cache_lock_count++;
}

static void htls_test_session_cache_unlock(void *usr)
{
    ((std::mutex *)usr)->unlock();
}

static bool htls_test_memory_session_resumption(const htls_test_certificate_t *certificate)
{
    htls_session_cache_t *cache=htls_session_cache_create(4);
    if(cache==NULL)
    {
        return false;
    }
    htls_session_cache_set_lock(cache,htls_test_session_cache_lock,htls_test_session_cache_unlock,&htls_test_session_cache_mutex);
    bool ok=(htls_session_cache_count(cache)==0);

    htls_test_memory_session_t session;
    for(int round=0; round<3; round++)
    {
        session=htls_test_memory_session_t();
        session.client_endpoint.link=&session.link;
        session.client_endpoint.from_a=true;
        session.server_endpoint.link=&session.link;
        session.server_endpoint.from_a=false;

        htls_config_t client_config;
        htls_config_init(&client_config,HTLS_ROLE_CLIENT);
        htls_config_set_io(&client_config,htls_test_memory_read,htls_test_memory_write,&session.client_endpoint);
        htls_config_set_verify(&client_config,HTLS_VERIFY_PEER,certificate->certificate.data(),certificate->certificate.size(),"localhost",true);
        htls_config_set_session_cache(&client_config,cache);

        htls_config_t server_config;
        htls_config_init(&server_config,HTLS_ROLE_SERVER);
        htls_config_set_io(&server_config,htls_test_memory_read,htls_test_memory_write,&session.server_endpoint);
        htls_config_set_certificate(&server_config,certificate->certificate.data(),certificate->certificate.size(),NULL,0);
        htls_config_set_rsa_private_key(&server_config,
                                        certificate->rsa_n.data(),certificate->rsa_n.size(),
                                        certificate->rsa_e.data(),certificate->rsa_e.size(),
                                        certificate->rsa_d.data(),certificate->rsa_d.size());
        htls_config_set_session_cache(&server_config,cache);

        session.client=htls_context_create(&client_config);
        session.server=htls_context_create(&server_config);
        ok=ok && (session.client!=NULL) && (session.server!=NULL);
        ok=ok && htls_test_memory_session_connect(&session);
        if(round>=1)
        {
            ok=ok && htls_is_session_reused(session.client) && htls_is_session_reused(session.server);
        }
        if(ok)
        {
            uint8_t buffer[8];
            ok=htls_test_write_all(session.client,(const uint8_t *)"ping",4);
            ok=ok && htls_test_read_all(session.server,buffer,4) && (memcmp(buffer,"ping",4)==0);
        }
        htls_test_memory_session_free(&session);
        ok=ok && (htls_session_cache_count(cache)>0);
    }

    htls_session_cache_clear(cache);
    ok=ok && (htls_session_cache_count(cache)==0);
    ok=ok && (htls_test_session_cache_lock_count.load()>0);
    htls_session_cache_free(cache);
    return ok;
}

static bool htls_test_memory_session_resumption_revocation(const htls_test_certificate_t *certificate)
{
    htls_session_cache_t *cache=htls_session_cache_create(4);
    if(cache==NULL)
    {
        return false;
    }
    bool ok=true;
    htls_test_memory_session_t session;
    for(int round=0; round<2; round++)
    {
        session=htls_test_memory_session_t();
        session.client_endpoint.link=&session.link;
        session.client_endpoint.from_a=true;
        session.server_endpoint.link=&session.link;
        session.server_endpoint.from_a=false;

        htls_config_t client_config;
        htls_config_init(&client_config,HTLS_ROLE_CLIENT);
        htls_config_set_io(&client_config,htls_test_memory_read,htls_test_memory_write,&session.client_endpoint);
        htls_config_set_verify(&client_config,HTLS_VERIFY_PEER,certificate->certificate.data(),certificate->certificate.size(),"localhost",true);
        htls_config_set_session_cache(&client_config,cache);
        htls_config_set_revocation(&client_config,HTLS_REVOCATION_CRL_OR_OCSP,true,NULL,0,NULL,0);
        htls_config_set_revocation_max_age(&client_config,3600);

        htls_config_t server_config;
        htls_config_init(&server_config,HTLS_ROLE_SERVER);
        htls_config_set_io(&server_config,htls_test_memory_read,htls_test_memory_write,&session.server_endpoint);
        htls_config_set_certificate(&server_config,certificate->certificate.data(),certificate->certificate.size(),NULL,0);
        htls_config_set_rsa_private_key(&server_config,
                                        certificate->rsa_n.data(),certificate->rsa_n.size(),
                                        certificate->rsa_e.data(),certificate->rsa_e.size(),
                                        certificate->rsa_d.data(),certificate->rsa_d.size());
        htls_config_set_session_cache(&server_config,cache);
        htls_config_set_revocation(&server_config,HTLS_REVOCATION_CRL_OR_OCSP,true,NULL,0,NULL,0);
        htls_config_set_revocation_max_age(&server_config,3600);

        session.client=htls_context_create(&client_config);
        session.server=htls_context_create(&server_config);
        ok=ok && (session.client!=NULL) && (session.server!=NULL);
        ok=ok && htls_test_memory_session_connect(&session);
        if(round==1)
        {
            ok=ok && htls_is_session_reused(session.client) && htls_is_session_reused(session.server);
        }
        htls_test_memory_session_free(&session);
    }
    htls_session_cache_free(cache);
    return ok;
}

static bool htls_test_memory_server_cache_multi_client(const htls_test_certificate_t *certificate)
{
    htls_session_cache_t *client_a_cache=htls_session_cache_create(4);
    htls_session_cache_t *client_b_cache=htls_session_cache_create(4);
    htls_session_cache_t *server_cache=htls_session_cache_create(4);
    if((client_a_cache==NULL) || (client_b_cache==NULL) || (server_cache==NULL))
    {
        if(client_a_cache!=NULL) htls_session_cache_free(client_a_cache);
        if(client_b_cache!=NULL) htls_session_cache_free(client_b_cache);
        if(server_cache!=NULL) htls_session_cache_free(server_cache);
        return false;
    }
    bool ok=true;
    for(int round=0; round<3; round++)
    {
        htls_session_cache_t *client_cache=(round==1)?client_b_cache:client_a_cache;
        htls_test_memory_session_t session;
        session=htls_test_memory_session_t();
        session.client_endpoint.link=&session.link;
        session.client_endpoint.from_a=true;
        session.server_endpoint.link=&session.link;
        session.server_endpoint.from_a=false;

        htls_config_t client_config;
        htls_config_init(&client_config,HTLS_ROLE_CLIENT);
        htls_config_set_io(&client_config,htls_test_memory_read,htls_test_memory_write,&session.client_endpoint);
        htls_config_set_verify(&client_config,HTLS_VERIFY_PEER,certificate->certificate.data(),certificate->certificate.size(),"localhost",true);
        htls_config_set_session_cache(&client_config,client_cache);

        htls_config_t server_config;
        htls_config_init(&server_config,HTLS_ROLE_SERVER);
        htls_config_set_io(&server_config,htls_test_memory_read,htls_test_memory_write,&session.server_endpoint);
        htls_config_set_certificate(&server_config,certificate->certificate.data(),certificate->certificate.size(),NULL,0);
        htls_config_set_rsa_private_key(&server_config,
                                        certificate->rsa_n.data(),certificate->rsa_n.size(),
                                        certificate->rsa_e.data(),certificate->rsa_e.size(),
                                        certificate->rsa_d.data(),certificate->rsa_d.size());
        htls_config_set_session_cache(&server_config,server_cache);

        session.client=htls_context_create(&client_config);
        session.server=htls_context_create(&server_config);
        ok=ok && (session.client!=NULL) && (session.server!=NULL);
        ok=ok && htls_test_memory_session_connect(&session);
        if(round<2)
        {
            ok=ok && !htls_is_session_reused(session.client);
        }
        else
        {
            ok=ok && htls_is_session_reused(session.client);
            ok=ok && htls_is_session_reused(session.server);
        }
        if(round==1)
        {
            ok=ok && (htls_session_cache_count(server_cache)==2);
        }
        htls_test_memory_session_free(&session);
    }
    htls_session_cache_free(client_a_cache);
    htls_session_cache_free(client_b_cache);
    htls_session_cache_free(server_cache);
    return ok;
}

static bool htls_test_memory_session_expiration(const htls_test_certificate_t *certificate)
{
    htls_session_cache_t *cache=htls_session_cache_create(4);
    if(cache==NULL)
    {
        return false;
    }
    htls_session_cache_set_timeout(cache,1);
    bool ok=true;
    for(int round=0; round<3; round++)
    {
        if(round==1)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(2100));
        }
        htls_test_memory_session_t session;
        session=htls_test_memory_session_t();
        session.client_endpoint.link=&session.link;
        session.client_endpoint.from_a=true;
        session.server_endpoint.link=&session.link;
        session.server_endpoint.from_a=false;

        htls_config_t client_config;
        htls_config_init(&client_config,HTLS_ROLE_CLIENT);
        htls_config_set_io(&client_config,htls_test_memory_read,htls_test_memory_write,&session.client_endpoint);
        htls_config_set_verify(&client_config,HTLS_VERIFY_PEER,certificate->certificate.data(),certificate->certificate.size(),"localhost",true);
        htls_config_set_session_cache(&client_config,cache);

        htls_config_t server_config;
        htls_config_init(&server_config,HTLS_ROLE_SERVER);
        htls_config_set_io(&server_config,htls_test_memory_read,htls_test_memory_write,&session.server_endpoint);
        htls_config_set_certificate(&server_config,certificate->certificate.data(),certificate->certificate.size(),NULL,0);
        htls_config_set_rsa_private_key(&server_config,
                                        certificate->rsa_n.data(),certificate->rsa_n.size(),
                                        certificate->rsa_e.data(),certificate->rsa_e.size(),
                                        certificate->rsa_d.data(),certificate->rsa_d.size());
        htls_config_set_session_cache(&server_config,cache);

        session.client=htls_context_create(&client_config);
        session.server=htls_context_create(&server_config);
        ok=ok && (session.client!=NULL) && (session.server!=NULL);
        ok=ok && htls_test_memory_session_connect(&session);
        if(round==0)
        {
            ok=ok && (htls_session_cache_count(cache)>0);
        }
        else if(round==1)
        {
            ok=ok && !htls_is_session_reused(session.client);
            ok=ok && !htls_is_session_reused(session.server);
        }
        else
        {
            ok=ok && htls_is_session_reused(session.client);
            ok=ok && htls_is_session_reused(session.server);
        }
        htls_test_memory_session_free(&session);
    }
    htls_session_cache_free(cache);
    return ok;
}

static bool htls_test_memory_session_capacity(const htls_test_certificate_t *certificate)
{
    htls_session_cache_t *client_cache=htls_session_cache_create(1);
    htls_session_cache_t *server_cache=htls_session_cache_create(1);
    if((client_cache==NULL) || (server_cache==NULL))
    {
        if(client_cache!=NULL) htls_session_cache_free(client_cache);
        if(server_cache!=NULL) htls_session_cache_free(server_cache);
        return false;
    }
    static const char *names[3]={"localhost","localhost2","localhost"};
    bool ok=true;
    for(int round=0; round<3; round++)
    {
        htls_test_memory_session_t session;
        session=htls_test_memory_session_t();
        session.client_endpoint.link=&session.link;
        session.client_endpoint.from_a=true;
        session.server_endpoint.link=&session.link;
        session.server_endpoint.from_a=false;

        htls_config_t client_config;
        htls_config_init(&client_config,HTLS_ROLE_CLIENT);
        htls_config_set_io(&client_config,htls_test_memory_read,htls_test_memory_write,&session.client_endpoint);
        htls_config_set_verify(&client_config,HTLS_VERIFY_PEER,certificate->certificate.data(),certificate->certificate.size(),names[round],false);
        htls_config_set_session_cache(&client_config,client_cache);

        htls_config_t server_config;
        htls_config_init(&server_config,HTLS_ROLE_SERVER);
        htls_config_set_io(&server_config,htls_test_memory_read,htls_test_memory_write,&session.server_endpoint);
        htls_config_set_certificate(&server_config,certificate->certificate.data(),certificate->certificate.size(),NULL,0);
        htls_config_set_rsa_private_key(&server_config,
                                        certificate->rsa_n.data(),certificate->rsa_n.size(),
                                        certificate->rsa_e.data(),certificate->rsa_e.size(),
                                        certificate->rsa_d.data(),certificate->rsa_d.size());
        htls_config_set_session_cache(&server_config,server_cache);

        session.client=htls_context_create(&client_config);
        session.server=htls_context_create(&server_config);
        ok=ok && (session.client!=NULL) && (session.server!=NULL);
        ok=ok && htls_test_memory_session_connect(&session);
        if(round==0)
        {
            ok=ok && !htls_is_session_reused(session.client);
        }
        else if(round==1)
        {
            ok=ok && !htls_is_session_reused(session.client);
        }
        else
        {
            /* 容量为1,前两个会话已被淘汰,第三次不能恢复。 */
            ok=ok && !htls_is_session_reused(session.client);
            ok=ok && !htls_is_session_reused(session.server);
        }
        ok=ok && (htls_session_cache_count(client_cache)==1);
        ok=ok && (htls_session_cache_count(server_cache)==1);
        htls_test_memory_session_free(&session);
    }
    htls_session_cache_free(client_cache);
    htls_session_cache_free(server_cache);
    return ok;
}

static bool htls_test_memory_resumption_fallback(const htls_test_certificate_t *certificate)
{
    static const uint8_t ticket_key[16]=
    {
        0x30,0x31,0x32,0x33,0x34,0x35,0x36,0x37,
        0x38,0x39,0x3a,0x3b,0x3c,0x3d,0x3e,0x3f
    };
    htls_session_cache_t *cache=htls_session_cache_create(4);
    if(cache==NULL)
    {
        return false;
    }
    bool ok=true;
    for(int round=0; round<2; round++)
    {
        htls_test_memory_session_t session;
        session=htls_test_memory_session_t();
        session.client_endpoint.link=&session.link;
        session.client_endpoint.from_a=true;
        session.server_endpoint.link=&session.link;
        session.server_endpoint.from_a=false;

        htls_config_t client_config;
        htls_config_init(&client_config,HTLS_ROLE_CLIENT);
        htls_config_set_io(&client_config,htls_test_memory_read,htls_test_memory_write,&session.client_endpoint);
        htls_config_set_verify(&client_config,HTLS_VERIFY_PEER,certificate->certificate.data(),certificate->certificate.size(),"localhost",true);
        htls_config_set_session_ticket(&client_config,true,NULL,0);
        htls_config_set_session_cache(&client_config,cache);

        htls_config_t server_config;
        htls_config_init(&server_config,HTLS_ROLE_SERVER);
        htls_config_set_io(&server_config,htls_test_memory_read,htls_test_memory_write,&session.server_endpoint);
        htls_config_set_certificate(&server_config,certificate->certificate.data(),certificate->certificate.size(),NULL,0);
        htls_config_set_rsa_private_key(&server_config,
                                        certificate->rsa_n.data(),certificate->rsa_n.size(),
                                        certificate->rsa_e.data(),certificate->rsa_e.size(),
                                        certificate->rsa_d.data(),certificate->rsa_d.size());
        if(round==0)
        {
            htls_config_set_session_ticket(&server_config,false,ticket_key,sizeof(ticket_key));
        }

        session.client=htls_context_create(&client_config);
        session.server=htls_context_create(&server_config);
        ok=ok && (session.client!=NULL) && (session.server!=NULL);
        ok=ok && htls_test_memory_session_connect(&session);
        if(round==1)
        {
            /* 服务器无法恢复时必须拒绝回显会话ID并完成完整握手。 */
            ok=ok && !htls_is_session_reused(session.client);
            ok=ok && !htls_is_session_reused(session.server);
        }
        htls_test_memory_session_free(&session);
    }
    htls_session_cache_free(cache);
    return ok;
}

static bool htls_test_memory_session_invalidate(const htls_test_certificate_t *certificate)
{
    static const uint8_t ticket_key[16]=
    {
        0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,
        0x18,0x19,0x1a,0x1b,0x1c,0x1d,0x1e,0x1f
    };
    htls_session_cache_t *cache=htls_session_cache_create(4);
    if(cache==NULL)
    {
        return false;
    }
    bool ok=true;

    for(int round=0; round<4; round++)
    {
        htls_test_memory_session_t session;
        session=htls_test_memory_session_t();
        session.client_endpoint.link=&session.link;
        session.client_endpoint.from_a=true;
        session.server_endpoint.link=&session.link;
        session.server_endpoint.from_a=false;

        htls_config_t client_config;
        htls_config_init(&client_config,HTLS_ROLE_CLIENT);
        htls_config_set_io(&client_config,htls_test_memory_read,htls_test_memory_write,&session.client_endpoint);
        if(round==1)
        {
            /* 错误的信任锚使客户端在恢复尝试后的完整握手中失败。 */
            htls_config_set_verify(&client_config,HTLS_VERIFY_PEER,
                                   certificate->ec_certificate.data(),certificate->ec_certificate.size(),
                                   "localhost",true);
        }
        else
        {
            htls_config_set_verify(&client_config,HTLS_VERIFY_PEER,
                                   certificate->certificate.data(),certificate->certificate.size(),
                                   "localhost",true);
        }
        htls_config_set_session_ticket(&client_config,true,NULL,0);
        htls_config_set_session_cache(&client_config,cache);

        htls_config_t server_config;
        htls_config_init(&server_config,HTLS_ROLE_SERVER);
        htls_config_set_io(&server_config,htls_test_memory_read,htls_test_memory_write,&session.server_endpoint);
        htls_config_set_certificate(&server_config,certificate->certificate.data(),certificate->certificate.size(),NULL,0);
        htls_config_set_rsa_private_key(&server_config,
                                        certificate->rsa_n.data(),certificate->rsa_n.size(),
                                        certificate->rsa_e.data(),certificate->rsa_e.size(),
                                        certificate->rsa_d.data(),certificate->rsa_d.size());
        if(round!=1)
        {
            htls_config_set_session_ticket(&server_config,false,ticket_key,sizeof(ticket_key));
        }

        session.client=htls_context_create(&client_config);
        session.server=htls_context_create(&server_config);
        ok=ok && (session.client!=NULL) && (session.server!=NULL);
        bool connected=ok && htls_test_memory_session_connect(&session);
        if((round==0) || (round==2))
        {
            ok=ok && connected;
            ok=ok && (htls_session_cache_count(cache)==1);
        }
        else if(round==1)
        {
            ok=ok && !connected;
            ok=ok && (htls_get_error(session.client)==HTLS_ERROR_BAD_CERTIFICATE);
            ok=ok && (htls_session_cache_count(cache)==0);
        }
        else
        {
            ok=ok && htls_session_cache_remove_by_host(cache,"localhost");
            ok=ok && (htls_session_cache_count(cache)==0);
        }
        htls_test_memory_session_free(&session);
    }
    htls_session_cache_free(cache);
    return ok;
}

static bool htls_test_memory_session_ticket(const htls_test_certificate_t *certificate)
{
    static const uint8_t ticket_key[16]=
    {
        0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,
        0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f
    };
    htls_session_cache_t *cache=htls_session_cache_create(4);
    if(cache==NULL)
    {
        return false;
    }
    bool ok=true;
    htls_test_memory_session_t session;
    for(int round=0; round<3; round++)
    {
        session=htls_test_memory_session_t();
        session.client_endpoint.link=&session.link;
        session.client_endpoint.from_a=true;
        session.server_endpoint.link=&session.link;
        session.server_endpoint.from_a=false;

        htls_config_t client_config;
        htls_config_init(&client_config,HTLS_ROLE_CLIENT);
        htls_config_set_io(&client_config,htls_test_memory_read,htls_test_memory_write,&session.client_endpoint);
        htls_config_set_verify(&client_config,HTLS_VERIFY_PEER,certificate->certificate.data(),certificate->certificate.size(),"localhost",true);
        htls_config_set_session_cache(&client_config,cache);
        htls_config_set_session_ticket(&client_config,true,NULL,0);

        htls_config_t server_config;
        htls_config_init(&server_config,HTLS_ROLE_SERVER);
        htls_config_set_io(&server_config,htls_test_memory_read,htls_test_memory_write,&session.server_endpoint);
        htls_config_set_certificate(&server_config,certificate->certificate.data(),certificate->certificate.size(),NULL,0);
        htls_config_set_rsa_private_key(&server_config,
                                        certificate->rsa_n.data(),certificate->rsa_n.size(),
                                        certificate->rsa_e.data(),certificate->rsa_e.size(),
                                        certificate->rsa_d.data(),certificate->rsa_d.size());
        htls_config_set_session_ticket(&server_config,false,ticket_key,sizeof(ticket_key));

        session.client=htls_context_create(&client_config);
        session.server=htls_context_create(&server_config);
        ok=ok && (session.client!=NULL) && (session.server!=NULL);
        ok=ok && htls_test_memory_session_connect(&session);
        if(round==0)
        {
            uint8_t buffer[8];
            size_t read_length=0;
            (void)htls_read(session.client,buffer,sizeof(buffer),&read_length);
        }
        else
        {
            ok=ok && htls_is_session_reused(session.client) && htls_is_session_reused(session.server);
        }
        if(ok)
        {
            uint8_t buffer[8];
            ok=htls_test_write_all(session.client,(const uint8_t *)"ping",4);
            bool read_ok=htls_test_read_all(session.server,buffer,4);
            ok=ok && read_ok && (memcmp(buffer,"ping",4)==0);
        }
        htls_test_memory_session_free(&session);
    }
    htls_session_cache_free(cache);
    return ok;
}

static bool htls_test_memory_session_ticket_rotation(const htls_test_certificate_t *certificate)
{
    static const uint8_t old_ticket_key[16]=
    {
        0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,
        0x18,0x19,0x1a,0x1b,0x1c,0x1d,0x1e,0x1f
    };
    static const uint8_t new_ticket_key[16]=
    {
        0x20,0x21,0x22,0x23,0x24,0x25,0x26,0x27,
        0x28,0x29,0x2a,0x2b,0x2c,0x2d,0x2e,0x2f
    };
    uint8_t rotated_keys[32];
    memcpy(rotated_keys,new_ticket_key,sizeof(new_ticket_key));
    memcpy(rotated_keys+sizeof(new_ticket_key),old_ticket_key,sizeof(old_ticket_key));

    htls_session_cache_t *cache=htls_session_cache_create(4);
    if(cache==NULL)
    {
        return false;
    }
    bool ok=true;
    htls_test_memory_session_t session;
    for(int round=0; round<2; round++)
    {
        session=htls_test_memory_session_t();
        session.client_endpoint.link=&session.link;
        session.client_endpoint.from_a=true;
        session.server_endpoint.link=&session.link;
        session.server_endpoint.from_a=false;

        htls_config_t client_config;
        htls_config_init(&client_config,HTLS_ROLE_CLIENT);
        htls_config_set_io(&client_config,htls_test_memory_read,htls_test_memory_write,&session.client_endpoint);
        htls_config_set_verify(&client_config,HTLS_VERIFY_PEER,certificate->certificate.data(),certificate->certificate.size(),"localhost",true);
        htls_config_set_session_cache(&client_config,cache);
        htls_config_set_session_ticket(&client_config,true,NULL,0);

        htls_config_t server_config;
        htls_config_init(&server_config,HTLS_ROLE_SERVER);
        htls_config_set_io(&server_config,htls_test_memory_read,htls_test_memory_write,&session.server_endpoint);
        htls_config_set_certificate(&server_config,certificate->certificate.data(),certificate->certificate.size(),NULL,0);
        htls_config_set_rsa_private_key(&server_config,
                                        certificate->rsa_n.data(),certificate->rsa_n.size(),
                                        certificate->rsa_e.data(),certificate->rsa_e.size(),
                                        certificate->rsa_d.data(),certificate->rsa_d.size());
        if(round==0)
        {
            htls_config_set_session_ticket(&server_config,false,old_ticket_key,sizeof(old_ticket_key));
        }
        else
        {
            htls_config_set_session_ticket_keys(&server_config,rotated_keys,sizeof(new_ticket_key),2);
        }

        session.client=htls_context_create(&client_config);
        session.server=htls_context_create(&server_config);
        ok=ok && (session.client!=NULL) && (session.server!=NULL);
        ok=ok && htls_test_memory_session_connect(&session);
        if(round==0)
        {
            uint8_t buffer[8];
            size_t read_length=0;
            (void)htls_read(session.client,buffer,sizeof(buffer),&read_length);
        }
        else
        {
            ok=ok && htls_is_session_reused(session.client) && htls_is_session_reused(session.server);
        }
        if(ok)
        {
            uint8_t buffer[8];
            ok=htls_test_write_all(session.client,(const uint8_t *)"ping",4);
            ok=ok && htls_test_read_all(session.server,buffer,4) && (memcmp(buffer,"ping",4)==0);
        }
        htls_test_memory_session_free(&session);
    }
    htls_session_cache_free(cache);
    return ok;
}

static bool htls_test_memory_client_auth(const htls_test_certificate_t *certificate,bool require_only=false)
{
    htls_test_memory_session_t session;
    session=htls_test_memory_session_t();
    session.client_endpoint.link=&session.link;
    session.client_endpoint.from_a=true;
    session.server_endpoint.link=&session.link;
    session.server_endpoint.from_a=false;

    htls_certificate_t client_chain[2];
    client_chain[0].der=certificate->chain_leaf_certificate.data();
    client_chain[0].length=certificate->chain_leaf_certificate.size();
    client_chain[1].der=certificate->chain_intermediate_certificate.data();
    client_chain[1].length=certificate->chain_intermediate_certificate.size();
    htls_certificate_t client_trust_anchor;
    client_trust_anchor.der=certificate->chain_root_certificate.data();
    client_trust_anchor.length=certificate->chain_root_certificate.size();

    htls_config_t client_config;
    memset(&client_config,0,sizeof(client_config));
    client_config.role=HTLS_ROLE_CLIENT;
    client_config.trust_anchor=certificate->certificate.data();
    client_config.trust_anchor_length=certificate->certificate.size();
    client_config.server_name="localhost";
    client_config.certificate=certificate->chain_leaf_certificate.data();
    client_config.certificate_length=certificate->chain_leaf_certificate.size();
    client_config.certificate_chain=client_chain;
    client_config.certificate_chain_count=2;
    client_config.rsa_n=certificate->rsa_n.data();
    client_config.rsa_n_length=certificate->rsa_n.size();
    client_config.rsa_e=certificate->rsa_e.data();
    client_config.rsa_e_length=certificate->rsa_e.size();
    client_config.rsa_d=certificate->rsa_d.data();
    client_config.rsa_d_length=certificate->rsa_d.size();
            HTLS_TEST_SET_RSA_CRT(client_config,*certificate);
    client_config.read_callback=htls_test_memory_read;
    client_config.write_callback=htls_test_memory_write;
    client_config.io_usr=&session.client_endpoint;

    htls_config_t server_config;
    memset(&server_config,0,sizeof(server_config));
    server_config.role=HTLS_ROLE_SERVER;
    server_config.certificate=certificate->certificate.data();
    server_config.certificate_length=certificate->certificate.size();
    server_config.rsa_n=certificate->rsa_n.data();
    server_config.rsa_n_length=certificate->rsa_n.size();
    server_config.rsa_e=certificate->rsa_e.data();
    server_config.rsa_e_length=certificate->rsa_e.size();
    server_config.rsa_d=certificate->rsa_d.data();
    server_config.rsa_d_length=certificate->rsa_d.size();
            HTLS_TEST_SET_RSA_CRT(server_config,*certificate);
    server_config.request_client_certificate=!require_only;
    server_config.require_client_certificate=true;
    server_config.client_trust_anchors=&client_trust_anchor;
    server_config.client_trust_anchor_count=1;
    server_config.read_callback=htls_test_memory_read;
    server_config.write_callback=htls_test_memory_write;
    server_config.io_usr=&session.server_endpoint;

    session.client=htls_context_create(&client_config);
    session.server=htls_context_create(&server_config);
    bool ok=(session.client!=NULL) && (session.server!=NULL);
    ok=ok && htls_test_memory_session_connect(&session);
    if(ok)
    {
        uint8_t buffer[8];
        ok=htls_test_write_all(session.client,(const uint8_t *)"ping",4);
        ok=ok && htls_test_read_all(session.server,buffer,4) && (memcmp(buffer,"ping",4)==0);
        ok=ok && htls_test_write_all(session.server,(const uint8_t *)"pong",4);
        ok=ok && htls_test_read_all(session.client,buffer,4) && (memcmp(buffer,"pong",4)==0);
    }
    htls_test_memory_session_free(&session);
    return ok;
}

static bool htls_test_cipher_restriction(const htls_test_certificate_t *certificate)
{
    static const uint16_t suites[]= {HTLS_CIPHER_RSA_AES128_SHA};
    htls_test_memory_session_t session;
    bool ok=htls_test_memory_session_init(&session,certificate,"localhost",HTLS_VERIFY_DEFAULT,false,suites,1);
    ok=ok && htls_test_memory_session_connect(&session);
    if(ok)
    {
        ok=(htls_get_cipher_suite(session.client)==HTLS_CIPHER_RSA_AES128_SHA)
           && (htls_get_cipher_suite(session.server)==HTLS_CIPHER_RSA_AES128_SHA);
        uint8_t buffer[8];
        ok=ok && htls_test_write_all(session.client,(const uint8_t *)"hello",5);
        ok=ok && htls_test_read_all(session.server,buffer,5) && (memcmp(buffer,"hello",5)==0);
    }
    htls_test_memory_session_free(&session);
    return ok;
}

typedef struct
{
    const uint8_t *data;
    size_t length;
    size_t offset;
}   htls_test_fuzz_io_t;

static int htls_test_fuzz_read(htls_context_t *context,uint8_t *buffer,size_t length)
{
    htls_test_fuzz_io_t *io=(htls_test_fuzz_io_t *)htls_context_get_io_usr(context);
    if(io->offset>=io->length)
    {
        return 0;
    }
    size_t read_length=io->length-io->offset;
    if(read_length>17)
    {
        read_length=17;
    }
    if(read_length>length)
    {
        read_length=length;
    }
    memcpy(buffer,io->data+io->offset,read_length);
    io->offset+=read_length;
    return (int)read_length;
}

static int htls_test_fuzz_write(htls_context_t *context,const uint8_t *buffer,size_t length)
{
    (void)context;
    (void)buffer;
    return (int)length;
}

static bool htls_test_fuzz_smoke(const htls_test_certificate_t *certificate)
{
    for(uint32_t seed=1; seed<=64; seed++)
    {
        uint8_t data[256];
        uint32_t value=seed;
        for(size_t i=0; i<sizeof(data); i++)
        {
            value^=value<<13;
            value^=value>>17;
            value^=value<<5;
            data[i]=(uint8_t)value;
        }
        size_t data_length=(size_t)(seed*3)%sizeof(data);
        htls_test_fuzz_io_t io;
        io.data=data;
        io.length=data_length;
        io.offset=0;

        htls_config_t client_config;
        memset(&client_config,0,sizeof(client_config));
        client_config.role=HTLS_ROLE_CLIENT;
        client_config.verify_mode=HTLS_VERIFY_NONE;
        client_config.read_callback=htls_test_fuzz_read;
        client_config.write_callback=htls_test_fuzz_write;
        client_config.io_usr=&io;
        htls_context_t *context=htls_context_create(&client_config);
        if(context!=NULL)
        {
            for(int i=0; i<8; i++)
            {
                (void)htls_connect(context);
            }
            htls_context_free(context);
        }

        io.offset=0;
        htls_config_t server_config;
        memset(&server_config,0,sizeof(server_config));
        server_config.role=HTLS_ROLE_SERVER;
        server_config.certificate=certificate->certificate.data();
        server_config.certificate_length=certificate->certificate.size();
        server_config.rsa_n=certificate->rsa_n.data();
        server_config.rsa_n_length=certificate->rsa_n.size();
        server_config.rsa_e=certificate->rsa_e.data();
        server_config.rsa_e_length=certificate->rsa_e.size();
        server_config.rsa_d=certificate->rsa_d.data();
        server_config.rsa_d_length=certificate->rsa_d.size();
            HTLS_TEST_SET_RSA_CRT(server_config,*certificate);
        server_config.read_callback=htls_test_fuzz_read;
        server_config.write_callback=htls_test_fuzz_write;
        server_config.io_usr=&io;
        context=htls_context_create(&server_config);
        if(context!=NULL)
        {
            for(int i=0; i<8; i++)
            {
                (void)htls_connect(context);
            }
            htls_context_free(context);
        }
    }
    return true;
}

static bool htls_test_config_and_buffer_api(const htls_test_certificate_t *certificate)
{
    BIO *certificate_bio=BIO_new(BIO_s_mem());
    BIO *private_key_bio=BIO_new(BIO_s_mem());
    bool ok=(certificate_bio!=NULL) && (private_key_bio!=NULL);
    ok=ok && (PEM_write_bio_X509(certificate_bio,certificate->x509)==1);
    ok=ok && (PEM_write_bio_PrivateKey(private_key_bio,certificate->private_key,NULL,NULL,0,NULL,NULL)==1);
    char *certificate_pem=NULL;
    long certificate_pem_length=0;
    char *private_key_pem=NULL;
    long private_key_pem_length=0;
    if(ok)
    {
        certificate_pem_length=BIO_get_mem_data(certificate_bio,&certificate_pem);
        private_key_pem_length=BIO_get_mem_data(private_key_bio,&private_key_pem);
        ok=(certificate_pem!=NULL) && (certificate_pem_length>0) && (private_key_pem!=NULL) && (private_key_pem_length>0);
    }

    htls_credentials_t *credentials=htls_credentials_create();
    ok=ok && (credentials!=NULL);
    ok=ok && htls_credentials_load_certificate_pem(credentials,(const uint8_t *)certificate_pem,(size_t)certificate_pem_length);
    ok=ok && htls_credentials_load_rsa_private_key_pem(credentials,(const uint8_t *)private_key_pem,(size_t)private_key_pem_length);

    htls_test_memory_link_t link;
    link.corrupt_client_record=false;
    htls_test_memory_endpoint_t client_endpoint;
    htls_test_memory_endpoint_t server_endpoint;
    client_endpoint.link=&link;
    client_endpoint.from_a=true;
    server_endpoint.link=&link;
    server_endpoint.from_a=false;

    htls_config_t client_config;
    htls_config_init(&client_config,HTLS_ROLE_CLIENT);
    htls_config_set_io(&client_config,htls_test_memory_read,htls_test_memory_write,&client_endpoint);
    htls_config_set_verify(&client_config,HTLS_VERIFY_PEER,certificate->certificate.data(),certificate->certificate.size(),"localhost",true);
    htls_config_set_protocol(&client_config,0x0303,0x0303,NULL,0);
    htls_config_set_verify_ocsp_stapling(&client_config,false);
    htls_config_set_revocation(&client_config,HTLS_REVOCATION_NONE,true,NULL,0,NULL,0);
    htls_config_set_revocation_max_age(&client_config,3600);
    ok=ok && htls_config_check(&client_config);

    htls_config_t insecure_etm_config=client_config;
    htls_config_set_encrypt_then_mac(&insecure_etm_config,HTLS_ETM_PREFER);
    ok=ok && !htls_config_check(&insecure_etm_config);
    htls_config_set_encrypt_then_mac(&insecure_etm_config,HTLS_ETM_DISABLED);
    ok=ok && !htls_config_check(&insecure_etm_config);

    htls_config_t server_config;
    htls_config_init(&server_config,HTLS_ROLE_SERVER);
    htls_config_set_io(&server_config,htls_test_memory_read,htls_test_memory_write,&server_endpoint);
    htls_config_set_rsa_signature(&server_config,HTLS_RSA_SIGNATURE_AUTO);
    ok=ok && htls_config_set_credentials(&server_config,credentials);
    ok=ok && htls_config_check(&server_config);

    htls_config_t invalid_config;
    htls_config_init(&invalid_config,HTLS_ROLE_CLIENT);
    ok=ok && !htls_config_check(&invalid_config);
    ok=ok && (htls_context_buffer_size(NULL)==0);

    htls_context_t *client=htls_context_create(&client_config);
    size_t buffer_size=htls_context_buffer_size(&server_config);
    size_t alignment=htls_context_alignment();
    std::vector<uint8_t> buffer(buffer_size+alignment);
    uintptr_t aligned_address=((uintptr_t)buffer.data()+alignment-1)&(~(uintptr_t)(alignment-1));
    ok=ok && (client!=NULL);
    ok=ok && (buffer_size>=htls_context_size());
    ok=ok && (htls_context_init(buffer.data(),buffer_size-1,&server_config)==NULL);
    htls_context_t *server=htls_context_init((void *)aligned_address,buffer_size,&server_config);
    ok=ok && (server!=NULL);

    htls_config_t small_config=server_config;
    htls_config_set_buffer_sizes(&small_config,4096,8192);
    size_t small_size=htls_context_buffer_size(&small_config);
    ok=ok && (small_size>=htls_context_size()) && (small_size<buffer_size);
    std::vector<uint8_t> small_buffer(small_size+alignment);
    uintptr_t small_aligned_address=((uintptr_t)small_buffer.data()+alignment-1)&(~(uintptr_t)(alignment-1));
    htls_context_t *small_context=htls_context_init((void *)small_aligned_address,small_size,&small_config);
    ok=ok && (small_context!=NULL);
    if(small_context!=NULL)
    {
        htls_context_deinit(small_context);
    }

    if(ok)
    {
        bool client_connected=false;
        bool server_connected=false;
        for(int i=0; (i<200000) && !(client_connected && server_connected); i++)
        {
            htls_result_t result=htls_connect(client);
            if(result==HTLS_OK) client_connected=true;
            else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE)) { ok=false; break; }
            result=htls_connect(server);
            if(result==HTLS_OK) server_connected=true;
            else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE)) { ok=false; break; }
        }
        ok=ok && client_connected && server_connected;
    }
    if(ok)
    {
        ok=htls_test_write_all(client,(const uint8_t *)"ping",4);
        uint8_t data[8];
        ok=ok && htls_test_read_all(server,data,4) && (memcmp(data,"ping",4)==0);
    }
    if(client!=NULL) htls_context_free(client);
    if(server!=NULL) htls_context_deinit(server);
    htls_credentials_free(credentials);
    BIO_free(certificate_bio);
    BIO_free(private_key_bio);
    return ok;
}

static bool htls_test_config_validation(const htls_test_certificate_t *certificate)
{
    htls_test_memory_link_t link;
    link.corrupt_client_record=false;
    htls_test_memory_endpoint_t endpoint;
    endpoint.link=&link;
    endpoint.from_a=true;

    htls_config_t config;
    memset(&config,0,sizeof(config));
    config.role=HTLS_ROLE_CLIENT;
    config.read_callback=htls_test_memory_read;
    config.write_callback=htls_test_memory_write;
    config.io_usr=&endpoint;

    const uint16_t bad_suite=0x1234;
    config.cipher_suites=&bad_suite;
    config.cipher_suite_count=1;
    htls_context_t *context=htls_context_create(&config);
    bool ok=(context==NULL);
    htls_context_free(context);

    memset(&config,0,sizeof(config));
    config.role=HTLS_ROLE_CLIENT;
    config.read_callback=htls_test_memory_read;
    config.write_callback=htls_test_memory_write;
    config.io_usr=&endpoint;
    config.min_version=0x0301;
    context=htls_context_create(&config);
    ok=ok && (context==NULL);
    htls_context_free(context);

    memset(&config,0,sizeof(config));
    config.role=HTLS_ROLE_CLIENT;
    config.verify_mode=HTLS_VERIFY_PEER;
    config.read_callback=htls_test_memory_read;
    config.write_callback=htls_test_memory_write;
    config.io_usr=&endpoint;
    context=htls_context_create(&config);
    ok=ok && (context==NULL);
    htls_context_free(context);

    memset(&config,0,sizeof(config));
    config.role=HTLS_ROLE_SERVER;
    config.read_callback=htls_test_memory_read;
    config.write_callback=htls_test_memory_write;
    config.io_usr=&endpoint;
    config.certificate=certificate->certificate.data();
    config.certificate_length=certificate->certificate.size();
    config.rsa_n=certificate->rsa_n.data();
    config.rsa_n_length=certificate->rsa_n.size();
    config.rsa_e=certificate->rsa_e.data();
    config.rsa_e_length=certificate->rsa_e.size();
    config.rsa_d=certificate->rsa_d.data();
    config.rsa_d_length=certificate->rsa_d.size();
            HTLS_TEST_SET_RSA_CRT(config,*certificate);
    config.request_client_certificate=true;
    context=htls_context_create(&config);
    ok=ok && (context==NULL);
    htls_context_free(context);

    htls_config_t invalid_client;
    htls_config_init(&invalid_client,HTLS_ROLE_CLIENT);
    htls_config_set_io(&invalid_client,htls_test_memory_read,htls_test_memory_write,&endpoint);
    htls_config_set_verify(&invalid_client,HTLS_VERIFY_PEER,certificate->certificate.data(),certificate->certificate.size(),NULL,true);
    ok=ok && (htls_context_create(&invalid_client)==NULL);

    htls_config_t invalid_ticket;
    htls_config_init(&invalid_ticket,HTLS_ROLE_SERVER);
    htls_config_set_io(&invalid_ticket,htls_test_memory_read,htls_test_memory_write,&endpoint);
    htls_config_set_certificate(&invalid_ticket,certificate->certificate.data(),certificate->certificate.size(),NULL,0);
    htls_config_set_rsa_private_key(&invalid_ticket,
                                    certificate->rsa_n.data(),certificate->rsa_n.size(),
                                    certificate->rsa_e.data(),certificate->rsa_e.size(),
                                    certificate->rsa_d.data(),certificate->rsa_d.size());
    htls_config_set_session_ticket_keys(&invalid_ticket,NULL,16,1);
    ok=ok && (htls_context_create(&invalid_ticket)==NULL);

    return ok;
}

static bool htls_test_server_against_openssl(const htls_test_certificate_t *certificate,bool ecdsa,const char *cipher,bool client_auth,bool ecdsa_client_auth,const char *groups,const char *sigalgs=NULL,bool no_etm=false,htls_etm_mode_t etm_mode=HTLS_ETM_REQUIRE)
{
    htls_test_socket_t sockets[2]= {HTLS_TEST_INVALID_SOCKET,HTLS_TEST_INVALID_SOCKET};
    if(!htls_test_socket_pair(sockets))
    {
        return false;
    }
    htls_test_set_nonblocking(sockets[0]);

    SSL_CTX *ssl_context=htls_test_make_ssl_context(certificate,false,ecdsa,cipher,client_auth,ecdsa_client_auth,NULL,groups,sigalgs,no_etm);
    if(ssl_context==NULL)
    {
        htls_test_socket_close(sockets[0]);
        htls_test_socket_close(sockets[1]);
        return false;
    }

    htls_test_openssl_args_t args;
    memset(&args,0,sizeof(args));
    args.fd=sockets[1];
    args.context=ssl_context;
    std::thread client_thread(htls_test_openssl_client_thread,&args);

    htls_test_io_t io;
    io.fd=sockets[0];
    htls_config_t config;
    memset(&config,0,sizeof(config));
    config.role=HTLS_ROLE_SERVER;
    htls_certificate_t client_trust_anchor;
    if(client_auth)
    {
        if(ecdsa_client_auth)
        {
            client_trust_anchor.der=certificate->ec_certificate.data();
            client_trust_anchor.length=certificate->ec_certificate.size();
        }
        else
        {
            client_trust_anchor.der=certificate->chain_root_certificate.data();
            client_trust_anchor.length=certificate->chain_root_certificate.size();
        }
        config.request_client_certificate=true;
        config.require_client_certificate=true;
        config.client_trust_anchors=&client_trust_anchor;
        config.client_trust_anchor_count=1;
    }
    if(ecdsa)
    {
        config.certificate=certificate->ec_certificate.data();
        config.certificate_length=certificate->ec_certificate.size();
        config.ec_curve=HTLS_EC_CURVE_P256;
        config.ec_private_key=certificate->ec_private_key.data();
        config.ec_private_key_length=certificate->ec_private_key.size();
    }
    else
    {
        config.certificate=certificate->certificate.data();
        config.certificate_length=certificate->certificate.size();
        config.rsa_n=certificate->rsa_n.data();
        config.rsa_n_length=certificate->rsa_n.size();
        config.rsa_e=certificate->rsa_e.data();
        config.rsa_e_length=certificate->rsa_e.size();
        config.rsa_d=certificate->rsa_d.data();
        config.rsa_d_length=certificate->rsa_d.size();
            HTLS_TEST_SET_RSA_CRT(config,*certificate);
    }
    htls_config_set_encrypt_then_mac(&config,etm_mode);
    config.read_callback=htls_test_io_read;
    config.write_callback=htls_test_io_write;
    config.io_usr=&io;

    bool ok=false;
    htls_context_t *context=htls_context_create(&config);
    if(context!=NULL)
    {
        ok=htls_test_drive_connect(context);
        uint8_t buffer[16];
        ok=ok && htls_test_read_all(context,buffer,4) && (memcmp(buffer,"ping",4)==0);
        ok=ok && htls_test_write_all(context,(const uint8_t *)"pong",4);
        htls_shutdown(context);
        htls_context_free(context);
    }

    htls_test_socket_shutdown_both(sockets[0]);
    client_thread.join();
    ok=ok && args.ok;
    SSL_CTX_free(ssl_context);
    htls_test_socket_close(sockets[0]);
    htls_test_socket_close(sockets[1]);
    return ok;
}

static bool htls_test_server_store_against_openssl(const htls_test_certificate_t *certificate,bool ec_first,const char *cipher)
{
    htls_test_socket_t sockets[2]= {HTLS_TEST_INVALID_SOCKET,HTLS_TEST_INVALID_SOCKET};
    if(!htls_test_socket_pair(sockets))
    {
        return false;
    }
    htls_test_set_nonblocking(sockets[0]);

    SSL_CTX *ssl_context=htls_test_make_ssl_context(certificate,false,false,cipher,false,false,NULL,NULL);
    if(ssl_context==NULL)
    {
        htls_test_socket_close(sockets[0]);
        htls_test_socket_close(sockets[1]);
        return false;
    }

    htls_certificate_store_t *store=htls_certificate_store_create(2);
    if(store==NULL)
    {
        SSL_CTX_free(ssl_context);
        htls_test_socket_close(sockets[0]);
        htls_test_socket_close(sockets[1]);
        return false;
    }

    htls_server_certificate_t ec_entry;
    memset(&ec_entry,0,sizeof(ec_entry));
    ec_entry.certificate=certificate->ec_certificate.data();
    ec_entry.certificate_length=certificate->ec_certificate.size();
    ec_entry.ec_curve=HTLS_EC_CURVE_P256;
    ec_entry.ec_private_key=certificate->ec_private_key.data();
    ec_entry.ec_private_key_length=certificate->ec_private_key.size();

    htls_server_certificate_t rsa_entry;
    memset(&rsa_entry,0,sizeof(rsa_entry));
    rsa_entry.certificate=certificate->certificate.data();
    rsa_entry.certificate_length=certificate->certificate.size();
    rsa_entry.rsa_n=certificate->rsa_n.data();
    rsa_entry.rsa_n_length=certificate->rsa_n.size();
    rsa_entry.rsa_e=certificate->rsa_e.data();
    rsa_entry.rsa_e_length=certificate->rsa_e.size();
    rsa_entry.rsa_d=certificate->rsa_d.data();
    rsa_entry.rsa_d_length=certificate->rsa_d.size();
    rsa_entry.rsa_p=certificate->rsa_p.data();
    rsa_entry.rsa_p_length=certificate->rsa_p.size();
    rsa_entry.rsa_q=certificate->rsa_q.data();
    rsa_entry.rsa_q_length=certificate->rsa_q.size();
    rsa_entry.rsa_dp=certificate->rsa_dp.data();
    rsa_entry.rsa_dp_length=certificate->rsa_dp.size();
    rsa_entry.rsa_dq=certificate->rsa_dq.data();
    rsa_entry.rsa_dq_length=certificate->rsa_dq.size();
    rsa_entry.rsa_qinv=certificate->rsa_qinv.data();
    rsa_entry.rsa_qinv_length=certificate->rsa_qinv.size();

    bool ok=ec_first
            ? (htls_certificate_store_add_server_certificate(store,&ec_entry)
               && htls_certificate_store_add_server_certificate(store,&rsa_entry))
            : (htls_certificate_store_add_server_certificate(store,&rsa_entry)
               && htls_certificate_store_add_server_certificate(store,&ec_entry));

    htls_test_openssl_args_t args;
    memset(&args,0,sizeof(args));
    args.fd=sockets[1];
    args.context=ssl_context;
    std::thread client_thread(htls_test_openssl_client_thread,&args);

    htls_test_io_t io;
    io.fd=sockets[0];
    htls_config_t config;
    memset(&config,0,sizeof(config));
    config.role=HTLS_ROLE_SERVER;
    htls_config_set_certificate_store(&config,store);
    htls_config_set_encrypt_then_mac(&config,HTLS_ETM_REQUIRE);
    config.read_callback=htls_test_io_read;
    config.write_callback=htls_test_io_write;
    config.io_usr=&io;

    if(ok)
    {
        htls_context_t *context=htls_context_create(&config);
        ok=context!=NULL;
        if(context!=NULL)
        {
            ok=htls_test_drive_connect(context);
            uint8_t buffer[16];
            ok=ok && htls_test_read_all(context,buffer,4) && (memcmp(buffer,"ping",4)==0);
            ok=ok && htls_test_write_all(context,(const uint8_t *)"pong",4);
            htls_shutdown(context);
            htls_context_free(context);
        }
    }

    htls_test_socket_shutdown_both(sockets[0]);
    client_thread.join();
    ok=ok && args.ok;
    htls_certificate_store_free(store);
    SSL_CTX_free(ssl_context);
    htls_test_socket_close(sockets[0]);
    htls_test_socket_close(sockets[1]);
    return ok;
}

static SSL_CTX *htls_test_make_ssl_context_direct(bool server,const char *cipher,X509 *x509,EVP_PKEY *key,const char *sigalgs=NULL)
{
    SSL_CTX *context=SSL_CTX_new(server?TLS_server_method():TLS_client_method());
    if(context==NULL)
    {
        return NULL;
    }
    SSL_CTX_set_min_proto_version(context,TLS1_2_VERSION);
    SSL_CTX_set_max_proto_version(context,TLS1_2_VERSION);
    SSL_CTX_set_security_level(context,0);
    if(SSL_CTX_set_cipher_list(context,cipher)!=1)
    {
        SSL_CTX_free(context);
        return NULL;
    }
    if((sigalgs!=NULL) && (SSL_CTX_set1_sigalgs_list(context,sigalgs)!=1))
    {
        SSL_CTX_free(context);
        return NULL;
    }
    if(server)
    {
        if((x509==NULL) || (key==NULL)
                || (SSL_CTX_use_certificate(context,x509)!=1)
                || (SSL_CTX_use_PrivateKey(context,key)!=1)
                || (SSL_CTX_check_private_key(context)!=1))
        {
            SSL_CTX_free(context);
            return NULL;
        }
    }
    else
    {
        SSL_CTX_set_verify(context,SSL_VERIFY_NONE,NULL);
    }
    return context;
}

static bool htls_test_eddsa_interop(const htls_test_certificate_t *certificate,int algorithm)
{
    const std::vector<uint8_t> *certificate_der=(algorithm==0)?&certificate->ed25519_certificate:&certificate->ed448_certificate;
    const std::vector<uint8_t> *private_key=(algorithm==0)?&certificate->ed25519_private_key:&certificate->ed448_private_key;
    X509 *x509=(algorithm==0)?certificate->ed25519_x509:certificate->ed448_x509;
    EVP_PKEY *private_key_obj=(algorithm==0)?certificate->ed25519_private_key_obj:certificate->ed448_private_key_obj;
    htls_eddsa_algorithm_t eddsa_algorithm=(algorithm==0)?HTLS_EDDSA_ED25519:HTLS_EDDSA_ED448;
    const char *cipher="ECDHE-ECDSA-AES128-GCM-SHA256:@SECLEVEL=0";
    bool ok=true;

    /* htls客户端验证OpenSSL EdDSA服务器 */
    {
        htls_test_socket_t sockets[2]= {HTLS_TEST_INVALID_SOCKET,HTLS_TEST_INVALID_SOCKET};
        if(!htls_test_socket_pair(sockets))
        {
            return false;
        }
        htls_test_set_nonblocking(sockets[0]);
        SSL_CTX *ssl_context=htls_test_make_ssl_context_direct(true,cipher,x509,private_key_obj);
        if(ssl_context==NULL)
        {
            htls_test_socket_close(sockets[0]);
            htls_test_socket_close(sockets[1]);
            return false;
        }
        htls_test_openssl_args_t args;
        memset(&args,0,sizeof(args));
        args.fd=sockets[1];
        args.context=ssl_context;
        std::thread server_thread(htls_test_openssl_server_thread,&args);

        htls_test_io_t io;
        io.fd=sockets[0];
        htls_config_t config;
        memset(&config,0,sizeof(config));
        config.role=HTLS_ROLE_CLIENT;
        config.trust_anchor=certificate_der->data();
        config.trust_anchor_length=certificate_der->size();
        config.server_name="localhost";
        config.read_callback=htls_test_io_read;
        config.write_callback=htls_test_io_write;
        config.io_usr=&io;

        bool part_ok=false;
        htls_context_t *context=htls_context_create(&config);
        if(context!=NULL)
        {
            part_ok=htls_test_drive_connect(context);
            part_ok=part_ok && htls_test_write_all(context,(const uint8_t *)"ping",4);
            uint8_t buffer[16];
            part_ok=part_ok && htls_test_read_all(context,buffer,4) && (memcmp(buffer,"pong",4)==0);
            htls_shutdown(context);
            htls_context_free(context);
        }
        htls_test_socket_shutdown_both(sockets[0]);
        server_thread.join();
        ok=ok && part_ok && args.ok;
        SSL_CTX_free(ssl_context);
        htls_test_socket_close(sockets[0]);
        htls_test_socket_close(sockets[1]);
    }

    /* OpenSSL客户端验证htls EdDSA服务器 */
    {
        htls_test_socket_t sockets[2]= {HTLS_TEST_INVALID_SOCKET,HTLS_TEST_INVALID_SOCKET};
        if(!htls_test_socket_pair(sockets))
        {
            return false;
        }
        htls_test_set_nonblocking(sockets[0]);
        SSL_CTX *ssl_context=htls_test_make_ssl_context_direct(false,cipher,NULL,NULL);
        if(ssl_context==NULL)
        {
            htls_test_socket_close(sockets[0]);
            htls_test_socket_close(sockets[1]);
            return false;
        }
        htls_test_openssl_args_t args;
        memset(&args,0,sizeof(args));
        args.fd=sockets[1];
        args.context=ssl_context;
        std::thread client_thread(htls_test_openssl_client_thread,&args);

        htls_test_io_t io;
        io.fd=sockets[0];
        htls_certificate_t chain[1];
        chain[0].der=certificate_der->data();
        chain[0].length=certificate_der->size();
        htls_config_t config;
        memset(&config,0,sizeof(config));
        config.role=HTLS_ROLE_SERVER;
        config.certificate=certificate_der->data();
        config.certificate_length=certificate_der->size();
        config.certificate_chain=chain;
        config.certificate_chain_count=1;
        htls_config_set_eddsa_private_key(&config,eddsa_algorithm,private_key->data(),private_key->size());
        htls_config_set_cipher_suite(&config,HTLS_CIPHER_ECDHE_ECDSA_AES128_GCM_SHA256);
        config.read_callback=htls_test_io_read;
        config.write_callback=htls_test_io_write;
        config.io_usr=&io;

        bool part_ok=false;
        htls_context_t *context=htls_context_create(&config);
        if(context!=NULL)
        {
            part_ok=htls_test_drive_connect(context);
            uint8_t buffer[16];
            part_ok=part_ok && htls_test_read_all(context,buffer,4) && (memcmp(buffer,"ping",4)==0);
            part_ok=part_ok && htls_test_write_all(context,(const uint8_t *)"pong",4);
            htls_shutdown(context);
            htls_context_free(context);
        }
        htls_test_socket_shutdown_both(sockets[0]);
        client_thread.join();
        ok=ok && part_ok && args.ok;
        SSL_CTX_free(ssl_context);
        htls_test_socket_close(sockets[0]);
        htls_test_socket_close(sockets[1]);
    }

    return ok;
}

static bool htls_test_eddsa_client_auth(const htls_test_certificate_t *certificate,int algorithm)
{
    const std::vector<uint8_t> *certificate_der=(algorithm==0)?&certificate->ed25519_certificate:&certificate->ed448_certificate;
    const std::vector<uint8_t> *private_key=(algorithm==0)?&certificate->ed25519_private_key:&certificate->ed448_private_key;
    X509 *x509=(algorithm==0)?certificate->ed25519_x509:certificate->ed448_x509;
    EVP_PKEY *private_key_obj=(algorithm==0)?certificate->ed25519_private_key_obj:certificate->ed448_private_key_obj;
    htls_eddsa_algorithm_t eddsa_algorithm=(algorithm==0)?HTLS_EDDSA_ED25519:HTLS_EDDSA_ED448;
    const char *cipher="ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0";
    const char *sigalgs=(algorithm==0)?"rsa_pss_rsae_sha256:ed25519":"rsa_pss_rsae_sha256:ed448";
    bool ok=true;

    /* htls客户端使用EdDSA客户端证书连接OpenSSL服务器 */
    {
        htls_test_socket_t sockets[2]= {HTLS_TEST_INVALID_SOCKET,HTLS_TEST_INVALID_SOCKET};
        if(!htls_test_socket_pair(sockets))
        {
            return false;
        }
        htls_test_set_nonblocking(sockets[0]);
        SSL_CTX *ssl_context=htls_test_make_ssl_context_direct(true,cipher,certificate->x509,certificate->private_key,sigalgs);
        if(ssl_context==NULL)
        {
            htls_test_socket_close(sockets[0]);
            htls_test_socket_close(sockets[1]);
            return false;
        }
        X509_STORE_add_cert(SSL_CTX_get_cert_store(ssl_context),x509);
        SSL_CTX_set_verify(ssl_context,SSL_VERIFY_PEER|SSL_VERIFY_FAIL_IF_NO_PEER_CERT,NULL);

        htls_test_openssl_args_t args;
        memset(&args,0,sizeof(args));
        args.fd=sockets[1];
        args.context=ssl_context;
        std::thread server_thread(htls_test_openssl_server_thread,&args);

        htls_test_io_t io;
        io.fd=sockets[0];
        htls_certificate_t client_chain[1];
        client_chain[0].der=certificate_der->data();
        client_chain[0].length=certificate_der->size();
        htls_config_t config;
        memset(&config,0,sizeof(config));
        config.role=HTLS_ROLE_CLIENT;
        config.trust_anchor=certificate->certificate.data();
        config.trust_anchor_length=certificate->certificate.size();
        config.server_name="localhost";
        config.certificate=certificate_der->data();
        config.certificate_length=certificate_der->size();
        config.certificate_chain=client_chain;
        config.certificate_chain_count=1;
        htls_config_set_eddsa_private_key(&config,eddsa_algorithm,private_key->data(),private_key->size());
        config.read_callback=htls_test_io_read;
        config.write_callback=htls_test_io_write;
        config.io_usr=&io;

        bool part_ok=false;
        htls_context_t *context=htls_context_create(&config);
        if(context!=NULL)
        {
            part_ok=htls_test_drive_connect(context);
            part_ok=part_ok && htls_test_write_all(context,(const uint8_t *)"ping",4);
            uint8_t buffer[16];
            part_ok=part_ok && htls_test_read_all(context,buffer,4) && (memcmp(buffer,"pong",4)==0);
            htls_shutdown(context);
            htls_context_free(context);
        }
        htls_test_socket_shutdown_both(sockets[0]);
        server_thread.join();
        ok=ok && part_ok && args.ok;
        SSL_CTX_free(ssl_context);
        htls_test_socket_close(sockets[0]);
        htls_test_socket_close(sockets[1]);
    }

    /* OpenSSL客户端使用EdDSA客户端证书连接htls服务器 */
    {
        htls_test_socket_t sockets[2]= {HTLS_TEST_INVALID_SOCKET,HTLS_TEST_INVALID_SOCKET};
        if(!htls_test_socket_pair(sockets))
        {
            return false;
        }
        htls_test_set_nonblocking(sockets[0]);
        SSL_CTX *ssl_context=htls_test_make_ssl_context_direct(false,cipher,NULL,NULL,sigalgs);
        if(ssl_context==NULL)
        {
            htls_test_socket_close(sockets[0]);
            htls_test_socket_close(sockets[1]);
            return false;
        }
        if((SSL_CTX_use_certificate(ssl_context,x509)!=1)
                || (SSL_CTX_use_PrivateKey(ssl_context,private_key_obj)!=1)
                || (SSL_CTX_check_private_key(ssl_context)!=1))
        {
            SSL_CTX_free(ssl_context);
            htls_test_socket_close(sockets[0]);
            htls_test_socket_close(sockets[1]);
            return false;
        }

        htls_test_openssl_args_t args;
        memset(&args,0,sizeof(args));
        args.fd=sockets[1];
        args.context=ssl_context;
        std::thread client_thread(htls_test_openssl_client_thread,&args);

        htls_test_io_t io;
        io.fd=sockets[0];
        htls_certificate_t client_trust_anchor;
        client_trust_anchor.der=certificate_der->data();
        client_trust_anchor.length=certificate_der->size();
        htls_config_t config;
        memset(&config,0,sizeof(config));
        config.role=HTLS_ROLE_SERVER;
        config.certificate=certificate->certificate.data();
        config.certificate_length=certificate->certificate.size();
        config.rsa_n=certificate->rsa_n.data();
        config.rsa_n_length=certificate->rsa_n.size();
        config.rsa_e=certificate->rsa_e.data();
        config.rsa_e_length=certificate->rsa_e.size();
        config.rsa_d=certificate->rsa_d.data();
        config.rsa_d_length=certificate->rsa_d.size();
            HTLS_TEST_SET_RSA_CRT(config,*certificate);
        config.request_client_certificate=true;
        config.require_client_certificate=true;
        config.client_trust_anchors=&client_trust_anchor;
        config.client_trust_anchor_count=1;
        htls_config_set_cipher_suite(&config,HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256);
        config.read_callback=htls_test_io_read;
        config.write_callback=htls_test_io_write;
        config.io_usr=&io;

        bool part_ok=false;
        htls_context_t *context=htls_context_create(&config);
        if(context!=NULL)
        {
            part_ok=htls_test_drive_connect(context);
            uint8_t buffer[16];
            part_ok=part_ok && htls_test_read_all(context,buffer,4) && (memcmp(buffer,"ping",4)==0);
            part_ok=part_ok && htls_test_write_all(context,(const uint8_t *)"pong",4);
            htls_shutdown(context);
            htls_context_free(context);
        }
        htls_test_socket_shutdown_both(sockets[0]);
        client_thread.join();
        ok=ok && part_ok && args.ok;
        SSL_CTX_free(ssl_context);
        htls_test_socket_close(sockets[0]);
        htls_test_socket_close(sockets[1]);
    }

    return ok;
}

static bool htls_test_pss_client_auth(const htls_test_certificate_t *certificate)
{
    const std::vector<uint8_t> *certificate_der=&certificate->pss_sha384_certificate;
    const std::vector<uint8_t> *rsa_n=&certificate->pss_sha384_n;
    const std::vector<uint8_t> *rsa_e=&certificate->pss_sha384_e;
    const std::vector<uint8_t> *rsa_d=&certificate->pss_sha384_d;
    X509 *x509=certificate->pss_sha384_x509;
    EVP_PKEY *private_key_obj=certificate->pss_sha384_private_key_obj;
    const char *cipher="ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0";
    const char *sigalgs="rsa_pss_rsae_sha256:rsa_pss_pss_sha384";
    bool ok=true;

    /* htls客户端使用RSA-PSS客户端证书连接OpenSSL服务器 */
    {
        htls_test_socket_t sockets[2]= {HTLS_TEST_INVALID_SOCKET,HTLS_TEST_INVALID_SOCKET};
        if(!htls_test_socket_pair(sockets))
        {
            return false;
        }
        htls_test_set_nonblocking(sockets[0]);
        SSL_CTX *ssl_context=htls_test_make_ssl_context_direct(true,cipher,certificate->x509,certificate->private_key,sigalgs);
        if(ssl_context==NULL)
        {
            htls_test_socket_close(sockets[0]);
            htls_test_socket_close(sockets[1]);
            return false;
        }
        X509_STORE_add_cert(SSL_CTX_get_cert_store(ssl_context),x509);
        SSL_CTX_set_verify(ssl_context,SSL_VERIFY_PEER|SSL_VERIFY_FAIL_IF_NO_PEER_CERT,NULL);

        htls_test_openssl_args_t args;
        memset(&args,0,sizeof(args));
        args.fd=sockets[1];
        args.context=ssl_context;
        std::thread server_thread(htls_test_openssl_server_thread,&args);

        htls_test_io_t io;
        io.fd=sockets[0];
        htls_certificate_t client_chain[1];
        client_chain[0].der=certificate_der->data();
        client_chain[0].length=certificate_der->size();
        htls_config_t config;
        memset(&config,0,sizeof(config));
        config.role=HTLS_ROLE_CLIENT;
        config.trust_anchor=certificate->certificate.data();
        config.trust_anchor_length=certificate->certificate.size();
        config.server_name="localhost";
        config.certificate=certificate_der->data();
        config.certificate_length=certificate_der->size();
        config.certificate_chain=client_chain;
        config.certificate_chain_count=1;
        config.rsa_n=rsa_n->data();
        config.rsa_n_length=rsa_n->size();
        config.rsa_e=rsa_e->data();
        config.rsa_e_length=rsa_e->size();
        config.rsa_d=rsa_d->data();
        config.rsa_d_length=rsa_d->size();
        config.read_callback=htls_test_io_read;
        config.write_callback=htls_test_io_write;
        config.io_usr=&io;

        bool part_ok=false;
        htls_context_t *context=htls_context_create(&config);
        if(context!=NULL)
        {
            part_ok=htls_test_drive_connect(context);
            part_ok=part_ok && htls_test_write_all(context,(const uint8_t *)"ping",4);
            uint8_t buffer[16];
            part_ok=part_ok && htls_test_read_all(context,buffer,4) && (memcmp(buffer,"pong",4)==0);
            htls_shutdown(context);
            htls_context_free(context);
        }
        htls_test_socket_shutdown_both(sockets[0]);
        server_thread.join();
        ok=ok && part_ok && args.ok;
        SSL_CTX_free(ssl_context);
        htls_test_socket_close(sockets[0]);
        htls_test_socket_close(sockets[1]);
    }

    /* OpenSSL客户端使用RSA-PSS客户端证书连接htls服务器 */
    {
        htls_test_socket_t sockets[2]= {HTLS_TEST_INVALID_SOCKET,HTLS_TEST_INVALID_SOCKET};
        if(!htls_test_socket_pair(sockets))
        {
            return false;
        }
        htls_test_set_nonblocking(sockets[0]);
        SSL_CTX *ssl_context=htls_test_make_ssl_context_direct(false,cipher,NULL,NULL,sigalgs);
        if(ssl_context==NULL)
        {
            htls_test_socket_close(sockets[0]);
            htls_test_socket_close(sockets[1]);
            return false;
        }
        if((SSL_CTX_use_certificate(ssl_context,x509)!=1)
                || (SSL_CTX_use_PrivateKey(ssl_context,private_key_obj)!=1)
                || (SSL_CTX_check_private_key(ssl_context)!=1))
        {
            SSL_CTX_free(ssl_context);
            htls_test_socket_close(sockets[0]);
            htls_test_socket_close(sockets[1]);
            return false;
        }

        htls_test_openssl_args_t args;
        memset(&args,0,sizeof(args));
        args.fd=sockets[1];
        args.context=ssl_context;
        std::thread client_thread(htls_test_openssl_client_thread,&args);

        htls_test_io_t io;
        io.fd=sockets[0];
        htls_certificate_t client_trust_anchor;
        client_trust_anchor.der=certificate_der->data();
        client_trust_anchor.length=certificate_der->size();
        htls_config_t config;
        memset(&config,0,sizeof(config));
        config.role=HTLS_ROLE_SERVER;
        config.certificate=certificate->certificate.data();
        config.certificate_length=certificate->certificate.size();
        config.rsa_n=certificate->rsa_n.data();
        config.rsa_n_length=certificate->rsa_n.size();
        config.rsa_e=certificate->rsa_e.data();
        config.rsa_e_length=certificate->rsa_e.size();
        config.rsa_d=certificate->rsa_d.data();
        config.rsa_d_length=certificate->rsa_d.size();
            HTLS_TEST_SET_RSA_CRT(config,*certificate);
        config.request_client_certificate=true;
        config.require_client_certificate=true;
        config.client_trust_anchors=&client_trust_anchor;
        config.client_trust_anchor_count=1;
        htls_config_set_cipher_suite(&config,HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256);
        config.read_callback=htls_test_io_read;
        config.write_callback=htls_test_io_write;
        config.io_usr=&io;

        bool part_ok=false;
        htls_context_t *context=htls_context_create(&config);
        if(context!=NULL)
        {
            part_ok=htls_test_drive_connect(context);
            uint8_t buffer[16];
            part_ok=part_ok && htls_test_read_all(context,buffer,4) && (memcmp(buffer,"ping",4)==0);
            part_ok=part_ok && htls_test_write_all(context,(const uint8_t *)"pong",4);
            htls_shutdown(context);
            htls_context_free(context);
        }
        htls_test_socket_shutdown_both(sockets[0]);
        client_thread.join();
        ok=ok && part_ok && args.ok;
        SSL_CTX_free(ssl_context);
        htls_test_socket_close(sockets[0]);
        htls_test_socket_close(sockets[1]);
    }

    return ok;
}

static bool htls_test_extra_ec_interop(const htls_test_certificate_t *certificate,int index)
{
    const htls_test_ec_certificate_t *ec=&certificate->extra_ec[index];
    const char *group=(index==0)?"P-224":((index==1)?"secp256k1":"brainpoolP256r1");
    const char *cipher="ECDHE-ECDSA-AES128-GCM-SHA256:@SECLEVEL=0";
    bool ok=true;

    /* htls客户端验证OpenSSL额外曲线ECDSA服务器 */
    {
        htls_test_socket_t sockets[2]= {HTLS_TEST_INVALID_SOCKET,HTLS_TEST_INVALID_SOCKET};
        if(!htls_test_socket_pair(sockets))
        {
            return false;
        }
        htls_test_set_nonblocking(sockets[0]);
        SSL_CTX *ssl_context=htls_test_make_ssl_context_direct(true,cipher,ec->x509,ec->private_key_obj);
        if(ssl_context==NULL)
        {
            htls_test_socket_close(sockets[0]);
            htls_test_socket_close(sockets[1]);
            return false;
        }
        htls_test_openssl_args_t args;
        memset(&args,0,sizeof(args));
        args.fd=sockets[1];
        args.context=ssl_context;
        std::thread server_thread(htls_test_openssl_server_thread,&args);

        htls_test_io_t io;
        io.fd=sockets[0];
        htls_config_t config;
        memset(&config,0,sizeof(config));
        config.role=HTLS_ROLE_CLIENT;
        config.trust_anchor=ec->certificate.data();
        config.trust_anchor_length=ec->certificate.size();
        config.server_name="localhost";
        config.read_callback=htls_test_io_read;
        config.write_callback=htls_test_io_write;
        config.io_usr=&io;

        bool part_ok=false;
        htls_context_t *context=htls_context_create(&config);
        if(context!=NULL)
        {
            part_ok=htls_test_drive_connect(context);
            part_ok=part_ok && htls_test_write_all(context,(const uint8_t *)"ping",4);
            uint8_t buffer[16];
            part_ok=part_ok && htls_test_read_all(context,buffer,4) && (memcmp(buffer,"pong",4)==0);
            htls_shutdown(context);
            htls_context_free(context);
        }
        htls_test_socket_shutdown_both(sockets[0]);
        server_thread.join();
        ok=ok && part_ok && args.ok;
        SSL_CTX_free(ssl_context);
        htls_test_socket_close(sockets[0]);
        htls_test_socket_close(sockets[1]);
    }

    /* OpenSSL客户端验证htls额外曲线ECDSA服务器 */
    {
        htls_test_socket_t sockets[2]= {HTLS_TEST_INVALID_SOCKET,HTLS_TEST_INVALID_SOCKET};
        if(!htls_test_socket_pair(sockets))
        {
            return false;
        }
        htls_test_set_nonblocking(sockets[0]);
        SSL_CTX *ssl_context=htls_test_make_ssl_context_direct(false,cipher,NULL,NULL);
        if(ssl_context==NULL)
        {
            htls_test_socket_close(sockets[0]);
            htls_test_socket_close(sockets[1]);
            return false;
        }
        if(SSL_CTX_set1_groups_list(ssl_context,group)!=1)
        {
            SSL_CTX_free(ssl_context);
            htls_test_socket_close(sockets[0]);
            htls_test_socket_close(sockets[1]);
            return false;
        }
        htls_test_openssl_args_t args;
        memset(&args,0,sizeof(args));
        args.fd=sockets[1];
        args.context=ssl_context;
        std::thread client_thread(htls_test_openssl_client_thread,&args);

        htls_test_io_t io;
        io.fd=sockets[0];
        htls_config_t config;
        memset(&config,0,sizeof(config));
        config.role=HTLS_ROLE_SERVER;
        config.certificate=ec->certificate.data();
        config.certificate_length=ec->certificate.size();
        config.ec_curve=ec->curve;
        config.ec_private_key=ec->private_key.data();
        config.ec_private_key_length=ec->private_key.size();
        htls_config_set_cipher_suite(&config,HTLS_CIPHER_ECDHE_ECDSA_AES128_GCM_SHA256);
        config.read_callback=htls_test_io_read;
        config.write_callback=htls_test_io_write;
        config.io_usr=&io;

        bool part_ok=false;
        htls_context_t *context=htls_context_create(&config);
        if(context!=NULL)
        {
            part_ok=htls_test_drive_connect(context);
            uint8_t buffer[16];
            part_ok=part_ok && htls_test_read_all(context,buffer,4) && (memcmp(buffer,"ping",4)==0);
            part_ok=part_ok && htls_test_write_all(context,(const uint8_t *)"pong",4);
            htls_shutdown(context);
            htls_context_free(context);
        }
        htls_test_socket_shutdown_both(sockets[0]);
        client_thread.join();
        ok=ok && part_ok && args.ok;
        SSL_CTX_free(ssl_context);
        htls_test_socket_close(sockets[0]);
        htls_test_socket_close(sockets[1]);
    }

    return ok;
}

static bool htls_test_pss_interop(const htls_test_certificate_t *certificate,bool sha384)
{
    const std::vector<uint8_t> *certificate_der=sha384?&certificate->pss_sha384_certificate:&certificate->pss_certificate;
    const std::vector<uint8_t> *rsa_n=sha384?&certificate->pss_sha384_n:&certificate->pss_n;
    const std::vector<uint8_t> *rsa_e=sha384?&certificate->pss_sha384_e:&certificate->pss_e;
    const std::vector<uint8_t> *rsa_d=sha384?&certificate->pss_sha384_d:&certificate->pss_d;
    X509 *x509=sha384?certificate->pss_sha384_x509:certificate->pss_x509;
    EVP_PKEY *private_key_obj=sha384?certificate->pss_sha384_private_key_obj:certificate->pss_private_key_obj;
    const char *sigalgs=sha384?"rsa_pss_pss_sha384":"rsa_pss_pss_sha256";
    const char *cipher="ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0";
    bool ok=true;

    /* htls客户端验证OpenSSL RSA-PSS服务器 */
    {
        htls_test_socket_t sockets[2]= {HTLS_TEST_INVALID_SOCKET,HTLS_TEST_INVALID_SOCKET};
        if(!htls_test_socket_pair(sockets))
        {
            return false;
        }
        htls_test_set_nonblocking(sockets[0]);
        SSL_CTX *ssl_context=htls_test_make_ssl_context_direct(true,cipher,x509,private_key_obj,sigalgs);
        if(ssl_context==NULL)
        {
            htls_test_socket_close(sockets[0]);
            htls_test_socket_close(sockets[1]);
            return false;
        }
        htls_test_openssl_args_t args;
        memset(&args,0,sizeof(args));
        args.fd=sockets[1];
        args.context=ssl_context;
        std::thread server_thread(htls_test_openssl_server_thread,&args);

        htls_test_io_t io;
        io.fd=sockets[0];
        htls_config_t config;
        memset(&config,0,sizeof(config));
        config.role=HTLS_ROLE_CLIENT;
        config.trust_anchor=certificate_der->data();
        config.trust_anchor_length=certificate_der->size();
        config.server_name="localhost";
        config.read_callback=htls_test_io_read;
        config.write_callback=htls_test_io_write;
        config.io_usr=&io;

        bool part_ok=false;
        htls_context_t *context=htls_context_create(&config);
        if(context!=NULL)
        {
            part_ok=htls_test_drive_connect(context);
            part_ok=part_ok && htls_test_write_all(context,(const uint8_t *)"ping",4);
            uint8_t buffer[16];
            part_ok=part_ok && htls_test_read_all(context,buffer,4) && (memcmp(buffer,"pong",4)==0);
            htls_shutdown(context);
            htls_context_free(context);
        }
        htls_test_socket_shutdown_both(sockets[0]);
        server_thread.join();
        ok=ok && part_ok && args.ok;
        SSL_CTX_free(ssl_context);
        htls_test_socket_close(sockets[0]);
        htls_test_socket_close(sockets[1]);
    }

    /* OpenSSL客户端验证htls RSA-PSS服务器 */
    {
        htls_test_socket_t sockets[2]= {HTLS_TEST_INVALID_SOCKET,HTLS_TEST_INVALID_SOCKET};
        if(!htls_test_socket_pair(sockets))
        {
            return false;
        }
        htls_test_set_nonblocking(sockets[0]);
        SSL_CTX *ssl_context=htls_test_make_ssl_context_direct(false,cipher,NULL,NULL,sigalgs);
        if(ssl_context==NULL)
        {
            htls_test_socket_close(sockets[0]);
            htls_test_socket_close(sockets[1]);
            return false;
        }
        htls_test_openssl_args_t args;
        memset(&args,0,sizeof(args));
        args.fd=sockets[1];
        args.context=ssl_context;
        std::thread client_thread(htls_test_openssl_client_thread,&args);

        htls_test_io_t io;
        io.fd=sockets[0];
        htls_certificate_t chain[1];
        chain[0].der=certificate_der->data();
        chain[0].length=certificate_der->size();
        htls_config_t config;
        memset(&config,0,sizeof(config));
        config.role=HTLS_ROLE_SERVER;
        config.certificate=certificate_der->data();
        config.certificate_length=certificate_der->size();
        config.certificate_chain=chain;
        config.certificate_chain_count=1;
        config.rsa_n=rsa_n->data();
        config.rsa_n_length=rsa_n->size();
        config.rsa_e=rsa_e->data();
        config.rsa_e_length=rsa_e->size();
        config.rsa_d=rsa_d->data();
        config.rsa_d_length=rsa_d->size();
        htls_config_set_cipher_suite(&config,HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256);
        config.read_callback=htls_test_io_read;
        config.write_callback=htls_test_io_write;
        config.io_usr=&io;

        bool part_ok=false;
        htls_context_t *context=htls_context_create(&config);
        if(context!=NULL)
        {
            part_ok=htls_test_drive_connect(context);
            uint8_t buffer[16];
            part_ok=part_ok && htls_test_read_all(context,buffer,4) && (memcmp(buffer,"ping",4)==0);
            part_ok=part_ok && htls_test_write_all(context,(const uint8_t *)"pong",4);
            htls_shutdown(context);
            htls_context_free(context);
        }
        htls_test_socket_shutdown_both(sockets[0]);
        client_thread.join();
        ok=ok && part_ok && args.ok;
        SSL_CTX_free(ssl_context);
        htls_test_socket_close(sockets[0]);
        htls_test_socket_close(sockets[1]);
    }

    return ok;
}

static bool htls_test_x25519_vector(void)
{
    static const uint8_t scalar[32]=
    {
        0xa5,0x46,0xe3,0x6b,0xf0,0x52,0x7c,0x9d,0x3b,0x16,0x15,0x4b,0x82,0x46,0x5e,0xdd,
        0x62,0x14,0x4c,0x0a,0xc1,0xfc,0x5a,0x18,0x50,0x6a,0x22,0x44,0xba,0x44,0x9a,0xc4
    };
    static const uint8_t point[32]=
    {
        0xe6,0xdb,0x68,0x67,0x58,0x30,0x30,0xdb,0x35,0x94,0xc1,0xa4,0x24,0xb1,0x5f,0x7c,
        0x72,0x66,0x24,0xec,0x26,0xb3,0x35,0x3b,0x10,0xa9,0x03,0xa6,0xd0,0xab,0x1c,0x4c
    };
    static const uint8_t expected[32]=
    {
        0xc3,0xda,0x55,0x37,0x9d,0xe9,0xc6,0x90,0x8e,0x94,0xea,0x4d,0xf2,0x8d,0x08,0x4f,
        0x32,0xec,0xcf,0x03,0x49,0x1c,0x71,0xf7,0x54,0xb4,0x07,0x55,0x77,0xa2,0x85,0x52
    };
    uint8_t output[32];
    hx25519_scalarmult(output,scalar,point);
    return memcmp(output,expected,sizeof(expected))==0;
}

static bool htls_test_pss_credentials(const htls_test_certificate_t *certificate)
{
    BIO *bio=BIO_new(BIO_s_mem());
    if(bio==NULL)
    {
        return false;
    }
    bool ok=(PEM_write_bio_X509(bio,certificate->pss_sha384_x509)==1)
            && (PEM_write_bio_PrivateKey(bio,certificate->pss_sha384_private_key_obj,NULL,NULL,0,NULL,NULL)==1);
    char *pem_data=NULL;
    long pem_length=0;
    if(ok)
    {
        pem_length=BIO_get_mem_data(bio,&pem_data);
        ok=(pem_length>0) && (pem_data!=NULL);
    }
    htls_credentials_t *credentials=htls_credentials_create();
    if(credentials==NULL)
    {
        BIO_free(bio);
        return false;
    }
    ok=ok && htls_credentials_load_certificate_pem(credentials,(const uint8_t *)pem_data,(size_t)pem_length);
    ok=ok && htls_credentials_load_rsa_private_key_pem(credentials,(const uint8_t *)pem_data,(size_t)pem_length);
    BIO_free(bio);

    htls_config_t config;
    memset(&config,0,sizeof(config));
    config.role=HTLS_ROLE_SERVER;
    config.read_callback=htls_test_io_read;
    config.write_callback=htls_test_io_write;
    ok=ok && htls_config_set_credentials(&config,credentials);
    ok=ok && (config.rsa_n!=NULL) && (config.rsa_d!=NULL);
    ok=ok && htls_config_check(&config);
    htls_credentials_free(credentials);
    return ok;
}

static bool htls_test_eddsa_credentials(const htls_test_certificate_t *certificate,int algorithm)
{
    X509 *x509=(algorithm==0)?certificate->ed25519_x509:certificate->ed448_x509;
    EVP_PKEY *private_key_obj=(algorithm==0)?certificate->ed25519_private_key_obj:certificate->ed448_private_key_obj;
    BIO *bio=BIO_new(BIO_s_mem());
    if(bio==NULL)
    {
        return false;
    }
    bool ok=(PEM_write_bio_X509(bio,x509)==1) && (PEM_write_bio_PrivateKey(bio,private_key_obj,NULL,NULL,0,NULL,NULL)==1);
    char *pem_data=NULL;
    long pem_length=0;
    if(ok)
    {
        pem_length=BIO_get_mem_data(bio,&pem_data);
        ok=(pem_length>0) && (pem_data!=NULL);
    }
    htls_credentials_t *credentials=htls_credentials_create();
    if(credentials==NULL)
    {
        BIO_free(bio);
        return false;
    }
    ok=ok && htls_credentials_load_certificate_pem(credentials,(const uint8_t *)pem_data,(size_t)pem_length);
    ok=ok && htls_credentials_load_eddsa_private_key_pem(credentials,(const uint8_t *)pem_data,(size_t)pem_length);
    BIO_free(bio);

    htls_config_t config;
    memset(&config,0,sizeof(config));
    config.role=HTLS_ROLE_SERVER;
    config.read_callback=htls_test_io_read;
    config.write_callback=htls_test_io_write;
    ok=ok && htls_config_set_credentials(&config,credentials);
    ok=ok && (config.eddsa_private_key!=NULL)
       && (config.rsa_n==NULL)
       && (config.ec_private_key==NULL);
    ok=ok && htls_config_check(&config);
    htls_credentials_free(credentials);
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;

#if !defined(_WIN32)
    signal(SIGPIPE,SIG_IGN);
#endif
    if(!htls_test_socket_init())
    {
        printf("htls: socket init failed\r\n");
        return 1;
    }

    htls_test_certificate_t certificate {};
    if(!htls_test_certificate_generate(&certificate) || !htls_test_ec_certificate_generate(&certificate) || !htls_test_chain_generate(&certificate)
            || !htls_test_eddsa_certificate_generate(&certificate,0) || !htls_test_eddsa_certificate_generate(&certificate,1)
            || !htls_test_pss_certificate_generate(&certificate,false) || !htls_test_pss_certificate_generate(&certificate,true)
            || !htls_test_extra_ec_certificate_generate(&certificate.extra_ec[0],NID_secp224r1,HTLS_EC_CURVE_P224,7,28,"localhost")
            || !htls_test_extra_ec_certificate_generate(&certificate.extra_ec[1],NID_secp256k1,HTLS_EC_CURVE_SECP256K1,8,32,"localhost")
            || !htls_test_extra_ec_certificate_generate(&certificate.extra_ec[2],NID_brainpoolP256r1,HTLS_EC_CURVE_BRAINPOOL_P256R1,9,32,"localhost")
            || !htls_test_extra_ec_certificate_generate(&certificate.extra_ec[3],NID_X9_62_prime256v1,HTLS_EC_CURVE_P256,10,32,"other.example"))
    {
        printf("htls: certificate generation failed\r\n");
        htls_test_certificate_free(&certificate);
        htls_test_socket_deinit();
        return 1;
    }

    static const char *rsa_ciphers[]=
    {
        "ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",
        "ECDHE-RSA-AES256-GCM-SHA384:@SECLEVEL=0",
        "ECDHE-RSA-CHACHA20-POLY1305:@SECLEVEL=0",
        "ECDHE-RSA-AES128-SHA256:@SECLEVEL=0",
        "ECDHE-RSA-AES256-SHA384:@SECLEVEL=0",
        "AES128-SHA256:@SECLEVEL=0",
        "AES128-SHA:@SECLEVEL=0",
        "AES256-SHA256:@SECLEVEL=0"
    };
    static const char *ecdsa_ciphers[]=
    {
        "ECDHE-ECDSA-AES128-GCM-SHA256:@SECLEVEL=0",
        "ECDHE-ECDSA-AES256-GCM-SHA384:@SECLEVEL=0",
        "ECDHE-ECDSA-CHACHA20-POLY1305:@SECLEVEL=0",
        "ECDHE-ECDSA-AES128-SHA256:@SECLEVEL=0",
        "ECDHE-ECDSA-AES256-SHA384:@SECLEVEL=0"
    };
    static const char *groups[]={"P-384","P-521","X25519"};

    typedef struct
    {
        std::string name;
        std::function<bool()> function;
    }   htls_test_case_t;
    std::vector<htls_test_case_t> tests;

    for(size_t i=0; i<(sizeof(rsa_ciphers)/sizeof(rsa_ciphers[0])); i++)
    {
        const char *cipher=rsa_ciphers[i];
        tests.push_back({std::string("client vs OpenSSL(")+cipher+")",[&certificate,cipher]()
        {
            return htls_test_client_against_openssl(&certificate,false,cipher,false,false,NULL,NULL);
        }});
        tests.push_back({std::string("server vs OpenSSL(")+cipher+")",[&certificate,cipher]()
        {
            return htls_test_server_against_openssl(&certificate,false,cipher,false,false,NULL);
        }});
    }
    for(size_t i=0; i<(sizeof(ecdsa_ciphers)/sizeof(ecdsa_ciphers[0])); i++)
    {
        const char *cipher=ecdsa_ciphers[i];
        tests.push_back({std::string("client vs OpenSSL(")+cipher+")",[&certificate,cipher]()
        {
            return htls_test_client_against_openssl(&certificate,true,cipher,false,false,NULL,NULL);
        }});
        tests.push_back({std::string("server vs OpenSSL(")+cipher+")",[&certificate,cipher]()
        {
            return htls_test_server_against_openssl(&certificate,true,cipher,false,false,NULL);
        }});
    }

    tests.push_back({"client mTLS vs OpenSSL",[&certificate]()
    {
        return htls_test_client_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",true,false,&certificate.chain_root_certificate,NULL);
    }});
    tests.push_back({"server mTLS vs OpenSSL",[&certificate]()
    {
        return htls_test_server_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",true,false,NULL);
    }});
    tests.push_back({"client mTLS ECDSA vs OpenSSL",[&certificate]()
    {
        return htls_test_client_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",true,true,&certificate.ec_certificate,NULL);
    }});
    tests.push_back({"server mTLS ECDSA vs OpenSSL",[&certificate]()
    {
        return htls_test_server_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",true,true,NULL);
    }});

    for(size_t i=0; i<(sizeof(groups)/sizeof(groups[0])); i++)
    {
        const char *group=groups[i];
        tests.push_back({"client ECDHE-RSA "+std::string(group),[&certificate,group]()
        {
            return htls_test_client_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",false,false,NULL,group);
        }});
        tests.push_back({"server ECDHE-RSA "+std::string(group),[&certificate,group]()
        {
            return htls_test_server_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",false,false,group);
        }});
        tests.push_back({"client ECDHE-ECDSA "+std::string(group),[&certificate,group]()
        {
            return htls_test_client_against_openssl(&certificate,true,"ECDHE-ECDSA-AES128-GCM-SHA256:@SECLEVEL=0",false,false,NULL,group);
        }});
    }

    tests.push_back({"client RSA-PSS vs OpenSSL",[&certificate]()
    {
        return htls_test_client_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",false,false,NULL,NULL,"rsa_pss_rsae_sha256");
    }});
    tests.push_back({"server RSA-PSS vs OpenSSL",[&certificate]()
    {
        return htls_test_server_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",false,false,NULL,"rsa_pss_rsae_sha256");
    }});
    tests.push_back({"client RSA-PSS-SHA384 vs OpenSSL",[&certificate]()
    {
        return htls_test_client_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",false,false,NULL,NULL,"rsa_pss_rsae_sha384");
    }});
    tests.push_back({"server RSA-PSS-SHA384 vs OpenSSL",[&certificate]()
    {
        return htls_test_server_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",false,false,NULL,"rsa_pss_rsae_sha384");
    }});
    tests.push_back({"client RSA-PSS-SHA512 vs OpenSSL",[&certificate]()
    {
        return htls_test_client_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",false,false,NULL,NULL,"rsa_pss_rsae_sha512");
    }});
    tests.push_back({"server RSA-PSS-SHA512 vs OpenSSL",[&certificate]()
    {
        return htls_test_server_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",false,false,NULL,"rsa_pss_rsae_sha512");
    }});
    tests.push_back({"client RSA-PKCS1 vs OpenSSL",[&certificate]()
    {
        return htls_test_client_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",false,false,NULL,NULL,"rsa_pkcs1_sha256");
    }});
    tests.push_back({"server RSA-PKCS1 vs OpenSSL",[&certificate]()
    {
        return htls_test_server_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",false,false,NULL,"rsa_pkcs1_sha256");
    }});
    tests.push_back({"client RSA-PKCS1-SHA384 vs OpenSSL",[&certificate]()
    {
        return htls_test_client_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",false,false,NULL,NULL,"rsa_pkcs1_sha384");
    }});
    tests.push_back({"server RSA-PKCS1-SHA384 vs OpenSSL",[&certificate]()
    {
        return htls_test_server_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",false,false,NULL,"rsa_pkcs1_sha384");
    }});
    tests.push_back({"client RSA-PKCS1-SHA512 vs OpenSSL",[&certificate]()
    {
        return htls_test_client_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",false,false,NULL,NULL,"rsa_pkcs1_sha512");
    }});
    tests.push_back({"server RSA-PKCS1-SHA512 vs OpenSSL",[&certificate]()
    {
        return htls_test_server_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0",false,false,NULL,"rsa_pkcs1_sha512");
    }});
    tests.push_back({"ECDSA P-224 vs OpenSSL",[&certificate](){ return htls_test_extra_ec_interop(&certificate,0); }});
    tests.push_back({"ECDSA secp256k1 vs OpenSSL",[&certificate](){ return htls_test_extra_ec_interop(&certificate,1); }});
    tests.push_back({"ECDSA brainpoolP256r1 vs OpenSSL",[&certificate](){ return htls_test_extra_ec_interop(&certificate,2); }});
    tests.push_back({"EdDSA Ed25519 vs OpenSSL",[&certificate](){ return htls_test_eddsa_interop(&certificate,0); }});
    tests.push_back({"EdDSA Ed448 vs OpenSSL",[&certificate](){ return htls_test_eddsa_interop(&certificate,1); }});
    tests.push_back({"EdDSA credentials Ed25519",[&certificate](){ return htls_test_eddsa_credentials(&certificate,0); }});
    tests.push_back({"EdDSA credentials Ed448",[&certificate](){ return htls_test_eddsa_credentials(&certificate,1); }});
    tests.push_back({"RSA-PSS credentials",[&certificate](){ return htls_test_pss_credentials(&certificate); }});
    tests.push_back({"RSA-PSS certificate SHA256 vs OpenSSL",[&certificate](){ return htls_test_pss_interop(&certificate,false); }});
    tests.push_back({"RSA-PSS certificate SHA384 vs OpenSSL",[&certificate](){ return htls_test_pss_interop(&certificate,true); }});
    tests.push_back({"EdDSA client auth Ed25519 vs OpenSSL",[&certificate](){ return htls_test_eddsa_client_auth(&certificate,0); }});
    tests.push_back({"EdDSA client auth Ed448 vs OpenSSL",[&certificate](){ return htls_test_eddsa_client_auth(&certificate,1); }});
    tests.push_back({"RSA-PSS client auth vs OpenSSL",[&certificate](){ return htls_test_pss_client_auth(&certificate); }});
    tests.push_back({"EtM require rejects no-ETM server",[&certificate]()
    {
        return !htls_test_client_against_openssl(&certificate,false,"ECDHE-RSA-AES128-SHA256:@SECLEVEL=0",false,false,NULL,NULL,NULL,true,HTLS_ETM_REQUIRE);
    }});
    tests.push_back({"EtM require rejects no-ETM client",[&certificate]()
    {
        return !htls_test_server_against_openssl(&certificate,false,"ECDHE-RSA-AES128-SHA256:@SECLEVEL=0",false,false,NULL,NULL,true,HTLS_ETM_REQUIRE);
    }});
    tests.push_back({"memory nonblocking",[&certificate](){ return htls_test_memory_pair(&certificate); }});
    tests.push_back({"record size limit",[&certificate](){ return htls_test_memory_record_size_limit(&certificate); }});
    tests.push_back({"revocation fetch callback",[&certificate](){ return htls_test_memory_revocation_fetch(&certificate); }});
    tests.push_back({"certificate store/sni/chain",[&certificate](){ return htls_test_memory_certificate_store(&certificate); }});
    tests.push_back({"certificate chain too long",[&certificate](){ return htls_test_memory_chain_too_long(&certificate); }});
    tests.push_back({"handshake too large",[&certificate](){ return htls_test_memory_handshake_too_large(&certificate); }});
    tests.push_back({"record too large",[&certificate](){ return htls_test_memory_record_too_large(&certificate); }});
    tests.push_back({"certificate store key select RSA first",[&certificate]()
    {
        return htls_test_server_store_against_openssl(&certificate,false,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0")
               && htls_test_server_store_against_openssl(&certificate,false,"ECDHE-ECDSA-AES128-GCM-SHA256:@SECLEVEL=0");
    }});
    tests.push_back({"certificate store key select EC first",[&certificate]()
    {
        return htls_test_server_store_against_openssl(&certificate,true,"ECDHE-RSA-AES128-GCM-SHA256:@SECLEVEL=0")
               && htls_test_server_store_against_openssl(&certificate,true,"ECDHE-ECDSA-AES128-GCM-SHA256:@SECLEVEL=0");
    }});
    tests.push_back({"cipher restriction",[&certificate](){ return htls_test_cipher_restriction(&certificate); }});
    tests.push_back({"cipher setter order",[&certificate](){ return htls_test_memory_cipher_setter_order(&certificate); }});
    tests.push_back({"hostname mismatch",[&certificate](){ return htls_test_memory_hostname_mismatch(&certificate); }});
    tests.push_back({"hostname optional",[&certificate](){ return htls_test_memory_hostname_optional(&certificate); }});
    tests.push_back({"bad mac detection",[&certificate](){ return htls_test_memory_bad_mac(&certificate); }});
    tests.push_back({"config validation",[&certificate](){ return htls_test_config_validation(&certificate); }});
    tests.push_back({"config api/user buffer",[&certificate](){ return htls_test_config_and_buffer_api(&certificate); }});
    tests.push_back({"session resumption",[&certificate](){ return htls_test_memory_session_resumption(&certificate); }});
    tests.push_back({"session ticket",[&certificate](){ return htls_test_memory_session_ticket(&certificate); }});
    tests.push_back({"session resumption with revocation",[&certificate](){ return htls_test_memory_session_resumption_revocation(&certificate); }});
    tests.push_back({"session cache invalidation",[&certificate](){ return htls_test_memory_session_invalidate(&certificate); }});
    tests.push_back({"session resumption fallback",[&certificate](){ return htls_test_memory_resumption_fallback(&certificate); }});
    tests.push_back({"session cache expiration",[&certificate](){ return htls_test_memory_session_expiration(&certificate); }});
    tests.push_back({"session cache capacity",[&certificate](){ return htls_test_memory_session_capacity(&certificate); }});
    tests.push_back({"server session cache multi-client",[&certificate](){ return htls_test_memory_server_cache_multi_client(&certificate); }});
    tests.push_back({"session ticket rotation",[&certificate](){ return htls_test_memory_session_ticket_rotation(&certificate); }});
    tests.push_back({"client certificate auth RSA",[&certificate](){ return htls_test_memory_client_auth(&certificate); }});
    tests.push_back({"client certificate require implies request",[&certificate](){ return htls_test_memory_client_auth(&certificate,true); }});
    tests.push_back({"client certificate auth ECDSA",[&certificate](){ return htls_test_memory_client_auth_ecdsa(&certificate); }});
    tests.push_back({"client certificate CA strict match",[&certificate](){ return htls_test_memory_client_auth_ecdsa(&certificate,true); }});
    tests.push_back({"alpn/sni",[&certificate](){ return htls_test_memory_alpn_sni(&certificate); }});
    tests.push_back({"ocsp stapling",[&certificate](){ return htls_test_memory_ocsp_stapling(&certificate); }});
    tests.push_back({"x25519 vector",[](){ return htls_test_x25519_vector(); }});
    tests.push_back({"fuzz smoke",[&certificate](){ return htls_test_fuzz_smoke(&certificate); }});

    size_t worker_count=std::thread::hardware_concurrency();
    if(worker_count==0)
    {
        worker_count=4;
    }
    if(worker_count>8)
    {
        worker_count=8;
    }
    if(worker_count>tests.size())
    {
        worker_count=tests.size();
    }
    std::vector<uint8_t> results(tests.size(),0);
    std::atomic<size_t> next_index(0);
    std::vector<std::thread> workers;
    for(size_t i=0; i<worker_count; i++)
    {
        workers.emplace_back([&]()
        {
            for(;;)
            {
                size_t index=next_index.fetch_add(1);
                if(index>=tests.size())
                {
                    break;
                }
                try
                {
                    results[index]=tests[index].function()?1:0;
                }
                catch(...)
                {
                    results[index]=0;
                }
            }
        });
    }
    for(size_t i=0; i<workers.size(); i++)
    {
        workers[i].join();
    }

    size_t failed=0;
    for(size_t i=0; i<tests.size(); i++)
    {
        printf("htls: %s %s\r\n",tests[i].name.c_str(),results[i]?"ok":"failed");
        if(!results[i])
        {
            failed++;
        }
    }
    printf("htls: summary passed=%zu total=%zu failed=%zu\r\n",tests.size()-failed,tests.size(),failed);

    htls_test_certificate_free(&certificate);
    htls_test_socket_deinit();
    return failed==0?0:(int)((failed>255)?255:failed);
}
