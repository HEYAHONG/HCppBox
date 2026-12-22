/***************************************************************
 * Name:      hx509_policy.c
 * Purpose:   实现证书有效期与策略检查
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hx509.h"
#include "../../hdefaults.h"
#include "../hasn1.h"
#include "hx509_time.h"

static const uint8_t hx509_oid_basic_constraints[] = {0x55,0x1D,0x13};
static const uint8_t hx509_oid_key_usage[] = {0x55,0x1D,0x0F};
static const uint8_t hx509_oid_extended_key_usage[] = {0x55,0x1D,0x25};

static int hx509_time_digit(const uint8_t *data,size_t length,size_t offset)
{
    if((offset+1)>=length)
    {
        return -1;
    }
    uint8_t high=data[offset];
    uint8_t low=data[offset+1];
    if((high<'0') || (high>'9') || (low<'0') || (low>'9'))
    {
        return -1;
    }
    return (high-'0')*10+(low-'0');
}

static bool hx509_time_fields_valid(int year,int month,int day,int hour,int minute,int second)
{
    if((month<1) || (month>12) || (day<1) || (hour<0) || (hour>23)
            || (minute<0) || (minute>59) || (second<0) || (second>59))
    {
        return false;
    }
    static const uint8_t days_in_month[]={31,28,31,30,31,30,31,31,30,31,30,31};
    int max_day=days_in_month[month-1];
    bool leap=((year%4)==0) && (((year%100)!=0) || ((year%400)==0));
    if((month==2) && leap)
    {
        max_day=29;
    }
    return day<=max_day;
}

static bool hx509_time_parse(const hx509_tlv_t *tlv,hx509_time_t *time)
{
    if((tlv==NULL) || (time==NULL))
    {
        return false;
    }
    if((hasn1_ber_type_class_get(&tlv->type)!=HASN1_BER_TYPE_CLASS_UNIVERSAL)
            || (hasn1_ber_type_p_c_get(&tlv->type)!=HASN1_BER_TYPE_PRIMITIVE))
    {
        return false;
    }
    size_t month_offset=0;
    size_t day_offset=0;
    size_t hour_offset=0;
    size_t minute_offset=0;
    size_t second_offset=0;
    size_t expected_length=0;
    int year=0;
    switch(hasn1_ber_type_tag_get(&tlv->type))
    {
    case HASN1_BER_TYPE_TAG_UTC:
        expected_length=13;
        month_offset=2;
        day_offset=4;
        hour_offset=6;
        minute_offset=8;
        second_offset=10;
        break;
    case HASN1_BER_TYPE_TAG_GENERALIZEDTIME:
        expected_length=15;
        month_offset=4;
        day_offset=6;
        hour_offset=8;
        minute_offset=10;
        second_offset=12;
        break;
    default:
        return false;
    }
    if((tlv->value_length!=expected_length) || (tlv->value[expected_length-1]!='Z'))
    {
        return false;
    }
    for(size_t i=0; i<(expected_length-1); i++)
    {
        if((tlv->value[i]<'0') || (tlv->value[i]>'9'))
        {
            return false;
        }
    }
    if(expected_length==13)
    {
        int yy=hx509_time_digit(tlv->value,tlv->value_length,0);
        if(yy<0)
        {
            return false;
        }
        year=(yy<50)?(2000+yy):(1900+yy);
    }
    else
    {
        int y0=hx509_time_digit(tlv->value,tlv->value_length,0);
        int y1=hx509_time_digit(tlv->value,tlv->value_length,2);
        if((y0<0) || (y1<0))
        {
            return false;
        }
        year=y0*100+y1;
    }
    int month=hx509_time_digit(tlv->value,tlv->value_length,month_offset);
    int day=hx509_time_digit(tlv->value,tlv->value_length,day_offset);
    int hour=hx509_time_digit(tlv->value,tlv->value_length,hour_offset);
    int minute=hx509_time_digit(tlv->value,tlv->value_length,minute_offset);
    int second=hx509_time_digit(tlv->value,tlv->value_length,second_offset);
    if(!hx509_time_fields_valid(year,month,day,hour,minute,second))
    {
        return false;
    }
    time->year=year;
    time->month=month;
    time->day=day;
    time->hour=hour;
    time->minute=minute;
    time->second=second;
    return true;
}

static int64_t hx509_days_from_civil(int year,int month,int day)
{
    year -= (month<=2)?1:0;
    int era=(year>=0)?(year/400):((year-399)/400);
    unsigned yoe=(unsigned)(year-era*400);
    unsigned doy=(unsigned)((153*(month+(month>2?-3:9))+2)/5+day-1);
    unsigned doe=yoe*365+yoe/4-yoe/100+doy;
    return (int64_t)era*146097+(int64_t)doe-719468;
}

static int64_t hx509_time_to_unix(const hx509_time_t *time)
{
    int64_t days=hx509_days_from_civil(time->year,time->month,time->day);
    return days*86400+time->hour*3600+time->minute*60+time->second;
}

bool hx509_certificate_validity_get(const uint8_t *cert_der,size_t cert_length,hx509_time_t *not_before,hx509_time_t *not_after)
{
    if((not_before==NULL) || (not_after==NULL))
    {
        return false;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    hx509_cursor_t before_cursor={object.data.certificate.not_before.data,object.data.certificate.not_before.length};
    hx509_cursor_t after_cursor={object.data.certificate.not_after.data,object.data.certificate.not_after.length};
    hx509_tlv_t before_tlv;
    hx509_tlv_t after_tlv;
    if(!hx509_cursor_next(&before_cursor,&before_tlv) || (before_cursor.length!=0)
            || !hx509_time_parse(&before_tlv,not_before))
    {
        return false;
    }
    if(!hx509_cursor_next(&after_cursor,&after_tlv) || (after_cursor.length!=0)
            || !hx509_time_parse(&after_tlv,not_after))
    {
        return false;
    }
    return true;
}

bool hx509_certificate_is_valid_at(const uint8_t *cert_der,size_t cert_length,int64_t unix_time)
{
    hx509_time_t not_before;
    hx509_time_t not_after;
    if(!hx509_certificate_validity_get(cert_der,cert_length,&not_before,&not_after))
    {
        return false;
    }
    int64_t before=hx509_time_to_unix(&not_before);
    int64_t after=hx509_time_to_unix(&not_after);
    return (unix_time>=before) && (unix_time<=after);
}

bool hx509_certificate_is_valid_now(const uint8_t *cert_der,size_t cert_length)
{
    return hx509_certificate_is_valid_at(cert_der,cert_length,hx509_time_now());
}

static bool hx509_key_usage_parse_value(const uint8_t *value,size_t value_length,uint16_t *key_usage);
static bool hx509_oid_is_known_critical(const uint8_t *oid,size_t oid_length);

static bool hx509_extensions_parse_strict(const hasn1_file_pem_slice_t *extensions,
        const uint8_t *find_oid,size_t find_oid_length,
        const uint8_t **value,size_t *value_length,bool *critical,bool *found,
        bool check_critical,bool *key_usage_present,uint16_t *key_usage)
{
    if(found!=NULL)
    {
        *found=false;
    }
    if(key_usage_present!=NULL)
    {
        *key_usage_present=false;
    }
    if(key_usage!=NULL)
    {
        *key_usage=0;
    }
    if((extensions==NULL) || (extensions->length==0))
    {
        return true;
    }
    if(extensions->data==NULL)
    {
        return false;
    }
    hx509_cursor_t outer={extensions->data,extensions->length};
    hx509_tlv_t tagged;
    if(!hx509_cursor_next(&outer,&tagged) || (outer.length!=0)
            || (hasn1_ber_type_class_get(&tagged.type)!=HASN1_BER_TYPE_CLASS_CONTEXT_SPECIFIC))
    {
        return false;
    }
    hx509_cursor_t sequence_cursor={tagged.value,tagged.value_length};
    hx509_tlv_t sequence;
    if(!hx509_cursor_next(&sequence_cursor,&sequence) || (sequence_cursor.length!=0)
            || !hx509_tlv_is_sequence(&sequence))
    {
        return false;
    }
    hx509_cursor_t extension_cursor={sequence.value,sequence.value_length};
    hx509_tlv_t extension;
    while(hx509_cursor_next(&extension_cursor,&extension))
    {
        if(!hx509_tlv_is_sequence(&extension))
        {
            return false;
        }
        const uint8_t *extension_raw=extension.raw;
        hx509_cursor_t fields={extension.value,extension.value_length};
        hx509_tlv_t oid_tlv;
        hx509_tlv_t field;
        if(!hx509_cursor_next(&fields,&oid_tlv) || !hx509_tlv_is_oid(&oid_tlv))
        {
            return false;
        }
        if(!hx509_cursor_next(&fields,&field))
        {
            return false;
        }
        bool is_critical=false;
        if((hasn1_ber_type_class_get(&field.type)==HASN1_BER_TYPE_CLASS_UNIVERSAL)
                && (hasn1_ber_type_tag_get(&field.type)==HASN1_BER_TYPE_TAG_BOOLEAN))
        {
            if((field.value_length!=1) || !hx509_cursor_next(&fields,&field))
            {
                return false;
            }
            is_critical=(field.value[0]!=0);
        }
        if((fields.length!=0) || !hx509_tlv_is_octet_string(&field))
        {
            return false;
        }
        hx509_cursor_t prior={sequence.value,(size_t)(extension_raw-sequence.value)};
        hx509_tlv_t prior_extension;
        while(hx509_cursor_next(&prior,&prior_extension))
        {
            if(!hx509_tlv_is_sequence(&prior_extension))
            {
                return false;
            }
            hx509_cursor_t prior_fields={prior_extension.value,prior_extension.value_length};
            hx509_tlv_t prior_oid;
            if(!hx509_cursor_next(&prior_fields,&prior_oid) || !hx509_tlv_is_oid(&prior_oid))
            {
                return false;
            }
            if(hx509_oid_equals(prior_oid.value,prior_oid.value_length,oid_tlv.value,oid_tlv.value_length))
            {
                return false;
            }
        }
        if(prior.length!=0)
        {
            return false;
        }
        if(hx509_oid_equals(oid_tlv.value,oid_tlv.value_length,hx509_oid_key_usage,sizeof(hx509_oid_key_usage)))
        {
            uint16_t usage=0;
            if(((key_usage_present!=NULL) && *key_usage_present)
                    || !hx509_key_usage_parse_value(field.value,field.value_length,&usage))
            {
                return false;
            }
            if(key_usage_present!=NULL)
            {
                *key_usage_present=true;
            }
            if(key_usage!=NULL)
            {
                *key_usage=usage;
            }
        }
        if(check_critical && is_critical && !hx509_oid_is_known_critical(oid_tlv.value,oid_tlv.value_length))
        {
            return false;
        }
        if((find_oid!=NULL) && hx509_oid_equals(oid_tlv.value,oid_tlv.value_length,find_oid,find_oid_length))
        {
            if((found!=NULL) && *found)
            {
                return false;
            }
            if(found!=NULL)
            {
                *found=true;
            }
            if(value!=NULL)
            {
                *value=field.value;
            }
            if(value_length!=NULL)
            {
                *value_length=field.value_length;
            }
            if(critical!=NULL)
            {
                *critical=is_critical;
            }
        }
    }
    return extension_cursor.length==0;
}

static bool hx509_extension_get_ex(const hasn1_file_pem_slice_t *extensions,const uint8_t *oid,size_t oid_length,const uint8_t **value,size_t *value_length,bool *critical,bool *found_out)
{
    if(found_out!=NULL)
    {
        *found_out=false;
    }
    if((extensions==NULL) || (value==NULL) || (value_length==NULL) || (critical==NULL))
    {
        return false;
    }
    if((extensions->data==NULL) || (extensions->length==0))
    {
        return true;
    }
    const uint8_t *found_value=NULL;
    size_t found_value_length=0;
    bool found_critical=false;
    bool found=false;
    if(!hx509_extensions_parse_strict(extensions,oid,oid_length,&found_value,&found_value_length,&found_critical,&found,false,NULL,NULL))
    {
        return false;
    }
    if(found_out!=NULL)
    {
        *found_out=found;
    }
    if(!found)
    {
        return true;
    }
    *value=found_value;
    *value_length=found_value_length;
    *critical=found_critical;
    return true;
}

static bool hx509_extension_get(const hasn1_file_pem_slice_t *extensions,const uint8_t *oid,size_t oid_length,const uint8_t **value,size_t *value_length,bool *critical)
{
    bool found=false;
    if(!hx509_extension_get_ex(extensions,oid,oid_length,value,value_length,critical,&found))
    {
        return false;
    }
    return found;
}

bool hx509_certificate_basic_constraints_get(const uint8_t *cert_der,size_t cert_length,bool *is_ca,int *path_length)
{
    if((is_ca==NULL) || (path_length==NULL))
    {
        return false;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    const uint8_t *value=NULL;
    size_t value_length=0;
    bool critical=false;
    if(!hx509_extension_get(&object.data.certificate.extensions,hx509_oid_basic_constraints,sizeof(hx509_oid_basic_constraints),&value,&value_length,&critical))
    {
        return false;
    }
    hx509_cursor_t cursor={value,value_length};
    hx509_tlv_t sequence;
    if(!hx509_cursor_next(&cursor,&sequence) || !hx509_tlv_is_sequence(&sequence) || (cursor.length!=0))
    {
        return false;
    }
    *is_ca=false;
    *path_length=-1;
    hx509_cursor_t fields={sequence.value,sequence.value_length};
    hx509_tlv_t field;
    bool seen_ca=false;
    bool seen_path_length=false;
    while(hx509_cursor_next(&fields,&field))
    {
        if((hasn1_ber_type_class_get(&field.type)==HASN1_BER_TYPE_CLASS_UNIVERSAL)
                && (hasn1_ber_type_tag_get(&field.type)==HASN1_BER_TYPE_TAG_BOOLEAN))
        {
            if(seen_ca || seen_path_length || (field.value_length!=1))
            {
                return false;
            }
            seen_ca=true;
            *is_ca=(field.value[0]!=0);
        }
        else if(hx509_tlv_is_integer(&field))
        {
            if(seen_path_length)
            {
                return false;
            }
            seen_path_length=true;
            const uint8_t *integer_value=NULL;
            size_t integer_length=0;
            if(!hx509_tlv_integer_bytes(&field,&integer_value,&integer_length) || (integer_length>sizeof(int))
                    || ((integer_length==sizeof(int)) && ((integer_value[0]&0x80)!=0)))
            {
                return false;
            }
            int length=0;
            for(size_t i=0; i<integer_length; i++)
            {
                length=(length<<8)|integer_value[i];
            }
            if(length>255)
            {
                return false;
            }
            *path_length=length;
        }
        else
        {
            return false;
        }
    }
    return fields.length==0;
}

static bool hx509_key_usage_parse_value(const uint8_t *value,size_t value_length,uint16_t *key_usage)
{
    if((value==NULL) || (key_usage==NULL))
    {
        return false;
    }
    hx509_cursor_t cursor={value,value_length};
    hx509_tlv_t bit_string;
    if(!hx509_cursor_next(&cursor,&bit_string)
            || (cursor.length!=0)
            || (hasn1_ber_type_class_get(&bit_string.type)!=HASN1_BER_TYPE_CLASS_UNIVERSAL)
            || (hasn1_ber_type_tag_get(&bit_string.type)!=HASN1_BER_TYPE_TAG_BITSTRING)
            || (hasn1_ber_type_p_c_get(&bit_string.type)!=HASN1_BER_TYPE_PRIMITIVE)
            || (bit_string.value_length<2)
            || (bit_string.value_length>3)
            || (bit_string.value[0]>7))
    {
        return false;
    }
    uint8_t unused_bits=bit_string.value[0];
    uint8_t unused_mask=(uint8_t)((1u<<unused_bits)-1u);
    if((bit_string.value[bit_string.value_length-1]&unused_mask)!=0)
    {
        return false;
    }
    uint16_t usage=0;
    size_t data_length=bit_string.value_length-1;
    if(data_length==1)
    {
        usage=(uint16_t)(bit_string.value[1]&(uint16_t)(0xFFu<<unused_bits));
    }
    else
    {
        usage=(uint16_t)((uint16_t)bit_string.value[1]|((uint16_t)bit_string.value[2]<<8));
        usage&=(uint16_t)(0x00FFu|(((0xFFu<<unused_bits)&0xFFu)<<8));
    }
    *key_usage=usage;
    return true;
}

static bool hx509_key_usage_parse_extensions(const hasn1_file_pem_slice_t *extensions,bool *present,uint16_t *key_usage,bool *critical)
{
    if((present==NULL) || (key_usage==NULL))
    {
        return false;
    }
    *present=false;
    *key_usage=0;
    if(critical!=NULL)
    {
        *critical=false;
    }
    if((extensions==NULL) || (extensions->length==0))
    {
        return true;
    }
    if(extensions->data==NULL)
    {
        return false;
    }
    bool usage_present=false;
    uint16_t usage=0;
    bool found_critical=false;
    bool found=false;
    if(!hx509_extensions_parse_strict(extensions,hx509_oid_key_usage,sizeof(hx509_oid_key_usage),
                                      NULL,NULL,&found_critical,&found,false,&usage_present,&usage))
    {
        return false;
    }
    *present=usage_present;
    if(usage_present)
    {
        *key_usage=usage;
    }
    if((critical!=NULL) && found)
    {
        *critical=found_critical;
    }
    return true;
}

static bool hx509_key_usage_get_status(const uint8_t *cert_der,size_t cert_length,bool *present,uint16_t *key_usage,bool *critical)
{
    if((present==NULL) || (key_usage==NULL))
    {
        return false;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    return hx509_key_usage_parse_extensions(&object.data.certificate.extensions,present,key_usage,critical);
}

bool hx509_certificate_key_usage_get(const uint8_t *cert_der,size_t cert_length,uint16_t *key_usage)
{
    if(key_usage==NULL)
    {
        return false;
    }
    bool present=false;
    uint16_t usage=0;
    if(!hx509_key_usage_get_status(cert_der,cert_length,&present,&usage,NULL) || !present)
    {
        return false;
    }
    *key_usage=usage;
    return true;
}

#define HX509_EKU_SERVER_AUTH           (1u<<0)
#define HX509_EKU_CLIENT_AUTH           (1u<<1)
#define HX509_EKU_EMAIL_PROTECTION      (1u<<2)
#define HX509_EKU_CODE_SIGNING          (1u<<3)
#define HX509_EKU_OCSP_SIGNING          (1u<<4)
#define HX509_EKU_ANY                   (1u<<5)
#define HX509_EKU_SGC                   (1u<<6)

static bool hx509_extended_key_usage_get_status(const uint8_t *cert_der,size_t cert_length,bool *present,uint32_t *flags)
{
    if((present==NULL) || (flags==NULL))
    {
        return false;
    }
    *present=false;
    *flags=0;
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    const uint8_t *value=NULL;
    size_t value_length=0;
    bool found=false;
    if(!hx509_extensions_parse_strict(&object.data.certificate.extensions,hx509_oid_extended_key_usage,
                                       sizeof(hx509_oid_extended_key_usage),&value,&value_length,NULL,&found,false,NULL,NULL))
    {
        return false;
    }
    if(!found)
    {
        return true;
    }
    *present=true;
    static const uint8_t oid_server_auth[]={0x2B,0x06,0x01,0x05,0x05,0x07,0x03,0x01};
    static const uint8_t oid_client_auth[]={0x2B,0x06,0x01,0x05,0x05,0x07,0x03,0x02};
    static const uint8_t oid_code_signing[]={0x2B,0x06,0x01,0x05,0x05,0x07,0x03,0x03};
    static const uint8_t oid_email_protection[]={0x2B,0x06,0x01,0x05,0x05,0x07,0x03,0x04};
    static const uint8_t oid_ocsp_signing[]={0x2B,0x06,0x01,0x05,0x05,0x07,0x03,0x09};
    static const uint8_t oid_any_eku[]={0x55,0x1D,0x25,0x00};
    static const uint8_t oid_ns_sgc[]={0x60,0x86,0x48,0x01,0x86,0xF8,0x42,0x04,0x01};
    static const uint8_t oid_ms_sgc[]={0x2B,0x06,0x01,0x04,0x01,0x82,0x37,0x0A,0x03,0x03};
    hx509_cursor_t cursor={value,value_length};
    hx509_tlv_t sequence;
    if(!hx509_cursor_next(&cursor,&sequence) || !hx509_tlv_is_sequence(&sequence) || (cursor.length!=0))
    {
        return false;
    }
    hx509_cursor_t oid_cursor={sequence.value,sequence.value_length};
    hx509_tlv_t current_oid;
    uint32_t result=0;
    while(hx509_cursor_next(&oid_cursor,&current_oid))
    {
        if(!hx509_tlv_is_oid(&current_oid))
        {
            return false;
        }
        if(hx509_oid_equals(current_oid.value,current_oid.value_length,oid_server_auth,sizeof(oid_server_auth)))
        {
            result|=HX509_EKU_SERVER_AUTH;
        }
        else if(hx509_oid_equals(current_oid.value,current_oid.value_length,oid_client_auth,sizeof(oid_client_auth)))
        {
            result|=HX509_EKU_CLIENT_AUTH;
        }
        else if(hx509_oid_equals(current_oid.value,current_oid.value_length,oid_code_signing,sizeof(oid_code_signing)))
        {
            result|=HX509_EKU_CODE_SIGNING;
        }
        else if(hx509_oid_equals(current_oid.value,current_oid.value_length,oid_email_protection,sizeof(oid_email_protection)))
        {
            result|=HX509_EKU_EMAIL_PROTECTION;
        }
        else if(hx509_oid_equals(current_oid.value,current_oid.value_length,oid_ocsp_signing,sizeof(oid_ocsp_signing)))
        {
            result|=HX509_EKU_OCSP_SIGNING;
        }
        else if(hx509_oid_equals(current_oid.value,current_oid.value_length,oid_any_eku,sizeof(oid_any_eku)))
        {
            result|=HX509_EKU_ANY;
        }
        else if(hx509_oid_equals(current_oid.value,current_oid.value_length,oid_ns_sgc,sizeof(oid_ns_sgc))
                || hx509_oid_equals(current_oid.value,current_oid.value_length,oid_ms_sgc,sizeof(oid_ms_sgc)))
        {
            result|=HX509_EKU_SGC;
        }
    }
    if(oid_cursor.length!=0)
    {
        return false;
    }
    *flags=result;
    return true;
}

bool hx509_certificate_extended_key_usage_has(const uint8_t *cert_der,size_t cert_length,const uint8_t *oid,size_t oid_length)
{
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    const uint8_t *value=NULL;
    size_t value_length=0;
    bool critical=false;
    if(!hx509_extension_get(&object.data.certificate.extensions,hx509_oid_extended_key_usage,sizeof(hx509_oid_extended_key_usage),&value,&value_length,&critical))
    {
        return false;
    }
    hx509_cursor_t cursor={value,value_length};
    hx509_tlv_t sequence;
    if(!hx509_cursor_next(&cursor,&sequence) || !hx509_tlv_is_sequence(&sequence) || (cursor.length!=0))
    {
        return false;
    }
    hx509_cursor_t oid_cursor={sequence.value,sequence.value_length};
    hx509_tlv_t current_oid;
    bool found=false;
    while(hx509_cursor_next(&oid_cursor,&current_oid))
    {
        if(!hx509_tlv_is_oid(&current_oid))
        {
            return false;
        }
        if(hx509_oid_equals(current_oid.value,current_oid.value_length,oid,oid_length))
        {
            found=true;
        }
    }
    return (oid_cursor.length==0) && found;
}

bool hx509_certificate_check_policy(const uint8_t *cert_der,size_t cert_length,int64_t unix_time,bool require_ca,uint16_t required_key_usage)
{
    if(!hx509_certificate_is_valid_at(cert_der,cert_length,unix_time))
    {
        return false;
    }
    if(require_ca)
    {
        bool is_ca=false;
        int path_length=-1;
        if(!hx509_certificate_basic_constraints_get(cert_der,cert_length,&is_ca,&path_length) || !is_ca)
        {
            return false;
        }
    }
    if(required_key_usage!=0)
    {
        bool key_usage_present=false;
        uint16_t key_usage=0;
        if(!hx509_key_usage_get_status(cert_der,cert_length,&key_usage_present,&key_usage,NULL))
        {
            return false;
        }
        if(key_usage_present && ((key_usage&required_key_usage)!=required_key_usage))
        {
            return false;
        }
    }
    return true;
}

static const uint8_t hx509_oid_name_constraints[] = {0x55,0x1D,0x1E};
static const uint8_t hx509_oid_subject_alt_name[] = {0x55,0x1D,0x11};

bool hx509_certificate_name_constraints_check(const uint8_t *cert_der,size_t cert_length,const uint8_t *issuer_der,size_t issuer_length)
{
    if((cert_der==NULL) || (issuer_der==NULL))
    {
        return false;
    }
    hasn1_file_pem_object_t issuer;
    if(!hasn1_file_pem_parse_object(issuer_der,issuer_length,"CERTIFICATE",&issuer,NULL,NULL)
            || (issuer.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    hasn1_file_pem_object_t certificate;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&certificate,NULL,NULL)
            || (certificate.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    const uint8_t *alt_names=NULL;
    size_t alt_names_length=0;
    bool critical=false;
    bool has_alt_names=false;
    if(!hx509_extension_get_ex(&certificate.data.certificate.extensions,hx509_oid_subject_alt_name,sizeof(hx509_oid_subject_alt_name),&alt_names,&alt_names_length,&critical,&has_alt_names))
    {
        return false;
    }
    const uint8_t *constraints=NULL;
    size_t constraints_length=0;
    bool has_constraints=false;
    if(!hx509_extension_get_ex(&issuer.data.certificate.extensions,hx509_oid_name_constraints,sizeof(hx509_oid_name_constraints),&constraints,&constraints_length,&critical,&has_constraints))
    {
        return false;
    }
    if(!has_constraints)
    {
        if(has_alt_names)
        {
            static const uint8_t empty_constraints[]={0x30,0x00};
            return hasn1_x509_name_constraints_check_ex(empty_constraints,sizeof(empty_constraints),
                    alt_names,alt_names_length,NULL,0);
        }
        return true;
    }
    return hasn1_x509_name_constraints_check_ex(constraints,constraints_length,
            has_alt_names?alt_names:NULL,has_alt_names?alt_names_length:0,
            certificate.data.certificate.subject.data,certificate.data.certificate.subject.length);
}

static size_t hx509_der_length_bytes(size_t length)
{
    if(length<128)
    {
        return 1;
    }
    size_t bytes=0;
    size_t value=length;
    while(value>0)
    {
        value>>=8;
        bytes++;
    }
    return 1+bytes;
}

static size_t hx509_der_write_length(uint8_t *output,size_t length)
{
    if(length<128)
    {
        output[0]=(uint8_t)length;
        return 1;
    }
    size_t bytes=0;
    size_t value=length;
    while(value>0)
    {
        value>>=8;
        bytes++;
    }
    output[0]=(uint8_t)(0x80|bytes);
    for(size_t i=0; i<bytes; i++)
    {
        output[1+i]=(uint8_t)(length>>(8*(bytes-1-i)));
    }
    return 1+bytes;
}

static bool hx509_crl_algorithm_consistent(const hasn1_x509_crl_t *crl)
{
    if((crl==NULL) || (crl->tbs_cert_list.data==NULL) || (crl->signature_algorithm.data==NULL))
    {
        return false;
    }
    hx509_cursor_t cursor={crl->tbs_cert_list.data,crl->tbs_cert_list.length};
    hx509_tlv_t sequence;
    if(!hx509_cursor_next(&cursor,&sequence) || !hx509_tlv_is_sequence(&sequence))
    {
        return false;
    }
    hx509_cursor_t fields={sequence.value,sequence.value_length};
    hx509_tlv_t field;
    if(!hx509_cursor_next(&fields,&field))
    {
        return false;
    }
    if(hx509_tlv_is_integer(&field))
    {
        if(!hx509_cursor_next(&fields,&field))
        {
            return false;
        }
    }
    if(!hx509_tlv_is_sequence(&field))
    {
        return false;
    }
    /*
     * TBSCertList与CertificateList的signature AlgorithmIdentifier必须一致。
     */
    return (field.length==crl->signature_algorithm.length)
           && (memcmp(field.raw,crl->signature_algorithm.data,field.length)==0);
}

static bool hx509_crl_verify_signature(const hasn1_x509_crl_t *crl,const uint8_t *issuer_spki,size_t issuer_spki_length)
{
    if(!hx509_crl_algorithm_consistent(crl))
    {
        return false;
    }
    size_t content_length=1+crl->signature.length;
    size_t total_length=1+hx509_der_length_bytes(content_length)+content_length;
    uint8_t *bit_string=(uint8_t *)hmalloc(total_length);
    if(bit_string==NULL)
    {
        return false;
    }
    uint8_t *current=bit_string;
    *current++=0x03;
    current+=hx509_der_write_length(current,content_length);
    *current++=0x00;
    memcpy(current,crl->signature.data,crl->signature.length);
    current+=crl->signature.length;

    hasn1_file_pem_slice_t signature_algorithm={crl->signature_algorithm.data,crl->signature_algorithm.length};
    hasn1_file_pem_slice_t signature={bit_string,(size_t)(current-bit_string)};
    bool ok=hx509_verify_raw_signature(&signature_algorithm,&signature,crl->tbs_cert_list.data,crl->tbs_cert_list.length,issuer_spki,issuer_spki_length);
    hfree(bit_string);
    return ok;
}

static int64_t hx509_crl_time_to_unix(const hasn1_x509_time_t *time)
{
    hx509_time_t converted;
    converted.year=time->year;
    converted.month=time->month;
    converted.day=time->day;
    converted.hour=time->hour;
    converted.minute=time->minute;
    converted.second=time->second;
    return hx509_time_to_unix(&converted);
}

static bool hx509_crl_time_valid(const hasn1_x509_crl_t *crl,int64_t unix_time)
{
    if(unix_time < hx509_crl_time_to_unix(&crl->this_update))
    {
        return false;
    }
    if(crl->has_next_update && (unix_time > hx509_crl_time_to_unix(&crl->next_update)))
    {
        return false;
    }
    return true;
}

typedef struct
{
    uint8_t type;
    const uint8_t *value;
    size_t length;
    bool matched;
} hx509_idp_probe_t;

static bool hx509_idp_probe_callback(void *usr,uint8_t type,const uint8_t *value,size_t value_length)
{
    hx509_idp_probe_t *probe=(hx509_idp_probe_t *)usr;
    if((type==probe->type) && (value_length==probe->length)
            && ((value_length==0) || ((value!=NULL) && (probe->value!=NULL) && (memcmp(value,probe->value,value_length)==0))))
    {
        probe->matched=true;
    }
    return true;
}

typedef struct
{
    const hasn1_x509_issuing_distribution_point_t *idp;
    bool matched;
    bool invalid;
} hx509_idp_cert_dp_context_t;

static bool hx509_idp_cert_dp_callback(void *usr,uint8_t type,const uint8_t *value,size_t value_length)
{
    hx509_idp_cert_dp_context_t *context=(hx509_idp_cert_dp_context_t *)usr;
    hx509_idp_probe_t probe={type,value,value_length,false};
    if(!hasn1_x509_issuing_distribution_point_names_parse(context->idp,hx509_idp_probe_callback,&probe))
    {
        context->invalid=true;
        return true;
    }
    if(probe.matched)
    {
        context->matched=true;
    }
    return true;
}

static bool hx509_crl_idp_matches_certificate(const hasn1_x509_crl_t *crl,const hasn1_file_pem_object_t *certificate,const uint8_t *cert_der,size_t cert_length)
{
    if((crl==NULL) || (certificate==NULL) || (cert_der==NULL) || (cert_length==0))
    {
        return false;
    }
    if(!crl->has_issuing_distribution_point)
    {
        return true;
    }
    const hasn1_x509_issuing_distribution_point_t *idp=&crl->issuing_distribution_point;
    if(idp->indirect_crl || idp->only_contains_attribute_certs)
    {
        return false;
    }
    bool is_ca=false;
    int path_length=-1;
    const uint8_t *bc_value=NULL;
    size_t bc_length=0;
    bool bc_critical=false;
    bool has_bc=false;
    if(!hx509_extension_get_ex(&certificate->data.certificate.extensions,hx509_oid_basic_constraints,
            sizeof(hx509_oid_basic_constraints),&bc_value,&bc_length,&bc_critical,&has_bc))
    {
        return false;
    }
    if(has_bc && !hx509_certificate_basic_constraints_get(cert_der,cert_length,&is_ca,&path_length))
    {
        return false;
    }
    if((idp->only_contains_user_certs && is_ca) || (idp->only_contains_ca_certs && !is_ca))
    {
        return false;
    }
    if(idp->has_distribution_point)
    {
        static const uint8_t oid_crl_distribution_points[]={0x55,0x1D,0x1F};
        const uint8_t *dp_value=NULL;
        size_t dp_length=0;
        bool dp_critical=false;
        bool has_dp=false;
        if(!hx509_extension_get_ex(&certificate->data.certificate.extensions,oid_crl_distribution_points,
                sizeof(oid_crl_distribution_points),&dp_value,&dp_length,&dp_critical,&has_dp)
                || !has_dp)
        {
            return false;
        }
        hx509_idp_cert_dp_context_t context={idp,false,false};
        if(!hasn1_x509_crl_distribution_points_parse(dp_value,dp_length,hx509_idp_cert_dp_callback,&context)
                || context.invalid || !context.matched)
        {
            return false;
        }
    }
    return true;
}

static bool hx509_crl_validate_certificate(const uint8_t *cert_der,size_t cert_length,
        const hasn1_x509_crl_t *crl,
        const uint8_t *issuer_spki,size_t issuer_spki_length,int64_t unix_time,
        const uint8_t **serial,size_t *serial_length)
{
    if((cert_der==NULL) || (crl==NULL) || (issuer_spki==NULL)
            || (serial==NULL) || (serial_length==NULL))
    {
        return false;
    }
    if(!hx509_crl_time_valid(crl,unix_time))
    {
        return false;
    }
    hasn1_file_pem_object_t certificate;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&certificate,NULL,NULL)
            || (certificate.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    if(!hx509_crl_idp_matches_certificate(crl,&certificate,cert_der,cert_length))
    {
        return false;
    }
    if((crl->issuer.length!=certificate.data.certificate.issuer.length)
            || (memcmp(crl->issuer.data,certificate.data.certificate.issuer.data,crl->issuer.length)!=0))
    {
        return false;
    }
    if(!hx509_crl_verify_signature(crl,issuer_spki,issuer_spki_length))
    {
        return false;
    }
    hx509_cursor_t serial_cursor={certificate.data.certificate.serial_number.data,certificate.data.certificate.serial_number.length};
    hx509_tlv_t serial_tlv;
    if(!hx509_cursor_next(&serial_cursor,&serial_tlv) || (serial_cursor.length!=0)
            || !hx509_tlv_integer_bytes(&serial_tlv,serial,serial_length))
    {
        return false;
    }
    return true;
}

bool hx509_certificate_check_crl_at(const uint8_t *cert_der,size_t cert_length,const uint8_t *crl_der,size_t crl_length,const uint8_t *issuer_spki,size_t issuer_spki_length,int64_t unix_time,bool *revoked)
{
    if((cert_der==NULL) || (crl_der==NULL) || (issuer_spki==NULL) || (revoked==NULL))
    {
        return false;
    }
    hasn1_x509_crl_t crl;
    if(!hasn1_x509_crl_parse(crl_der,crl_length,&crl))
    {
        return false;
    }
    if(crl.is_delta || crl.has_delta_crl_indicator)
    {
        return false;
    }
    const uint8_t *serial=NULL;
    size_t serial_length=0;
    if(!hx509_crl_validate_certificate(cert_der,cert_length,&crl,
            issuer_spki,issuer_spki_length,unix_time,&serial,&serial_length))
    {
        return false;
    }
    hasn1_x509_crl_entry_status_t status=HASN1_X509_CRL_ENTRY_NOT_LISTED;
    if(!hasn1_x509_crl_entry_status(crl_der,crl_length,serial,serial_length,&status))
    {
        return false;
    }
    if(crl.has_issuing_distribution_point && crl.issuing_distribution_point.only_some_reasons
            && (status!=HASN1_X509_CRL_ENTRY_REVOKED))
    {
        return false;
    }
    *revoked=(status==HASN1_X509_CRL_ENTRY_REVOKED);
    return true;
}

bool hx509_certificate_check_crl(const uint8_t *cert_der,size_t cert_length,const uint8_t *crl_der,size_t crl_length,const uint8_t *issuer_spki,size_t issuer_spki_length,bool *revoked)
{
    return hx509_certificate_check_crl_at(cert_der,cert_length,crl_der,crl_length,issuer_spki,issuer_spki_length,hx509_time_now(),revoked);
}

static bool hx509_oid_is_known_critical(const uint8_t *oid,size_t oid_length)
{
    static const uint8_t known[][8] =
    {
        {0x55,0x1D,0x13},
        {0x55,0x1D,0x0F},
        {0x55,0x1D,0x25},
        {0x55,0x1D,0x11},
        {0x55,0x1D,0x1E},
        {0x55,0x1D,0x0E},
        {0x55,0x1D,0x23},
        {0x55,0x1D,0x20},
        {0x55,0x1D,0x21},
        {0x55,0x1D,0x24},
        {0x55,0x1D,0x36},
        {0x55,0x1D,0x1F},
        {0x55,0x1D,0x2E},
        {0x2B,0x06,0x01,0x05,0x05,0x07,0x01,0x01},
        {0x2B,0x06,0x01,0x05,0x05,0x07,0x01,0x0B},
        {0x2B,0x06,0x01,0x05,0x05,0x07,0x01,0x07},
        {0x2B,0x06,0x01,0x05,0x05,0x07,0x01,0x08}
    };
    static const size_t known_lengths[] = {3,3,3,3,3,3,3,3,3,3,3,3,3,8,8,8,8};
    for(size_t i=0; i<sizeof(known_lengths)/sizeof(known_lengths[0]); i++)
    {
        if((oid_length==known_lengths[i]) && (memcmp(oid,known[i],oid_length)==0))
        {
            return true;
        }
    }
    return false;
}

static bool hx509_extensions_check_critical(const uint8_t *cert_der,size_t cert_length)
{
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    if((object.data.certificate.extensions.data==NULL) || (object.data.certificate.extensions.length==0))
    {
        return true;
    }
    return hx509_extensions_parse_strict(&object.data.certificate.extensions,NULL,0,NULL,NULL,NULL,NULL,true,NULL,NULL);
}

static const uint8_t hx509_oid_crl_distribution_points[] = {0x55,0x1D,0x1F};
static const uint8_t hx509_oid_authority_info_access[] = {0x2B,0x06,0x01,0x05,0x05,0x07,0x01,0x01};
static const uint8_t hx509_oid_ad_ocsp[] = {0x2B,0x06,0x01,0x05,0x05,0x07,0x30,0x01};

typedef struct
{
    hx509_uri_callback_t callback;
    void *usr;
} hx509_uri_context_t;

static bool hx509_crl_dp_uri_callback(void *usr,uint8_t type,const uint8_t *value,size_t value_length)
{
    hx509_uri_context_t *context=(hx509_uri_context_t *)usr;
    if(type!=6)
    {
        return true;
    }
    return context->callback(context->usr,value,value_length);
}

bool hx509_certificate_crl_distribution_points_get(const uint8_t *cert_der,size_t cert_length,hx509_uri_callback_t callback,void *usr)
{
    if((cert_der==NULL) || (callback==NULL))
    {
        return false;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    const uint8_t *value=NULL;
    size_t value_length=0;
    bool critical=false;
    if(!hx509_extension_get(&object.data.certificate.extensions,hx509_oid_crl_distribution_points,sizeof(hx509_oid_crl_distribution_points),&value,&value_length,&critical))
    {
        return false;
    }
    hx509_uri_context_t context={callback,usr};
    return hasn1_x509_crl_distribution_points_parse(value,value_length,hx509_crl_dp_uri_callback,&context);
}

typedef struct
{
    hx509_uri_callback_t callback;
    void *usr;
} hx509_aia_uri_context_t;

static bool hx509_aia_ocsp_callback(void *usr,const uint8_t *method_oid,size_t method_oid_length,uint8_t type,const uint8_t *value,size_t value_length)
{
    hx509_aia_uri_context_t *context=(hx509_aia_uri_context_t *)usr;
    if((method_oid_length!=sizeof(hx509_oid_ad_ocsp)) || (memcmp(method_oid,hx509_oid_ad_ocsp,sizeof(hx509_oid_ad_ocsp))!=0))
    {
        return true;
    }
    if(type!=6)
    {
        return true;
    }
    return context->callback(context->usr,value,value_length);
}

bool hx509_certificate_ocsp_responder_uris_get(const uint8_t *cert_der,size_t cert_length,hx509_uri_callback_t callback,void *usr)
{
    if((cert_der==NULL) || (callback==NULL))
    {
        return false;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    const uint8_t *value=NULL;
    size_t value_length=0;
    bool critical=false;
    if(!hx509_extension_get(&object.data.certificate.extensions,hx509_oid_authority_info_access,sizeof(hx509_oid_authority_info_access),&value,&value_length,&critical))
    {
        return false;
    }
    hx509_aia_uri_context_t context={callback,usr};
    return hasn1_x509_authority_info_access_parse(value,value_length,hx509_aia_ocsp_callback,&context);
}

bool hx509_certificate_check_crl_delta_at(const uint8_t *cert_der,size_t cert_length,const uint8_t *base_crl_der,size_t base_crl_length,const uint8_t *delta_crl_der,size_t delta_crl_length,const uint8_t *issuer_spki,size_t issuer_spki_length,int64_t unix_time,bool *revoked)
{
    if((cert_der==NULL) || (base_crl_der==NULL) || (delta_crl_der==NULL) || (issuer_spki==NULL) || (revoked==NULL))
    {
        return false;
    }
    hasn1_x509_crl_t base_crl;
    hasn1_x509_crl_t delta_crl;
    if(!hasn1_x509_crl_parse(base_crl_der,base_crl_length,&base_crl)
            || !hasn1_x509_crl_parse(delta_crl_der,delta_crl_length,&delta_crl))
    {
        return false;
    }
    if(base_crl.is_delta || base_crl.has_delta_crl_indicator)
    {
        return false;
    }
    if(!delta_crl.is_delta || !delta_crl.has_delta_crl_indicator)
    {
        return false;
    }
    if(!base_crl.has_crl_number || (delta_crl.base_crl_number!=base_crl.crl_number))
    {
        return false;
    }
    const uint8_t *serial=NULL;
    size_t serial_length=0;
    if(!hx509_crl_validate_certificate(cert_der,cert_length,&delta_crl,
            issuer_spki,issuer_spki_length,unix_time,&serial,&serial_length))
    {
        return false;
    }
    const uint8_t *base_serial=NULL;
    size_t base_serial_length=0;
    if(!hx509_crl_validate_certificate(cert_der,cert_length,&base_crl,
            issuer_spki,issuer_spki_length,unix_time,&base_serial,&base_serial_length))
    {
        return false;
    }
    if((serial_length!=base_serial_length)
            || (memcmp(serial,base_serial,serial_length)!=0))
    {
        return false;
    }
    hasn1_x509_crl_entry_status_t delta_status=HASN1_X509_CRL_ENTRY_NOT_LISTED;
    hasn1_x509_crl_entry_status_t base_status=HASN1_X509_CRL_ENTRY_NOT_LISTED;
    if(!hasn1_x509_crl_entry_status(delta_crl_der,delta_crl_length,serial,serial_length,&delta_status)
            || !hasn1_x509_crl_entry_status(base_crl_der,base_crl_length,serial,serial_length,&base_status))
    {
        return false;
    }
    if(delta_status==HASN1_X509_CRL_ENTRY_REVOKED)
    {
        *revoked=true;
    }
    else if(delta_status==HASN1_X509_CRL_ENTRY_REMOVED)
    {
        *revoked=false;
    }
    else
    {
        *revoked=(base_status==HASN1_X509_CRL_ENTRY_REVOKED);
    }
    if(((delta_crl.has_issuing_distribution_point && delta_crl.issuing_distribution_point.only_some_reasons)
            || (base_crl.has_issuing_distribution_point && base_crl.issuing_distribution_point.only_some_reasons))
            && !*revoked)
    {
        return false;
    }
    return true;
}

bool hx509_certificate_check_crl_delta(const uint8_t *cert_der,size_t cert_length,const uint8_t *base_crl_der,size_t base_crl_length,const uint8_t *delta_crl_der,size_t delta_crl_length,const uint8_t *issuer_spki,size_t issuer_spki_length,bool *revoked)
{
    return hx509_certificate_check_crl_delta_at(cert_der,cert_length,base_crl_der,base_crl_length,delta_crl_der,delta_crl_length,issuer_spki,issuer_spki_length,hx509_time_now(),revoked);
}

static const uint8_t hx509_oid_certificate_policies_local[] = {0x55,0x1D,0x20};

bool hx509_certificate_policy_qualifiers_get(const uint8_t *cert_der,size_t cert_length,hx509_policy_qualifier_callback_t callback,void *usr)
{
    if((cert_der==NULL) || (callback==NULL))
    {
        return false;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    const uint8_t *value=NULL;
    size_t value_length=0;
    bool critical=false;
    if(!hx509_extension_get(&object.data.certificate.extensions,hx509_oid_certificate_policies_local,sizeof(hx509_oid_certificate_policies_local),&value,&value_length,&critical))
    {
        return false;
    }
    return hasn1_x509_certificate_policies_parse_ex(value,value_length,(hasn1_x509_policy_qualifier_callback_t)callback,usr);
}

static const uint8_t hx509_oid_ip_addr_blocks[] = {0x2B,0x06,0x01,0x05,0x05,0x07,0x01,0x07};
static const uint8_t hx509_oid_autonomous_sys_ids[] = {0x2B,0x06,0x01,0x05,0x05,0x07,0x01,0x08};

static bool hx509_certificate_rfc3779_extension_get(const uint8_t *cert_der,size_t cert_length,const uint8_t *oid,size_t oid_length,const uint8_t **value,size_t *value_length,hx509_rfc3779_status_t *status)
{
    if(status!=NULL)
    {
        *status=HX509_RFC3779_STATUS_ERROR;
    }
    if((cert_der==NULL) || (cert_length==0) || (value==NULL) || (value_length==NULL))
    {
        if(status!=NULL)
        {
            *status=HX509_RFC3779_STATUS_INVALID_ARGUMENT;
        }
        return false;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    const uint8_t *found_value=NULL;
    size_t found_value_length=0;
    bool critical=false;
    bool found=false;
    if(!hx509_extension_get_ex(&object.data.certificate.extensions,oid,oid_length,&found_value,&found_value_length,&critical,&found))
    {
        return false;
    }
    if(!found)
    {
        if(status!=NULL)
        {
            *status=HX509_RFC3779_STATUS_EXTENSION_NOT_FOUND;
        }
        return false;
    }
    *value=found_value;
    *value_length=found_value_length;
    if(status!=NULL)
    {
        *status=HX509_RFC3779_STATUS_OK;
    }
    return true;
}

bool hx509_certificate_ip_addr_blocks_get(const uint8_t *cert_der,size_t cert_length,hx509_ip_addr_blocks_t **blocks,hx509_rfc3779_status_t *status)
{
    if(blocks!=NULL)
    {
        *blocks=NULL;
    }
    if((blocks==NULL) || (cert_der==NULL) || (cert_length==0))
    {
        if(status!=NULL)
        {
            *status=HX509_RFC3779_STATUS_INVALID_ARGUMENT;
        }
        return false;
    }
    const uint8_t *value=NULL;
    size_t value_length=0;
    if(!hx509_certificate_rfc3779_extension_get(cert_der,cert_length,hx509_oid_ip_addr_blocks,sizeof(hx509_oid_ip_addr_blocks),&value,&value_length,status))
    {
        return false;
    }
    return hx509_ip_addr_blocks_parse(value,value_length,blocks,status);
}

bool hx509_certificate_as_identifiers_get(const uint8_t *cert_der,size_t cert_length,hx509_as_identifiers_t **identifiers,hx509_rfc3779_status_t *status)
{
    if(identifiers!=NULL)
    {
        *identifiers=NULL;
    }
    if((identifiers==NULL) || (cert_der==NULL) || (cert_length==0))
    {
        if(status!=NULL)
        {
            *status=HX509_RFC3779_STATUS_INVALID_ARGUMENT;
        }
        return false;
    }
    const uint8_t *value=NULL;
    size_t value_length=0;
    if(!hx509_certificate_rfc3779_extension_get(cert_der,cert_length,hx509_oid_autonomous_sys_ids,sizeof(hx509_oid_autonomous_sys_ids),&value,&value_length,status))
    {
        return false;
    }
    return hx509_as_identifiers_parse(value,value_length,identifiers,status);
}
