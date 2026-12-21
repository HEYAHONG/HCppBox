/***************************************************************
 * Name:      hpkcs7_sign.c
 * Purpose:   实现hpkcs7 SignedData签名与验签
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hpkcs7_internal.h"
#include "../hconstanttime.h"
#include "../hsm2.h"
#include "../hdsa.h"
#include "../hx509/hx509.h"
#include "../hx509/hx509_hsm.h"
#include "../hx509/hx509_time.h"

static bool hpkcs7_sign_oid_equals(const uint8_t *value,size_t value_length,const uint8_t *oid,size_t oid_length)
{
    return (value!=NULL) && (oid!=NULL) && (value_length==oid_length)
           && (memcmp(value,oid,oid_length)==0);
}

static hpkcs7_status_t hpkcs7_attributes_reserve(hpkcs7_attributes_t *attributes,size_t *capacity,size_t limit)
{
    if(attributes->count>=limit)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    if(attributes->count<*capacity)
    {
        return HPKCS7_OK;
    }
    size_t new_capacity=(*capacity==0)?4:(*capacity*2);
    if(new_capacity>limit)
    {
        new_capacity=limit;
    }
    size_t bytes=0;
    if(!hpkcs7_size_mul(new_capacity,sizeof(hpkcs7_attribute_t),&bytes))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_attribute_t *items=(hpkcs7_attribute_t *)hmalloc(bytes);
    if(items==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    if(attributes->count>0)
    {
        memcpy(items,attributes->items,attributes->count*sizeof(hpkcs7_attribute_t));
    }
    if(attributes->items!=NULL)
    {
        hfree(attributes->items);
    }
    attributes->items=items;
    *capacity=new_capacity;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_attribute_clone(hpkcs7_attribute_t *destination,const hpkcs7_attribute_t *source,const hpkcs7_limits_t *limits)
{
    if((destination==NULL) || (source==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_attribute_init(destination);
    hpkcs7_status_t status=hpkcs7_oid_copy(&destination->type,source->type.data,source->type.length,limits);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_attribute_free(destination);
        return status;
    }
    if((source->value_count==0) || (source->values==NULL) || (source->value_lengths==NULL))
    {
        hpkcs7_attribute_free(destination);
        return HPKCS7_ERROR_INVALID_ATTRIBUTE;
    }
    if(source->value_count>limits->max_attribute_values)
    {
        hpkcs7_attribute_free(destination);
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    size_t pointer_bytes=0;
    size_t length_bytes=0;
    if(!hpkcs7_size_mul(source->value_count,sizeof(uint8_t *),&pointer_bytes)
            || !hpkcs7_size_mul(source->value_count,sizeof(size_t),&length_bytes))
    {
        hpkcs7_attribute_free(destination);
        return HPKCS7_ERROR_TOO_LARGE;
    }
    destination->values=(uint8_t **)hmalloc(pointer_bytes);
    destination->value_lengths=(size_t *)hmalloc(length_bytes);
    if((destination->values==NULL) || (destination->value_lengths==NULL))
    {
        hpkcs7_attribute_free(destination);
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(destination->values,0,pointer_bytes);
    memset(destination->value_lengths,0,length_bytes);
    for(size_t i=0; i<source->value_count; i++)
    {
        if((source->values[i]==NULL) || (source->value_lengths[i]==0)
                || (source->value_lengths[i]>limits->max_content_length))
        {
            hpkcs7_attribute_free(destination);
            return HPKCS7_ERROR_INVALID_ATTRIBUTE;
        }
        status=hpkcs7_alloc_copy(source->values[i],source->value_lengths[i],&destination->values[i]);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_attribute_free(destination);
            return status;
        }
        destination->value_lengths[i]=source->value_lengths[i];
    }
    destination->value_count=source->value_count;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_attributes_append_cloned(hpkcs7_attributes_t *attributes,size_t *capacity,const hpkcs7_attribute_t *source,const hpkcs7_limits_t *limits)
{
    if((attributes==NULL) || (capacity==NULL) || (source==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_status_t status=hpkcs7_attributes_reserve(attributes,capacity,limits->max_attributes);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hpkcs7_attribute_t attribute;
    hpkcs7_attribute_init(&attribute);
    status=hpkcs7_attribute_clone(&attribute,source,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    attributes->items[attributes->count]=attribute;
    attributes->count++;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_build_single_value_attribute(hpkcs7_attribute_t *attribute,const uint8_t *type_oid,size_t type_oid_length,const uint8_t *value_der,size_t value_der_length,const hpkcs7_limits_t *limits)
{
    if((attribute==NULL) || (type_oid==NULL) || (value_der==NULL) || (value_der_length==0) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_attribute_init(attribute);
    hpkcs7_status_t status=hpkcs7_oid_copy(&attribute->type,type_oid,type_oid_length,limits);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_attribute_free(attribute);
        return status;
    }
    attribute->values=(uint8_t **)hmalloc(sizeof(uint8_t *));
    attribute->value_lengths=(size_t *)hmalloc(sizeof(size_t));
    if((attribute->values==NULL) || (attribute->value_lengths==NULL))
    {
        hpkcs7_attribute_free(attribute);
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(attribute->values,0,sizeof(uint8_t *));
    memset(attribute->value_lengths,0,sizeof(size_t));
    status=hpkcs7_alloc_copy(value_der,value_der_length,&attribute->values[0]);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_attribute_free(attribute);
        return status;
    }
    attribute->value_lengths[0]=value_der_length;
    attribute->value_count=1;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_build_oid_attribute(hpkcs7_attribute_t *attribute,const uint8_t *type_oid,size_t type_oid_length,const uint8_t *value_oid,size_t value_oid_length,const hpkcs7_limits_t *limits)
{
    hpkcs7_buffer_t value;
    hpkcs7_buffer_init(&value);
    hpkcs7_status_t status=hpkcs7_buffer_append_oid(&value,value_oid,value_oid_length);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_build_single_value_attribute(attribute,type_oid,type_oid_length,value.data,value.length,limits);
    }
    hpkcs7_buffer_free(&value);
    return status;
}

static hpkcs7_status_t hpkcs7_build_octet_attribute(hpkcs7_attribute_t *attribute,const uint8_t *type_oid,size_t type_oid_length,const uint8_t *octets,size_t octets_length,const hpkcs7_limits_t *limits)
{
    hpkcs7_buffer_t value;
    hpkcs7_buffer_init(&value);
    hpkcs7_status_t status=hpkcs7_buffer_append_tlv(&value,0x04,octets,octets_length);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_build_single_value_attribute(attribute,type_oid,type_oid_length,value.data,value.length,limits);
    }
    hpkcs7_buffer_free(&value);
    return status;
}

static bool hpkcs7_hash_algorithm_to_digest(hpss_hash_algorithm_t hash,hx509_digest_algorithm_t *digest)
{
    if(digest==NULL)
    {
        return false;
    }
    switch(hash)
    {
    case HPSS_HASH_SHA1:
        *digest=HX509_DIGEST_ALGORITHM_SHA1; return true;
    case HPSS_HASH_SHA224:
        *digest=HX509_DIGEST_ALGORITHM_SHA224; return true;
    case HPSS_HASH_SHA256:
        *digest=HX509_DIGEST_ALGORITHM_SHA256; return true;
    case HPSS_HASH_SHA384:
        *digest=HX509_DIGEST_ALGORITHM_SHA384; return true;
    case HPSS_HASH_SHA512:
        *digest=HX509_DIGEST_ALGORITHM_SHA512; return true;
    default:
        return false;
    }
}

static hpkcs7_status_t hpkcs7_resolve_signer_digest(const hpkcs7_signer_params_t *signer,const hx509_private_key_t *key,bool allow_weak,hx509_digest_algorithm_t *digest,hx509_pss_parameters_t *pss,bool *is_pss)
{
    if((signer==NULL) || (key==NULL) || (digest==NULL) || (pss==NULL) || (is_pss==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(pss,0,sizeof(*pss));
    *is_pss=false;
    if((signer->signature_algorithm==HX509_SIGNATURE_ALGORITHM_UNKNOWN)
            || (signer->signature_algorithm==HX509_SIGNATURE_ALGORITHM_HSS_LMS))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(signer->signature_algorithm==HX509_SIGNATURE_ALGORITHM_RSA_PSS)
    {
        hpss_hash_algorithm_t hash=(key->pss_hash==0)?HPSS_HASH_SHA256:key->pss_hash;
        hpss_hash_algorithm_t mgf_hash=(key->pss_mgf1_hash==0)?hash:key->pss_mgf1_hash;
        hx509_digest_algorithm_t hash_digest=HX509_DIGEST_ALGORITHM_NONE;
        hx509_digest_algorithm_t mgf_digest=HX509_DIGEST_ALGORITHM_NONE;
        if(!hpkcs7_hash_algorithm_to_digest(hash,&hash_digest)
                || !hpkcs7_hash_algorithm_to_digest(mgf_hash,&mgf_digest))
        {
            return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        }
        if(signer->digest_algorithm!=HX509_DIGEST_ALGORITHM_NONE)
        {
            if(signer->digest_algorithm!=hash_digest)
            {
                return HPKCS7_ERROR_INVALID_PARAMETERS;
            }
        }
        pss->hash=hash_digest;
        pss->mgf_hash=mgf_digest;
        pss->salt_length=key->pss_salt_length;
        if(pss->salt_length==0)
        {
            pss->salt_length=hpkcs7_internal_digest_length(hash_digest);
        }
        pss->has_parameters=true;
        *is_pss=true;
        *digest=hash_digest;
    }
    else
    {
        hx509_digest_algorithm_t required=HX509_DIGEST_ALGORITHM_NONE;
        if(hpkcs7_internal_signature_required_digest(signer->signature_algorithm,&required))
        {
            if(signer->digest_algorithm!=HX509_DIGEST_ALGORITHM_NONE)
            {
                if(signer->digest_algorithm!=required)
                {
                    return HPKCS7_ERROR_INVALID_PARAMETERS;
                }
            }
            *digest=required;
        }
        else
        {
            if(signer->digest_algorithm==HX509_DIGEST_ALGORITHM_NONE)
            {
                *digest=HX509_DIGEST_ALGORITHM_SHA512;
            }
            else
            {
                *digest=signer->digest_algorithm;
            }
        }
    }
    if(hpkcs7_internal_digest_length(*digest)==0)
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(!allow_weak && hpkcs7_internal_digest_is_weak(*digest))
    {
        return HPKCS7_ERROR_WEAK_ALGORITHM;
    }
    if(*is_pss)
    {
        if(hpkcs7_internal_digest_length(pss->mgf_hash)==0)
        {
            return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        }
        if(!allow_weak && hpkcs7_internal_digest_is_weak(pss->mgf_hash))
        {
            return HPKCS7_ERROR_WEAK_ALGORITHM;
        }
    }
    if(hpkcs7_internal_signature_oid(signer->signature_algorithm,NULL)==NULL)
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_signer_identifier_from_certificate(const hpkcs7_signer_params_t *signer,const hpkcs7_certificate_info_t *certificate,hpkcs7_signer_identifier_t *identifier)
{
    if((signer==NULL) || (certificate==NULL) || (identifier==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_signer_identifier_init(identifier);
    if(signer->identifier_type==HPKCS7_SIGNER_IDENTIFIER_SUBJECT_KEY_IDENTIFIER)
    {
        if(!certificate->has_subject_key_identifier || (certificate->subject_key_identifier==NULL)
                || (certificate->subject_key_identifier_length==0))
        {
            return HPKCS7_ERROR_MISSING;
        }
        hpkcs7_status_t status=hpkcs7_alloc_copy(certificate->subject_key_identifier,certificate->subject_key_identifier_length,&identifier->subject_key_identifier);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        identifier->subject_key_identifier_length=certificate->subject_key_identifier_length;
        identifier->type=HPKCS7_SIGNER_IDENTIFIER_SUBJECT_KEY_IDENTIFIER;
        return HPKCS7_OK;
    }
    if(signer->identifier_type==HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL)
    {
        hpkcs7_status_t status=hpkcs7_alloc_copy(certificate->issuer,certificate->issuer_length,&identifier->issuer);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        identifier->issuer_length=certificate->issuer_length;
        status=hpkcs7_alloc_copy(certificate->serial_number,certificate->serial_number_length,&identifier->serial_number);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signer_identifier_free(identifier);
            return status;
        }
        identifier->serial_number_length=certificate->serial_number_length;
        identifier->type=HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL;
        return HPKCS7_OK;
    }
    return HPKCS7_ERROR_UNSUPPORTED;
}


/* CMS中的SM2签名使用空用户ID以兼容OpenSSL CMS默认行为。 */
static bool hpkcs7_sign_sm2_cms(const hx509_private_key_t *key,const uint8_t *message,size_t message_length,uint8_t *signature,size_t *signature_length)
{
    if((key==NULL) || (signature==NULL) || (signature_length==NULL))
    {
        return false;
    }
    if((message==NULL) && (message_length!=0))
    {
        return false;
    }
    if(message==NULL)
    {
        message=(const uint8_t *)"";
    }
    static const uint8_t empty_id[]={0};
    if(key->hsm_key!=NULL)
    {
        hhsm_mechanism_params_t params;
        if(hhsm_mechanism_params_from_signature_algorithm(HX509_SIGNATURE_ALGORITHM_SM2_SM3,&params)!=HHSM_OK)
        {
            return false;
        }
        params.id=empty_id;
        params.id_length=0;
        hhsm_error_t error=hx509_hsm_key_use((const hx509_hsm_key_binding_t *)(const void *)key->hsm_key,
                HHSM_OPERATION_KIND_SIGN,&params,message,message_length,NULL,0,
                signature,*signature_length,signature_length);
        return error==HHSM_OK;
    }
    if((key->sm2_private_key==NULL) || (key->sm2_private_key_length!=HSM2_BYTES))
    {
        return false;
    }
    hsm2_signature_t raw_signature;
    memset(raw_signature,0,sizeof(raw_signature));
    bool ok=hsm2_sign(&hsm2_curve_sm2,key->sm2_private_key,empty_id,0,message,message_length,raw_signature);
    if(ok)
    {
        size_t der_length=*signature_length;
        ok=hdsa_signature_to_der(raw_signature,HSM2_SIGNATURE_SIZE,signature,&der_length);
        if(ok)
        {
            *signature_length=der_length;
        }
    }
    hsecure_zero(raw_signature,sizeof(raw_signature));
    return ok;
}

static hpkcs7_status_t hpkcs7_signer_info_sign_one(const hpkcs7_signer_params_t *signer,const uint8_t *content_type,size_t content_type_length,const uint8_t *content,size_t content_length,const hpkcs7_limits_t *limits,bool allow_weak,hpkcs7_signer_info_t *info,hx509_digest_algorithm_t *digest)
{
    if((signer==NULL) || (content_type==NULL) || (limits==NULL) || (info==NULL) || (digest==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(info,0,sizeof(*info));
    if((signer->certificate==NULL) || (signer->certificate_length==0) || (signer->private_key==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_certificate_info_t certificate;
    hpkcs7_status_t status=hpkcs7_internal_parse_certificate(signer->certificate,signer->certificate_length,limits,&certificate);
    if(status!=HPKCS7_OK)
    {
        return HPKCS7_ERROR_INVALID_CERTIFICATE;
    }
    status=hpkcs7_signer_identifier_from_certificate(signer,&certificate,&info->sid);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    info->version=(info->sid.type==HPKCS7_SIGNER_IDENTIFIER_SUBJECT_KEY_IDENTIFIER)?3u:1u;
    hx509_digest_algorithm_t digest_algorithm=HX509_DIGEST_ALGORITHM_NONE;
    hx509_pss_parameters_t pss;
    memset(&pss,0,sizeof(pss));
    bool is_pss=false;
    status=hpkcs7_resolve_signer_digest(signer,signer->private_key,allow_weak,&digest_algorithm,&pss,&is_pss);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signer_info_free(info);
        return status;
    }
    size_t digest_oid_length=0;
    const uint8_t *digest_oid=hpkcs7_internal_digest_oid(digest_algorithm,&digest_oid_length);
    if(digest_oid==NULL)
    {
        hpkcs7_signer_info_free(info);
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    static const uint8_t null_parameters[]={0x05,0x00};
    const uint8_t *digest_parameters=(digest_algorithm==HX509_DIGEST_ALGORITHM_SM3)?null_parameters:NULL;
    size_t digest_parameters_length=(digest_algorithm==HX509_DIGEST_ALGORITHM_SM3)?sizeof(null_parameters):0U;
    status=hpkcs7_algorithm_identifier_set(&info->digest_algorithm,digest_oid,digest_oid_length,
                                           digest_parameters,digest_parameters_length,limits);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signer_info_free(info);
        return status;
    }
    status=hpkcs7_internal_build_signature_algorithm(signer->signature_algorithm,is_pss?&pss:NULL,&info->signature_algorithm,limits);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signer_info_free(info);
        return status;
    }
    if(signer->omit_signed_attributes)
    {
        if(signer->include_signing_time
                || ((signer->additional_signed_attributes!=NULL)
                    && (signer->additional_signed_attributes->count!=0)))
        {
            hpkcs7_signer_info_free(info);
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
    }
    else
    {
        size_t capacity=0;
        size_t type_oid_length=0;
        const uint8_t *type_oid=NULL;
        hpkcs7_attribute_t attribute;
        hpkcs7_attribute_init(&attribute);
        type_oid=hpkcs7_internal_oid_content_type_attribute(&type_oid_length);
        status=hpkcs7_build_oid_attribute(&attribute,type_oid,type_oid_length,content_type,content_type_length,limits);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_attributes_reserve(&info->signed_attributes,&capacity,limits->max_attributes);
        }
        if(status==HPKCS7_OK)
        {
            info->signed_attributes.items[info->signed_attributes.count]=attribute;
            info->signed_attributes.count++;
            hpkcs7_attribute_init(&attribute);
        }
        else
        {
            hpkcs7_attribute_free(&attribute);
        }
        if(status==HPKCS7_OK)
        {
            uint8_t digest_buffer[64];
            size_t digest_buffer_length=0;
            memset(digest_buffer,0,sizeof(digest_buffer));
            status=hpkcs7_internal_digest_compute(digest_algorithm,content,content_length,digest_buffer,&digest_buffer_length);
            if(status==HPKCS7_OK)
            {
                type_oid=hpkcs7_internal_oid_message_digest_attribute(&type_oid_length);
                status=hpkcs7_build_octet_attribute(&attribute,type_oid,type_oid_length,digest_buffer,digest_buffer_length,limits);
            }
            hsecure_zero(digest_buffer,sizeof(digest_buffer));
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_attributes_reserve(&info->signed_attributes,&capacity,limits->max_attributes);
            }
            if(status==HPKCS7_OK)
            {
                info->signed_attributes.items[info->signed_attributes.count]=attribute;
                info->signed_attributes.count++;
                hpkcs7_attribute_init(&attribute);
            }
            else
            {
                hpkcs7_attribute_free(&attribute);
            }
        }
        if((status==HPKCS7_OK) && signer->include_signing_time)
        {
            int64_t timestamp=signer->signing_time;
            if(timestamp==0)
            {
                timestamp=hx509_time_now();
            }
            uint8_t time_der[32];
            size_t time_length=0;
            status=hpkcs7_internal_encode_time(timestamp,time_der,sizeof(time_der),&time_length);
            if(status==HPKCS7_OK)
            {
                type_oid=hpkcs7_internal_oid_signing_time_attribute(&type_oid_length);
                status=hpkcs7_build_single_value_attribute(&attribute,type_oid,type_oid_length,time_der,time_length,limits);
            }
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_attributes_reserve(&info->signed_attributes,&capacity,limits->max_attributes);
            }
            if(status==HPKCS7_OK)
            {
                info->signed_attributes.items[info->signed_attributes.count]=attribute;
                info->signed_attributes.count++;
                hpkcs7_attribute_init(&attribute);
            }
            else
            {
                hpkcs7_attribute_free(&attribute);
            }
        }
        if((status==HPKCS7_OK) && (signer->additional_signed_attributes!=NULL))
        {
            if((signer->additional_signed_attributes->count!=0) && (signer->additional_signed_attributes->items==NULL))
            {
                status=HPKCS7_ERROR_INVALID_ARGUMENT;
            }
            for(size_t i=0; (status==HPKCS7_OK) && (i<signer->additional_signed_attributes->count); i++)
            {
                status=hpkcs7_attributes_append_cloned(&info->signed_attributes,&capacity,
                                                       &signer->additional_signed_attributes->items[i],limits);
                if(status!=HPKCS7_OK)
                {
                    break;
                }
            }
        }
        if(status==HPKCS7_OK)
        {
            hpkcs7_oid_t content_type_oid;
            memset(&content_type_oid,0,sizeof(content_type_oid));
            content_type_oid.data=(uint8_t *)content_type;
            content_type_oid.length=content_type_length;
            status=hpkcs7_internal_validate_signed_attributes(&info->signed_attributes,
                    &content_type_oid,digest_algorithm,limits);
            if(status==HPKCS7_OK)
            {
                info->has_signed_attributes=true;
            }
        }
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signer_info_free(info);
            return status;
        }
    }
    if(signer->unsigned_attributes!=NULL)
    {
        if(signer->unsigned_attributes->count>0)
        {
            if(signer->unsigned_attributes->items==NULL)
            {
                hpkcs7_signer_info_free(info);
                return HPKCS7_ERROR_INVALID_ARGUMENT;
            }
            size_t capacity=0;
            for(size_t i=0; i<signer->unsigned_attributes->count; i++)
            {
                status=hpkcs7_attributes_append_cloned(&info->unsigned_attributes,&capacity,
                                                       &signer->unsigned_attributes->items[i],limits);
                if(status!=HPKCS7_OK)
                {
                    break;
                }
            }
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_internal_validate_unsigned_attributes(&info->unsigned_attributes,limits);
                if(status==HPKCS7_OK)
                {
                    info->has_unsigned_attributes=true;
                }
            }
            if(status!=HPKCS7_OK)
            {
                hpkcs7_signer_info_free(info);
                return status;
            }
        }
    }
    uint8_t *signed_attributes_encoded=NULL;
    size_t signed_attributes_encoded_length=0;
    const uint8_t *to_sign=NULL;
    size_t to_sign_length=0;
    if(info->has_signed_attributes)
    {
        status=hpkcs7_attributes_encode(&info->signed_attributes,NULL,0,&signed_attributes_encoded_length,limits);
        if(status==HPKCS7_OK)
        {
            signed_attributes_encoded=(uint8_t *)hmalloc(signed_attributes_encoded_length);
            if(signed_attributes_encoded==NULL)
            {
                status=HPKCS7_ERROR_ALLOCATION;
            }
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_attributes_encode(&info->signed_attributes,signed_attributes_encoded,
                                            signed_attributes_encoded_length,&signed_attributes_encoded_length,limits);
        }
        if(status!=HPKCS7_OK)
        {
            if(signed_attributes_encoded!=NULL)
            {
                hsecure_zero(signed_attributes_encoded,signed_attributes_encoded_length);
                hfree(signed_attributes_encoded);
            }
            hpkcs7_signer_info_free(info);
            return status;
        }
        to_sign=signed_attributes_encoded;
        to_sign_length=signed_attributes_encoded_length;
    }
    else
    {
        to_sign=content;
        to_sign_length=content_length;
    }
    if(limits->max_signature_length==0)
    {
        if(signed_attributes_encoded!=NULL)
        {
            hsecure_zero(signed_attributes_encoded,signed_attributes_encoded_length);
            hfree(signed_attributes_encoded);
        }
        hpkcs7_signer_info_free(info);
        return HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *signature_buffer=(uint8_t *)hmalloc(limits->max_signature_length);
    if(signature_buffer==NULL)
    {
        if(signed_attributes_encoded!=NULL)
        {
            hsecure_zero(signed_attributes_encoded,signed_attributes_encoded_length);
            hfree(signed_attributes_encoded);
        }
        hpkcs7_signer_info_free(info);
        return HPKCS7_ERROR_ALLOCATION;
    }
    size_t signature_length=limits->max_signature_length;
    bool signed_ok=false;
    if(signer->signature_algorithm==HX509_SIGNATURE_ALGORITHM_SM2_SM3)
    {
        signed_ok=hpkcs7_sign_sm2_cms(signer->private_key,to_sign,to_sign_length,
                                      signature_buffer,&signature_length);
    }
    else
    {
        signed_ok=hx509_tbs_sign(signer->signature_algorithm,to_sign,to_sign_length,
                                 signer->private_key,signature_buffer,&signature_length);
    }
    if(signed_attributes_encoded!=NULL)
    {
        hsecure_zero(signed_attributes_encoded,signed_attributes_encoded_length);
        hfree(signed_attributes_encoded);
        signed_attributes_encoded=NULL;
        signed_attributes_encoded_length=0;
    }
    if(!signed_ok || (signature_length==0) || (signature_length>limits->max_signature_length))
    {
        hsecure_zero(signature_buffer,limits->max_signature_length);
        hfree(signature_buffer);
        hpkcs7_signer_info_free(info);
        return HPKCS7_ERROR_SIGNING_FAILED;
    }
    status=hpkcs7_alloc_copy(signature_buffer,signature_length,&info->signature);
    hsecure_zero(signature_buffer,limits->max_signature_length);
    hfree(signature_buffer);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signer_info_free(info);
        return status;
    }
    info->signature_length=signature_length;
    *digest=digest_algorithm;
    return HPKCS7_OK;
}
static hpkcs7_status_t hpkcs7_certificate_set_add(hpkcs7_certificate_set_t *set,hpkcs7_certificate_choice_type_t expected_type,bool check_type,const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits)
{
    if((set==NULL) || (der==NULL) || (der_length==0) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(set->count>=limits->max_certificates)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    hpkcs7_certificate_choice_t choice;
    memset(&choice,0,sizeof(choice));
    hpkcs7_status_t status=hpkcs7_certificate_choice_parse(der,der_length,limits,&choice);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(check_type && (choice.type!=expected_type))
    {
        hpkcs7_certificate_choice_free(&choice);
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    if(choice.type==HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE)
    {
        hpkcs7_certificate_info_t certificate;
        status=hpkcs7_internal_parse_certificate(choice.der,choice.der_length,limits,&certificate);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_certificate_choice_free(&choice);
            return HPKCS7_ERROR_INVALID_CERTIFICATE;
        }
    }
    for(size_t i=0; i<set->count; i++)
    {
        if((set->items[i].der_length==choice.der_length)
                && (memcmp(set->items[i].der,choice.der,choice.der_length)==0))
        {
            hpkcs7_certificate_choice_free(&choice);
            return HPKCS7_OK;
        }
    }
    size_t bytes=0;
    if(!hpkcs7_size_mul(set->count+1,sizeof(hpkcs7_certificate_choice_t),&bytes))
    {
        hpkcs7_certificate_choice_free(&choice);
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_certificate_choice_t *items=(hpkcs7_certificate_choice_t *)hmalloc(bytes);
    if(items==NULL)
    {
        hpkcs7_certificate_choice_free(&choice);
        return HPKCS7_ERROR_ALLOCATION;
    }
    if(set->count>0)
    {
        memcpy(items,set->items,set->count*sizeof(hpkcs7_certificate_choice_t));
    }
    if(set->items!=NULL)
    {
        hfree(set->items);
    }
    set->items=items;
    set->items[set->count]=choice;
    set->count++;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_revocation_set_add(hpkcs7_revocation_set_t *set,hpkcs7_revocation_choice_type_t expected_type,bool check_type,const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits)
{
    if((set==NULL) || (der==NULL) || (der_length==0) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(set->count>=limits->max_crls)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    hpkcs7_revocation_choice_t choice;
    memset(&choice,0,sizeof(choice));
    hpkcs7_status_t status=hpkcs7_revocation_choice_parse(der,der_length,limits,&choice);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(check_type && (choice.type!=expected_type))
    {
        hpkcs7_revocation_choice_free(&choice);
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    if(choice.type==HPKCS7_REVOCATION_CHOICE_CRL)
    {
        hasn1_x509_crl_t crl;
        if(!hasn1_x509_crl_parse(choice.der,choice.der_length,&crl))
        {
            hpkcs7_revocation_choice_free(&choice);
            return HPKCS7_ERROR_MALFORMED;
        }
    }
    for(size_t i=0; i<set->count; i++)
    {
        if((set->items[i].der_length==choice.der_length)
                && (memcmp(set->items[i].der,choice.der,choice.der_length)==0))
        {
            hpkcs7_revocation_choice_free(&choice);
            return HPKCS7_OK;
        }
    }
    size_t bytes=0;
    if(!hpkcs7_size_add(set->count,1,&bytes) || !hpkcs7_size_mul(bytes,sizeof(hpkcs7_revocation_choice_t),&bytes))
    {
        hpkcs7_revocation_choice_free(&choice);
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_revocation_choice_t *items=(hpkcs7_revocation_choice_t *)hmalloc(bytes);
    if(items==NULL)
    {
        hpkcs7_revocation_choice_free(&choice);
        return HPKCS7_ERROR_ALLOCATION;
    }
    if(set->count>0)
    {
        memcpy(items,set->items,set->count*sizeof(hpkcs7_revocation_choice_t));
    }
    if(set->items!=NULL)
    {
        hfree(set->items);
    }
    set->items=items;
    set->items[set->count]=choice;
    set->count++;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_digest_set_add(hpkcs7_algorithm_identifier_set_t *set,const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits)
{
    if((set==NULL) || (algorithm==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    for(size_t i=0; i<set->count; i++)
    {
        if(hpkcs7_sign_oid_equals(set->items[i].algorithm.data,set->items[i].algorithm.length,
                                  algorithm->algorithm.data,algorithm->algorithm.length))
        {
            return HPKCS7_OK;
        }
    }
    if(set->count>=limits->max_signers)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    size_t bytes=0;
    if(!hpkcs7_size_add(set->count,1,&bytes)
            || !hpkcs7_size_mul(bytes,sizeof(hpkcs7_algorithm_identifier_t),&bytes))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_algorithm_identifier_t *items=(hpkcs7_algorithm_identifier_t *)hmalloc(bytes);
    if(items==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    if(set->count>0)
    {
        memcpy(items,set->items,set->count*sizeof(hpkcs7_algorithm_identifier_t));
    }
    if(set->items!=NULL)
    {
        hfree(set->items);
    }
    set->items=items;
    hpkcs7_algorithm_identifier_t copy;
    hpkcs7_algorithm_identifier_init(&copy);
    hpkcs7_status_t status=hpkcs7_algorithm_identifier_set(&copy,
            algorithm->algorithm.data,algorithm->algorithm.length,
            algorithm->has_parameters?algorithm->parameters:NULL,
            algorithm->has_parameters?algorithm->parameters_length:0,limits);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_algorithm_identifier_free(&copy);
        return status;
    }
    set->items[set->count]=copy;
    set->count++;
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_signed_data_sign(const hpkcs7_signed_data_sign_params_t *params,hpkcs7_signed_data_t *signed_data,const hpkcs7_limits_t *limits)
{
    if((params==NULL) || (signed_data==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_signed_data_init(signed_data);
    hpkcs7_limits_t effective;
    if(limits!=NULL)
    {
        effective=*limits;
    }
    else
    {
        hpkcs7_limits_init(&effective);
    }
    if((params->signer_count==0) || (params->signers==NULL) || (params->signer_count>effective.max_signers))
    {
        return (params->signer_count>effective.max_signers)?HPKCS7_ERROR_TOO_MANY_ELEMENTS:HPKCS7_ERROR_MISSING;
    }
    if((params->content==NULL) && (params->content_length!=0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(params->content_length>effective.max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    size_t data_oid_length=0;
    const uint8_t *data_oid=hpkcs7_content_type_oid(HPKCS7_CONTENT_TYPE_DATA,&data_oid_length);
    const uint8_t *content_type=data_oid;
    size_t content_type_length=data_oid_length;
    if((params->content_type!=NULL) || (params->content_type_length!=0))
    {
        if((params->content_type==NULL) || (params->content_type_length==0))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        content_type=params->content_type;
        content_type_length=params->content_type_length;
        hpkcs7_status_t status=hpkcs7_oid_validate_content(content_type,content_type_length,&effective);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        if(hpkcs7_content_type_from_oid(content_type,content_type_length)==HPKCS7_CONTENT_TYPE_UNKNOWN)
        {
            return HPKCS7_ERROR_UNKNOWN_OID;
        }
    }
    hpkcs7_status_t status=hpkcs7_oid_copy(&signed_data->encapsulated_content_info.content_type,content_type,content_type_length,&effective);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signed_data_free(signed_data);
        return status;
    }
    if(!params->detached)
    {
        if(params->content_length>0)
        {
            status=hpkcs7_alloc_copy(params->content,params->content_length,&signed_data->encapsulated_content_info.content);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_signed_data_free(signed_data);
                return status;
            }
        }
        signed_data->encapsulated_content_info.content_length=params->content_length;
        signed_data->encapsulated_content_info.has_content=true;
    }
    size_t signer_array_bytes=0;
    if(!hpkcs7_size_mul(params->signer_count,sizeof(hpkcs7_signer_info_t),&signer_array_bytes))
    {
        hpkcs7_signed_data_free(signed_data);
        return HPKCS7_ERROR_TOO_LARGE;
    }
    signed_data->signer_infos=(hpkcs7_signer_info_t *)hmalloc(signer_array_bytes);
    if(signed_data->signer_infos==NULL)
    {
        hpkcs7_signed_data_free(signed_data);
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(signed_data->signer_infos,0,signer_array_bytes);
    if((params->certificates==NULL) && (params->certificate_count!=0))
    {
        hpkcs7_signed_data_free(signed_data);
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(params->certificate_count>effective.max_certificates)
    {
        hpkcs7_signed_data_free(signed_data);
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    for(size_t i=0; i<params->certificate_count; i++)
    {
        status=hpkcs7_certificate_set_add(&signed_data->certificates,params->certificates[i].type,true,
                                          params->certificates[i].der,params->certificates[i].der_length,&effective);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signed_data_free(signed_data);
            return status;
        }
    }
    if((params->crls==NULL) && (params->crl_count!=0))
    {
        hpkcs7_signed_data_free(signed_data);
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(params->crl_count>effective.max_crls)
    {
        hpkcs7_signed_data_free(signed_data);
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    for(size_t i=0; i<params->crl_count; i++)
    {
        status=hpkcs7_revocation_set_add(&signed_data->crls,params->crls[i].type,true,
                                         params->crls[i].der,params->crls[i].der_length,&effective);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signed_data_free(signed_data);
            return status;
        }
    }
    bool allow_weak=params->allow_weak_algorithms || (HPKCS7_ALLOW_WEAK_ALGORITHMS!=0);
    for(size_t i=0; i<params->signer_count; i++)
    {
        hx509_digest_algorithm_t digest=HX509_DIGEST_ALGORITHM_NONE;
        status=hpkcs7_signer_info_sign_one(&params->signers[i],content_type,content_type_length,
                                           params->content,params->content_length,&effective,allow_weak,
                                           &signed_data->signer_infos[i],&digest);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signed_data_free(signed_data);
            return status;
        }
        signed_data->signer_info_count++;
        status=hpkcs7_digest_set_add(&signed_data->digest_algorithms,&signed_data->signer_infos[i].digest_algorithm,&effective);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signed_data_free(signed_data);
            return status;
        }
        if(!params->signers[i].omit_certificate)
        {
            status=hpkcs7_certificate_set_add(&signed_data->certificates,HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE,true,
                                              params->signers[i].certificate,params->signers[i].certificate_length,&effective);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_signed_data_free(signed_data);
                return status;
            }
        }
    }
    signed_data->has_certificates=(signed_data->certificates.count>0);
    signed_data->has_crls=(signed_data->crls.count>0);
    uint32_t required_version=1;
    if(!hpkcs7_sign_oid_equals(signed_data->encapsulated_content_info.content_type.data,
                               signed_data->encapsulated_content_info.content_type.length,
                               data_oid,data_oid_length))
    {
        required_version=3;
    }
    for(size_t i=0; i<signed_data->certificates.count; i++)
    {
        if(signed_data->certificates.items[i].type!=HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE)
        {
            if(required_version<3)
            {
                required_version=3;
            }
        }
    }
    for(size_t i=0; i<signed_data->crls.count; i++)
    {
        if(signed_data->crls.items[i].type!=HPKCS7_REVOCATION_CHOICE_CRL)
        {
            required_version=5;
        }
    }
    for(size_t i=0; i<signed_data->signer_info_count; i++)
    {
        if(signed_data->signer_infos[i].version==3)
        {
            if(required_version<3)
            {
                required_version=3;
            }
        }
    }
    signed_data->version=required_version;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_verify_prepare_algorithm(const hpkcs7_algorithm_identifier_t *signature_algorithm,hx509_digest_algorithm_t digest,bool allow_weak,const hpkcs7_limits_t *limits,hpkcs7_buffer_t *encoded_algorithm)
{
    if((signature_algorithm==NULL) || (limits==NULL) || (encoded_algorithm==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hx509_signature_algorithm_t parsed=HX509_SIGNATURE_ALGORITHM_UNKNOWN;
    hx509_pss_parameters_t pss;
    memset(&pss,0,sizeof(pss));
    bool is_pss=false;
    bool is_generic_rsa=false;
    hpkcs7_status_t status=hpkcs7_internal_validate_signature_algorithm(signature_algorithm,limits,&parsed,&pss,&is_pss,&is_generic_rsa);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(is_pss)
    {
        if(pss.hash!=digest)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(!allow_weak && hpkcs7_internal_digest_is_weak(pss.mgf_hash))
        {
            return HPKCS7_ERROR_WEAK_ALGORITHM;
        }
    }
    else if(is_generic_rsa)
    {
        hx509_signature_algorithm_t combined=HX509_SIGNATURE_ALGORITHM_UNKNOWN;
        if(!hpkcs7_internal_rsa_combined_algorithm(digest,&combined))
        {
            return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        }
        size_t oid_length=0;
        const uint8_t *oid=hpkcs7_internal_signature_oid(combined,&oid_length);
        if(oid==NULL)
        {
            return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        }
        hpkcs7_algorithm_identifier_t combined_algorithm;
        hpkcs7_algorithm_identifier_init(&combined_algorithm);
        static const uint8_t null_parameters[]={0x05,0x00};
        status=hpkcs7_algorithm_identifier_set(&combined_algorithm,oid,oid_length,
                null_parameters,sizeof(null_parameters),limits);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_algorithm_identifier(encoded_algorithm,&combined_algorithm,limits);
        }
        hpkcs7_algorithm_identifier_free(&combined_algorithm);
        return status;
    }
    else
    {
        hx509_digest_algorithm_t required=HX509_DIGEST_ALGORITHM_NONE;
        if(hpkcs7_internal_signature_required_digest(parsed,&required) && (required!=digest))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    return hpkcs7_buffer_append_algorithm_identifier(encoded_algorithm,signature_algorithm,limits);
}

static hpkcs7_status_t hpkcs7_verify_signature_value(const hpkcs7_signer_info_t *signer,const uint8_t *subject_public_key_info,size_t subject_public_key_info_length,const uint8_t *message,size_t message_length,bool allow_weak,const hpkcs7_limits_t *limits)
{
    if((signer==NULL) || (subject_public_key_info==NULL) || (subject_public_key_info_length==0) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((signer->signature==NULL) || (signer->signature_length==0))
    {
        return HPKCS7_ERROR_MISSING;
    }
    if((signer->signature_length>limits->max_signature_length) || (signer->signature_length>limits->max_content_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hx509_digest_algorithm_t digest=HX509_DIGEST_ALGORITHM_NONE;
    hpkcs7_status_t status=hpkcs7_internal_validate_digest_algorithm(&signer->digest_algorithm,limits,&digest);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(!allow_weak && hpkcs7_internal_digest_is_weak(digest))
    {
        return HPKCS7_ERROR_WEAK_ALGORITHM;
    }
    hpkcs7_buffer_t algorithm;
    hpkcs7_buffer_init(&algorithm);
    status=hpkcs7_verify_prepare_algorithm(&signer->signature_algorithm,digest,allow_weak,limits,&algorithm);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_buffer_free(&algorithm);
        return status;
    }
    bool verified=hx509_public_key_verify(subject_public_key_info,subject_public_key_info_length,
                                          algorithm.data,algorithm.length,
                                          signer->signature,signer->signature_length,
                                          message,message_length);
    hpkcs7_buffer_free(&algorithm);
    return verified?HPKCS7_OK:HPKCS7_ERROR_INVALID_SIGNATURE;
}

static hpkcs7_status_t hpkcs7_verify_signed_attributes_message(const hpkcs7_signer_info_t *signer,const uint8_t *content,size_t content_length,hx509_digest_algorithm_t digest,const hpkcs7_limits_t *limits,uint8_t **encoded,size_t *encoded_length)
{
    if((signer==NULL) || (limits==NULL) || (encoded==NULL) || (encoded_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *encoded=NULL;
    *encoded_length=0;
    size_t oid_length=0;
    const uint8_t *oid=hpkcs7_internal_oid_message_digest_attribute(&oid_length);
    const hpkcs7_attribute_t *attribute=NULL;
    hpkcs7_status_t status=hpkcs7_attributes_get(&signer->signed_attributes,oid,oid_length,&attribute);
    if((status!=HPKCS7_OK) || (attribute==NULL) || (attribute->value_count!=1) || (attribute->values==NULL))
    {
        return (status==HPKCS7_OK)?HPKCS7_ERROR_MISSING:status;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,limits);
    hpkcs7_tlv_t value_tlv;
    size_t consumed=0;
    status=hpkcs7_read_der_shallow(&state,attribute->values[0],attribute->value_lengths[0],0,&value_tlv,&consumed);
    if((status!=HPKCS7_OK) || (consumed!=attribute->value_lengths[0])
            || !hpkcs7_tlv_is_universal(&value_tlv,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
    {
        return HPKCS7_ERROR_INVALID_ATTRIBUTE;
    }
    uint8_t digest_buffer[64];
    size_t digest_length=0;
    memset(digest_buffer,0,sizeof(digest_buffer));
    status=hpkcs7_internal_digest_compute(digest,content,content_length,digest_buffer,&digest_length);
    if(status!=HPKCS7_OK)
    {
        hsecure_zero(digest_buffer,sizeof(digest_buffer));
        return status;
    }
    bool match=(digest_length==value_tlv.value_length)
               && (hconstant_time_memcmp(digest_buffer,value_tlv.value,digest_length)==0);
    hsecure_zero(digest_buffer,sizeof(digest_buffer));
    if(!match)
    {
        return HPKCS7_ERROR_INVALID_SIGNATURE;
    }
    size_t attributes_length=0;
    status=hpkcs7_attributes_encode(&signer->signed_attributes,NULL,0,&attributes_length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    uint8_t *attributes_encoded=(uint8_t *)hmalloc(attributes_length);
    if(attributes_encoded==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    status=hpkcs7_attributes_encode(&signer->signed_attributes,attributes_encoded,attributes_length,&attributes_length,limits);
    if(status!=HPKCS7_OK)
    {
        hsecure_zero(attributes_encoded,attributes_length);
        hfree(attributes_encoded);
        return status;
    }
    *encoded=attributes_encoded;
    *encoded_length=attributes_length;
    return HPKCS7_OK;
}

static bool hpkcs7_certificate_matches_sid(const hpkcs7_signer_identifier_t *sid,const hpkcs7_certificate_info_t *certificate)
{
    if((sid==NULL) || (certificate==NULL))
    {
        return false;
    }
    if(sid->type==HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL)
    {
        return (sid->issuer!=NULL) && (sid->issuer_length==certificate->issuer_length)
               && (memcmp(sid->issuer,certificate->issuer,certificate->issuer_length)==0)
               && (sid->serial_number!=NULL) && (sid->serial_number_length==certificate->serial_number_length)
               && (memcmp(sid->serial_number,certificate->serial_number,certificate->serial_number_length)==0);
    }
    if(sid->type==HPKCS7_SIGNER_IDENTIFIER_SUBJECT_KEY_IDENTIFIER)
    {
        return certificate->has_subject_key_identifier
               && (sid->subject_key_identifier!=NULL)
               && (sid->subject_key_identifier_length==certificate->subject_key_identifier_length)
               && (memcmp(sid->subject_key_identifier,certificate->subject_key_identifier,certificate->subject_key_identifier_length)==0);
    }
    return false;
}

static hpkcs7_status_t hpkcs7_find_signer_certificate(const hpkcs7_signed_data_t *signed_data,const hpkcs7_signed_data_verify_options_t *options,const hpkcs7_signer_identifier_t *sid,const hpkcs7_limits_t *limits,const uint8_t **certificate_der,size_t *certificate_length,hpkcs7_certificate_info_t *certificate_info)
{
    if((signed_data==NULL) || (options==NULL) || (sid==NULL) || (limits==NULL)
            || (certificate_der==NULL) || (certificate_length==NULL) || (certificate_info==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *certificate_der=NULL;
    *certificate_length=0;
    memset(certificate_info,0,sizeof(*certificate_info));
    if(signed_data->has_certificates)
    {
        for(size_t i=0; i<signed_data->certificates.count; i++)
        {
            const hpkcs7_certificate_choice_t *choice=&signed_data->certificates.items[i];
            if(choice->type!=HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE)
            {
                continue;
            }
            hpkcs7_certificate_info_t info;
            hpkcs7_status_t status=hpkcs7_internal_parse_certificate(choice->der,choice->der_length,limits,&info);
            if(status!=HPKCS7_OK)
            {
                return HPKCS7_ERROR_INVALID_CERTIFICATE;
            }
            if(hpkcs7_certificate_matches_sid(sid,&info))
            {
                *certificate_der=choice->der;
                *certificate_length=choice->der_length;
                *certificate_info=info;
                return HPKCS7_OK;
            }
        }
    }
    if(options->extra_certificate_count>0)
    {
        if(options->extra_certificates==NULL)
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        for(size_t i=0; i<options->extra_certificate_count; i++)
        {
            const hpkcs7_slice_t *slice=&options->extra_certificates[i];
            if((slice->data==NULL) || (slice->length==0))
            {
                return HPKCS7_ERROR_INVALID_CERTIFICATE;
            }
            hpkcs7_certificate_info_t info;
            hpkcs7_status_t status=hpkcs7_internal_parse_certificate(slice->data,slice->length,limits,&info);
            if(status!=HPKCS7_OK)
            {
                return HPKCS7_ERROR_INVALID_CERTIFICATE;
            }
            if(hpkcs7_certificate_matches_sid(sid,&info))
            {
                *certificate_der=slice->data;
                *certificate_length=slice->length;
                *certificate_info=info;
                return HPKCS7_OK;
            }
        }
    }
    return HPKCS7_ERROR_CERTIFICATE_NOT_FOUND;
}

static hpkcs7_status_t hpkcs7_verify_certificate_chain(const hpkcs7_signed_data_t *signed_data,const hpkcs7_signed_data_verify_options_t *options,const uint8_t *certificate_der,size_t certificate_length,const hpkcs7_limits_t *limits)
{
    if((signed_data==NULL) || (options==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!options->validate_certificate_chain)
    {
        return HPKCS7_OK;
    }
    if((options->trusted_certificates==NULL) || (options->trusted_certificate_count==0))
    {
        return HPKCS7_ERROR_INVALID_CERTIFICATE;
    }
    size_t intermediate_count=0;
    if(signed_data->has_certificates)
    {
        for(size_t i=0; i<signed_data->certificates.count; i++)
        {
            if(signed_data->certificates.items[i].type==HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE)
            {
                intermediate_count++;
            }
        }
    }
    if(options->extra_certificate_count>0)
    {
        if(options->extra_certificates==NULL)
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        intermediate_count+=options->extra_certificate_count;
    }
    size_t crl_count=0;
    if(options->check_revocation)
    {
        if(signed_data->has_crls)
        {
            for(size_t i=0; i<signed_data->crls.count; i++)
            {
                if(signed_data->crls.items[i].type==HPKCS7_REVOCATION_CHOICE_CRL)
                {
                    crl_count++;
                }
            }
        }
        if(options->extra_crl_count>0)
        {
            if(options->extra_crls==NULL)
            {
                return HPKCS7_ERROR_INVALID_ARGUMENT;
            }
            crl_count+=options->extra_crl_count;
        }
    }
    hx509_certificate_der_t *intermediates=NULL;
    hx509_certificate_der_t *anchors=NULL;
    hx509_certificate_der_t *crls=NULL;
    if(intermediate_count>0)
    {
        size_t bytes=0;
        if(!hpkcs7_size_mul(intermediate_count,sizeof(hx509_certificate_der_t),&bytes))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        intermediates=(hx509_certificate_der_t *)hmalloc(bytes);
        if(intermediates==NULL)
        {
            return HPKCS7_ERROR_ALLOCATION;
        }
        memset(intermediates,0,bytes);
        size_t index=0;
        if(signed_data->has_certificates)
        {
            for(size_t i=0; i<signed_data->certificates.count; i++)
            {
                if(signed_data->certificates.items[i].type==HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE)
                {
                    intermediates[index].der=signed_data->certificates.items[i].der;
                    intermediates[index].length=signed_data->certificates.items[i].der_length;
                    index++;
                }
            }
        }
        for(size_t i=0; i<options->extra_certificate_count; i++)
        {
            intermediates[index].der=options->extra_certificates[i].data;
            intermediates[index].length=options->extra_certificates[i].length;
            index++;
        }
    }
    {
        size_t bytes=0;
        if(!hpkcs7_size_mul(options->trusted_certificate_count,sizeof(hx509_certificate_der_t),&bytes))
        {
            if(intermediates!=NULL)
            {
                hfree(intermediates);
            }
            return HPKCS7_ERROR_TOO_LARGE;
        }
        anchors=(hx509_certificate_der_t *)hmalloc(bytes);
        if(anchors==NULL)
        {
            if(intermediates!=NULL)
            {
                hfree(intermediates);
            }
            return HPKCS7_ERROR_ALLOCATION;
        }
        memset(anchors,0,bytes);
        for(size_t i=0; i<options->trusted_certificate_count; i++)
        {
            anchors[i].der=options->trusted_certificates[i].data;
            anchors[i].length=options->trusted_certificates[i].length;
        }
    }
    if(crl_count>0)
    {
        size_t bytes=0;
        if(!hpkcs7_size_mul(crl_count,sizeof(hx509_certificate_der_t),&bytes))
        {
            hfree(anchors);
            if(intermediates!=NULL)
            {
                hfree(intermediates);
            }
            return HPKCS7_ERROR_TOO_LARGE;
        }
        crls=(hx509_certificate_der_t *)hmalloc(bytes);
        if(crls==NULL)
        {
            hfree(anchors);
            if(intermediates!=NULL)
            {
                hfree(intermediates);
            }
            return HPKCS7_ERROR_ALLOCATION;
        }
        memset(crls,0,bytes);
        size_t index=0;
        if(signed_data->has_crls)
        {
            for(size_t i=0; i<signed_data->crls.count; i++)
            {
                if(signed_data->crls.items[i].type==HPKCS7_REVOCATION_CHOICE_CRL)
                {
                    crls[index].der=signed_data->crls.items[i].der;
                    crls[index].length=signed_data->crls.items[i].der_length;
                    index++;
                }
            }
        }
        for(size_t i=0; i<options->extra_crl_count; i++)
        {
            crls[index].der=options->extra_crls[i].data;
            crls[index].length=options->extra_crls[i].length;
            index++;
        }
    }
    hx509_path_validation_params_t params;
    memset(&params,0,sizeof(params));
    params.trust_anchors=anchors;
    params.trust_anchor_count=options->trusted_certificate_count;
    params.validation_time=options->validation_time;
    params.max_depth=16;
    params.purpose=options->purpose;
    params.revocation_mode=options->check_revocation?HX509_REVOCATION_MODE_CRL:HX509_REVOCATION_MODE_NONE;
    params.revocation_soft_fail=options->revocation_soft_fail;
    params.crls=crls;
    params.crl_count=crl_count;
    hx509_path_validation_result_t result=hx509_path_validate(certificate_der,certificate_length,intermediates,intermediate_count,&params);
    if(crls!=NULL)
    {
        hfree(crls);
    }
    hfree(anchors);
    if(intermediates!=NULL)
    {
        hfree(intermediates);
    }
    if(result!=HX509_PATH_VALIDATION_OK)
    {
        return HPKCS7_ERROR_INVALID_CERTIFICATE;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_signed_data_verify(const hpkcs7_signed_data_t *signed_data,const hpkcs7_signed_data_verify_options_t *options,const hpkcs7_limits_t *limits)
{
    if(signed_data==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective;
    if(limits!=NULL)
    {
        effective=*limits;
    }
    else
    {
        hpkcs7_limits_init(&effective);
    }
    hpkcs7_signed_data_verify_options_t defaults;
    memset(&defaults,0,sizeof(defaults));
    const hpkcs7_signed_data_verify_options_t *opts=(options!=NULL)?options:&defaults;
    if((signed_data->signer_info_count==0) || (signed_data->signer_infos==NULL))
    {
        return HPKCS7_ERROR_MISSING;
    }
    if(signed_data->signer_info_count>effective.max_signers)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    if(signed_data->has_certificates && (signed_data->certificates.count!=0) && (signed_data->certificates.items==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(signed_data->has_crls && (signed_data->crls.count!=0) && (signed_data->crls.items==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((signed_data->digest_algorithms.count!=0) && (signed_data->digest_algorithms.items==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((opts->extra_certificate_count>effective.max_certificates)
            || (opts->extra_crl_count>effective.max_crls))
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    if((signed_data->version!=1) && (signed_data->version!=3)
            && (signed_data->version!=4) && (signed_data->version!=5))
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    {
        uint32_t required_version=1;
        size_t data_oid_length=0;
        const uint8_t *data_oid=hpkcs7_content_type_oid(HPKCS7_CONTENT_TYPE_DATA,&data_oid_length);
        if(!hpkcs7_sign_oid_equals(signed_data->encapsulated_content_info.content_type.data,
                                   signed_data->encapsulated_content_info.content_type.length,
                                   data_oid,data_oid_length))
        {
            required_version=3;
        }
        if(signed_data->has_certificates)
        {
            for(size_t i=0; i<signed_data->certificates.count; i++)
            {
                if(signed_data->certificates.items[i].type!=HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE)
                {
                    if(required_version<3)
                    {
                        required_version=3;
                    }
                }
            }
        }
        if(signed_data->has_crls)
        {
            for(size_t i=0; i<signed_data->crls.count; i++)
            {
                if(signed_data->crls.items[i].type!=HPKCS7_REVOCATION_CHOICE_CRL)
                {
                    required_version=5;
                }
            }
        }
        for(size_t i=0; i<signed_data->signer_info_count; i++)
        {
            if(signed_data->signer_infos[i].version==3)
            {
                if(required_version<3)
                {
                    required_version=3;
                }
            }
        }
        if(signed_data->version<required_version)
        {
            return HPKCS7_ERROR_MALFORMED;
        }
    }
    if((opts->extra_certificate_count>0) && (opts->extra_certificates==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((opts->extra_crl_count>0) && (opts->extra_crls==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((opts->trusted_certificate_count>0) && (opts->trusted_certificates==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    const uint8_t *content=NULL;
    size_t content_length=0;
    if(signed_data->encapsulated_content_info.has_content)
    {
        content=signed_data->encapsulated_content_info.content;
        content_length=signed_data->encapsulated_content_info.content_length;
        if((content==NULL) && (content_length!=0))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
    }
    else
    {
        if(options==NULL)
        {
            return HPKCS7_ERROR_MISSING;
        }
        content=opts->detached_content;
        content_length=opts->detached_content_length;
        if((content==NULL) && (content_length!=0))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
    }
    if(content_length>effective.max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    bool allow_weak=opts->allow_weak_algorithms || (HPKCS7_ALLOW_WEAK_ALGORITHMS!=0);
    for(size_t i=0; i<signed_data->signer_info_count; i++)
    {
        const hpkcs7_signer_info_t *signer=&signed_data->signer_infos[i];
        if((signer->version!=1) && (signer->version!=3))
        {
            return HPKCS7_ERROR_INVALID_INTEGER;
        }
        if(((signer->version==1) && (signer->sid.type!=HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL))
                || ((signer->version==3) && (signer->sid.type!=HPKCS7_SIGNER_IDENTIFIER_SUBJECT_KEY_IDENTIFIER)))
        {
            return HPKCS7_ERROR_UNEXPECTED_TAG;
        }
        hx509_digest_algorithm_t digest=HX509_DIGEST_ALGORITHM_NONE;
        hpkcs7_status_t status=hpkcs7_internal_validate_digest_algorithm(&signer->digest_algorithm,&effective,&digest);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        bool digest_listed=false;
        for(size_t j=0; j<signed_data->digest_algorithms.count; j++)
        {
            if(hpkcs7_sign_oid_equals(signed_data->digest_algorithms.items[j].algorithm.data,
                                      signed_data->digest_algorithms.items[j].algorithm.length,
                                      signer->digest_algorithm.algorithm.data,
                                      signer->digest_algorithm.algorithm.length))
            {
                digest_listed=true;
                break;
            }
        }
        if(!digest_listed)
        {
            return HPKCS7_ERROR_MISSING;
        }
        if(signer->has_unsigned_attributes)
        {
            status=hpkcs7_internal_validate_unsigned_attributes(&signer->unsigned_attributes,&effective);
            if(status!=HPKCS7_OK)
            {
                return status;
            }
        }
        if(!allow_weak && hpkcs7_internal_digest_is_weak(digest))
        {
            return HPKCS7_ERROR_WEAK_ALGORITHM;
        }
        const uint8_t *certificate_der=NULL;
        size_t certificate_length=0;
        hpkcs7_certificate_info_t certificate_info;
        status=hpkcs7_find_signer_certificate(signed_data,opts,&signer->sid,&effective,
                                              &certificate_der,&certificate_length,&certificate_info);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        status=hpkcs7_verify_certificate_chain(signed_data,opts,certificate_der,certificate_length,&effective);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        const uint8_t *message=NULL;
        size_t message_length=0;
        uint8_t *signed_attributes_encoded=NULL;
        size_t signed_attributes_length=0;
        if(signer->has_signed_attributes)
        {
            status=hpkcs7_internal_validate_signed_attributes(&signer->signed_attributes,
                    &signed_data->encapsulated_content_info.content_type,digest,&effective);
            if(status!=HPKCS7_OK)
            {
                return status;
            }
            status=hpkcs7_verify_signed_attributes_message(signer,content,content_length,digest,&effective,
                                                           &signed_attributes_encoded,&signed_attributes_length);
            if(status!=HPKCS7_OK)
            {
                return status;
            }
            message=signed_attributes_encoded;
            message_length=signed_attributes_length;
        }
        else
        {
            message=content;
            message_length=content_length;
        }
        status=hpkcs7_verify_signature_value(signer,certificate_info.subject_public_key_info,
                                              certificate_info.subject_public_key_info_length,
                                              message,message_length,allow_weak,&effective);
        if(signed_attributes_encoded!=NULL)
        {
            hsecure_zero(signed_attributes_encoded,signed_attributes_length);
            hfree(signed_attributes_encoded);
        }
        if(status!=HPKCS7_OK)
        {
            return status;
        }
    }
    return HPKCS7_OK;
}
