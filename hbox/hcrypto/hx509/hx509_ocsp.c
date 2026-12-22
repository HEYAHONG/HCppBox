/***************************************************************
 * Name:      hx509_ocsp.c
 * Purpose:   实现OCSP证书状态检查
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hx509.h"
#include "../../hdefaults.h"
#include "../hasn1.h"
#include "../hconstanttime.h"
#include "hx509_time.h"

static int64_t hx509_ocsp_days_from_civil(int year,int month,int day)
{
    year -= (month<=2)?1:0;
    int era=(year>=0)?(year/400):((year-399)/400);
    unsigned yoe=(unsigned)(year-era*400);
    unsigned doy=(unsigned)((153*(month+(month>2?-3:9))+2)/5+day-1);
    unsigned doe=yoe*365+yoe/4-yoe/100+doy;
    return (int64_t)era*146097+(int64_t)doe-719468;
}

static int64_t hx509_ocsp_time_to_unix(const hasn1_x509_time_t *time)
{
    int64_t days=hx509_ocsp_days_from_civil(time->year,time->month,time->day);
    return days*86400+time->hour*3600+time->minute*60+time->second;
}

static bool hx509_ocsp_verify_with_spki(const hasn1_x509_ocsp_basic_response_t *basic,const uint8_t *spki,size_t spki_length)
{
    size_t signature_content=1+basic->signature.length;
    size_t signature_tlv_length=1+hx509_der_length_bytes(signature_content)+signature_content;
    uint8_t *signature_tlv=(uint8_t *)hmalloc(signature_tlv_length);
    if(signature_tlv==NULL)
    {
        return false;
    }
    uint8_t *current=signature_tlv;
    *current++=0x03;
    current+=hx509_der_write_length(current,signature_content);
    *current++=0x00;
    memcpy(current,basic->signature.data,basic->signature.length);
    current+=basic->signature.length;

    hasn1_file_pem_slice_t signature_algorithm={basic->signature_algorithm.data,basic->signature_algorithm.length};
    hasn1_file_pem_slice_t signature={signature_tlv,(size_t)(current-signature_tlv)};
    bool verified=hx509_verify_raw_signature(&signature_algorithm,&signature,basic->tbs_response_data.data,basic->tbs_response_data.length,spki,spki_length);
    hfree(signature_tlv);
    return verified;
}

typedef struct
{
    const hasn1_x509_ocsp_basic_response_t *basic;
    const uint8_t *issuer_spki;
    size_t issuer_spki_length;
    const uint8_t *issuer_der;
    size_t issuer_der_length;
    int64_t validation_time;
    bool verified;
} hx509_ocsp_responder_context_t;

static bool hx509_ocsp_responder_callback(void *usr,const uint8_t *der,size_t der_length)
{
    static const uint8_t oid_ocsp_signing[] = {0x2B,0x06,0x01,0x05,0x05,0x07,0x03,0x09};
    hx509_ocsp_responder_context_t *context=(hx509_ocsp_responder_context_t *)usr;
    if((der_length==context->issuer_der_length) && (memcmp(der,context->issuer_der,der_length)==0))
    {
        return true;
    }
    int64_t validation_time=(context->validation_time!=0)?context->validation_time:hx509_time_now();
    if(!hx509_certificate_is_valid_at(der,der_length,validation_time))
    {
        return true;
    }
    if(!hx509_certificate_extended_key_usage_has(der,der_length,oid_ocsp_signing,sizeof(oid_ocsp_signing)))
    {
        return true;
    }
    if(!hx509_certificate_verify(der,der_length,context->issuer_spki,context->issuer_spki_length))
    {
        return true;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(der,der_length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return true;
    }
    if(hx509_ocsp_verify_with_spki(context->basic,object.data.certificate.subject_public_key_info.data,object.data.certificate.subject_public_key_info.length))
    {
        context->verified=true;
        return false;
    }
    return true;
}

bool hx509_certificate_check_ocsp_at(const uint8_t *cert_der,size_t cert_length,const uint8_t *issuer_der,size_t issuer_length,const uint8_t *ocsp_der,size_t ocsp_length,int64_t validation_time,hx509_ocsp_cert_status_t *status)
{
    if((cert_der==NULL) || (issuer_der==NULL) || (ocsp_der==NULL) || (status==NULL))
    {
        return false;
    }
    hasn1_file_pem_object_t certificate;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&certificate,NULL,NULL)
            || (certificate.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    hasn1_file_pem_object_t issuer;
    if(!hasn1_file_pem_parse_object(issuer_der,issuer_length,"CERTIFICATE",&issuer,NULL,NULL)
            || (issuer.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }

    hasn1_x509_ocsp_basic_response_t basic;
    if(!hasn1_x509_ocsp_basic_response_parse(ocsp_der,ocsp_length,&basic))
    {
        return false;
    }

    int64_t now=(validation_time!=0)?validation_time:hx509_time_now();
    bool verified=hx509_ocsp_verify_with_spki(&basic,issuer.data.certificate.subject_public_key_info.data,issuer.data.certificate.subject_public_key_info.length);
    if(!verified)
    {
        hx509_ocsp_responder_context_t context=
        {
            &basic,
            issuer.data.certificate.subject_public_key_info.data,
            issuer.data.certificate.subject_public_key_info.length,
            issuer_der,
            issuer_length,
            validation_time,
            false
        };
        hasn1_x509_ocsp_certificates_parse(ocsp_der,ocsp_length,hx509_ocsp_responder_callback,&context);
        verified=context.verified;
    }
    if(!verified)
    {
        return false;
    }

    hx509_cursor_t serial_cursor={certificate.data.certificate.serial_number.data,certificate.data.certificate.serial_number.length};
    hx509_tlv_t serial_tlv;
    const uint8_t *serial=NULL;
    size_t serial_length=0;
    if(!hx509_cursor_next(&serial_cursor,&serial_tlv)
            || !hx509_tlv_integer_bytes(&serial_tlv,&serial,&serial_length))
    {
        return false;
    }

    hasn1_x509_ocsp_single_response_t single;
    if(!hasn1_x509_ocsp_response_find(ocsp_der,ocsp_length,serial,serial_length,&single))
    {
        return false;
    }

    int64_t this_update=hx509_ocsp_time_to_unix(&single.this_update);
    if(this_update>(now+300))
    {
        return false;
    }
    if(single.has_next_update)
    {
        int64_t next_update=hx509_ocsp_time_to_unix(&single.next_update);
        if((next_update<this_update) || (next_update<(now-300)))
        {
            return false;
        }
    }

    hx509_digest_algorithm_t digest=HX509_DIGEST_ALGORITHM_NONE;
    if(!hx509_hash_algorithm_get(single.hash_algorithm.data,single.hash_algorithm.length,&digest))
    {
        return false;
    }
    uint8_t hash[64];
    size_t hash_length=0;
    if(!hx509_digest_compute(digest,issuer.data.certificate.subject.data,issuer.data.certificate.subject.length,hash,&hash_length))
    {
        return false;
    }
    if((hash_length!=single.issuer_name_hash.length) || (hconstant_time_memcmp(hash,single.issuer_name_hash.data,hash_length)!=0))
    {
        return false;
    }

    hasn1_file_pem_object_t issuer_key;
    if(!hasn1_file_pem_parse_object(issuer.data.certificate.subject_public_key_info.data,issuer.data.certificate.subject_public_key_info.length,"PUBLIC KEY",&issuer_key,NULL,NULL)
            || (issuer_key.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY))
    {
        return false;
    }
    const uint8_t *public_key=NULL;
    size_t public_key_length=0;
    if(!hx509_bit_string_value(&issuer_key.data.pkey.public_key,&public_key,&public_key_length))
    {
        return false;
    }
    if(!hx509_digest_compute(digest,public_key,public_key_length,hash,&hash_length))
    {
        return false;
    }
    if((hash_length!=single.issuer_key_hash.length) || (hconstant_time_memcmp(hash,single.issuer_key_hash.data,hash_length)!=0))
    {
        return false;
    }

    switch(single.status)
    {
    case HASN1_X509_OCSP_STATUS_GOOD:
        *status=HX509_OCSP_STATUS_GOOD;
        break;
    case HASN1_X509_OCSP_STATUS_REVOKED:
        *status=HX509_OCSP_STATUS_REVOKED;
        break;
    default:
        *status=HX509_OCSP_STATUS_UNKNOWN;
        break;
    }
    return true;
}

bool hx509_certificate_check_ocsp(const uint8_t *cert_der,size_t cert_length,const uint8_t *issuer_der,size_t issuer_length,const uint8_t *ocsp_der,size_t ocsp_length,hx509_ocsp_cert_status_t *status)
{
    return hx509_certificate_check_ocsp_at(cert_der,cert_length,issuer_der,issuer_length,ocsp_der,ocsp_length,0,status);
}
