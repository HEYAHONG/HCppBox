/***************************************************************
 * Name:      htls_certificate.c
 * Purpose:   实现htls证书处理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls.c包含,不单独编译。 */
#include "htls_internal.h"

/* 证书链解析上限：配置字段可能被直接写入，必须收敛到栈数组容量。 */
static size_t htls_certificate_chain_limit(const htls_tls_config_t *config)
{
    size_t limit=(config!=NULL)?config->max_certificate_chain:0;
    if((limit==0) || (limit>HTLS_MAX_CERTIFICATE_CHAIN))
    {
        limit=HTLS_MAX_CERTIFICATE_CHAIN;
    }
    return limit;
}

static void htls_peer_buffer_free(htls_context_t *context,void *pointer,bool heap_allocated,size_t capacity)
{
    if(pointer==NULL)
    {
        return;
    }
    htls_secure_zero(pointer,capacity);
    if(heap_allocated)
    {
        hfree(pointer);
    }
    else if((context!=NULL) && context->heap.initialized)
    {
        htls_heap_free(&context->heap,pointer);
    }
    else
    {
        hfree(pointer);
    }
}

static void htls_rsa_key_buffers_clear(htls_context_t *context,
                                       uint8_t **n,size_t *n_length,size_t *n_capacity,bool *n_heap_allocated,
                                       uint8_t **e,size_t *e_length,size_t *e_capacity,bool *e_heap_allocated)
{
    if(n!=NULL)
    {
        htls_peer_buffer_free(context,*n,(n_heap_allocated!=NULL)?*n_heap_allocated:false,(n_capacity!=NULL)?*n_capacity:0);
        *n=NULL;
        if(n_heap_allocated!=NULL) *n_heap_allocated=false;
    }
    if(n_length!=NULL) *n_length=0;
    if(n_capacity!=NULL) *n_capacity=0;
    if(e!=NULL)
    {
        htls_peer_buffer_free(context,*e,(e_heap_allocated!=NULL)?*e_heap_allocated:false,(e_capacity!=NULL)?*e_capacity:0);
        *e=NULL;
        if(e_heap_allocated!=NULL) *e_heap_allocated=false;
    }
    if(e_length!=NULL) *e_length=0;
    if(e_capacity!=NULL) *e_capacity=0;
}

static void htls_peer_key_rsa_clear(htls_context_t *context,htls_rsa_peer_key_t *key)
{
    if(key==NULL)
    {
        return;
    }
    htls_rsa_key_buffers_clear(context,
                               &key->n,&key->n_length,&key->n_capacity,&key->n_heap_allocated,
                               &key->e,&key->e_length,&key->e_capacity,&key->e_heap_allocated);
}

static void htls_peer_key_clear(htls_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    if((context->peer_key_type==HTLS_CERTIFICATE_KEY_RSA)
            || (context->peer_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS))
    {
        htls_peer_key_rsa_clear(context,&context->peer_key.rsa);
    }
    else if((context->peer_key_type==HTLS_CERTIFICATE_KEY_EC)
            || (context->peer_key_type==HTLS_CERTIFICATE_KEY_ED25519)
            || (context->peer_key_type==HTLS_CERTIFICATE_KEY_ED448)
            || (context->peer_key_type==HTLS_CERTIFICATE_KEY_DSA)
            || (context->peer_key_type==HTLS_CERTIFICATE_KEY_SM2)
            || (context->peer_key_type==HTLS_CERTIFICATE_KEY_PQ)
            || (context->peer_key_type==HTLS_CERTIFICATE_KEY_STATEFUL))
    {
        htls_peer_buffer_free(context,context->peer_key.ec.spki,context->peer_key.ec.spki_heap_allocated,context->peer_key.ec.spki_capacity);
    }
    memset(&context->peer_key,0,sizeof(context->peer_key));
    context->peer_key_type=HTLS_CERTIFICATE_KEY_NONE;
    context->peer_pq_algorithm=HTLS_PQ_SIGNATURE_ALGORITHM_NONE;
    context->peer_gost_curve=0;
    context->peer_gost_public_key_length=0;
    htls_secure_zero(context->peer_gost_public_key,sizeof(context->peer_gost_public_key));
}

static void htls_client_peer_key_clear(htls_context_t *context)
{
    if((context==NULL) || (context->client_auth_state==NULL))
    {
        return;
    }
    if((context->peer_client_key_type==HTLS_CERTIFICATE_KEY_RSA)
            || (context->peer_client_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS))
    {
        htls_rsa_key_buffers_clear(context,
                                   &context->peer_client_key.rsa.n,&context->peer_client_key.rsa.n_length,
                                   &context->peer_client_key.rsa.n_capacity,&context->peer_client_key.rsa.n_heap_allocated,
                                   &context->peer_client_key.rsa.e,&context->peer_client_key.rsa.e_length,
                                   &context->peer_client_key.rsa.e_capacity,&context->peer_client_key.rsa.e_heap_allocated);
    }
    htls_peer_buffer_free(context,context->peer_client_spki,
                          context->client_auth_state->peer_client_spki_heap_allocated,
                          context->client_auth_state->peer_client_spki_capacity);
    memset(&context->peer_client_key,0,sizeof(context->peer_client_key));
    memset(&context->peer_client_pss,0,sizeof(context->peer_client_pss));
    context->peer_client_key_type=HTLS_CERTIFICATE_KEY_NONE;
    context->peer_client_pq_algorithm=HTLS_PQ_SIGNATURE_ALGORITHM_NONE;
    context->peer_client_gost_curve=0;
    context->peer_client_gost_public_key_length=0;
    htls_secure_zero(context->peer_client_gost_public_key,sizeof(context->peer_client_gost_public_key));
    context->peer_client_spki=NULL;
    context->peer_client_spki_length=0;
    context->client_auth_state->peer_client_spki_capacity=0;
    context->client_auth_state->peer_client_spki_heap_allocated=false;
}

static bool htls_peer_client_spki_set(htls_context_t *context,const uint8_t *spki,size_t spki_length)
{
    if((context==NULL) || (context->client_auth_state==NULL) || (spki==NULL) || (spki_length==0))
    {
        return false;
    }
#if HTLS_ENABLE_INTERNAL_TEST_API
    if(context->peer_client_spki_test_mode==1)
    {
        return false;
    }
#endif
    uint8_t *storage=NULL;
    bool heap_allocated=false;
    if(context->heap.initialized)
    {
        storage=(uint8_t *)htls_heap_alloc(&context->heap,spki_length);
    }
    if(storage==NULL)
    {
        storage=(uint8_t *)hmalloc(spki_length);
        heap_allocated=true;
    }
    if(storage==NULL)
    {
        return false;
    }
    memcpy(storage,spki,spki_length);
    htls_peer_buffer_free(context,context->peer_client_spki,
                          context->client_auth_state->peer_client_spki_heap_allocated,
                          context->client_auth_state->peer_client_spki_capacity);
    context->peer_client_spki=storage;
    context->peer_client_spki_length=spki_length;
    context->client_auth_state->peer_client_spki_capacity=spki_length;
    context->client_auth_state->peer_client_spki_heap_allocated=heap_allocated;
    return true;
}

static bool htls_peer_key_set_spki(htls_context_t *context,const uint8_t *spki,size_t spki_length)
{
    if((context==NULL) || (spki==NULL) || (spki_length==0))
    {
        return false;
    }
#if HTLS_ENABLE_INTERNAL_TEST_API
    if(context->peer_spki_test_mode==1)
    {
        return false;
    }
#endif
    uint8_t *storage=NULL;
    bool heap_allocated=false;
    if(context->heap.initialized)
    {
        storage=(uint8_t *)htls_heap_alloc(&context->heap,spki_length);
    }
    if(storage==NULL)
    {
        storage=(uint8_t *)hmalloc(spki_length);
        heap_allocated=true;
    }
    if(storage==NULL)
    {
        return false;
    }
    memcpy(storage,spki,spki_length);
    context->peer_key.ec.spki=storage;
    context->peer_key.ec.spki_length=spki_length;
    context->peer_key.ec.spki_capacity=spki_length;
    context->peer_key.ec.spki_heap_allocated=heap_allocated;
    return true;
}


static bool htls_tls13_cert_sig_alg_match(uint16_t scheme,hx509_signature_algorithm_t algorithm,hx509_digest_algorithm_t digest)
{
    switch(scheme)
    {
    case 0x0201:
        return algorithm==HX509_SIGNATURE_ALGORITHM_RSA_SHA1;
    case 0x0401:
        return algorithm==HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
    case 0x0501:
        return algorithm==HX509_SIGNATURE_ALGORITHM_RSA_SHA384;
    case 0x0601:
        return algorithm==HX509_SIGNATURE_ALGORITHM_RSA_SHA512;
    case 0x0203:
        return algorithm==HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1;
    case 0x0403:
    case 0x081A:
        return algorithm==HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256;
    case 0x0503:
    case 0x081B:
        return algorithm==HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384;
    case 0x0603:
    case 0x081C:
        return algorithm==HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512;
    case 0x0804:
    case 0x0809:
        return (algorithm==HX509_SIGNATURE_ALGORITHM_RSA_PSS) && (digest==HX509_DIGEST_ALGORITHM_SHA256);
    case 0x0805:
    case 0x080A:
        return (algorithm==HX509_SIGNATURE_ALGORITHM_RSA_PSS) && (digest==HX509_DIGEST_ALGORITHM_SHA384);
    case 0x0806:
    case 0x080B:
        return (algorithm==HX509_SIGNATURE_ALGORITHM_RSA_PSS) && (digest==HX509_DIGEST_ALGORITHM_SHA512);
    case 0x0807:
        return algorithm==HX509_SIGNATURE_ALGORITHM_ED25519;
    case 0x0808:
        return algorithm==HX509_SIGNATURE_ALGORITHM_ED448;
    case 0x0709:
    case 0x070A:
    case 0x070B:
    case 0x070C:
        return (algorithm==HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256)
               && (digest==HX509_DIGEST_ALGORITHM_STREEBOG_256);
    case 0x070D:
    case 0x070E:
    case 0x070F:
        return (algorithm==HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512)
               && (digest==HX509_DIGEST_ALGORITHM_STREEBOG_512);
    case 0xFE01:
    case 0xFE02:
    case 0xFE03:
        return algorithm==HX509_SIGNATURE_ALGORITHM_HSS_LMS;
    default:
    {
        htls_pq_signature_algorithm_t pq_algorithm=htls_pq_from_tls_scheme(scheme);
        if(pq_algorithm!=HTLS_PQ_SIGNATURE_ALGORITHM_NONE)
        {
            return algorithm==htls_pq_hx509_algorithm(pq_algorithm);
        }
        break;
    }
    }
    return false;
}

static bool htls_tls13_cert_signature_list_allowed(const uint16_t *algorithms,size_t algorithm_count,const uint8_t *certificate,size_t certificate_length)
{
    if((certificate==NULL) || (certificate_length==0) || (algorithms==NULL) || (algorithm_count==0))
    {
        return true;
    }
    hx509_signature_algorithm_t algorithm=hx509_signature_algorithm_get(certificate,certificate_length);
    hx509_digest_algorithm_t digest=hx509_signature_digest_get(certificate,certificate_length);
    if(algorithm==HX509_SIGNATURE_ALGORITHM_UNKNOWN)
    {
        return false;
    }
    for(size_t i=0; i<algorithm_count; i++)
    {
        if(htls_tls13_cert_sig_alg_match(algorithms[i],algorithm,digest))
        {
            return true;
        }
    }
    return false;
}

static bool htls_tls13_cert_signature_allowed(const htls_context_t *context,const uint8_t *certificate,size_t certificate_length)
{
    if((context==NULL) || !context->flags.tls13_cert_sig_algs_set)
    {
        return true;
    }
    return htls_tls13_cert_signature_list_allowed(context->tls13_cert_sig_algs,context->tls13_cert_sig_alg_count,certificate,certificate_length);
}

static bool htls_tls13_client_cert_signature_allowed(const htls_context_t *context,const uint8_t *certificate,size_t certificate_length)
{
    if((context==NULL) || !context->flags.tls13_client_cert_sig_algs_set)
    {
        return true;
    }
    return htls_tls13_cert_signature_list_allowed(context->tls13_client_cert_sig_algs,context->tls13_client_cert_sig_alg_count,certificate,certificate_length);
}

static bool htls_integer_value(const hasn1_file_pem_slice_t *slice,const uint8_t **value,size_t *length)
{
    if((slice==NULL) || (slice->data==NULL) || (slice->length==0) || (value==NULL) || (length==NULL))
    {
        return false;
    }
    const uint8_t *data=slice->data;
    size_t data_length=slice->length;
    if(data[0]==0x02)
    {
        hasn1_ber_type_t type;
        hasn1_ber_length_t ber_length;
        size_t type_length=hasn1_ber_type_get(&type,slice->data,slice->length);
        size_t length_length=hasn1_ber_length_get(&ber_length,slice->data,slice->length);
        size_t header_length=type_length+length_length;
        if((type_length>0) && (length_length>0) && (header_length<=slice->length) && (ber_length.length==(uint64_t)(slice->length-header_length)))
        {
            data=slice->data+header_length;
            data_length=(size_t)ber_length.length;
        }
    }
    size_t offset=0;
    while((offset<data_length) && (data[offset]==0))
    {
        offset++;
    }
    size_t normalized_length=data_length-offset;
    if(normalized_length==0)
    {
        return false;
    }
    *value=data+offset;
    *length=normalized_length;
    return true;
}

static bool htls_copy_integer(htls_context_t *context,const hasn1_file_pem_slice_t *slice,
                              uint8_t **output,size_t *output_length,size_t *output_capacity,bool *heap_allocated)
{
    if((context==NULL) || (output==NULL) || (output_length==NULL) || (output_capacity==NULL) || (heap_allocated==NULL))
    {
        return false;
    }
    const uint8_t *value=NULL;
    size_t length=0;
    if(!htls_integer_value(slice,&value,&length))
    {
        return false;
    }
    if((*output!=NULL) && (*output_capacity>=length))
    {
        memcpy(*output,value,length);
        *output_length=length;
        return true;
    }
    uint8_t *storage=NULL;
    bool storage_heap_allocated=false;
    if(context->heap.initialized)
    {
        storage=(uint8_t *)htls_heap_alloc(&context->heap,length);
    }
    if(storage==NULL)
    {
        storage=(uint8_t *)hmalloc(length);
        storage_heap_allocated=true;
    }
    if(storage==NULL)
    {
        return false;
    }
    memcpy(storage,value,length);
    htls_peer_buffer_free(context,*output,*heap_allocated,*output_capacity);
    *output=storage;
    *output_length=length;
    *output_capacity=length;
    *heap_allocated=storage_heap_allocated;
    return true;
}

static bool htls_rsa_key_buffers_set_integers(htls_context_t *context,
                                              uint8_t **n,size_t *n_length,size_t *n_capacity,bool *n_heap_allocated,
                                              uint8_t **e,size_t *e_length,size_t *e_capacity,bool *e_heap_allocated,
                                              const hasn1_file_pem_slice_t *modulus,const hasn1_file_pem_slice_t *exponent)
{
    if(!htls_copy_integer(context,modulus,n,n_length,n_capacity,n_heap_allocated)
            || !htls_copy_integer(context,exponent,e,e_length,e_capacity,e_heap_allocated))
    {
        htls_rsa_key_buffers_clear(context,n,n_length,n_capacity,n_heap_allocated,e,e_length,e_capacity,e_heap_allocated);
        return false;
    }
    size_t key_bytes=0;
    if(!htls_rsa_public_key_validate(*n,*n_length,*e,*e_length,NULL,&key_bytes,NULL,NULL))
    {
        htls_rsa_key_buffers_clear(context,n,n_length,n_capacity,n_heap_allocated,e,e_length,e_capacity,e_heap_allocated);
        return false;
    }
    return true;
}

static bool htls_peer_key_rsa_set_integers(htls_context_t *context,htls_rsa_peer_key_t *key,
                                           const hasn1_file_pem_slice_t *modulus,const hasn1_file_pem_slice_t *exponent)
{
    if((context==NULL) || (key==NULL))
    {
        return false;
    }
    return htls_rsa_key_buffers_set_integers(context,
                                             &key->n,&key->n_length,&key->n_capacity,&key->n_heap_allocated,
                                             &key->e,&key->e_length,&key->e_capacity,&key->e_heap_allocated,
                                             modulus,exponent);
}

#define HTLS_MAX_REVOCATION_ITEMS 16
#define HTLS_MAX_REVOCATION_FETCHED 32

typedef struct
{
    hx509_certificate_der_t htls_tls_crls[HTLS_MAX_REVOCATION_ITEMS];
    size_t crl_count;
    hx509_certificate_der_t ocsp_responses[HTLS_MAX_REVOCATION_ITEMS];
    size_t ocsp_response_count;
    uint8_t *htls_tls_fetched[HTLS_MAX_REVOCATION_FETCHED];
    size_t fetched_count;
} htls_revocation_data_t;

typedef struct
{
    htls_context_t *htls_tls_context;
    htls_revocation_data_t *htls_tls_data;
    bool htls_tls_crl;
} htls_revocation_fetch_context_t;

static void htls_revocation_data_cleanup(htls_revocation_data_t *data)
{
    if(data==NULL)
    {
        return;
    }
    for(size_t i=0; i<data->fetched_count; i++)
    {
        if(data->htls_tls_fetched[i]!=NULL)
        {
            hfree(data->htls_tls_fetched[i]);
            data->htls_tls_fetched[i]=NULL;
        }
    }
    data->fetched_count=0;
}

static bool htls_revocation_uri_callback(void *usr,const uint8_t *uri,size_t uri_length)
{
    htls_revocation_fetch_context_t *fetch_context=(htls_revocation_fetch_context_t *)usr;
    if((fetch_context==NULL) || (fetch_context->htls_tls_context==NULL) || (fetch_context->htls_tls_data==NULL)
            || (uri==NULL) || (uri_length==0))
    {
        return true;
    }
    if(fetch_context->htls_tls_context->htls_tls_config.revocation_fetch_callback==NULL)
    {
        return true;
    }
    uint8_t *der=NULL;
    size_t der_length=0;
    if(!fetch_context->htls_tls_context->htls_tls_config.revocation_fetch_callback(fetch_context->htls_tls_context,uri,uri_length,&der,&der_length,
            fetch_context->htls_tls_context->htls_tls_config.revocation_fetch_usr))
    {
        return true;
    }
    if((der==NULL) || (der_length==0))
    {
        if(der!=NULL)
        {
            hfree(der);
        }
        return true;
    }
    bool stored=false;
    if(fetch_context->htls_tls_crl)
    {
        if(fetch_context->htls_tls_data->crl_count<HTLS_MAX_REVOCATION_ITEMS)
        {
            fetch_context->htls_tls_data->htls_tls_crls[fetch_context->htls_tls_data->crl_count].der=der;
            fetch_context->htls_tls_data->htls_tls_crls[fetch_context->htls_tls_data->crl_count].length=der_length;
            fetch_context->htls_tls_data->crl_count++;
            stored=true;
        }
    }
    else
    {
        if(fetch_context->htls_tls_data->ocsp_response_count<HTLS_MAX_REVOCATION_ITEMS)
        {
            fetch_context->htls_tls_data->ocsp_responses[fetch_context->htls_tls_data->ocsp_response_count].der=der;
            fetch_context->htls_tls_data->ocsp_responses[fetch_context->htls_tls_data->ocsp_response_count].length=der_length;
            fetch_context->htls_tls_data->ocsp_response_count++;
            stored=true;
        }
    }
    if(stored && (fetch_context->htls_tls_data->fetched_count<HTLS_MAX_REVOCATION_FETCHED))
    {
        fetch_context->htls_tls_data->htls_tls_fetched[fetch_context->htls_tls_data->fetched_count++]=der;
    }
    else
    {
        hfree(der);
    }
    return true;
}

static void htls_prepare_validation_params(htls_context_t *context,const hx509_certificate_der_t *certificates,size_t certificate_count,
        hx509_path_validation_params_t *params,htls_revocation_data_t *revocation_data)
{
    memset(revocation_data,0,sizeof(*revocation_data));
    memset(params,0,sizeof(*params));
    params->validation_time=htls_time_now();
    params->max_depth=16;
    params->purpose=HX509_PURPOSE_SERVER_AUTH;
    params->revocation_mode=(hx509_revocation_mode_t)context->htls_tls_config.revocation_mode;
    params->revocation_soft_fail=context->htls_tls_config.flags.revocation_soft_fail;
    size_t crl_count=context->htls_tls_config.crl_count;
    if(crl_count>HTLS_MAX_REVOCATION_ITEMS)
    {
        crl_count=HTLS_MAX_REVOCATION_ITEMS;
    }
    for(size_t i=0; i<crl_count; i++)
    {
        revocation_data->htls_tls_crls[i].der=context->htls_tls_config.crls[i].der;
        revocation_data->htls_tls_crls[i].length=context->htls_tls_config.crls[i].length;
    }
    revocation_data->crl_count=crl_count;
    size_t ocsp_count=context->htls_tls_config.ocsp_response_count;
    if(ocsp_count>HTLS_MAX_REVOCATION_ITEMS)
    {
        ocsp_count=HTLS_MAX_REVOCATION_ITEMS;
    }
    for(size_t i=0; i<ocsp_count; i++)
    {
        revocation_data->ocsp_responses[i].der=context->htls_tls_config.ocsp_responses[i].der;
        revocation_data->ocsp_responses[i].length=context->htls_tls_config.ocsp_responses[i].length;
    }
    revocation_data->ocsp_response_count=ocsp_count;

    if((context->htls_tls_config.revocation_fetch_callback!=NULL)
            && (context->htls_tls_config.revocation_mode!=HTLS_REVOCATION_NONE))
    {
        htls_revocation_fetch_context_t fetch_context;
        fetch_context.htls_tls_context=context;
        fetch_context.htls_tls_data=revocation_data;
        for(size_t i=0; i<certificate_count; i++)
        {
            if((certificates[i].der==NULL) || (certificates[i].length==0))
            {
                continue;
            }
            if((context->htls_tls_config.revocation_mode==HTLS_REVOCATION_CRL)
                    || (context->htls_tls_config.revocation_mode==HTLS_REVOCATION_CRL_OR_OCSP))
            {
                fetch_context.htls_tls_crl=true;
                (void)hx509_certificate_crl_distribution_points_get(certificates[i].der,certificates[i].length,
                        htls_revocation_uri_callback,&fetch_context);
            }
            if((context->htls_tls_config.revocation_mode==HTLS_REVOCATION_OCSP)
                    || (context->htls_tls_config.revocation_mode==HTLS_REVOCATION_CRL_OR_OCSP))
            {
                fetch_context.htls_tls_crl=false;
                (void)hx509_certificate_ocsp_responder_uris_get(certificates[i].der,certificates[i].length,
                        htls_revocation_uri_callback,&fetch_context);
            }
        }
    }

    params->crls=revocation_data->htls_tls_crls;
    params->crl_count=revocation_data->crl_count;
    params->ocsp_responses=revocation_data->ocsp_responses;
    params->ocsp_response_count=revocation_data->ocsp_response_count;
}

/* 读取DER TLV并返回内容，用于解析DH证书公钥参数。 */
static bool htls_dh_der_read_tlv(const uint8_t *data,size_t length,size_t *offset,uint8_t expected_tag,
                                 const uint8_t **value,size_t *value_length)
{
    if((data==NULL) || (offset==NULL) || (value==NULL) || (value_length==NULL) || (*offset>=length))
    {
        return false;
    }
    size_t position=*offset;
    uint8_t tag=data[position++];
    if((expected_tag!=0) && (tag!=expected_tag))
    {
        return false;
    }
    if(position>=length)
    {
        return false;
    }
    size_t content_length=data[position++];
    if((content_length&0x80)!=0)
    {
        size_t count=content_length&0x7F;
        if((count==0) || (count>4) || ((position+count)>length))
        {
            return false;
        }
        content_length=0;
        for(size_t i=0; i<count; i++)
        {
            content_length=(content_length<<8)|data[position++];
        }
    }
    if(content_length>(length-position))
    {
        return false;
    }
    *value=data+position;
    *value_length=content_length;
    *offset=position+content_length;
    return true;
}

static bool htls_dh_der_integer(const uint8_t *data,size_t length,size_t *offset,
                                const uint8_t **value,size_t *value_length)
{
    const uint8_t *integer=NULL;
    size_t integer_length=0;
    if(!htls_dh_der_read_tlv(data,length,offset,0x02,&integer,&integer_length)
            || (integer==NULL) || (integer_length==0) || ((integer[0]&0x80)!=0))
    {
        return false;
    }
    size_t skip=0;
    while((skip<integer_length) && (integer[skip]==0))
    {
        skip++;
    }
    if(skip==integer_length)
    {
        return false;
    }
    *value=integer+skip;
    *value_length=integer_length-skip;
    return true;
}

/* 从SPKI公钥对象提取DH参数(p,g)与公钥Y（支持dhpublicnumber与dhKeyAgreement）。 */
static bool htls_certificate_dh_public_key_from_object(const hasn1_file_pem_object_t *key_object,
                                                       const uint8_t **prime,size_t *prime_length,
                                                       const uint8_t **generator,size_t *generator_length,
                                                       const uint8_t **public_key,size_t *public_key_length)
{
    if((key_object==NULL) || (prime==NULL) || (prime_length==NULL)
            || (generator==NULL) || (generator_length==NULL)
            || (public_key==NULL) || (public_key_length==NULL)
            || (key_object->type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY)
            || (key_object->data.pkey.algorithm_type!=HASN1_FILE_PEM_PKEY_ALGORITHM_DH))
    {
        return false;
    }
    const hasn1_file_pem_slice_t *algorithm=&key_object->data.pkey.algorithm;
    const uint8_t *sequence=NULL;
    size_t sequence_length=0;
    size_t offset=0;
    if(!htls_dh_der_read_tlv(algorithm->data,algorithm->length,&offset,0x30,&sequence,&sequence_length))
    {
        return false;
    }
    size_t inner_offset=0;
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    if(!htls_dh_der_read_tlv(sequence,sequence_length,&inner_offset,0x06,&oid,&oid_length))
    {
        return false;
    }
    static const uint8_t dh_public_oid[]={0x2A,0x86,0x48,0xCE,0x3E,0x02,0x01};
    static const uint8_t dh_key_agreement_oid[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x03,0x01};
    bool dh_public_number=(oid_length==sizeof(dh_public_oid)) && (memcmp(oid,dh_public_oid,oid_length)==0);
    bool dh_key_agreement=(oid_length==sizeof(dh_key_agreement_oid)) && (memcmp(oid,dh_key_agreement_oid,oid_length)==0);
    if(!dh_public_number && !dh_key_agreement)
    {
        return false;
    }
    const uint8_t *params=NULL;
    size_t params_length=0;
    if(!htls_dh_der_read_tlv(sequence,sequence_length,&inner_offset,0x30,&params,&params_length)
            || (inner_offset!=sequence_length))
    {
        return false;
    }
    size_t params_offset=0;
    if(!htls_dh_der_integer(params,params_length,&params_offset,prime,prime_length)
            || !htls_dh_der_integer(params,params_length,&params_offset,generator,generator_length))
    {
        return false;
    }
    /* 可选的q/j/validationParms或privateValueLength：仅校验TLV结构完整。 */
    while(params_offset<params_length)
    {
        const uint8_t *ignored=NULL;
        size_t ignored_length=0;
        if(!htls_dh_der_read_tlv(params,params_length,&params_offset,0,&ignored,&ignored_length))
        {
            return false;
        }
    }
    const uint8_t *bit_string=NULL;
    size_t bit_string_length=0;
    if(!htls_bit_string_value(&key_object->data.pkey.public_key,&bit_string,&bit_string_length)
            || (bit_string==NULL) || (bit_string_length==0))
    {
        return false;
    }
    size_t public_offset=0;
    if(!htls_dh_der_integer(bit_string,bit_string_length,&public_offset,public_key,public_key_length)
            || (public_offset!=bit_string_length))
    {
        return false;
    }
    return true;
}

/*
 * 从SPKI公钥对象中提取并校验EC公钥（静态ECDH使用）。
 * 输出为压缩点，便于后续与htls_ec_shared_secret/ec_public_from_private比较。
 */
static bool htls_ec_public_key_from_object(const hasn1_file_pem_object_t *key_object,uint16_t *named_curve,
        uint8_t *compressed,size_t *compressed_length)
{
    if((key_object==NULL) || (named_curve==NULL) || (compressed==NULL) || (compressed_length==NULL)
            || (key_object->type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY)
            || (key_object->data.pkey.algorithm_type!=HASN1_FILE_PEM_PKEY_ALGORITHM_EC))
    {
        return false;
    }
    uint16_t curve=htls_ec_curve_from_algorithm(&key_object->data.pkey.algorithm);
    if((curve==0) || (htls_ec_field_bytes(curve)==0))
    {
        return false;
    }
    const uint8_t *point=NULL;
    size_t point_length=0;
    if(!htls_bit_string_value(&key_object->data.pkey.public_key,&point,&point_length)
            || (point==NULL) || !htls_ec_public_validate(curve,point,point_length))
    {
        return false;
    }
    if(!htls_ec_public_compress(curve,point,point_length,compressed,compressed_length))
    {
        return false;
    }
    *named_curve=curve;
    return true;
}

/* 从DER证书提取并校验静态ECDH的EC公钥。 */
static bool htls_certificate_ec_public_key(const uint8_t *certificate,size_t certificate_length,
        uint16_t *named_curve,uint8_t *compressed,size_t *compressed_length)
{
    if((certificate==NULL) || (certificate_length==0))
    {
        return false;
    }
    hasn1_file_pem_object_t certificate_object;
    if(!hasn1_file_pem_parse_object(certificate,certificate_length,"CERTIFICATE",&certificate_object,NULL,NULL)
            || (certificate_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    const hasn1_file_pem_slice_t *spki=&certificate_object.data.certificate.subject_public_key_info;
    hasn1_file_pem_object_t key_object;
    if(!hasn1_file_pem_parse_object(spki->data,spki->length,"PUBLIC KEY",&key_object,NULL,NULL))
    {
        return false;
    }
    return htls_ec_public_key_from_object(&key_object,named_curve,compressed,compressed_length);
}

static bool htls_certificate_spki(const uint8_t *certificate,size_t certificate_length,
                                  const uint8_t **spki,size_t *spki_length)
{
    if((certificate==NULL) || (certificate_length==0) || (spki==NULL) || (spki_length==NULL))
    {
        return false;
    }
    hasn1_file_pem_object_t certificate_object;
    if(!hasn1_file_pem_parse_object(certificate,certificate_length,"CERTIFICATE",&certificate_object,NULL,NULL)
            || (certificate_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    const hasn1_file_pem_slice_t *slice=&certificate_object.data.certificate.subject_public_key_info;
    if((slice->data==NULL) || (slice->length==0))
    {
        return false;
    }
    *spki=slice->data;
    *spki_length=slice->length;
    return true;
}

static bool htls_peer_key_set_from_spki(htls_context_t *context,const uint8_t *spki_data,size_t spki_length)
{
    if(context==NULL)
    {
        return false;
    }
    htls_peer_key_clear(context);
    if((spki_data==NULL) || (spki_length==0))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    hasn1_file_pem_object_t key_object;
    if(!hasn1_file_pem_parse_object(spki_data,spki_length,"PUBLIC KEY",&key_object,NULL,NULL)
            || (key_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
    {
        if(!htls_peer_key_rsa_set_integers(context,&context->peer_key.rsa,
                                           &key_object.data.rsa_public_key.modulus,
                                           &key_object.data.rsa_public_key.public_exponent))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        memset(&context->peer_pss,0,sizeof(context->peer_pss));
        if(htls_pss_info_from_algorithm(&key_object.data.pkey.algorithm,&context->peer_pss))
        {
            context->peer_key_type=HTLS_CERTIFICATE_KEY_RSA_PSS;
        }
        else
        {
            context->peer_key_type=HTLS_CERTIFICATE_KEY_RSA;
        }
        return true;
    }
    htls_pq_signature_algorithm_t pq_algorithm=htls_pq_from_asn1_pkey(key_object.data.pkey.algorithm_type);
    if(pq_algorithm!=HTLS_PQ_SIGNATURE_ALGORITHM_NONE)
    {
        context->peer_key_type=HTLS_CERTIFICATE_KEY_PQ;
        context->peer_pq_algorithm=pq_algorithm;
        if(!htls_peer_key_set_spki(context,spki_data,spki_length))
        {
            htls_peer_key_clear(context);
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        return true;
    }
    if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_EC)
    {
        context->peer_key_type=HTLS_CERTIFICATE_KEY_EC;
    }
    else if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519)
    {
        context->peer_key_type=HTLS_CERTIFICATE_KEY_ED25519;
    }
    else if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED448)
    {
        context->peer_key_type=HTLS_CERTIFICATE_KEY_ED448;
    }
    else if((key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_256)
            || (key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512))
    {
        bool is512=(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512);
        uint8_t curve=0;
        uint8_t public_key[128];
        size_t public_key_length=0;
        if(!htls_gost_parse_spki(spki_data,spki_length,&curve,public_key,&public_key_length)
                || (htls_gost_curve_from_index(curve)==NULL)
                || (htls_gost_curve_from_index(curve)->bytes!=(is512?64u:32u)))
        {
            htls_peer_key_clear(context);
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        context->peer_key_type=is512?HTLS_CERTIFICATE_KEY_GOST_512:HTLS_CERTIFICATE_KEY_GOST_256;
        context->peer_gost_curve=curve;
        memcpy(context->peer_gost_public_key,public_key,public_key_length);
        context->peer_gost_public_key_length=public_key_length;
        return true;
    }
    else if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_DSA)
    {
        context->peer_key_type=HTLS_CERTIFICATE_KEY_DSA;
    }
    else if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_SM2)
    {
        context->peer_key_type=HTLS_CERTIFICATE_KEY_SM2;
    }
    else
    {
        /* 有状态LMS/HSS/XMSS公钥由TLS1.3私有方案按SPKI原始位串验证。 */
        context->peer_key_type=HTLS_CERTIFICATE_KEY_STATEFUL;
    }
    if(!htls_peer_key_set_spki(context,spki_data,spki_length))
    {
        htls_peer_key_clear(context);
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    return true;
}

static bool htls_peer_key_set_from_certificate(htls_context_t *context,const uint8_t *certificate,size_t certificate_length)
{
    htls_peer_key_clear(context);
    const uint8_t *spki_data=NULL;
    size_t spki_length=0;
    if(!htls_certificate_spki(certificate,certificate_length,&spki_data,&spki_length))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    return htls_peer_key_set_from_spki(context,spki_data,spki_length);
}

static bool htls_peer_client_key_set_from_spki(htls_context_t *context,const uint8_t *spki_data,size_t spki_length)
{
    if(context==NULL)
    {
        return false;
    }
    htls_client_peer_key_clear(context);
    if((spki_data==NULL) || (spki_length==0))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    hasn1_file_pem_object_t key_object;
    if(!hasn1_file_pem_parse_object(spki_data,spki_length,"PUBLIC KEY",&key_object,NULL,NULL)
            || (key_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
    {
        if(!htls_rsa_key_buffers_set_integers(context,
                                              &context->peer_client_key.rsa.n,&context->peer_client_key.rsa.n_length,
                                              &context->peer_client_key.rsa.n_capacity,&context->peer_client_key.rsa.n_heap_allocated,
                                              &context->peer_client_key.rsa.e,&context->peer_client_key.rsa.e_length,
                                              &context->peer_client_key.rsa.e_capacity,&context->peer_client_key.rsa.e_heap_allocated,
                                              &key_object.data.rsa_public_key.modulus,
                                              &key_object.data.rsa_public_key.public_exponent))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        memset(&context->peer_client_pss,0,sizeof(context->peer_client_pss));
        if(htls_pss_info_from_algorithm(&key_object.data.pkey.algorithm,&context->peer_client_pss))
        {
            context->peer_client_key_type=HTLS_CERTIFICATE_KEY_RSA_PSS;
        }
        else
        {
            context->peer_client_key_type=HTLS_CERTIFICATE_KEY_RSA;
        }
        return true;
    }
    htls_pq_signature_algorithm_t pq_algorithm=htls_pq_from_asn1_pkey(key_object.data.pkey.algorithm_type);
    if(pq_algorithm!=HTLS_PQ_SIGNATURE_ALGORITHM_NONE)
    {
        context->peer_client_key_type=HTLS_CERTIFICATE_KEY_PQ;
        context->peer_client_pq_algorithm=pq_algorithm;
        if(!htls_peer_client_spki_set(context,spki_data,spki_length))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        return true;
    }
    if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_EC)
    {
        uint16_t named_curve=htls_ec_curve_from_algorithm(&key_object.data.pkey.algorithm);
        const uint8_t *point=NULL;
        size_t point_length=0;
        if((named_curve==0)
                || !htls_bit_string_value(&key_object.data.pkey.public_key,&point,&point_length)
                || !htls_ec_public_compress(named_curve,point,point_length,context->peer_client_key.ec.public_key,&context->peer_client_key.ec.public_key_length))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        context->peer_client_key.ec.htls_tls_curve=named_curve;
        context->peer_client_key_type=HTLS_CERTIFICATE_KEY_EC;
    }
    else if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519)
    {
        context->peer_client_key_type=HTLS_CERTIFICATE_KEY_ED25519;
    }
    else if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED448)
    {
        context->peer_client_key_type=HTLS_CERTIFICATE_KEY_ED448;
    }
    else if((key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_256)
            || (key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512))
    {
        bool is512=(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512);
        uint8_t curve=0;
        uint8_t public_key[128];
        size_t public_key_length=0;
        if(!htls_gost_parse_spki(spki_data,spki_length,&curve,public_key,&public_key_length)
                || (htls_gost_curve_from_index(curve)==NULL)
                || (htls_gost_curve_from_index(curve)->bytes!=(is512?64u:32u)))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        context->peer_client_key_type=is512?HTLS_CERTIFICATE_KEY_GOST_512:HTLS_CERTIFICATE_KEY_GOST_256;
        context->peer_client_gost_curve=curve;
        memcpy(context->peer_client_gost_public_key,public_key,public_key_length);
        context->peer_client_gost_public_key_length=public_key_length;
        return true;
    }
    else if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_DSA)
    {
        context->peer_client_key_type=HTLS_CERTIFICATE_KEY_DSA;
    }
    else if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_SM2)
    {
        context->peer_client_key_type=HTLS_CERTIFICATE_KEY_SM2;
    }
    else
    {
        context->peer_client_key_type=HTLS_CERTIFICATE_KEY_STATEFUL;
    }
    if(!htls_peer_client_spki_set(context,spki_data,spki_length))
    {
        htls_client_peer_key_clear(context);
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    return true;
}

static bool htls_peer_client_key_set_from_certificate(htls_context_t *context,const uint8_t *certificate,size_t certificate_length)
{
    htls_client_peer_key_clear(context);
    const uint8_t *spki_data=NULL;
    size_t spki_length=0;
    if(!htls_certificate_spki(certificate,certificate_length,&spki_data,&spki_length))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    return htls_peer_client_key_set_from_spki(context,spki_data,spki_length);
}

static bool htls_parse_certificate(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    if(context->flags.server_certificate_type_mismatch)
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED_CERTIFICATE);
        htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_VERIFY);
        return false;
    }
    if(context->server_certificate_type==HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY)
    {
        htls_reader_t reader;
        htls_reader_init(&reader,body,body_length);
        uint32_t spki_length=htls_reader_u24(&reader);
        const uint8_t *spki=htls_reader_bytes(&reader,spki_length);
        if(!reader.flags.ok || (spki_length==0) || (spki==NULL)
                || (reader.htls_tls_offset!=reader.htls_tls_length))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        if((context->htls_tls_config.verify_callback!=NULL)
                && !context->htls_tls_config.verify_callback(context,spki,spki_length,context->htls_tls_config.verify_usr))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_VERIFY);
            return false;
        }
        return htls_peer_key_set_from_spki(context,spki,spki_length);
    }
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint32_t certificate_list_length=htls_reader_u24(&reader);
    if(!reader.flags.ok || (certificate_list_length==0) || (certificate_list_length > (reader.htls_tls_length-reader.htls_tls_offset)))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    hx509_certificate_der_t certificates[HTLS_MAX_CERTIFICATE_CHAIN];
    size_t certificate_count=0;
    size_t consumed=0;
    while(consumed < certificate_list_length)
    {
        size_t max_chain=htls_certificate_chain_limit(&context->htls_tls_config);
        if(certificate_count >= max_chain)
        {
            htls_set_error(context,HTLS_ERROR_CERTIFICATE_CHAIN_TOO_LONG);
            htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_VERIFY);
            return false;
        }
        uint32_t certificate_length=htls_reader_u24(&reader);
        const uint8_t *certificate=htls_reader_bytes(&reader,certificate_length);
        if(!reader.flags.ok || (certificate==NULL))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        certificates[certificate_count].der=certificate;
        certificates[certificate_count].length=certificate_length;
        certificate_count++;
        consumed+=3+certificate_length;
    }
    if((certificate_count==0) || (consumed!=certificate_list_length))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }

    if(context->htls_tls_config.flags.verify_ocsp_stapling)
    {
        if(context->peer_leaf_certificate!=NULL)
        {
            htls_secure_zero(context->peer_leaf_certificate,context->peer_leaf_certificate_length);
            hfree(context->peer_leaf_certificate);
            context->peer_leaf_certificate=NULL;
            context->peer_leaf_certificate_length=0;
        }
        if(context->peer_issuer_certificate!=NULL)
        {
            htls_secure_zero(context->peer_issuer_certificate,context->peer_issuer_certificate_length);
            hfree(context->peer_issuer_certificate);
            context->peer_issuer_certificate=NULL;
            context->peer_issuer_certificate_length=0;
        }
        size_t issuer_index=(certificate_count>1)?1:0;
        context->peer_leaf_certificate=(uint8_t *)hmalloc(certificates[0].length);
        context->peer_issuer_certificate=(uint8_t *)hmalloc(certificates[issuer_index].length);
        if((context->peer_leaf_certificate==NULL) || (context->peer_issuer_certificate==NULL))
        {
            if(context->peer_leaf_certificate!=NULL)
            {
                hfree(context->peer_leaf_certificate);
                context->peer_leaf_certificate=NULL;
            }
            if(context->peer_issuer_certificate!=NULL)
            {
                hfree(context->peer_issuer_certificate);
                context->peer_issuer_certificate=NULL;
            }
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        memcpy(context->peer_leaf_certificate,certificates[0].der,certificates[0].length);
        context->peer_leaf_certificate_length=certificates[0].length;
        memcpy(context->peer_issuer_certificate,certificates[issuer_index].der,certificates[issuer_index].length);
        context->peer_issuer_certificate_length=certificates[issuer_index].length;
    }

    const uint8_t *certificate=certificates[0].der;
    size_t certificate_length=certificates[0].length;
    hasn1_file_pem_object_t certificate_object;
    if(!hasn1_file_pem_parse_object(certificate,certificate_length,"CERTIFICATE",&certificate_object,NULL,NULL)
            || (certificate_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }

    htls_verify_mode_t verify_mode=context->htls_tls_config.verify_mode;
    /* 安全默认：DEFAULT与PEER都验证；仅显式NONE跳过。无信任锚时验证失败。 */
    bool verify_peer=(verify_mode!=HTLS_VERIFY_NONE);
    if(verify_peer)
    {
        hx509_certificate_der_t anchors[8];
        size_t anchor_count=0;
        if((context->htls_tls_config.trust_anchors!=NULL) && (context->htls_tls_config.trust_anchor_count>0))
        {
            anchor_count=context->htls_tls_config.trust_anchor_count;
            if(anchor_count>sizeof(anchors)/sizeof(anchors[0]))
            {
                /* 信任锚数量超出验证数组上限：失败关闭，不静默忽略。 */
                htls_set_error(context,HTLS_ERROR_UNKNOWN_CA);
                htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_UNKNOWN_CA);
                return false;
            }
            for(size_t i=0; i<anchor_count; i++)
            {
                anchors[i].der=context->htls_tls_config.trust_anchors[i].der;
                anchors[i].length=context->htls_tls_config.trust_anchors[i].length;
            }
        }
        else if((context->htls_tls_config.trust_anchor!=NULL) && (context->htls_tls_config.trust_anchor_length>0))
        {
            anchors[0].der=context->htls_tls_config.trust_anchor;
            anchors[0].length=context->htls_tls_config.trust_anchor_length;
            anchor_count=1;
        }
        if(anchor_count==0)
        {
            htls_set_error(context,HTLS_ERROR_UNKNOWN_CA);
            htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_UNKNOWN_CA);
            return false;
        }
        hx509_path_validation_params_t params;
        htls_revocation_data_t revocation_data;
        htls_prepare_validation_params(context,certificates,certificate_count,&params,&revocation_data);
        params.trust_anchors=anchors;
        params.trust_anchor_count=anchor_count;
        hx509_path_validation_result_t validation_result=hx509_path_validate(certificate,certificate_length,certificates+1,certificate_count-1,&params);
        htls_revocation_data_cleanup(&revocation_data);
        if(validation_result!=HX509_PATH_VALIDATION_OK)
        {
#if HTLS_ENABLE_OPS_HOOKS
            uint32_t reason=HTLS_OPS_REASON_VERIFY;
#endif
            switch(validation_result)
            {
            case HX509_PATH_VALIDATION_ERROR_EXPIRED:
            case HX509_PATH_VALIDATION_ERROR_NOT_YET_VALID:
                htls_set_error(context,HTLS_ERROR_CERTIFICATE_EXPIRED);
#if HTLS_ENABLE_OPS_HOOKS
            reason=HTLS_OPS_REASON_EXPIRED;
#endif
                break;
            case HX509_PATH_VALIDATION_ERROR_ISSUER_NOT_FOUND:
                htls_set_error(context,HTLS_ERROR_UNKNOWN_CA);
#if HTLS_ENABLE_OPS_HOOKS
            reason=HTLS_OPS_REASON_UNKNOWN_CA;
#endif
                break;
            default:
                htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
                break;
            }
            htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,reason);
            return false;
        }
        if(context->htls_tls_config.flags.require_hostname)
        {
            if((context->htls_tls_config.server_name==NULL) || (context->htls_tls_config.server_name[0]=='\0'))
            {
                htls_set_error(context,HTLS_ERROR_HOSTNAME_MISMATCH);
                htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_HOSTNAME_MISMATCH);
                return false;
            }
            if(!hx509_certificate_match_hostname(certificate,certificate_length,context->htls_tls_config.server_name))
            {
                htls_set_error(context,HTLS_ERROR_HOSTNAME_MISMATCH);
                htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_HOSTNAME_MISMATCH);
                return false;
            }
        }
    }

    if((context->htls_tls_config.verify_callback!=NULL)
            && !context->htls_tls_config.verify_callback(context,certificate,certificate_length,context->htls_tls_config.verify_usr))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_VERIFY);
        return false;
    }

    const hasn1_file_pem_slice_t *spki=&certificate_object.data.certificate.subject_public_key_info;
    hasn1_file_pem_object_t key_object;
    if(!hasn1_file_pem_parse_object(spki->data,spki->length,"PUBLIC KEY",&key_object,NULL,NULL)
            || (key_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }

    htls_peer_key_clear(context);
    bool need_rsa=(context->suite_info==NULL)
                  || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_RSA)
                  || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA)
                  || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_RSA)
                  || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_RSA)
                  || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_RSA_PSK);
    if(need_rsa)
    {
        if(key_object.data.pkey.algorithm_type!=HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        if(!htls_peer_key_rsa_set_integers(context,&context->peer_key.rsa,
                                           &key_object.data.rsa_public_key.modulus,
                                           &key_object.data.rsa_public_key.public_exponent))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        /* 先设置类型,确保任何失败路径都能由htls_peer_key_clear释放n/e。 */
        context->peer_key_type=HTLS_CERTIFICATE_KEY_RSA;
        memset(&context->peer_pss,0,sizeof(context->peer_pss));
        if(htls_pss_info_from_algorithm(&key_object.data.pkey.algorithm,&context->peer_pss))
        {
            if((context->suite_info!=NULL)
                    && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_RSA)
                        || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_RSA_PSK)))
            {
                htls_peer_key_clear(context);
                htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
                return false;
            }
            context->peer_key_type=HTLS_CERTIFICATE_KEY_RSA_PSS;
        }
        return true;
    }

    if((context->suite_info!=NULL) && htls_key_exchange_is_static_dh(context->suite_info->key_exchange))
    {
        hx509_signature_algorithm_t signature_algorithm
            =hx509_signature_algorithm_get(certificate,certificate_length);
        bool signature_ok=(context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DH_RSA_STATIC)
                          ?htls_certificate_signature_is_rsa(signature_algorithm)
                          :htls_certificate_signature_is_dsa(signature_algorithm);
        const uint8_t *dh_prime=NULL;
        size_t dh_prime_length=0;
        const uint8_t *dh_generator=NULL;
        size_t dh_generator_length=0;
        const uint8_t *dh_public=NULL;
        size_t dh_public_length=0;
        if(!signature_ok
                || (key_object.data.pkey.algorithm_type!=HASN1_FILE_PEM_PKEY_ALGORITHM_DH)
                || !htls_certificate_dh_public_key_from_object(&key_object,&dh_prime,&dh_prime_length,
                        &dh_generator,&dh_generator_length,&dh_public,&dh_public_length)
                || !htls_dh_setup_public(context,dh_prime,dh_prime_length,dh_generator,dh_generator_length,
                                         dh_public,dh_public_length))
        {
            htls_peer_key_clear(context);
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        context->peer_key_type=HTLS_CERTIFICATE_KEY_DH;
        return true;
    }

    if((key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_256)
            || (key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512))
    {
        bool is512=(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512);
        uint8_t curve=0;
        uint8_t public_key[128];
        size_t public_key_length=0;
        if(!htls_gost_parse_spki(spki->data,spki->length,&curve,public_key,&public_key_length)
                || (htls_gost_curve_from_index(curve)==NULL)
                || (htls_gost_curve_from_index(curve)->bytes!=(is512?64u:32u)))
        {
            htls_peer_key_clear(context);
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        context->peer_key_type=is512?HTLS_CERTIFICATE_KEY_GOST_512:HTLS_CERTIFICATE_KEY_GOST_256;
        context->peer_gost_curve=curve;
        memcpy(context->peer_gost_public_key,public_key,public_key_length);
        context->peer_gost_public_key_length=public_key_length;
        return true;
    }

    htls_pq_signature_algorithm_t pq_algorithm=htls_pq_from_asn1_pkey(key_object.data.pkey.algorithm_type);
    if(pq_algorithm!=HTLS_PQ_SIGNATURE_ALGORITHM_NONE)
    {
        context->peer_key_type=HTLS_CERTIFICATE_KEY_PQ;
        context->peer_pq_algorithm=pq_algorithm;
        if(!htls_peer_key_set_spki(context,spki->data,spki->length))
        {
            htls_peer_key_clear(context);
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        return true;
    }
    if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_EC)
    {
        context->peer_key_type=HTLS_CERTIFICATE_KEY_EC;
    }
    else if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519)
    {
        context->peer_key_type=HTLS_CERTIFICATE_KEY_ED25519;
    }
    else if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED448)
    {
        context->peer_key_type=HTLS_CERTIFICATE_KEY_ED448;
    }
    else if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_DSA)
    {
        context->peer_key_type=HTLS_CERTIFICATE_KEY_DSA;
    }
    else
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    if(!htls_peer_key_set_spki(context,spki->data,spki->length))
    {
        htls_peer_key_clear(context);
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    if((context->suite_info!=NULL) && htls_key_exchange_is_static_ecdh(context->suite_info->key_exchange))
    {
        /* ECDH_RSA/ECDH_ECDSA套件要求EC证书分别由RSA/ECDSA签发。 */
        hx509_signature_algorithm_t signature_algorithm
            =hx509_signature_algorithm_get(certificates[0].der,certificates[0].length);
        bool signature_ok=(context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC)
                          ?htls_certificate_signature_is_ecdsa(signature_algorithm)
                          :htls_certificate_signature_is_rsa(signature_algorithm);
        if(!signature_ok)
        {
            htls_peer_key_clear(context);
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        /* 静态ECDH：服务端证书的EC公钥即ECDH公钥，必须为合法曲线点。 */
        uint16_t named_curve=0;
        uint8_t compressed[67];
        size_t compressed_length=0;
        if((context->peer_key_type!=HTLS_CERTIFICATE_KEY_EC)
                || !htls_ec_public_key_from_object(&key_object,&named_curve,compressed,&compressed_length)
                || (compressed_length>sizeof(context->ec_public_state.peer_public_key.htls_tls_data)))
        {
            htls_peer_key_clear(context);
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        context->ec_named_curve=named_curve;
        memcpy(context->ec_public_state.peer_public_key.htls_tls_data,compressed,compressed_length);
        context->ec_public_state.peer_public_key.htls_tls_length=compressed_length;
    }
    return true;
}

static bool htls_parse_client_certificate(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    if(context->client_certificate_type==HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY)
    {
        htls_reader_t rpk_reader;
        htls_reader_init(&rpk_reader,body,body_length);
        uint32_t spki_length=htls_reader_u24(&rpk_reader);
        const uint8_t *spki=htls_reader_bytes(&rpk_reader,spki_length);
        if(!rpk_reader.flags.ok || (spki==NULL))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        if(rpk_reader.htls_tls_offset!=rpk_reader.htls_tls_length)
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        htls_client_peer_key_clear(context);
        context->flags.client_certificate_present=false;
        if(spki_length==0)
        {
            if(context->htls_tls_config.flags.require_client_certificate)
            {
                htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
                htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_CERTIFICATE_REQUIRED);
                return false;
            }
            return true;
        }
        if((context->htls_tls_config.verify_callback!=NULL)
                && !context->htls_tls_config.verify_callback(context,spki,spki_length,context->htls_tls_config.verify_usr))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_VERIFY);
            return false;
        }
        if(!htls_peer_client_key_set_from_spki(context,spki,spki_length))
        {
            return false;
        }
        context->flags.client_certificate_present=true;
        return true;
    }
    if(context->client_certificate_type!=HTLS_CERTIFICATE_TYPE_X509)
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED_CERTIFICATE);
        htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_VERIFY);
        return false;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint32_t certificate_list_length=htls_reader_u24(&reader);
    if(!reader.flags.ok || (certificate_list_length > (reader.htls_tls_length-reader.htls_tls_offset)))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    htls_client_peer_key_clear(context);
    context->flags.client_certificate_present=false;
    if(certificate_list_length==0)
    {
        if(context->htls_tls_config.flags.require_client_certificate)
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_CERTIFICATE_REQUIRED);
            return false;
        }
        return true;
    }

    hx509_certificate_der_t certificates[HTLS_MAX_CERTIFICATE_CHAIN];
    size_t certificate_count=0;
    size_t consumed=0;
    while(consumed < certificate_list_length)
    {
        size_t max_chain=htls_certificate_chain_limit(&context->htls_tls_config);
        if(certificate_count >= max_chain)
        {
            htls_set_error(context,HTLS_ERROR_CERTIFICATE_CHAIN_TOO_LONG);
            htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_VERIFY);
            return false;
        }
        uint32_t certificate_length=htls_reader_u24(&reader);
        const uint8_t *certificate=htls_reader_bytes(&reader,certificate_length);
        if(!reader.flags.ok || (certificate==NULL))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        certificates[certificate_count].der=certificate;
        certificates[certificate_count].length=certificate_length;
        certificate_count++;
        consumed+=3+certificate_length;
    }
    if((certificate_count==0) || (consumed!=certificate_list_length))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }

    if((context->htls_tls_config.client_trust_anchors==NULL) || (context->htls_tls_config.client_trust_anchor_count==0))
    {
        htls_set_error(context,HTLS_ERROR_UNKNOWN_CA);
        htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_UNKNOWN_CA);
        return false;
    }
    if((context->htls_tls_config.client_trust_anchors!=NULL) && (context->htls_tls_config.client_trust_anchor_count>0))
    {
        hx509_certificate_der_t trust_anchors[8];
        size_t trust_anchor_count=context->htls_tls_config.client_trust_anchor_count;
        if(trust_anchor_count>(sizeof(trust_anchors)/sizeof(trust_anchors[0])))
        {
            htls_set_error(context,HTLS_ERROR_UNKNOWN_CA);
            return false;
        }
        for(size_t i=0; i<trust_anchor_count; i++)
        {
            trust_anchors[i].der=context->htls_tls_config.client_trust_anchors[i].der;
            trust_anchors[i].length=context->htls_tls_config.client_trust_anchors[i].length;
        }
        hx509_path_validation_params_t params;
        htls_revocation_data_t revocation_data;
        htls_prepare_validation_params(context,certificates,certificate_count,&params,&revocation_data);
        params.trust_anchors=trust_anchors;
        params.trust_anchor_count=trust_anchor_count;
        params.purpose=HX509_PURPOSE_CLIENT_AUTH;
        hx509_path_validation_result_t validation_result=hx509_path_validate(certificates[0].der,certificates[0].length,certificates+1,certificate_count-1,&params);
        htls_revocation_data_cleanup(&revocation_data);
        if(validation_result!=HX509_PATH_VALIDATION_OK)
        {
#if HTLS_ENABLE_OPS_HOOKS
            uint32_t reason=HTLS_OPS_REASON_VERIFY;
#endif
            switch(validation_result)
            {
            case HX509_PATH_VALIDATION_ERROR_EXPIRED:
            case HX509_PATH_VALIDATION_ERROR_NOT_YET_VALID:
                htls_set_error(context,HTLS_ERROR_CERTIFICATE_EXPIRED);
#if HTLS_ENABLE_OPS_HOOKS
            reason=HTLS_OPS_REASON_EXPIRED;
#endif
                break;
            case HX509_PATH_VALIDATION_ERROR_ISSUER_NOT_FOUND:
                htls_set_error(context,HTLS_ERROR_UNKNOWN_CA);
#if HTLS_ENABLE_OPS_HOOKS
            reason=HTLS_OPS_REASON_UNKNOWN_CA;
#endif
                break;
            default:
                htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
                break;
            }
            htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,reason);
            return false;
        }
    }

    if((context->htls_tls_config.verify_callback!=NULL)
            && !context->htls_tls_config.verify_callback(context,certificates[0].der,certificates[0].length,context->htls_tls_config.verify_usr))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_VERIFY);
        return false;
    }
    hasn1_file_pem_object_t certificate_object;
    if(!hasn1_file_pem_parse_object(certificates[0].der,certificates[0].length,"CERTIFICATE",&certificate_object,NULL,NULL)
            || (certificate_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    const hasn1_file_pem_slice_t *spki=&certificate_object.data.certificate.subject_public_key_info;
    hasn1_file_pem_object_t key_object;
    if(!hasn1_file_pem_parse_object(spki->data,spki->length,"PUBLIC KEY",&key_object,NULL,NULL)
            || (key_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY))
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return false;
    }
    if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
    {
        if(!htls_rsa_key_buffers_set_integers(context,
                                              &context->peer_client_key.rsa.n,&context->peer_client_key.rsa.n_length,
                                              &context->peer_client_key.rsa.n_capacity,&context->peer_client_key.rsa.n_heap_allocated,
                                              &context->peer_client_key.rsa.e,&context->peer_client_key.rsa.e_length,
                                              &context->peer_client_key.rsa.e_capacity,&context->peer_client_key.rsa.e_heap_allocated,
                                              &key_object.data.rsa_public_key.modulus,
                                              &key_object.data.rsa_public_key.public_exponent))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        memset(&context->peer_client_pss,0,sizeof(context->peer_client_pss));
        if(htls_pss_info_from_algorithm(&key_object.data.pkey.algorithm,&context->peer_client_pss))
        {
            context->peer_client_key_type=HTLS_CERTIFICATE_KEY_RSA_PSS;
        }
        else
        {
            context->peer_client_key_type=HTLS_CERTIFICATE_KEY_RSA;
        }
    }
    else if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_EC)
    {
        uint16_t named_curve=htls_ec_curve_from_algorithm(&key_object.data.pkey.algorithm);
        if(named_curve==0)
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        const uint8_t *point=NULL;
        size_t point_length=0;
        if(!htls_bit_string_value(&key_object.data.pkey.public_key,&point,&point_length)
                || !htls_ec_public_compress(named_curve,point,point_length,context->peer_client_key.ec.public_key,&context->peer_client_key.ec.public_key_length))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        context->peer_client_key.ec.htls_tls_curve=named_curve;
        context->peer_client_key_type=HTLS_CERTIFICATE_KEY_EC;
    }
    else if((key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_256)
            || (key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512))
    {
        bool is512=(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512);
        uint8_t curve=0;
        uint8_t public_key[128];
        size_t public_key_length=0;
        if(!htls_gost_parse_spki(spki->data,spki->length,&curve,public_key,&public_key_length)
                || (htls_gost_curve_from_index(curve)==NULL)
                || (htls_gost_curve_from_index(curve)->bytes!=(is512?64u:32u)))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        context->peer_client_key_type=is512?HTLS_CERTIFICATE_KEY_GOST_512:HTLS_CERTIFICATE_KEY_GOST_256;
        context->peer_client_gost_curve=curve;
        memcpy(context->peer_client_gost_public_key,public_key,public_key_length);
        context->peer_client_gost_public_key_length=public_key_length;
    }
    else if((key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_DSA)
            || (key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_SM2))
    {
        context->peer_client_key_type=(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_DSA)
                                      ?HTLS_CERTIFICATE_KEY_DSA
                                      :HTLS_CERTIFICATE_KEY_SM2;
    }
    else if(htls_pq_from_asn1_pkey(key_object.data.pkey.algorithm_type)!=HTLS_PQ_SIGNATURE_ALGORITHM_NONE)
    {
        context->peer_client_key_type=HTLS_CERTIFICATE_KEY_PQ;
        context->peer_client_pq_algorithm=htls_pq_from_asn1_pkey(key_object.data.pkey.algorithm_type);
    }
    else if((key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519)
            || (key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED448))
    {
        context->peer_client_key_type=(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519)
                                      ?HTLS_CERTIFICATE_KEY_ED25519
                                      :HTLS_CERTIFICATE_KEY_ED448;
    }
    else
    {
        context->peer_client_key_type=HTLS_CERTIFICATE_KEY_STATEFUL;
    }
    if((spki->data!=NULL) && (spki->length>0))
    {
        if(!htls_peer_client_spki_set(context,spki->data,spki->length))
        {
            htls_client_peer_key_clear(context);
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
    }
    context->flags.client_certificate_present=true;
    return true;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_cert_signature_allowed(htls_context_t *context,const uint8_t *certificate,size_t certificate_length)
{
    return htls_tls13_cert_signature_allowed(context,certificate,certificate_length);
}

size_t htls_internal_test_certificate_chain_limit(size_t configured)
{
    htls_tls_config_t config;
    memset(&config,0,sizeof(config));
    config.max_certificate_chain=configured;
    return htls_certificate_chain_limit(&config);
}
#endif

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_parse_server_certificate_suite(htls_context_t *context,uint16_t suite,const uint8_t *certificate,size_t certificate_length)
{
    if((context==NULL) || (certificate==NULL) || (certificate_length==0) || (certificate_length>(0xFFFFFFu-3)))
    {
        return false;
    }
    const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
    if(info==NULL)
    {
        return false;
    }
    size_t body_length=6+certificate_length;
    uint8_t *body=(uint8_t *)hmalloc(body_length);
    if(body==NULL)
    {
        return false;
    }
    uint32_t list_length=(uint32_t)(3+certificate_length);
    uint32_t cert_length=(uint32_t)certificate_length;
    body[0]=(uint8_t)(list_length>>16);
    body[1]=(uint8_t)(list_length>>8);
    body[2]=(uint8_t)list_length;
    body[3]=(uint8_t)(cert_length>>16);
    body[4]=(uint8_t)(cert_length>>8);
    body[5]=(uint8_t)cert_length;
    memcpy(body+6,certificate,certificate_length);
    context->suite_info=info;
    context->negotiated_version=HTLS_VERSION_TLS12;
    bool ok=htls_parse_certificate(context,body,body_length);
    hfree(body);
    return ok;
}
#endif
