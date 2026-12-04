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

static bool htls_copy_integer(const hasn1_file_pem_slice_t *slice,uint8_t *output,size_t capacity,size_t *output_length)
{
    if((slice==NULL) || (slice->data==NULL) || (slice->length==0))
    {
        return false;
    }
    const uint8_t *value=slice->data;
    size_t value_length=slice->length;
    if(value[0]==0x02)
    {
        hasn1_ber_type_t type;
        hasn1_ber_length_t length;
        size_t type_length=hasn1_ber_type_get(&type,slice->data,slice->length);
        size_t length_length=hasn1_ber_length_get(&length,slice->data,slice->length);
        size_t header_length=type_length+length_length;
        if((type_length>0) && (length_length>0) && (header_length<=slice->length) && (length.length==(uint64_t)(slice->length-header_length)))
        {
            value=slice->data+header_length;
            value_length=(size_t)length.length;
        }
    }
    size_t offset=0;
    while((offset<value_length) && (value[offset]==0))
    {
        offset++;
    }
    size_t length=value_length-offset;
    if((length==0) || (length>capacity))
    {
        return false;
    }
    memcpy(output,value+offset,length);
    *output_length=length;
    return true;
}

static bool htls_parse_certificate(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint32_t certificate_list_length=htls_reader_u24(&reader);
    if(!reader.ok || (certificate_list_length==0) || (certificate_list_length > (reader.length-reader.offset)))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    hx509_certificate_der_t certificates[8];
    size_t certificate_count=0;
    size_t consumed=0;
    while(consumed < certificate_list_length)
    {
        if(certificate_count >= (sizeof(certificates)/sizeof(certificates[0])))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        uint32_t certificate_length=htls_reader_u24(&reader);
        const uint8_t *certificate=htls_reader_bytes(&reader,certificate_length);
        if(!reader.ok || (certificate==NULL))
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

    const uint8_t *certificate=certificates[0].der;
    size_t certificate_length=certificates[0].length;
    hasn1_file_pem_object_t certificate_object;
    if(!hasn1_file_pem_parse_object(certificate,certificate_length,"CERTIFICATE",&certificate_object,NULL,NULL)
            || (certificate_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }

    htls_verify_mode_t verify_mode=context->config.verify_mode;
    bool verify_peer=(verify_mode==HTLS_VERIFY_PEER)
                     || ((verify_mode==HTLS_VERIFY_DEFAULT)
                         && (context->config.trust_anchor!=NULL)
                         && (context->config.trust_anchor_length>0));
    if(verify_peer)
    {
        if((context->config.trust_anchor==NULL) || (context->config.trust_anchor_length==0))
        {
            htls_set_error(context,HTLS_ERROR_UNKNOWN_CA);
            return false;
        }
        hx509_certificate_der_t anchor;
        anchor.der=context->config.trust_anchor;
        anchor.length=context->config.trust_anchor_length;
        hx509_path_validation_params_t params;
        memset(&params,0,sizeof(params));
        params.trust_anchors=&anchor;
        params.trust_anchor_count=1;
        params.validation_time=htls_time_now();
        params.max_depth=16;
        params.purpose=HX509_PURPOSE_SERVER_AUTH;
        params.revocation_mode=HX509_REVOCATION_MODE_NONE;
        params.revocation_soft_fail=true;
        hx509_path_validation_result_t validation_result=hx509_path_validate(certificate,certificate_length,certificates+1,certificate_count-1,&params);
        if(validation_result!=HX509_PATH_VALIDATION_OK)
        {
            switch(validation_result)
            {
            case HX509_PATH_VALIDATION_ERROR_EXPIRED:
            case HX509_PATH_VALIDATION_ERROR_NOT_YET_VALID:
                htls_set_error(context,HTLS_ERROR_CERTIFICATE_EXPIRED);
                break;
            case HX509_PATH_VALIDATION_ERROR_ISSUER_NOT_FOUND:
                htls_set_error(context,HTLS_ERROR_UNKNOWN_CA);
                break;
            default:
                htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
                break;
            }
            return false;
        }
        if((context->config.require_hostname)
                || ((context->config.server_name!=NULL) && (context->config.server_name[0]!='\0')))
        {
            if((context->config.server_name==NULL) || (context->config.server_name[0]=='\0'))
            {
                htls_set_error(context,HTLS_ERROR_HOSTNAME_MISMATCH);
                return false;
            }
            if(!hx509_certificate_match_hostname(certificate,certificate_length,context->config.server_name))
            {
                htls_set_error(context,HTLS_ERROR_HOSTNAME_MISMATCH);
                return false;
            }
        }
    }

    if((context->config.verify_callback!=NULL)
            && !context->config.verify_callback(context,certificate,certificate_length,context->config.verify_usr))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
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

    bool need_rsa=(context->suite_info==NULL)
                  || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_RSA)
                  || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA);
    if(need_rsa)
    {
        if(key_object.data.pkey.algorithm_type!=HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        if(!htls_copy_integer(&key_object.data.rsa_public_key.modulus,context->peer_key.rsa.n,sizeof(context->peer_key.rsa.n),&context->peer_key.rsa.n_length))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        if(!htls_copy_integer(&key_object.data.rsa_public_key.public_exponent,context->peer_key.rsa.e,sizeof(context->peer_key.rsa.e),&context->peer_key.rsa.e_length))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        memset(&context->peer_pss,0,sizeof(context->peer_pss));
        if(htls_pss_info_from_algorithm(&key_object.data.pkey.algorithm,&context->peer_pss))
        {
            if((context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_RSA))
            {
                htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
                return false;
            }
            context->peer_key_type=HTLS_CERTIFICATE_KEY_RSA_PSS;
        }
        else
        {
            context->peer_key_type=HTLS_CERTIFICATE_KEY_RSA;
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
    else
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    if(spki->length > sizeof(context->peer_key.ec.spki))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    memcpy(context->peer_key.ec.spki,spki->data,spki->length);
    context->peer_key.ec.spki_length=spki->length;
    return true;
}

static bool htls_parse_client_certificate(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint32_t certificate_list_length=htls_reader_u24(&reader);
    if(!reader.ok || (certificate_list_length > (reader.length-reader.offset)))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    context->client_certificate_present=false;
    if(certificate_list_length==0)
    {
        if(context->config.require_client_certificate)
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        return true;
    }

    hx509_certificate_der_t certificates[8];
    size_t certificate_count=0;
    size_t consumed=0;
    while(consumed < certificate_list_length)
    {
        if(certificate_count >= (sizeof(certificates)/sizeof(certificates[0])))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        uint32_t certificate_length=htls_reader_u24(&reader);
        const uint8_t *certificate=htls_reader_bytes(&reader,certificate_length);
        if(!reader.ok || (certificate==NULL))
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

    if((context->config.client_trust_anchors!=NULL) && (context->config.client_trust_anchor_count>0))
    {
        hx509_certificate_der_t trust_anchors[8];
        size_t trust_anchor_count=context->config.client_trust_anchor_count;
        if(trust_anchor_count>(sizeof(trust_anchors)/sizeof(trust_anchors[0])))
        {
            trust_anchor_count=sizeof(trust_anchors)/sizeof(trust_anchors[0]);
        }
        for(size_t i=0; i<trust_anchor_count; i++)
        {
            trust_anchors[i].der=context->config.client_trust_anchors[i].der;
            trust_anchors[i].length=context->config.client_trust_anchors[i].length;
        }
        hx509_path_validation_params_t params;
        memset(&params,0,sizeof(params));
        params.trust_anchors=trust_anchors;
        params.trust_anchor_count=trust_anchor_count;
        params.validation_time=htls_time_now();
        params.max_depth=16;
        params.purpose=HX509_PURPOSE_CLIENT_AUTH;
        params.revocation_mode=HX509_REVOCATION_MODE_NONE;
        params.revocation_soft_fail=true;
        hx509_path_validation_result_t validation_result=hx509_path_validate(certificates[0].der,certificates[0].length,certificates+1,certificate_count-1,&params);
        if(validation_result!=HX509_PATH_VALIDATION_OK)
        {
            switch(validation_result)
            {
            case HX509_PATH_VALIDATION_ERROR_EXPIRED:
            case HX509_PATH_VALIDATION_ERROR_NOT_YET_VALID:
                htls_set_error(context,HTLS_ERROR_CERTIFICATE_EXPIRED);
                break;
            case HX509_PATH_VALIDATION_ERROR_ISSUER_NOT_FOUND:
                htls_set_error(context,HTLS_ERROR_UNKNOWN_CA);
                break;
            default:
                htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
                break;
            }
            return false;
        }
    }

    if((context->config.verify_callback!=NULL)
            && !context->config.verify_callback(context,certificates[0].der,certificates[0].length,context->config.verify_usr))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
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
        if(!htls_copy_integer(&key_object.data.rsa_public_key.modulus,context->peer_client_key.rsa.n,sizeof(context->peer_client_key.rsa.n),&context->peer_client_key.rsa.n_length))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        if(!htls_copy_integer(&key_object.data.rsa_public_key.public_exponent,context->peer_client_key.rsa.e,sizeof(context->peer_client_key.rsa.e),&context->peer_client_key.rsa.e_length))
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
        context->peer_client_key.ec.curve=named_curve;
        context->peer_client_key_type=HTLS_CERTIFICATE_KEY_EC;
    }
    else if((key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519)
            || (key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED448))
    {
        if(spki->length>sizeof(context->peer_client_key.eddsa.spki))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        memcpy(context->peer_client_key.eddsa.spki,spki->data,spki->length);
        context->peer_client_key.eddsa.spki_length=spki->length;
        context->peer_client_key_type=(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519)
                                      ?HTLS_CERTIFICATE_KEY_ED25519
                                      :HTLS_CERTIFICATE_KEY_ED448;
    }
    else
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return false;
    }
    context->client_certificate_present=true;
    return true;
}
