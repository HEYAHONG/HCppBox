/***************************************************************
 * Name:      hpkcs7_core.c
 * Purpose:   实现hpkcs7核心结构及严格DER/BER/PEM编解码
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hpkcs7_internal.h"
#include "../hbase64.h"

#define HPKCS7_TAG_UNIVERSAL_MASK       0xC0u
#define HPKCS7_TAG_CONSTRUCTED_BIT      0x20u

static const uint8_t hpkcs7_oid_data[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x01};
static const uint8_t hpkcs7_oid_signed_data[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x02};
static const uint8_t hpkcs7_oid_enveloped_data[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x03};
static const uint8_t hpkcs7_oid_signed_and_enveloped[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x04};
static const uint8_t hpkcs7_oid_digested_data[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x05};
static const uint8_t hpkcs7_oid_encrypted_data[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x06};
static const uint8_t hpkcs7_oid_authenticated_data[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x01,0x02};
static const uint8_t hpkcs7_oid_compressed_data[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x01,0x09};
static const uint8_t hpkcs7_oid_auth_enveloped_data[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x01,0x17};

void hpkcs7_limits_init(hpkcs7_limits_t *limits)
{
    if(limits==NULL)
    {
        return;
    }
    memset(limits,0,sizeof(*limits));
    limits->max_input_length=HPKCS7_MAX_INPUT_LENGTH;
    limits->max_depth=HPKCS7_MAX_DEPTH;
    limits->max_elements=HPKCS7_MAX_ELEMENTS;
    limits->max_content_length=HPKCS7_MAX_CONTENT_LENGTH;
    limits->max_oid_length=HPKCS7_MAX_OID_LENGTH;
    limits->max_algorithm_parameters_length=HPKCS7_MAX_ALGORITHM_PARAMETERS_LENGTH;
    limits->max_attributes=HPKCS7_MAX_ATTRIBUTES;
    limits->max_attribute_values=HPKCS7_MAX_ATTRIBUTE_VALUES;
    limits->max_certificates=HPKCS7_MAX_CERTIFICATES;
    limits->max_crls=HPKCS7_MAX_CRLS;
    limits->max_signers=HPKCS7_MAX_SIGNERS;
    limits->max_signature_length=HPKCS7_MAX_SIGNATURE_LENGTH;
    limits->max_recipients=HPKCS7_MAX_RECIPIENTS;
    limits->max_encrypted_key_length=HPKCS7_MAX_ENCRYPTED_KEY_LENGTH;
    limits->max_kdf_iterations=HPKCS7_MAX_KDF_ITERATIONS;
    limits->max_salt_length=HPKCS7_MAX_SALT_LENGTH;
    limits->max_iv_length=HPKCS7_MAX_IV_LENGTH;
    limits->max_password_length=HPKCS7_MAX_PASSWORD_LENGTH;
}

const char *hpkcs7_status_string(hpkcs7_status_t status)
{
    switch(status)
    {
    case HPKCS7_OK:
        return "ok";
    case HPKCS7_ERROR_INVALID_ARGUMENT:
        return "invalid argument";
    case HPKCS7_ERROR_TRUNCATED:
        return "truncated data";
    case HPKCS7_ERROR_MALFORMED:
        return "malformed data";
    case HPKCS7_ERROR_NONCANONICAL:
        return "non-canonical encoding";
    case HPKCS7_ERROR_TRAILING_DATA:
        return "trailing data";
    case HPKCS7_ERROR_UNSUPPORTED:
        return "unsupported";
    case HPKCS7_ERROR_TOO_LARGE:
        return "length limit exceeded";
    case HPKCS7_ERROR_TOO_MANY_ELEMENTS:
        return "element count limit exceeded";
    case HPKCS7_ERROR_DEPTH_EXCEEDED:
        return "depth limit exceeded";
    case HPKCS7_ERROR_DUPLICATE:
        return "duplicate field";
    case HPKCS7_ERROR_MISSING:
        return "missing field";
    case HPKCS7_ERROR_INVALID_INTEGER:
        return "invalid integer";
    case HPKCS7_ERROR_INVALID_OID:
        return "invalid object identifier";
    case HPKCS7_ERROR_INVALID_PARAMETERS:
        return "invalid algorithm parameters";
    case HPKCS7_ERROR_BUFFER_TOO_SMALL:
        return "buffer too small";
    case HPKCS7_ERROR_ALLOCATION:
        return "allocation failed";
    case HPKCS7_ERROR_PEM:
        return "invalid PEM";
    case HPKCS7_ERROR_UNKNOWN_OID:
        return "unknown content type OID";
    case HPKCS7_ERROR_UNEXPECTED_TAG:
        return "unexpected tag";
    case HPKCS7_ERROR_INVALID_SIGNATURE:
        return "invalid signature";
    case HPKCS7_ERROR_INVALID_ATTRIBUTE:
        return "invalid attribute";
    case HPKCS7_ERROR_CERTIFICATE_NOT_FOUND:
        return "certificate not found";
    case HPKCS7_ERROR_INVALID_CERTIFICATE:
        return "invalid certificate";
    case HPKCS7_ERROR_WEAK_ALGORITHM:
        return "weak algorithm";
    case HPKCS7_ERROR_UNSUPPORTED_ALGORITHM:
        return "unsupported algorithm";
    case HPKCS7_ERROR_SIGNING_FAILED:
        return "signing failed";
    case HPKCS7_ERROR_DECRYPTION_FAILED:
        return "decryption failed";
    case HPKCS7_ERROR_RECIPIENT_NOT_FOUND:
        return "recipient not found";
    case HPKCS7_ERROR_KEY_OPERATION_FAILED:
        return "key operation failed";
    case HPKCS7_ERROR_POLICY_DENIED:
        return "policy denied";
    case HPKCS7_ERROR_KEY_AGREEMENT_FAILED:
        return "key agreement failed";
    default:
        return "unknown status";
    }
}

void hpkcs7_state_init(hpkcs7_parse_state_t *state,const hpkcs7_limits_t *limits)
{
    if(state==NULL)
    {
        return;
    }
    memset(state,0,sizeof(*state));
    if(limits!=NULL)
    {
        state->limits=*limits;
    }
    else
    {
        hpkcs7_limits_init(&state->limits);
    }
}

static hpkcs7_limits_t hpkcs7_effective_limits(const hpkcs7_limits_t *limits)
{
    hpkcs7_limits_t result;
    if(limits!=NULL)
    {
        return *limits;
    }
    hpkcs7_limits_init(&result);
    return result;
}

hpkcs7_status_t hpkcs7_check_input_length(const hpkcs7_limits_t *limits,size_t length)
{
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    return HPKCS7_OK;
}

bool hpkcs7_size_add(size_t a,size_t b,size_t *result)
{
    if(result==NULL)
    {
        return false;
    }
    if(a > SIZE_MAX-b)
    {
        return false;
    }
    *result=a+b;
    return true;
}

bool hpkcs7_size_mul(size_t a,size_t b,size_t *result)
{
    if(result==NULL)
    {
        return false;
    }
    if((a!=0) && (b > SIZE_MAX/a))
    {
        return false;
    }
    *result=a*b;
    return true;
}

int hpkcs7_der_compare(const uint8_t *left,size_t left_length,const uint8_t *right,size_t right_length)
{
    size_t common=(left_length<right_length)?left_length:right_length;
    if(common>0)
    {
        int cmp=memcmp(left,right,common);
        if(cmp!=0)
        {
            return cmp;
        }
    }
    if(left_length<right_length)
    {
        return -1;
    }
    if(left_length>right_length)
    {
        return 1;
    }
    return 0;
}

static hpkcs7_status_t hpkcs7_state_count_element(hpkcs7_parse_state_t *state)
{
    if(state==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(state->elements >= state->limits.max_elements)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    state->elements++;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_parse_tag(const uint8_t *data,size_t length,hasn1_ber_type_t *type,size_t *type_length)
{
    if((data==NULL) || (type==NULL) || (type_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(length==0)
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    memset(type,0,sizeof(*type));
    type->type=data[0];
    if((data[0] & 0x1Fu)!=0x1Fu)
    {
        *type_length=1;
        return HPKCS7_OK;
    }
    if(length<2)
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    if(data[1]==0x80)
    {
        return HPKCS7_ERROR_NONCANONICAL;
    }
    size_t tag_bytes=0;
    uint64_t tag_value=0;
    size_t position=1;
    for(;;)
    {
        if(position>=length)
        {
            return HPKCS7_ERROR_TRUNCATED;
        }
        if(tag_bytes >= sizeof(type->tag))
        {
            return HPKCS7_ERROR_MALFORMED;
        }
        uint8_t current=data[position];
        if(tag_value > (UINT64_MAX >> 7))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        tag_value=(tag_value<<7)|(uint64_t)(current & 0x7Fu);
        type->tag[tag_bytes]=current;
        tag_bytes++;
        position++;
        if((current & 0x80u)==0)
        {
            break;
        }
    }
    if(tag_value < 31)
    {
        return HPKCS7_ERROR_NONCANONICAL;
    }
    *type_length=position;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_parse_der_length(const uint8_t *data,size_t length,size_t *field_length,size_t *value_length)
{
    if((data==NULL) || (field_length==NULL) || (value_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(length==0)
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    uint8_t first=data[0];
    if(first < 0x80u)
    {
        *field_length=1;
        *value_length=(size_t)first;
        return HPKCS7_OK;
    }
    if(first == 0x80u)
    {
        return HPKCS7_ERROR_NONCANONICAL;
    }
    size_t count=(size_t)(first & 0x7Fu);
    if(count > sizeof(size_t))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    if(length < (1+count))
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    if(data[1]==0x00u)
    {
        return HPKCS7_ERROR_NONCANONICAL;
    }
    size_t result=0;
    for(size_t i=0; i<count; i++)
    {
        result=(result<<8)|(size_t)data[1+i];
    }
    if((count==1) && (result < 0x80u))
    {
        return HPKCS7_ERROR_NONCANONICAL;
    }
    *field_length=1+count;
    *value_length=result;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_parse_ber_length(const uint8_t *data,size_t length,size_t *field_length,size_t *value_length,bool *indefinite)
{
    if((data==NULL) || (field_length==NULL) || (value_length==NULL) || (indefinite==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *indefinite=false;
    *value_length=0;
    if(length==0)
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    uint8_t first=data[0];
    if(first < 0x80u)
    {
        *field_length=1;
        *value_length=(size_t)first;
        return HPKCS7_OK;
    }
    if(first == 0x80u)
    {
        *field_length=1;
        *indefinite=true;
        return HPKCS7_OK;
    }
    size_t count=(size_t)(first & 0x7Fu);
    if(count > sizeof(size_t))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    if(length < (1+count))
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    size_t result=0;
    for(size_t i=0; i<count; i++)
    {
        result=(result<<8)|(size_t)data[1+i];
    }
    *field_length=1+count;
    *value_length=result;
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_oid_validate_content(const uint8_t *data,size_t length,const hpkcs7_limits_t *limits)
{
    if((data==NULL) || (length==0))
    {
        return HPKCS7_ERROR_INVALID_OID;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(length > effective.max_oid_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    size_t position=0;
    while(position < length)
    {
        if(data[position]==0x80u)
        {
            return HPKCS7_ERROR_INVALID_OID;
        }
        for(;;)
        {
            if(position >= length)
            {
                return HPKCS7_ERROR_INVALID_OID;
            }
            uint8_t current=data[position];
            position++;
            if((current & 0x80u)==0)
            {
                break;
            }
        }
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_check_universal(const hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,bool strict_der)
{
    if((state==NULL) || (tlv==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(hasn1_ber_type_class_get(&tlv->type)!=HASN1_BER_TYPE_CLASS_UNIVERSAL)
    {
        return HPKCS7_OK;
    }
    uint64_t tag=hasn1_ber_type_tag_get(&tlv->type);
    if(tag==0)
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    if((tag==HASN1_BER_TYPE_TAG_SEQUENCE) || (tag==HASN1_BER_TYPE_TAG_SET)
            || (tag==HASN1_BER_TYPE_TAG_EXTERNAL) || (tag==HASN1_BER_TYPE_TAG_EMBEDDED_PDV)
            || (tag==HASN1_BER_TYPE_TAG_CHARACTER_STRING))
    {
        if(!tlv->constructed)
        {
            return HPKCS7_ERROR_MALFORMED;
        }
        return HPKCS7_OK;
    }
    if((tag==HASN1_BER_TYPE_TAG_BOOLEAN) || (tag==HASN1_BER_TYPE_TAG_INTEGER)
            || (tag==HASN1_BER_TYPE_TAG_ENUMERATED) || (tag==HASN1_BER_TYPE_TAG_NULL)
            || (tag==HASN1_BER_TYPE_TAG_IDENTIFIER) || (tag==HASN1_BER_TYPE_TAG_RELATIVE_OID))
    {
        if(tlv->constructed)
        {
            return HPKCS7_ERROR_MALFORMED;
        }
    }
    else if(strict_der)
    {
        if((tag==HASN1_BER_TYPE_TAG_BITSTRING) || (tag==HASN1_BER_TYPE_TAG_OCTETSTRING)
                || (tag==HASN1_BER_TYPE_TAG_UTF8STRING) || (tag==HASN1_BER_TYPE_TAG_NUMERICSTRING)
                || (tag==HASN1_BER_TYPE_TAG_PRINTABLESTRING) || (tag==HASN1_BER_TYPE_TAG_TELETEXSTRING)
                || (tag==HASN1_BER_TYPE_TAG_VIDEOTEXSTRING) || (tag==HASN1_BER_TYPE_TAG_IA5STRING)
                || (tag==HASN1_BER_TYPE_TAG_UTC) || (tag==HASN1_BER_TYPE_TAG_GENERALIZEDTIME)
                || (tag==HASN1_BER_TYPE_TAG_GRAPHICSTRING) || (tag==HASN1_BER_TYPE_TAG_VISIBLESSTRING)
                || (tag==HASN1_BER_TYPE_TAG_GENERALSTRING) || (tag==HASN1_BER_TYPE_TAG_UNIVERSALSTRING)
                || (tag==HASN1_BER_TYPE_TAG_BMPSTRING))
        {
            if(tlv->constructed)
            {
                return HPKCS7_ERROR_NONCANONICAL;
            }
        }
    }

    switch(tag)
    {
    case HASN1_BER_TYPE_TAG_BOOLEAN:
    {
        if(tlv->value_length!=1)
        {
            return HPKCS7_ERROR_MALFORMED;
        }
        if(strict_der && (tlv->value[0]!=0x00u) && (tlv->value[0]!=0xFFu))
        {
            return HPKCS7_ERROR_NONCANONICAL;
        }
    }
    break;
    case HASN1_BER_TYPE_TAG_INTEGER:
    case HASN1_BER_TYPE_TAG_ENUMERATED:
    {
        if(tlv->value_length==0)
        {
            return HPKCS7_ERROR_MALFORMED;
        }
        if(tlv->value_length>1)
        {
            if(((tlv->value[0]==0x00u) && ((tlv->value[1]&0x80u)==0))
                    || ((tlv->value[0]==0xFFu) && ((tlv->value[1]&0x80u)!=0)))
            {
                return HPKCS7_ERROR_NONCANONICAL;
            }
        }
    }
    break;
    case HASN1_BER_TYPE_TAG_BITSTRING:
    {
        if(strict_der && tlv->constructed)
        {
            return HPKCS7_ERROR_NONCANONICAL;
        }
        if(!tlv->constructed)
        {
            if(tlv->value_length==0)
            {
                return HPKCS7_ERROR_MALFORMED;
            }
            uint8_t unused=tlv->value[0];
            if(unused>7)
            {
                return HPKCS7_ERROR_MALFORMED;
            }
            if((tlv->value_length==1) && (unused!=0))
            {
                return HPKCS7_ERROR_MALFORMED;
            }
            if(unused>0)
            {
                uint8_t mask=(uint8_t)((1u<<unused)-1u);
                if((tlv->value[tlv->value_length-1]&mask)!=0)
                {
                    return HPKCS7_ERROR_MALFORMED;
                }
            }
        }
    }
    break;
    case HASN1_BER_TYPE_TAG_NULL:
    {
        if(tlv->value_length!=0)
        {
            return HPKCS7_ERROR_MALFORMED;
        }
    }
    break;
    case HASN1_BER_TYPE_TAG_IDENTIFIER:
    case HASN1_BER_TYPE_TAG_RELATIVE_OID:
    {
        hpkcs7_status_t status=hpkcs7_oid_validate_content(tlv->value,tlv->value_length,&state->limits);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
    }
    break;
    default:
        break;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_read_der_shallow(hpkcs7_parse_state_t *state,const uint8_t *data,size_t length,size_t depth,hpkcs7_tlv_t *tlv,size_t *consumed)
{
    if((state==NULL) || (data==NULL) || (tlv==NULL) || (consumed==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(length==0)
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    if(depth > state->limits.max_depth)
    {
        return HPKCS7_ERROR_DEPTH_EXCEEDED;
    }
    hasn1_ber_type_t type;
    size_t type_length=0;
    hpkcs7_status_t status=hpkcs7_parse_tag(data,length,&type,&type_length);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(type_length >= length)
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    size_t length_field=0;
    size_t value_length=0;
    status=hpkcs7_parse_der_length(data+type_length,length-type_length,&length_field,&value_length);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    size_t header_length=0;
    if(!hpkcs7_size_add(type_length,length_field,&header_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    if(header_length > length)
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    if(value_length > length-header_length)
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    size_t total_length=0;
    if(!hpkcs7_size_add(header_length,value_length,&total_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    if(total_length > state->limits.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    status=hpkcs7_state_count_element(state);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    memset(tlv,0,sizeof(*tlv));
    tlv->type=type;
    tlv->raw=data;
    tlv->length=total_length;
    tlv->value=data+header_length;
    tlv->value_length=value_length;
    tlv->constructed=(hasn1_ber_type_p_c_get(&type)==HASN1_BER_TYPE_CONSTRUCTED);
    tlv->indefinite=false;
    status=hpkcs7_check_universal(state,tlv,true);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    *consumed=total_length;
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_validate_der_children(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,size_t depth)
{
    if((state==NULL) || (tlv==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!tlv->constructed)
    {
        return HPKCS7_OK;
    }
    bool check_set_order=hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SET,true);
    const uint8_t *position=tlv->value;
    size_t remaining=tlv->value_length;
    const uint8_t *previous=NULL;
    size_t previous_length=0;
    while(remaining>0)
    {
        hpkcs7_tlv_t child;
        size_t consumed=0;
        hpkcs7_status_t status=hpkcs7_read_der_shallow(state,position,remaining,depth+1,&child,&consumed);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        status=hpkcs7_validate_der_children(state,&child,depth+1);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        if(check_set_order && (previous!=NULL))
        {
            if(hpkcs7_der_compare(previous,previous_length,child.raw,child.length)>0)
            {
                return HPKCS7_ERROR_NONCANONICAL;
            }
        }
        previous=child.raw;
        previous_length=child.length;
        position+=consumed;
        remaining-=consumed;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_validate_der_prefix(hpkcs7_parse_state_t *state,const uint8_t *data,size_t length,size_t depth,hpkcs7_tlv_t *tlv,size_t *consumed)
{
    hpkcs7_status_t status=hpkcs7_read_der_shallow(state,data,length,depth,tlv,consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    status=hpkcs7_validate_der_children(state,tlv,depth);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_validate_ber_one(hpkcs7_parse_state_t *state,const uint8_t *data,size_t length,size_t depth,hpkcs7_tlv_t *tlv,size_t *consumed)
{
    if((state==NULL) || (data==NULL) || (tlv==NULL) || (consumed==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(length==0)
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    if(depth > state->limits.max_depth)
    {
        return HPKCS7_ERROR_DEPTH_EXCEEDED;
    }
    hasn1_ber_type_t type;
    size_t type_length=0;
    hpkcs7_status_t status=hpkcs7_parse_tag(data,length,&type,&type_length);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(type_length >= length)
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    size_t length_field=0;
    size_t value_length=0;
    bool indefinite=false;
    status=hpkcs7_parse_ber_length(data+type_length,length-type_length,&length_field,&value_length,&indefinite);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    bool constructed=(hasn1_ber_type_p_c_get(&type)==HASN1_BER_TYPE_CONSTRUCTED);
    if(indefinite && !constructed)
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    size_t header_length=0;
    if(!hpkcs7_size_add(type_length,length_field,&header_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    if(header_length > length)
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    if(!indefinite)
    {
        if(value_length > length-header_length)
        {
            return HPKCS7_ERROR_TRUNCATED;
        }
    }
    size_t total_length=0;
    if(!indefinite)
    {
        if(!hpkcs7_size_add(header_length,value_length,&total_length))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        if(total_length > state->limits.max_input_length)
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
    }
    status=hpkcs7_state_count_element(state);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    memset(tlv,0,sizeof(*tlv));
    tlv->type=type;
    tlv->raw=data;
    tlv->constructed=constructed;
    tlv->indefinite=indefinite;
    if(indefinite)
    {
        size_t position=header_length;
        for(;;)
        {
            if((position > length) || ((length-position)<2))
            {
                return HPKCS7_ERROR_TRUNCATED;
            }
            if(data[position]==0x00u)
            {
                if(data[position+1]!=0x00u)
                {
                    return HPKCS7_ERROR_MALFORMED;
                }
                tlv->value=data+header_length;
                tlv->value_length=position-header_length;
                tlv->length=position+2;
                status=hpkcs7_check_universal(state,tlv,false);
                if(status!=HPKCS7_OK)
                {
                    return status;
                }
                *consumed=tlv->length;
                return HPKCS7_OK;
            }
            hpkcs7_tlv_t child;
            size_t child_consumed=0;
            status=hpkcs7_validate_ber_one(state,data+position,length-position,depth+1,&child,&child_consumed);
            if(status!=HPKCS7_OK)
            {
                return status;
            }
            if((child_consumed==0) || (child_consumed > (length-position)))
            {
                return HPKCS7_ERROR_MALFORMED;
            }
            position+=child_consumed;
        }
    }
    tlv->value=data+header_length;
    tlv->value_length=value_length;
    tlv->length=total_length;
    status=hpkcs7_check_universal(state,tlv,false);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(constructed)
    {
        size_t position=0;
        while(position<value_length)
        {
            hpkcs7_tlv_t child;
            size_t child_consumed=0;
            status=hpkcs7_validate_ber_one(state,tlv->value+position,value_length-position,depth+1,&child,&child_consumed);
            if(status!=HPKCS7_OK)
            {
                return status;
            }
            if((child_consumed==0) || (child_consumed > (value_length-position)))
            {
                return HPKCS7_ERROR_MALFORMED;
            }
            position+=child_consumed;
        }
    }
    *consumed=total_length;
    return HPKCS7_OK;
}

bool hpkcs7_tlv_is_universal(const hpkcs7_tlv_t *tlv,uint64_t tag,bool constructed)
{
    if(tlv==NULL)
    {
        return false;
    }
    return (hasn1_ber_type_class_get(&tlv->type)==HASN1_BER_TYPE_CLASS_UNIVERSAL)
           && (hasn1_ber_type_tag_get(&tlv->type)==tag)
           && ((hasn1_ber_type_p_c_get(&tlv->type)==HASN1_BER_TYPE_CONSTRUCTED)==constructed);
}

bool hpkcs7_tlv_is_context(const hpkcs7_tlv_t *tlv,uint64_t tag,bool constructed)
{
    if(tlv==NULL)
    {
        return false;
    }
    return (hasn1_ber_type_class_get(&tlv->type)==HASN1_BER_TYPE_CLASS_CONTEXT_SPECIFIC)
           && (hasn1_ber_type_tag_get(&tlv->type)==tag)
           && ((hasn1_ber_type_p_c_get(&tlv->type)==HASN1_BER_TYPE_CONSTRUCTED)==constructed);
}

hpkcs7_status_t hpkcs7_asn1_validate(const uint8_t *data,size_t length,hpkcs7_asn1_encoding_t encoding,const hpkcs7_limits_t *limits)
{
    if((data==NULL) || (length==0))
    {
        return (data==NULL)?HPKCS7_ERROR_INVALID_ARGUMENT:HPKCS7_ERROR_TRUNCATED;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t tlv;
    size_t consumed=0;
    hpkcs7_status_t status;
    if(encoding==HPKCS7_ASN1_DER)
    {
        status=hpkcs7_validate_der_prefix(&state,data,length,0,&tlv,&consumed);
    }
    else if(encoding==HPKCS7_ASN1_BER)
    {
        status=hpkcs7_validate_ber_one(&state,data,length,0,&tlv,&consumed);
    }
    else
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_der_validate(const uint8_t *data,size_t length,const hpkcs7_limits_t *limits)
{
    return hpkcs7_asn1_validate(data,length,HPKCS7_ASN1_DER,limits);
}

hpkcs7_status_t hpkcs7_ber_validate(const uint8_t *data,size_t length,const hpkcs7_limits_t *limits)
{
    return hpkcs7_asn1_validate(data,length,HPKCS7_ASN1_BER,limits);
}

hpkcs7_status_t hpkcs7_tlv_parse(const uint8_t *data,size_t length,hpkcs7_asn1_encoding_t encoding,const hpkcs7_limits_t *limits,hpkcs7_tlv_t *tlv,size_t *consumed)
{
    if((data==NULL) || (length==0) || (tlv==NULL) || (consumed==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    if(encoding==HPKCS7_ASN1_DER)
    {
        return hpkcs7_validate_der_prefix(&state,data,length,0,tlv,consumed);
    }
    if(encoding==HPKCS7_ASN1_BER)
    {
        return hpkcs7_validate_ber_one(&state,data,length,0,tlv,consumed);
    }
    return HPKCS7_ERROR_INVALID_ARGUMENT;
}

void hpkcs7_cursor_init(hpkcs7_cursor_t *cursor,hpkcs7_parse_state_t *state,const uint8_t *data,size_t length,size_t depth)
{
    if(cursor==NULL)
    {
        return;
    }
    memset(cursor,0,sizeof(*cursor));
    cursor->data=data;
    cursor->length=length;
    cursor->state=state;
    cursor->depth=depth;
}

bool hpkcs7_cursor_has_more(const hpkcs7_cursor_t *cursor)
{
    return (cursor!=NULL) && (cursor->offset < cursor->length);
}

hpkcs7_status_t hpkcs7_cursor_next(hpkcs7_cursor_t *cursor,hpkcs7_tlv_t *tlv)
{
    if((cursor==NULL) || (cursor->state==NULL) || (tlv==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(cursor->offset >= cursor->length)
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_read_der_shallow(cursor->state,cursor->data+cursor->offset,cursor->length-cursor->offset,cursor->depth,tlv,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    cursor->offset+=consumed;
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_read_sequence(hpkcs7_cursor_t *cursor,hpkcs7_tlv_t *tlv)
{
    if(!hpkcs7_cursor_has_more(cursor))
    {
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_status_t status=hpkcs7_cursor_next(cursor,tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(!hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_read_oid(hpkcs7_cursor_t *cursor,const hpkcs7_parse_state_t *state,hpkcs7_tlv_t *tlv)
{
    if(!hpkcs7_cursor_has_more(cursor))
    {
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_status_t status=hpkcs7_cursor_next(cursor,tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(!hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_IDENTIFIER,false))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    return hpkcs7_oid_validate_content(tlv->value,tlv->value_length,(state!=NULL)?&state->limits:NULL);
}

hpkcs7_status_t hpkcs7_read_integer_tlv(hpkcs7_cursor_t *cursor,hpkcs7_tlv_t *tlv)
{
    if(!hpkcs7_cursor_has_more(cursor))
    {
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_status_t status=hpkcs7_cursor_next(cursor,tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(!hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_INTEGER,false))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_integer_tlv_to_u32(const hpkcs7_tlv_t *tlv,uint32_t *value)
{
    if((tlv==NULL) || (value==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(tlv->value_length==0)
    {
        return HPKCS7_ERROR_INVALID_INTEGER;
    }
    if((tlv->value[0]&0x80u)!=0)
    {
        return HPKCS7_ERROR_INVALID_INTEGER;
    }
    size_t offset=0;
    if((tlv->value_length>1) && (tlv->value[0]==0x00u))
    {
        offset=1;
    }
    size_t effective=tlv->value_length-offset;
    if((effective==0) || (effective>4))
    {
        return HPKCS7_ERROR_INVALID_INTEGER;
    }
    uint32_t result=0;
    for(size_t i=offset; i<tlv->value_length; i++)
    {
        result=(result<<8)|(uint32_t)tlv->value[i];
    }
    *value=result;
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_validate_der_blob(const uint8_t *data,size_t length,const hpkcs7_limits_t *limits)
{
    if((data==NULL) || (length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    return hpkcs7_der_validate(data,length,limits);
}

size_t hpkcs7_der_header_size(size_t content_length)
{
    if(content_length < 0x80u)
    {
        return 2;
    }
    size_t bytes=0;
    size_t value=content_length;
    while(value>0)
    {
        value>>=8;
        bytes++;
    }
    return 2+bytes;
}

size_t hpkcs7_der_write_header(uint8_t tag,size_t content_length,uint8_t *output)
{
    if(output==NULL)
    {
        return 0;
    }
    output[0]=tag;
    if(content_length < 0x80u)
    {
        output[1]=(uint8_t)content_length;
        return 2;
    }
    size_t bytes=0;
    size_t value=content_length;
    while(value>0)
    {
        value>>=8;
        bytes++;
    }
    output[1]=(uint8_t)(0x80u|bytes);
    for(size_t i=0; i<bytes; i++)
    {
        output[2+i]=(uint8_t)(content_length >> (8*(bytes-1-i)));
    }
    return 2+bytes;
}

hpkcs7_status_t hpkcs7_der_encode_wrap(uint8_t tag,const uint8_t *content,size_t content_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((content==NULL) && (content_length!=0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    size_t header_length=hpkcs7_der_header_size(content_length);
    size_t total_length=0;
    if(!hpkcs7_size_add(header_length,content_length,&total_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    *output_length=total_length;
    if(output==NULL)
    {
        return HPKCS7_OK;
    }
    if(output_capacity < total_length)
    {
        return HPKCS7_ERROR_BUFFER_TOO_SMALL;
    }
    size_t written=hpkcs7_der_write_header(tag,content_length,output);
    if(written!=header_length)
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    if(content_length>0)
    {
        memcpy(output+written,content,content_length);
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_alloc_copy(const uint8_t *data,size_t length,uint8_t **output)
{
    if(output==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *output=NULL;
    if(length==0)
    {
        return HPKCS7_OK;
    }
    if(data==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    uint8_t *copy=(uint8_t *)hmalloc(length);
    if(copy==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memcpy(copy,data,length);
    *output=copy;
    return HPKCS7_OK;
}

void hpkcs7_free_buffer(uint8_t **data,size_t *length)
{
    if(data==NULL)
    {
        return;
    }
    if(*data!=NULL)
    {
        if(length!=NULL)
        {
            hsecure_zero(*data,*length);
        }
        hfree(*data);
        *data=NULL;
    }
    if(length!=NULL)
    {
        *length=0;
    }
}

/* OID */

void hpkcs7_oid_init(hpkcs7_oid_t *oid)
{
    if(oid==NULL)
    {
        return;
    }
    memset(oid,0,sizeof(*oid));
}

void hpkcs7_oid_free(hpkcs7_oid_t *oid)
{
    if(oid==NULL)
    {
        return;
    }
    hpkcs7_free_buffer(&oid->data,&oid->length);
}

hpkcs7_status_t hpkcs7_oid_copy(hpkcs7_oid_t *oid,const uint8_t *data,size_t length,const hpkcs7_limits_t *limits)
{
    if(oid==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_oid_free(oid);
    hpkcs7_status_t status=hpkcs7_oid_validate_content(data,length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    status=hpkcs7_alloc_copy(data,length,&oid->data);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    oid->length=length;
    return HPKCS7_OK;
}

bool hpkcs7_oid_equal(const hpkcs7_oid_t *oid,const uint8_t *data,size_t length)
{
    if((oid==NULL) || (data==NULL))
    {
        return false;
    }
    return (oid->length==length) && (memcmp(oid->data,data,length)==0);
}

hpkcs7_status_t hpkcs7_oid_decode(const uint8_t *der,size_t der_length,hpkcs7_oid_t *oid,const hpkcs7_limits_t *limits)
{
    if(oid==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(oid,0,sizeof(*oid));
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(der_length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t tlv;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,der,der_length,0,&tlv,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    if(!hpkcs7_tlv_is_universal(&tlv,HASN1_BER_TYPE_TAG_IDENTIFIER,false))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    return hpkcs7_oid_copy(oid,tlv.value,tlv.value_length,&effective);
}

hpkcs7_status_t hpkcs7_oid_encode(const hpkcs7_oid_t *oid,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((oid==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_status_t status=hpkcs7_oid_validate_content(oid->data,oid->length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    return hpkcs7_der_encode_wrap((uint8_t)(HASN1_BER_TYPE_CLASS_UNIVERSAL|HASN1_BER_TYPE_TAG_IDENTIFIER),oid->data,oid->length,output,output_capacity,output_length);
}

const uint8_t *hpkcs7_content_type_oid(hpkcs7_content_type_t type,size_t *length)
{
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    switch(type)
    {
    case HPKCS7_CONTENT_TYPE_DATA:
        oid=hpkcs7_oid_data;
        oid_length=sizeof(hpkcs7_oid_data);
        break;
    case HPKCS7_CONTENT_TYPE_SIGNED_DATA:
        oid=hpkcs7_oid_signed_data;
        oid_length=sizeof(hpkcs7_oid_signed_data);
        break;
    case HPKCS7_CONTENT_TYPE_ENVELOPED_DATA:
        oid=hpkcs7_oid_enveloped_data;
        oid_length=sizeof(hpkcs7_oid_enveloped_data);
        break;
    case HPKCS7_CONTENT_TYPE_SIGNED_AND_ENVELOPED:
        oid=hpkcs7_oid_signed_and_enveloped;
        oid_length=sizeof(hpkcs7_oid_signed_and_enveloped);
        break;
    case HPKCS7_CONTENT_TYPE_DIGESTED_DATA:
        oid=hpkcs7_oid_digested_data;
        oid_length=sizeof(hpkcs7_oid_digested_data);
        break;
    case HPKCS7_CONTENT_TYPE_ENCRYPTED_DATA:
        oid=hpkcs7_oid_encrypted_data;
        oid_length=sizeof(hpkcs7_oid_encrypted_data);
        break;
    case HPKCS7_CONTENT_TYPE_AUTHENTICATED_DATA:
        oid=hpkcs7_oid_authenticated_data;
        oid_length=sizeof(hpkcs7_oid_authenticated_data);
        break;
    case HPKCS7_CONTENT_TYPE_COMPRESSED_DATA:
        oid=hpkcs7_oid_compressed_data;
        oid_length=sizeof(hpkcs7_oid_compressed_data);
        break;
    case HPKCS7_CONTENT_TYPE_AUTH_ENVELOPED_DATA:
        oid=hpkcs7_oid_auth_enveloped_data;
        oid_length=sizeof(hpkcs7_oid_auth_enveloped_data);
        break;
    default:
        break;
    }
    if(length!=NULL)
    {
        *length=oid_length;
    }
    return oid;
}

hpkcs7_content_type_t hpkcs7_content_type_from_oid(const uint8_t *oid,size_t length)
{
    if((oid==NULL) || (length==0))
    {
        return HPKCS7_CONTENT_TYPE_UNKNOWN;
    }
    for(int i=HPKCS7_CONTENT_TYPE_DATA; i<=HPKCS7_CONTENT_TYPE_AUTH_ENVELOPED_DATA; i++)
    {
        size_t candidate_length=0;
        const uint8_t *candidate=hpkcs7_content_type_oid((hpkcs7_content_type_t)i,&candidate_length);
        if((candidate!=NULL) && (candidate_length==length) && (memcmp(candidate,oid,length)==0))
        {
            return (hpkcs7_content_type_t)i;
        }
    }
    return HPKCS7_CONTENT_TYPE_UNKNOWN;
}

/* PEM */

static bool hpkcs7_pem_is_space(uint8_t current)
{
    return (current==' ') || (current=='\t') || (current=='\r') || (current=='\n');
}

static bool hpkcs7_pem_label_valid(const char *label,size_t length)
{
    if((label==NULL) || (length==0) || (length>HPKCS7_PEM_MAX_LABEL_LENGTH))
    {
        return false;
    }
    for(size_t i=0; i<length; i++)
    {
        uint8_t current=(uint8_t)label[i];
        if((current<0x21u) || (current>0x7Eu) || (current=='-'))
        {
            return false;
        }
    }
    return true;
}

static hpkcs7_status_t hpkcs7_pem_next_line(const uint8_t *pem,size_t pem_length,size_t *position,const uint8_t **line,size_t *line_length)
{
    if((pem==NULL) || (position==NULL) || (line==NULL) || (line_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(*position >= pem_length)
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    size_t start=*position;
    size_t end=start;
    while((end<pem_length) && (pem[end]!='\n'))
    {
        end++;
    }
    size_t next=(end<pem_length)?(end+1):end;
    size_t body_end=end;
    if((body_end>start) && (pem[body_end-1]=='\r'))
    {
        body_end--;
    }
    if((body_end-start) > HPKCS7_PEM_MAX_LINE_LENGTH)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    *line=pem+start;
    *line_length=body_end-start;
    *position=next;
    return HPKCS7_OK;
}

static bool hpkcs7_pem_line_is_base64(const uint8_t *line,size_t line_length)
{
    if((line==NULL) || (line_length==0))
    {
        return false;
    }
    for(size_t i=0; i<line_length; i++)
    {
        uint8_t current=line[i];
        bool valid=((current>='A') && (current<='Z'))
                   || ((current>='a') && (current<='z'))
                   || ((current>='0') && (current<='9'))
                   || (current=='+') || (current=='/') || (current=='=');
        if(!valid)
        {
            return false;
        }
    }
    return true;
}

hpkcs7_status_t hpkcs7_pem_decode(const uint8_t *pem,size_t pem_length,const char *expected_label,uint8_t *der,size_t der_capacity,size_t *der_length,const hpkcs7_limits_t *limits)
{
    static const char begin_prefix[]="-----BEGIN ";
    static const char end_prefix[]="-----END ";
    static const char tail[]="-----";
    if(der_length==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *der_length=0;
    if((pem==NULL) || (pem_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(pem_length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    if(expected_label!=NULL)
    {
        size_t expected_length=strlen(expected_label);
        if(!hpkcs7_pem_label_valid(expected_label,expected_length))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
    }
    size_t position=0;
    if((pem_length>=3) && (pem[0]==0xEFu) && (pem[1]==0xBBu) && (pem[2]==0xBFu))
    {
        position=3;
    }
    while((position<pem_length) && hpkcs7_pem_is_space(pem[position]))
    {
        position++;
    }
    if(position>=pem_length)
    {
        return HPKCS7_ERROR_PEM;
    }
    const uint8_t *line=NULL;
    size_t line_length=0;
    hpkcs7_status_t status=hpkcs7_pem_next_line(pem,pem_length,&position,&line,&line_length);
    if(status!=HPKCS7_OK)
    {
        return (status==HPKCS7_ERROR_TOO_LARGE)?status:HPKCS7_ERROR_PEM;
    }
    size_t begin_prefix_length=sizeof(begin_prefix)-1;
    size_t tail_length=sizeof(tail)-1;
    if((line_length < (begin_prefix_length+tail_length+1))
            || (memcmp(line,begin_prefix,begin_prefix_length)!=0)
            || (memcmp(line+line_length-tail_length,tail,tail_length)!=0))
    {
        return HPKCS7_ERROR_PEM;
    }
    const char *label=(const char *)(line+begin_prefix_length);
    size_t label_length=line_length-begin_prefix_length-tail_length;
    if(!hpkcs7_pem_label_valid(label,label_length))
    {
        return HPKCS7_ERROR_PEM;
    }
    if(expected_label!=NULL)
    {
        size_t expected_length=strlen(expected_label);
        if((label_length!=expected_length) || (memcmp(label,expected_label,expected_length)!=0))
        {
            return HPKCS7_ERROR_PEM;
        }
    }
    size_t body_start=position;
    size_t body_end=0;
    bool found_end=false;
    size_t end_prefix_length=sizeof(end_prefix)-1;
    while(position<pem_length)
    {
        size_t line_start=position;
        status=hpkcs7_pem_next_line(pem,pem_length,&position,&line,&line_length);
        if(status!=HPKCS7_OK)
        {
            return (status==HPKCS7_ERROR_TOO_LARGE)?status:HPKCS7_ERROR_PEM;
        }
        if((line_length >= end_prefix_length)
                && (memcmp(line,end_prefix,end_prefix_length)==0))
        {
            if((line_length < (end_prefix_length+tail_length))
                    || (memcmp(line+line_length-tail_length,tail,tail_length)!=0))
            {
                return HPKCS7_ERROR_PEM;
            }
            size_t end_label_length=line_length-end_prefix_length-tail_length;
            if((end_label_length!=label_length)
                    || (memcmp(line+end_prefix_length,label,label_length)!=0))
            {
                return HPKCS7_ERROR_PEM;
            }
            body_end=line_start;
            found_end=true;
            break;
        }
        if(!hpkcs7_pem_line_is_base64(line,line_length))
        {
            return HPKCS7_ERROR_PEM;
        }
    }
    if(!found_end)
    {
        return HPKCS7_ERROR_TRUNCATED;
    }
    while((position<pem_length) && hpkcs7_pem_is_space(pem[position]))
    {
        position++;
    }
    if(position!=pem_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    if(body_end<=body_start)
    {
        return HPKCS7_ERROR_PEM;
    }
    size_t decoded_length=0;
    hbase64_decode_status_t decode_status=hbase64_decode_ex(NULL,0,(const char *)(pem+body_start),body_end-body_start,HBASE64_DECODE_FLAG_ALLOW_WHITESPACE,&decoded_length);
    if((decode_status!=HBASE64_DECODE_STATUS_OK) || (decoded_length==0))
    {
        return HPKCS7_ERROR_PEM;
    }
    if(decoded_length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    if(der==NULL)
    {
        *der_length=decoded_length;
        return HPKCS7_OK;
    }
    if(der_capacity < decoded_length)
    {
        *der_length=decoded_length;
        return HPKCS7_ERROR_BUFFER_TOO_SMALL;
    }
    size_t actual_length=0;
    decode_status=hbase64_decode_ex(der,der_capacity,(const char *)(pem+body_start),body_end-body_start,HBASE64_DECODE_FLAG_ALLOW_WHITESPACE,&actual_length);
    if(decode_status!=HBASE64_DECODE_STATUS_OK)
    {
        return (decode_status==HBASE64_DECODE_STATUS_NO_SPACE)?HPKCS7_ERROR_BUFFER_TOO_SMALL:HPKCS7_ERROR_PEM;
    }
    if(actual_length!=decoded_length)
    {
        return HPKCS7_ERROR_PEM;
    }
    *der_length=actual_length;
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_pem_encode(const uint8_t *der,size_t der_length,const char *label,uint8_t *pem,size_t pem_capacity,size_t *pem_length)
{
    static const char begin_prefix[]="-----BEGIN ";
    static const char end_prefix[]="-----END ";
    static const char tail[]="-----";
    if(pem_length==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *pem_length=0;
    if((der==NULL) || (der_length==0) || (label==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    size_t label_length=strlen(label);
    if(!hpkcs7_pem_label_valid(label,label_length))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((HPKCS7_PEM_LINE_LENGTH==0) || ((HPKCS7_PEM_LINE_LENGTH%4)!=0))
    {
        return HPKCS7_ERROR_UNSUPPORTED;
    }
    size_t padded_length=0;
    if(!hpkcs7_size_add(der_length,2,&padded_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    size_t groups=padded_length/3;
    size_t base64_length=0;
    if(!hpkcs7_size_mul(groups,4,&base64_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    size_t line_length=(size_t)HPKCS7_PEM_LINE_LENGTH;
    size_t line_count=((base64_length-1)/line_length)+1;
    size_t body_length=0;
    if(!hpkcs7_size_add(base64_length,line_count,&body_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    size_t begin_length=0;
    size_t end_length=0;
    if(!hpkcs7_size_add(sizeof(begin_prefix)-1,label_length,&begin_length)
            || !hpkcs7_size_add(begin_length,sizeof(tail)-1,&begin_length)
            || !hpkcs7_size_add(begin_length,1,&begin_length)
            || !hpkcs7_size_add(sizeof(end_prefix)-1,label_length,&end_length)
            || !hpkcs7_size_add(end_length,sizeof(tail)-1,&end_length)
            || !hpkcs7_size_add(end_length,1,&end_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    size_t total_length=0;
    if(!hpkcs7_size_add(begin_length,body_length,&total_length)
            || !hpkcs7_size_add(total_length,end_length,&total_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    *pem_length=total_length;
    if(pem==NULL)
    {
        return HPKCS7_OK;
    }
    if(pem_capacity < total_length)
    {
        return HPKCS7_ERROR_BUFFER_TOO_SMALL;
    }
    size_t offset=0;
    size_t begin_prefix_length=sizeof(begin_prefix)-1;
    memcpy(pem+offset,begin_prefix,begin_prefix_length);
    offset+=begin_prefix_length;
    memcpy(pem+offset,label,label_length);
    offset+=label_length;
    memcpy(pem+offset,tail,sizeof(tail)-1);
    offset+=sizeof(tail)-1;
    pem[offset++]='\n';
    size_t chunk_bytes=(line_length/4)*3;
    size_t der_offset=0;
    while(der_offset<der_length)
    {
        size_t remaining=der_length-der_offset;
        size_t chunk_length=(remaining<chunk_bytes)?remaining:chunk_bytes;
        size_t encoded_length=hbase64_encode((char *)(pem+offset),pem_capacity-offset,der+der_offset,chunk_length);
        if((encoded_length==0) || (encoded_length > line_length))
        {
            hsecure_zero(pem,total_length);
            return HPKCS7_ERROR_UNSUPPORTED;
        }
        offset+=encoded_length;
        pem[offset++]='\n';
        der_offset+=chunk_length;
    }
    size_t end_prefix_length=sizeof(end_prefix)-1;
    memcpy(pem+offset,end_prefix,end_prefix_length);
    offset+=end_prefix_length;
    memcpy(pem+offset,label,label_length);
    offset+=label_length;
    memcpy(pem+offset,tail,sizeof(tail)-1);
    offset+=sizeof(tail)-1;
    pem[offset++]='\n';
    if(offset!=total_length)
    {
        hsecure_zero(pem,offset);
        return HPKCS7_ERROR_MALFORMED;
    }
    return HPKCS7_OK;
}

/* Version */

hpkcs7_status_t hpkcs7_version_parse(const uint8_t *der,size_t der_length,uint32_t *version,const hpkcs7_limits_t *limits)
{
    if(version==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *version=0;
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(der_length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t tlv;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_read_der_shallow(&state,der,der_length,0,&tlv,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    if(!hpkcs7_tlv_is_universal(&tlv,HASN1_BER_TYPE_TAG_INTEGER,false))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    return hpkcs7_integer_tlv_to_u32(&tlv,version);
}

hpkcs7_status_t hpkcs7_version_encode(uint32_t version,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    uint8_t content[5];
    size_t content_length=0;
    if(version<=0x7Fu)
    {
        content[content_length++]=(uint8_t)version;
    }
    else
    {
        uint8_t temporary[4];
        size_t count=0;
        uint32_t value=version;
        while(value>0)
        {
            temporary[count++]=(uint8_t)(value & 0xFFu);
            value>>=8;
        }
        if((temporary[count-1]&0x80u)!=0)
        {
            content[content_length++]=0x00u;
        }
        while(count>0)
        {
            content[content_length++]=temporary[count-1];
            count--;
        }
    }
    return hpkcs7_der_encode_wrap((uint8_t)(HASN1_BER_TYPE_CLASS_UNIVERSAL|HASN1_BER_TYPE_TAG_INTEGER),content,content_length,output,output_capacity,output_length);
}

/* AlgorithmIdentifier */

void hpkcs7_algorithm_identifier_init(hpkcs7_algorithm_identifier_t *algorithm)
{
    if(algorithm==NULL)
    {
        return;
    }
    memset(algorithm,0,sizeof(*algorithm));
}

void hpkcs7_algorithm_identifier_free(hpkcs7_algorithm_identifier_t *algorithm)
{
    if(algorithm==NULL)
    {
        return;
    }
    hpkcs7_oid_free(&algorithm->algorithm);
    hpkcs7_free_buffer(&algorithm->parameters,&algorithm->parameters_length);
    algorithm->has_parameters=false;
}

static hpkcs7_status_t hpkcs7_parse_algorithm_tlv(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,size_t depth,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm)
{
    if((state==NULL) || (tlv==NULL) || (algorithm==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(algorithm,0,sizeof(*algorithm));
    if(!hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,state,tlv->value,tlv->value_length,depth+1);
    hpkcs7_tlv_t oid_tlv;
    hpkcs7_status_t status=hpkcs7_read_oid(&cursor,state,&oid_tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    status=hpkcs7_oid_copy(&algorithm->algorithm,oid_tlv.value,oid_tlv.value_length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t parameters_tlv;
        status=hpkcs7_cursor_next(&cursor,&parameters_tlv);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_algorithm_identifier_free(algorithm);
            return status;
        }
        status=hpkcs7_validate_der_children(state,&parameters_tlv,depth+1);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_algorithm_identifier_free(algorithm);
            return status;
        }
        hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
        if(parameters_tlv.length > effective.max_algorithm_parameters_length)
        {
            hpkcs7_algorithm_identifier_free(algorithm);
            return HPKCS7_ERROR_TOO_LARGE;
        }
        status=hpkcs7_alloc_copy(parameters_tlv.raw,parameters_tlv.length,&algorithm->parameters);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_algorithm_identifier_free(algorithm);
            return status;
        }
        algorithm->parameters_length=parameters_tlv.length;
        algorithm->has_parameters=true;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_algorithm_identifier_free(algorithm);
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_algorithm_identifier_set(hpkcs7_algorithm_identifier_t *algorithm,const uint8_t *oid,size_t oid_length,const uint8_t *parameters_der,size_t parameters_length,const hpkcs7_limits_t *limits)
{
    if((algorithm==NULL) || (oid==NULL) || (oid_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_algorithm_identifier_free(algorithm);
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    hpkcs7_status_t status=hpkcs7_oid_copy(&algorithm->algorithm,oid,oid_length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if((parameters_der==NULL) && (parameters_length==0))
    {
        return HPKCS7_OK;
    }
    if((parameters_der==NULL) || (parameters_length==0))
    {
        hpkcs7_algorithm_identifier_free(algorithm);
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(parameters_length > effective.max_algorithm_parameters_length)
    {
        hpkcs7_algorithm_identifier_free(algorithm);
        return HPKCS7_ERROR_TOO_LARGE;
    }
    status=hpkcs7_validate_der_blob(parameters_der,parameters_length,&effective);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_algorithm_identifier_free(algorithm);
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    status=hpkcs7_alloc_copy(parameters_der,parameters_length,&algorithm->parameters);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_algorithm_identifier_free(algorithm);
        return status;
    }
    algorithm->parameters_length=parameters_length;
    algorithm->has_parameters=true;
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_algorithm_identifier_parse(const uint8_t *der,size_t der_length,hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits)
{
    if(algorithm==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(algorithm,0,sizeof(*algorithm));
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(der_length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t root;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_read_der_shallow(&state,der,der_length,0,&root,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    status=hpkcs7_parse_algorithm_tlv(&state,&root,0,&effective,algorithm);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_algorithm_identifier_free(algorithm);
        return status;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_algorithm_identifier_encode(const hpkcs7_algorithm_identifier_t *algorithm,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((algorithm==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    hpkcs7_status_t status=hpkcs7_oid_validate_content(algorithm->algorithm.data,algorithm->algorithm.length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(algorithm->has_parameters)
    {
        if((algorithm->parameters==NULL) || (algorithm->parameters_length==0))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(algorithm->parameters_length > effective.max_algorithm_parameters_length)
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        status=hpkcs7_validate_der_blob(algorithm->parameters,algorithm->parameters_length,&effective);
        if(status!=HPKCS7_OK)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    else if((algorithm->parameters!=NULL) || (algorithm->parameters_length!=0))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    size_t oid_tlv_length=hpkcs7_der_header_size(algorithm->algorithm.length)+algorithm->algorithm.length;
    size_t sequence_content=0;
    if(!hpkcs7_size_add(oid_tlv_length,algorithm->has_parameters?algorithm->parameters_length:0,&sequence_content))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    size_t sequence_header=hpkcs7_der_header_size(sequence_content);
    size_t total_length=0;
    if(!hpkcs7_size_add(sequence_header,sequence_content,&total_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    *output_length=total_length;
    if(output==NULL)
    {
        return HPKCS7_OK;
    }
    if(output_capacity < total_length)
    {
        return HPKCS7_ERROR_BUFFER_TOO_SMALL;
    }
    size_t offset=0;
    offset+=hpkcs7_der_write_header(0x30,sequence_content,output+offset);
    offset+=hpkcs7_der_write_header(0x06,algorithm->algorithm.length,output+offset);
    memcpy(output+offset,algorithm->algorithm.data,algorithm->algorithm.length);
    offset+=algorithm->algorithm.length;
    if(algorithm->has_parameters)
    {
        memcpy(output+offset,algorithm->parameters,algorithm->parameters_length);
        offset+=algorithm->parameters_length;
    }
    if(offset!=total_length)
    {
        hsecure_zero(output,offset);
        return HPKCS7_ERROR_MALFORMED;
    }
    return HPKCS7_OK;
}

/* Attribute */

static hpkcs7_status_t hpkcs7_attribute_grow_values(hpkcs7_attribute_t *attribute,size_t *capacity,size_t limit)
{
    if(*capacity >= limit)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    size_t new_capacity=(*capacity==0)?4:(*capacity*2);
    if(new_capacity > limit)
    {
        new_capacity=limit;
    }
    size_t pointer_bytes=0;
    size_t length_bytes=0;
    if(!hpkcs7_size_mul(new_capacity,sizeof(uint8_t *),&pointer_bytes)
            || !hpkcs7_size_mul(new_capacity,sizeof(size_t),&length_bytes))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t **new_values=(uint8_t **)hmalloc(pointer_bytes);
    size_t *new_lengths=(size_t *)hmalloc(length_bytes);
    if((new_values==NULL) || (new_lengths==NULL))
    {
        if(new_values!=NULL)
        {
            hfree(new_values);
        }
        if(new_lengths!=NULL)
        {
            hfree(new_lengths);
        }
        return HPKCS7_ERROR_ALLOCATION;
    }
    if(attribute->value_count>0)
    {
        memcpy(new_values,attribute->values,attribute->value_count*sizeof(uint8_t *));
        memcpy(new_lengths,attribute->value_lengths,attribute->value_count*sizeof(size_t));
    }
    if(attribute->values!=NULL)
    {
        hfree(attribute->values);
    }
    if(attribute->value_lengths!=NULL)
    {
        hfree(attribute->value_lengths);
    }
    attribute->values=new_values;
    attribute->value_lengths=new_lengths;
    *capacity=new_capacity;
    return HPKCS7_OK;
}

void hpkcs7_attribute_init(hpkcs7_attribute_t *attribute)
{
    if(attribute==NULL)
    {
        return;
    }
    memset(attribute,0,sizeof(*attribute));
}

void hpkcs7_attribute_free(hpkcs7_attribute_t *attribute)
{
    if(attribute==NULL)
    {
        return;
    }
    hpkcs7_oid_free(&attribute->type);
    if(attribute->values!=NULL)
    {
        for(size_t i=0; i<attribute->value_count; i++)
        {
            if(attribute->values[i]!=NULL)
            {
                hsecure_zero(attribute->values[i],attribute->value_lengths[i]);
                hfree(attribute->values[i]);
            }
        }
        hfree(attribute->values);
    }
    if(attribute->value_lengths!=NULL)
    {
        hfree(attribute->value_lengths);
    }
    memset(attribute,0,sizeof(*attribute));
}

hpkcs7_status_t hpkcs7_parse_attribute_internal(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,size_t depth,const hpkcs7_limits_t *limits,hpkcs7_attribute_t *attribute)
{
    if((state==NULL) || (tlv==NULL) || (attribute==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(attribute,0,sizeof(*attribute));
    if(!hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,state,tlv->value,tlv->value_length,depth+1);
    hpkcs7_tlv_t type_tlv;
    hpkcs7_status_t status=hpkcs7_read_oid(&cursor,state,&type_tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    status=hpkcs7_oid_copy(&attribute->type,type_tlv.value,type_tlv.value_length,&effective);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_attribute_free(attribute);
        return status;
    }
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_attribute_free(attribute);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t values_tlv;
    status=hpkcs7_cursor_next(&cursor,&values_tlv);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_attribute_free(attribute);
        return status;
    }
    if(!hpkcs7_tlv_is_universal(&values_tlv,HASN1_BER_TYPE_TAG_SET,true))
    {
        hpkcs7_attribute_free(attribute);
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_attribute_free(attribute);
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    hpkcs7_cursor_t values_cursor;
    hpkcs7_cursor_init(&values_cursor,state,values_tlv.value,values_tlv.value_length,depth+2);
    size_t capacity=0;
    const uint8_t *previous=NULL;
    size_t previous_length=0;
    while(hpkcs7_cursor_has_more(&values_cursor))
    {
        hpkcs7_tlv_t value_tlv;
        status=hpkcs7_cursor_next(&values_cursor,&value_tlv);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_attribute_free(attribute);
            return status;
        }
        if(previous!=NULL && hpkcs7_der_compare(previous,previous_length,value_tlv.raw,value_tlv.length)>0)
        {
            hpkcs7_attribute_free(attribute);
            return HPKCS7_ERROR_NONCANONICAL;
        }
        status=hpkcs7_validate_der_children(state,&value_tlv,depth+2);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_attribute_free(attribute);
            return status;
        }
        if(value_tlv.length > effective.max_content_length)
        {
            hpkcs7_attribute_free(attribute);
            return HPKCS7_ERROR_TOO_LARGE;
        }
        if(attribute->value_count >= effective.max_attribute_values)
        {
            hpkcs7_attribute_free(attribute);
            return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
        }
        if(attribute->value_count >= capacity)
        {
            status=hpkcs7_attribute_grow_values(attribute,&capacity,effective.max_attribute_values);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_attribute_free(attribute);
                return status;
            }
        }
        status=hpkcs7_alloc_copy(value_tlv.raw,value_tlv.length,&attribute->values[attribute->value_count]);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_attribute_free(attribute);
            return status;
        }
        attribute->value_lengths[attribute->value_count]=value_tlv.length;
        attribute->value_count++;
        previous=value_tlv.raw;
        previous_length=value_tlv.length;
    }
    if(attribute->value_count==0)
    {
        hpkcs7_attribute_free(attribute);
        return HPKCS7_ERROR_MISSING;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_attribute_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_attribute_t *attribute)
{
    if(attribute==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(attribute,0,sizeof(*attribute));
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(der_length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t root;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_read_der_shallow(&state,der,der_length,0,&root,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    status=hpkcs7_parse_attribute_internal(&state,&root,0,&effective,attribute);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_attribute_free(attribute);
        return status;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_encode_attribute_internal(const hpkcs7_attribute_t *attribute,const hpkcs7_limits_t *limits,uint8_t **output,size_t *output_length)
{
    if((attribute==NULL) || (output==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *output=NULL;
    *output_length=0;
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    hpkcs7_status_t status=hpkcs7_oid_validate_content(attribute->type.data,attribute->type.length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if((attribute->value_count==0) || (attribute->values==NULL) || (attribute->value_lengths==NULL))
    {
        return HPKCS7_ERROR_MISSING;
    }
    if(attribute->value_count > effective.max_attribute_values)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    size_t index_bytes=0;
    if(!hpkcs7_size_mul(attribute->value_count,sizeof(size_t),&index_bytes))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    size_t *order=(size_t *)hmalloc(index_bytes);
    if(order==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    for(size_t i=0; i<attribute->value_count; i++)
    {
        if((attribute->values[i]==NULL) || (attribute->value_lengths[i]==0))
        {
            hfree(order);
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        if(attribute->value_lengths[i] > effective.max_content_length)
        {
            hfree(order);
            return HPKCS7_ERROR_TOO_LARGE;
        }
        status=hpkcs7_validate_der_blob(attribute->values[i],attribute->value_lengths[i],&effective);
        if(status!=HPKCS7_OK)
        {
            hfree(order);
            return status;
        }
        order[i]=i;
    }
    for(size_t i=1; i<attribute->value_count; i++)
    {
        size_t current=order[i];
        size_t j=i;
        while(j>0)
        {
            size_t previous=order[j-1];
            if(hpkcs7_der_compare(attribute->values[previous],attribute->value_lengths[previous],attribute->values[current],attribute->value_lengths[current])<=0)
            {
                break;
            }
            order[j]=previous;
            j--;
        }
        order[j]=current;
    }
    size_t values_content=0;
    for(size_t i=0; i<attribute->value_count; i++)
    {
        if(!hpkcs7_size_add(values_content,attribute->value_lengths[order[i]],&values_content))
        {
            hfree(order);
            return HPKCS7_ERROR_TOO_LARGE;
        }
    }
    size_t set_header=hpkcs7_der_header_size(values_content);
    size_t set_length=0;
    if(!hpkcs7_size_add(set_header,values_content,&set_length))
    {
        hfree(order);
        return HPKCS7_ERROR_TOO_LARGE;
    }
    size_t oid_length=hpkcs7_der_header_size(attribute->type.length)+attribute->type.length;
    size_t content_length=0;
    if(!hpkcs7_size_add(oid_length,set_length,&content_length))
    {
        hfree(order);
        return HPKCS7_ERROR_TOO_LARGE;
    }
    size_t sequence_header=hpkcs7_der_header_size(content_length);
    size_t total_length=0;
    if(!hpkcs7_size_add(sequence_header,content_length,&total_length))
    {
        hfree(order);
        return HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *buffer=(uint8_t *)hmalloc(total_length);
    if(buffer==NULL)
    {
        hfree(order);
        return HPKCS7_ERROR_ALLOCATION;
    }
    size_t offset=0;
    offset+=hpkcs7_der_write_header(0x30,content_length,buffer+offset);
    offset+=hpkcs7_der_write_header(0x06,attribute->type.length,buffer+offset);
    memcpy(buffer+offset,attribute->type.data,attribute->type.length);
    offset+=attribute->type.length;
    offset+=hpkcs7_der_write_header(0x31,values_content,buffer+offset);
    for(size_t i=0; i<attribute->value_count; i++)
    {
        size_t current=order[i];
        memcpy(buffer+offset,attribute->values[current],attribute->value_lengths[current]);
        offset+=attribute->value_lengths[current];
    }
    hfree(order);
    if(offset!=total_length)
    {
        hsecure_zero(buffer,offset);
        hfree(buffer);
        return HPKCS7_ERROR_MALFORMED;
    }
    *output=buffer;
    *output_length=total_length;
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_attribute_encode(const hpkcs7_attribute_t *attribute,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if(output_length==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    uint8_t *encoded=NULL;
    size_t encoded_length=0;
    hpkcs7_status_t status=hpkcs7_encode_attribute_internal(attribute,limits,&encoded,&encoded_length);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    *output_length=encoded_length;
    if(output==NULL)
    {
        hsecure_zero(encoded,encoded_length);
        hfree(encoded);
        return HPKCS7_OK;
    }
    if(output_capacity < encoded_length)
    {
        hsecure_zero(encoded,encoded_length);
        hfree(encoded);
        return HPKCS7_ERROR_BUFFER_TOO_SMALL;
    }
    memcpy(output,encoded,encoded_length);
    hsecure_zero(encoded,encoded_length);
    hfree(encoded);
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_attributes_grow(hpkcs7_attributes_t *attributes,size_t *capacity,size_t limit)
{
    if(*capacity >= limit)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    size_t new_capacity=(*capacity==0)?4:(*capacity*2);
    if(new_capacity > limit)
    {
        new_capacity=limit;
    }
    size_t bytes=0;
    if(!hpkcs7_size_mul(new_capacity,sizeof(hpkcs7_attribute_t),&bytes))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_attribute_t *new_items=(hpkcs7_attribute_t *)hmalloc(bytes);
    if(new_items==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    if(attributes->count>0)
    {
        memcpy(new_items,attributes->items,attributes->count*sizeof(hpkcs7_attribute_t));
    }
    if(attributes->items!=NULL)
    {
        hfree(attributes->items);
    }
    attributes->items=new_items;
    *capacity=new_capacity;
    return HPKCS7_OK;
}

void hpkcs7_attributes_init(hpkcs7_attributes_t *attributes)
{
    if(attributes==NULL)
    {
        return;
    }
    memset(attributes,0,sizeof(*attributes));
}

void hpkcs7_attributes_free(hpkcs7_attributes_t *attributes)
{
    if(attributes==NULL)
    {
        return;
    }
    if(attributes->items!=NULL)
    {
        for(size_t i=0; i<attributes->count; i++)
        {
            hpkcs7_attribute_free(&attributes->items[i]);
        }
        hfree(attributes->items);
    }
    memset(attributes,0,sizeof(*attributes));
}

hpkcs7_status_t hpkcs7_attributes_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_attributes_t *attributes)
{
    if(attributes==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(attributes,0,sizeof(*attributes));
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(der_length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t root;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_read_der_shallow(&state,der,der_length,0,&root,&consumed);
    if(status!=HPKCS7_OK)
    {
        attributes->count=0;
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    if(!hpkcs7_tlv_is_universal(&root,HASN1_BER_TYPE_TAG_SET,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,root.value,root.value_length,1);
    size_t capacity=0;
    const uint8_t *previous=NULL;
    size_t previous_length=0;
    while(hpkcs7_cursor_has_more(&cursor))
    {
        if(attributes->count >= effective.max_attributes)
        {
            hpkcs7_attributes_free(attributes);
            return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
        }
        hpkcs7_tlv_t attribute_tlv;
        status=hpkcs7_cursor_next(&cursor,&attribute_tlv);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_attributes_free(attributes);
            return status;
        }
        if(previous!=NULL && hpkcs7_der_compare(previous,previous_length,attribute_tlv.raw,attribute_tlv.length)>0)
        {
            hpkcs7_attributes_free(attributes);
            return HPKCS7_ERROR_NONCANONICAL;
        }
        hpkcs7_attribute_t attribute;
        hpkcs7_attribute_init(&attribute);
        status=hpkcs7_parse_attribute_internal(&state,&attribute_tlv,1,&effective,&attribute);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_attribute_free(&attribute);
            hpkcs7_attributes_free(attributes);
            return status;
        }
        for(size_t i=0; i<attributes->count; i++)
        {
            if(hpkcs7_oid_equal(&attributes->items[i].type,attribute.type.data,attribute.type.length))
            {
                hpkcs7_attribute_free(&attribute);
                hpkcs7_attributes_free(attributes);
                return HPKCS7_ERROR_DUPLICATE;
            }
        }
        if(attributes->count >= capacity)
        {
            status=hpkcs7_attributes_grow(attributes,&capacity,effective.max_attributes);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_attribute_free(&attribute);
                hpkcs7_attributes_free(attributes);
                return status;
            }
        }
        attributes->items[attributes->count]=attribute;
        attributes->count++;
        previous=attribute_tlv.raw;
        previous_length=attribute_tlv.length;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_attributes_encode(const hpkcs7_attributes_t *attributes,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((attributes==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(attributes->count > effective.max_attributes)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    if(attributes->count==0)
    {
        uint8_t empty_set[2]={0x31,0x00};
        *output_length=sizeof(empty_set);
        if(output==NULL)
        {
            return HPKCS7_OK;
        }
        if(output_capacity < sizeof(empty_set))
        {
            return HPKCS7_ERROR_BUFFER_TOO_SMALL;
        }
        memcpy(output,empty_set,sizeof(empty_set));
        return HPKCS7_OK;
    }
    if(attributes->items==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    for(size_t i=0; i<attributes->count; i++)
    {
        hpkcs7_status_t check_status=hpkcs7_oid_validate_content(attributes->items[i].type.data,attributes->items[i].type.length,&effective);
        if(check_status!=HPKCS7_OK)
        {
            return check_status;
        }
        for(size_t j=0; j<i; j++)
        {
            if(hpkcs7_oid_equal(&attributes->items[j].type,attributes->items[i].type.data,attributes->items[i].type.length))
            {
                return HPKCS7_ERROR_DUPLICATE;
            }
        }
    }
    typedef struct
    {
        uint8_t *data;
        size_t length;
    } hpkcs7_encoded_attribute_t;
    size_t array_bytes=0;
    if(!hpkcs7_size_mul(attributes->count,sizeof(hpkcs7_encoded_attribute_t),&array_bytes))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_encoded_attribute_t *encoded=(hpkcs7_encoded_attribute_t *)hmalloc(array_bytes);
    if(encoded==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(encoded,0,array_bytes);
    hpkcs7_status_t status=HPKCS7_OK;
    for(size_t i=0; i<attributes->count; i++)
    {
        status=hpkcs7_encode_attribute_internal(&attributes->items[i],&effective,&encoded[i].data,&encoded[i].length);
        if(status!=HPKCS7_OK)
        {
            for(size_t j=0; j<attributes->count; j++)
            {
                hpkcs7_free_buffer(&encoded[j].data,&encoded[j].length);
            }
            hfree(encoded);
            return status;
        }
    }
    for(size_t i=1; i<attributes->count; i++)
    {
        hpkcs7_encoded_attribute_t current=encoded[i];
        size_t j=i;
        while(j>0)
        {
            if(hpkcs7_der_compare(encoded[j-1].data,encoded[j-1].length,current.data,current.length)<=0)
            {
                break;
            }
            encoded[j]=encoded[j-1];
            j--;
        }
        encoded[j]=current;
    }
    size_t content_length=0;
    for(size_t i=0; i<attributes->count; i++)
    {
        if(!hpkcs7_size_add(content_length,encoded[i].length,&content_length))
        {
            for(size_t j=0; j<attributes->count; j++)
            {
                hpkcs7_free_buffer(&encoded[j].data,&encoded[j].length);
            }
            hfree(encoded);
            return HPKCS7_ERROR_TOO_LARGE;
        }
    }
    size_t header_length=hpkcs7_der_header_size(content_length);
    size_t total_length=0;
    if(!hpkcs7_size_add(header_length,content_length,&total_length))
    {
        for(size_t j=0; j<attributes->count; j++)
        {
            hpkcs7_free_buffer(&encoded[j].data,&encoded[j].length);
        }
        hfree(encoded);
        return HPKCS7_ERROR_TOO_LARGE;
    }
    *output_length=total_length;
    if(output==NULL)
    {
        for(size_t j=0; j<attributes->count; j++)
        {
            hpkcs7_free_buffer(&encoded[j].data,&encoded[j].length);
        }
        hfree(encoded);
        return HPKCS7_OK;
    }
    if(output_capacity < total_length)
    {
        for(size_t j=0; j<attributes->count; j++)
        {
            hpkcs7_free_buffer(&encoded[j].data,&encoded[j].length);
        }
        hfree(encoded);
        return HPKCS7_ERROR_BUFFER_TOO_SMALL;
    }
    size_t offset=0;
    offset+=hpkcs7_der_write_header(0x31,content_length,output+offset);
    for(size_t i=0; i<attributes->count; i++)
    {
        memcpy(output+offset,encoded[i].data,encoded[i].length);
        offset+=encoded[i].length;
    }
    for(size_t j=0; j<attributes->count; j++)
    {
        hpkcs7_free_buffer(&encoded[j].data,&encoded[j].length);
    }
    hfree(encoded);
    if(offset!=total_length)
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_attributes_get(const hpkcs7_attributes_t *attributes,const uint8_t *oid,size_t oid_length,const hpkcs7_attribute_t **attribute)
{
    if(attribute==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *attribute=NULL;
    if((attributes==NULL) || (oid==NULL) || (oid_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    for(size_t i=0; i<attributes->count; i++)
    {
        if(hpkcs7_oid_equal(&attributes->items[i].type,oid,oid_length))
        {
            *attribute=&attributes->items[i];
            return HPKCS7_OK;
        }
    }
    return HPKCS7_ERROR_MISSING;
}

/* ContentInfo */

void hpkcs7_content_info_init(hpkcs7_content_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    memset(info,0,sizeof(*info));
}

void hpkcs7_content_info_free(hpkcs7_content_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    hpkcs7_oid_free(&info->content_type);
    hpkcs7_free_buffer(&info->content,&info->content_length);
    hpkcs7_free_buffer(&info->data,&info->data_length);
    memset(info,0,sizeof(*info));
}

hpkcs7_status_t hpkcs7_content_info_set_data(hpkcs7_content_info_t *info,const uint8_t *data,size_t data_length,const hpkcs7_limits_t *limits)
{
    if(info==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((data==NULL) && (data_length!=0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(data_length > effective.max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_content_info_free(info);
    hpkcs7_status_t status=hpkcs7_oid_copy(&info->content_type,hpkcs7_oid_data,sizeof(hpkcs7_oid_data),&effective);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(info);
        return status;
    }
    size_t content_length=0;
    if(!hpkcs7_size_add(hpkcs7_der_header_size(data_length),data_length,&content_length))
    {
        hpkcs7_content_info_free(info);
        return HPKCS7_ERROR_TOO_LARGE;
    }
    info->content=(uint8_t *)hmalloc(content_length);
    if(info->content==NULL)
    {
        hpkcs7_content_info_free(info);
        return HPKCS7_ERROR_ALLOCATION;
    }
    size_t offset=hpkcs7_der_write_header(0x04,data_length,info->content);
    if(data_length>0)
    {
        memcpy(info->content+offset,data,data_length);
    }
    info->content_length=content_length;
    info->has_content=true;
    info->known_type=HPKCS7_CONTENT_TYPE_DATA;
    if(data_length>0)
    {
        status=hpkcs7_alloc_copy(data,data_length,&info->data);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_content_info_free(info);
            return status;
        }
        info->data_length=data_length;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_content_info_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_content_info_t *info)
{
    if(info==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(info,0,sizeof(*info));
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(der_length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t root;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_read_der_shallow(&state,der,der_length,0,&root,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    if(!hpkcs7_tlv_is_universal(&root,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,root.value,root.value_length,1);
    hpkcs7_tlv_t content_type_tlv;
    status=hpkcs7_read_oid(&cursor,&state,&content_type_tlv);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(info);
        return status;
    }
    status=hpkcs7_oid_copy(&info->content_type,content_type_tlv.value,content_type_tlv.value_length,&effective);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(info);
        return status;
    }
    info->known_type=hpkcs7_content_type_from_oid(info->content_type.data,info->content_type.length);
    if(info->known_type==HPKCS7_CONTENT_TYPE_UNKNOWN)
    {
        hpkcs7_content_info_free(info);
        return HPKCS7_ERROR_UNKNOWN_OID;
    }
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_content_info_free(info);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t content_wrapper;
    status=hpkcs7_cursor_next(&cursor,&content_wrapper);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(info);
        return status;
    }
    if(!hpkcs7_tlv_is_context(&content_wrapper,0,true))
    {
        hpkcs7_content_info_free(info);
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_content_info_free(info);
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    hpkcs7_tlv_t content_tlv;
    size_t content_consumed=0;
    status=hpkcs7_validate_der_prefix(&state,content_wrapper.value,content_wrapper.value_length,2,&content_tlv,&content_consumed);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(info);
        return status;
    }
    if(content_consumed!=content_wrapper.value_length)
    {
        hpkcs7_content_info_free(info);
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    if(content_tlv.length > effective.max_content_length)
    {
        hpkcs7_content_info_free(info);
        return HPKCS7_ERROR_TOO_LARGE;
    }
    status=hpkcs7_alloc_copy(content_tlv.raw,content_tlv.length,&info->content);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(info);
        return status;
    }
    info->content_length=content_tlv.length;
    info->has_content=true;
    if(info->known_type==HPKCS7_CONTENT_TYPE_DATA)
    {
        if(!hpkcs7_tlv_is_universal(&content_tlv,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
        {
            hpkcs7_content_info_free(info);
            return HPKCS7_ERROR_UNEXPECTED_TAG;
        }
        if(content_tlv.value_length > effective.max_content_length)
        {
            hpkcs7_content_info_free(info);
            return HPKCS7_ERROR_TOO_LARGE;
        }
        if(content_tlv.value_length>0)
        {
            status=hpkcs7_alloc_copy(content_tlv.value,content_tlv.value_length,&info->data);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_content_info_free(info);
                return status;
            }
            info->data_length=content_tlv.value_length;
        }
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_content_info_parse_pem(const uint8_t *pem,size_t pem_length,const char *expected_label,const hpkcs7_limits_t *limits,hpkcs7_content_info_t *info)
{
    if(info==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(info,0,sizeof(*info));
    if((pem==NULL) || (pem_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    size_t der_length=0;
    hpkcs7_status_t status=hpkcs7_pem_decode(pem,pem_length,expected_label,NULL,0,&der_length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if((der_length==0) || (der_length > effective.max_input_length))
    {
        return (der_length==0)?HPKCS7_ERROR_MALFORMED:HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *der=(uint8_t *)hmalloc(der_length);
    if(der==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    status=hpkcs7_pem_decode(pem,pem_length,expected_label,der,der_length,&der_length,&effective);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_content_info_parse(der,der_length,&effective,info);
    }
    hsecure_zero(der,der_length);
    hfree(der);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(info);
    }
    return status;
}

hpkcs7_status_t hpkcs7_content_info_encode(const hpkcs7_content_info_t *info,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((info==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    hpkcs7_status_t status=hpkcs7_oid_validate_content(info->content_type.data,info->content_type.length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hpkcs7_content_type_t known=hpkcs7_content_type_from_oid(info->content_type.data,info->content_type.length);
    if(known==HPKCS7_CONTENT_TYPE_UNKNOWN)
    {
        return HPKCS7_ERROR_UNKNOWN_OID;
    }
    if(!info->has_content || (info->content==NULL) || (info->content_length==0))
    {
        return HPKCS7_ERROR_MISSING;
    }
    if(info->content_length > effective.max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t content_state;
    hpkcs7_state_init(&content_state,&effective);
    hpkcs7_tlv_t content_tlv;
    size_t content_consumed=0;
    status=hpkcs7_validate_der_prefix(&content_state,info->content,info->content_length,0,&content_tlv,&content_consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(content_consumed!=info->content_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    if(known==HPKCS7_CONTENT_TYPE_DATA)
    {
        if(!hpkcs7_tlv_is_universal(&content_tlv,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
        {
            return HPKCS7_ERROR_UNEXPECTED_TAG;
        }
    }
    size_t oid_tlv_length=hpkcs7_der_header_size(info->content_type.length)+info->content_type.length;
    size_t wrapper_header=hpkcs7_der_header_size(info->content_length);
    size_t wrapper_length=0;
    if(!hpkcs7_size_add(wrapper_header,info->content_length,&wrapper_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    size_t sequence_content=0;
    if(!hpkcs7_size_add(oid_tlv_length,wrapper_length,&sequence_content))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    size_t sequence_header=hpkcs7_der_header_size(sequence_content);
    size_t total_length=0;
    if(!hpkcs7_size_add(sequence_header,sequence_content,&total_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    *output_length=total_length;
    if(output==NULL)
    {
        return HPKCS7_OK;
    }
    if(output_capacity < total_length)
    {
        return HPKCS7_ERROR_BUFFER_TOO_SMALL;
    }
    size_t offset=0;
    offset+=hpkcs7_der_write_header(0x30,sequence_content,output+offset);
    offset+=hpkcs7_der_write_header(0x06,info->content_type.length,output+offset);
    memcpy(output+offset,info->content_type.data,info->content_type.length);
    offset+=info->content_type.length;
    offset+=hpkcs7_der_write_header(0xA0,info->content_length,output+offset);
    memcpy(output+offset,info->content,info->content_length);
    offset+=info->content_length;
    if(offset!=total_length)
    {
        hsecure_zero(output,offset);
        return HPKCS7_ERROR_MALFORMED;
    }
    return HPKCS7_OK;
}

/* Certificate and CRL references */

static hpkcs7_status_t hpkcs7_classify_certificate_choice(const hpkcs7_tlv_t *tlv,hpkcs7_certificate_choice_type_t *type)
{
    if(tlv==NULL || type==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        *type=HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE;
        return HPKCS7_OK;
    }
    if(hpkcs7_tlv_is_context(tlv,0,true))
    {
        *type=HPKCS7_CERTIFICATE_CHOICE_EXTENDED;
        return HPKCS7_OK;
    }
    if(hpkcs7_tlv_is_context(tlv,1,true))
    {
        *type=HPKCS7_CERTIFICATE_CHOICE_ATTRIBUTE_V1;
        return HPKCS7_OK;
    }
    if(hpkcs7_tlv_is_context(tlv,2,true))
    {
        *type=HPKCS7_CERTIFICATE_CHOICE_ATTRIBUTE_V2;
        return HPKCS7_OK;
    }
    if(hpkcs7_tlv_is_context(tlv,3,true))
    {
        *type=HPKCS7_CERTIFICATE_CHOICE_OTHER;
        return HPKCS7_OK;
    }
    return HPKCS7_ERROR_UNEXPECTED_TAG;
}

static hpkcs7_status_t hpkcs7_classify_revocation_choice(const hpkcs7_tlv_t *tlv,hpkcs7_revocation_choice_type_t *type)
{
    if(tlv==NULL || type==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        *type=HPKCS7_REVOCATION_CHOICE_CRL;
        return HPKCS7_OK;
    }
    if(hpkcs7_tlv_is_context(tlv,1,true))
    {
        *type=HPKCS7_REVOCATION_CHOICE_OTHER;
        return HPKCS7_OK;
    }
    return HPKCS7_ERROR_UNEXPECTED_TAG;
}

void hpkcs7_certificate_choice_free(hpkcs7_certificate_choice_t *choice)
{
    if(choice==NULL)
    {
        return;
    }
    hpkcs7_free_buffer(&choice->der,&choice->der_length);
    choice->type=HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE;
}

hpkcs7_status_t hpkcs7_certificate_choice_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_certificate_choice_t *choice)
{
    if(choice==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(choice,0,sizeof(*choice));
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(der_length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t tlv;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,der,der_length,0,&tlv,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    hpkcs7_certificate_choice_type_t type;
    status=hpkcs7_classify_certificate_choice(&tlv,&type);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    status=hpkcs7_alloc_copy(der,der_length,&choice->der);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    choice->type=type;
    choice->der_length=der_length;
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_certificate_choice_encode(const hpkcs7_certificate_choice_t *choice,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((choice==NULL) || (choice->der==NULL) || (choice->der_length==0) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(choice->der_length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t tlv;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,choice->der,choice->der_length,0,&tlv,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=choice->der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    hpkcs7_certificate_choice_type_t type;
    status=hpkcs7_classify_certificate_choice(&tlv,&type);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(type!=choice->type)
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    *output_length=choice->der_length;
    if(output==NULL)
    {
        return HPKCS7_OK;
    }
    if(output_capacity < choice->der_length)
    {
        return HPKCS7_ERROR_BUFFER_TOO_SMALL;
    }
    memcpy(output,choice->der,choice->der_length);
    return HPKCS7_OK;
}

void hpkcs7_certificate_set_init(hpkcs7_certificate_set_t *set)
{
    if(set==NULL)
    {
        return;
    }
    memset(set,0,sizeof(*set));
}

void hpkcs7_certificate_set_free(hpkcs7_certificate_set_t *set)
{
    if(set==NULL)
    {
        return;
    }
    if(set->items!=NULL)
    {
        for(size_t i=0; i<set->count; i++)
        {
            hpkcs7_certificate_choice_free(&set->items[i]);
        }
        hfree(set->items);
    }
    memset(set,0,sizeof(*set));
}

static hpkcs7_status_t hpkcs7_certificate_set_grow(hpkcs7_certificate_set_t *set,size_t *capacity,size_t limit)
{
    if(*capacity >= limit)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    size_t new_capacity=(*capacity==0)?4:(*capacity*2);
    if(new_capacity > limit)
    {
        new_capacity=limit;
    }
    size_t bytes=0;
    if(!hpkcs7_size_mul(new_capacity,sizeof(hpkcs7_certificate_choice_t),&bytes))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_certificate_choice_t *new_items=(hpkcs7_certificate_choice_t *)hmalloc(bytes);
    if(new_items==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    if(set->count>0)
    {
        memcpy(new_items,set->items,set->count*sizeof(hpkcs7_certificate_choice_t));
    }
    if(set->items!=NULL)
    {
        hfree(set->items);
    }
    set->items=new_items;
    *capacity=new_capacity;
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_certificate_set_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_certificate_set_t *set)
{
    if(set==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(set,0,sizeof(*set));
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(der_length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t root;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_read_der_shallow(&state,der,der_length,0,&root,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    if(!hpkcs7_tlv_is_context(&root,0,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,root.value,root.value_length,1);
    size_t capacity=0;
    const uint8_t *previous=NULL;
    size_t previous_length=0;
    while(hpkcs7_cursor_has_more(&cursor))
    {
        if(set->count >= effective.max_certificates)
        {
            hpkcs7_certificate_set_free(set);
            return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
        }
        hpkcs7_tlv_t choice_tlv;
        status=hpkcs7_cursor_next(&cursor,&choice_tlv);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_certificate_set_free(set);
            return status;
        }
        if(previous!=NULL && hpkcs7_der_compare(previous,previous_length,choice_tlv.raw,choice_tlv.length)>0)
        {
            hpkcs7_certificate_set_free(set);
            return HPKCS7_ERROR_NONCANONICAL;
        }
        status=hpkcs7_validate_der_children(&state,&choice_tlv,1);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_certificate_set_free(set);
            return status;
        }
        hpkcs7_certificate_choice_t choice;
        memset(&choice,0,sizeof(choice));
        status=hpkcs7_classify_certificate_choice(&choice_tlv,&choice.type);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_certificate_set_free(set);
            return status;
        }
        status=hpkcs7_alloc_copy(choice_tlv.raw,choice_tlv.length,&choice.der);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_certificate_set_free(set);
            return status;
        }
        choice.der_length=choice_tlv.length;
        if(set->count >= capacity)
        {
            status=hpkcs7_certificate_set_grow(set,&capacity,effective.max_certificates);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_certificate_choice_free(&choice);
                hpkcs7_certificate_set_free(set);
                return status;
            }
        }
        set->items[set->count]=choice;
        set->count++;
        previous=choice_tlv.raw;
        previous_length=choice_tlv.length;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_encode_choice_set(const uint8_t tag,const uint8_t *const *items,const size_t *lengths,size_t count,size_t limit,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    (void)limits;
    if(output_length==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(count > limit)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    if((count>0) && ((items==NULL) || (lengths==NULL)))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    size_t *order=NULL;
    if(count>0)
    {
        size_t order_bytes=0;
        if(!hpkcs7_size_mul(count,sizeof(size_t),&order_bytes))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        order=(size_t *)hmalloc(order_bytes);
        if(order==NULL)
        {
            return HPKCS7_ERROR_ALLOCATION;
        }
        for(size_t i=0; i<count; i++)
        {
            if((items[i]==NULL) || (lengths[i]==0))
            {
                hfree(order);
                return HPKCS7_ERROR_INVALID_ARGUMENT;
            }
            order[i]=i;
        }
        for(size_t i=1; i<count; i++)
        {
            size_t current=order[i];
            size_t j=i;
            while(j>0)
            {
                size_t previous=order[j-1];
                if(hpkcs7_der_compare(items[previous],lengths[previous],items[current],lengths[current])<=0)
                {
                    break;
                }
                order[j]=previous;
                j--;
            }
            order[j]=current;
        }
    }
    size_t content_length=0;
    for(size_t i=0; i<count; i++)
    {
        size_t index=(order!=NULL)?order[i]:i;
        if(!hpkcs7_size_add(content_length,lengths[index],&content_length))
        {
            if(order!=NULL)
            {
                hfree(order);
            }
            return HPKCS7_ERROR_TOO_LARGE;
        }
    }
    size_t header_length=hpkcs7_der_header_size(content_length);
    size_t total_length=0;
    if(!hpkcs7_size_add(header_length,content_length,&total_length))
    {
        if(order!=NULL)
        {
            hfree(order);
        }
        return HPKCS7_ERROR_TOO_LARGE;
    }
    *output_length=total_length;
    if(output==NULL)
    {
        if(order!=NULL)
        {
            hfree(order);
        }
        return HPKCS7_OK;
    }
    if(output_capacity < total_length)
    {
        if(order!=NULL)
        {
            hfree(order);
        }
        return HPKCS7_ERROR_BUFFER_TOO_SMALL;
    }
    size_t offset=0;
    offset+=hpkcs7_der_write_header(tag,content_length,output+offset);
    for(size_t i=0; i<count; i++)
    {
        size_t index=(order!=NULL)?order[i]:i;
        memcpy(output+offset,items[index],lengths[index]);
        offset+=lengths[index];
    }
    if(order!=NULL)
    {
        hfree(order);
    }
    if(offset!=total_length)
    {
        hsecure_zero(output,offset);
        return HPKCS7_ERROR_MALFORMED;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_certificate_set_encode(const hpkcs7_certificate_set_t *set,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((set==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(set->count > effective.max_certificates)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    if(set->count>0 && set->items==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    const uint8_t **items=NULL;
    size_t *lengths=NULL;
    const uint8_t tag=0xA0;
    if(set->count>0)
    {
        size_t pointer_bytes=0;
        size_t length_bytes=0;
        if(!hpkcs7_size_mul(set->count,sizeof(uint8_t *),&pointer_bytes)
                || !hpkcs7_size_mul(set->count,sizeof(size_t),&length_bytes))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        items=(const uint8_t **)hmalloc(pointer_bytes);
        lengths=(size_t *)hmalloc(length_bytes);
        if((items==NULL) || (lengths==NULL))
        {
            if(items!=NULL) hfree(items);
            if(lengths!=NULL) hfree(lengths);
            return HPKCS7_ERROR_ALLOCATION;
        }
        for(size_t i=0; i<set->count; i++)
        {
            if((set->items[i].der==NULL) || (set->items[i].der_length==0))
            {
                hfree(items);
                hfree(lengths);
                return HPKCS7_ERROR_INVALID_ARGUMENT;
            }
            hpkcs7_parse_state_t local_state;
            hpkcs7_state_init(&local_state,&effective);
            hpkcs7_tlv_t local_tlv;
            size_t consumed=0;
            hpkcs7_status_t status=hpkcs7_validate_der_prefix(&local_state,set->items[i].der,set->items[i].der_length,0,&local_tlv,&consumed);
            if(status!=HPKCS7_OK || consumed!=set->items[i].der_length)
            {
                hfree(items);
                hfree(lengths);
                return (status!=HPKCS7_OK)?status:HPKCS7_ERROR_TRAILING_DATA;
            }
            hpkcs7_certificate_choice_type_t type;
            status=hpkcs7_classify_certificate_choice(&local_tlv,&type);
            if(status!=HPKCS7_OK || type!=set->items[i].type)
            {
                hfree(items);
                hfree(lengths);
                return (status!=HPKCS7_OK)?status:HPKCS7_ERROR_UNEXPECTED_TAG;
            }
            items[i]=set->items[i].der;
            lengths[i]=set->items[i].der_length;
        }
    }
    hpkcs7_status_t status=hpkcs7_encode_choice_set(tag,items,lengths,set->count,effective.max_certificates,output,output_capacity,output_length,&effective);
    if(items!=NULL) hfree(items);
    if(lengths!=NULL) hfree(lengths);
    return status;
}

void hpkcs7_revocation_choice_free(hpkcs7_revocation_choice_t *choice)
{
    if(choice==NULL)
    {
        return;
    }
    hpkcs7_free_buffer(&choice->der,&choice->der_length);
    choice->type=HPKCS7_REVOCATION_CHOICE_CRL;
}

hpkcs7_status_t hpkcs7_revocation_choice_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_revocation_choice_t *choice)
{
    if(choice==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(choice,0,sizeof(*choice));
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(der_length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t tlv;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,der,der_length,0,&tlv,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    hpkcs7_revocation_choice_type_t type;
    status=hpkcs7_classify_revocation_choice(&tlv,&type);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    status=hpkcs7_alloc_copy(der,der_length,&choice->der);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    choice->type=type;
    choice->der_length=der_length;
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_revocation_choice_encode(const hpkcs7_revocation_choice_t *choice,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((choice==NULL) || (choice->der==NULL) || (choice->der_length==0) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(choice->der_length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t tlv;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,choice->der,choice->der_length,0,&tlv,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=choice->der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    hpkcs7_revocation_choice_type_t type;
    status=hpkcs7_classify_revocation_choice(&tlv,&type);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(type!=choice->type)
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    *output_length=choice->der_length;
    if(output==NULL)
    {
        return HPKCS7_OK;
    }
    if(output_capacity < choice->der_length)
    {
        return HPKCS7_ERROR_BUFFER_TOO_SMALL;
    }
    memcpy(output,choice->der,choice->der_length);
    return HPKCS7_OK;
}

void hpkcs7_revocation_set_init(hpkcs7_revocation_set_t *set)
{
    if(set==NULL)
    {
        return;
    }
    memset(set,0,sizeof(*set));
}

void hpkcs7_revocation_set_free(hpkcs7_revocation_set_t *set)
{
    if(set==NULL)
    {
        return;
    }
    if(set->items!=NULL)
    {
        for(size_t i=0; i<set->count; i++)
        {
            hpkcs7_revocation_choice_free(&set->items[i]);
        }
        hfree(set->items);
    }
    memset(set,0,sizeof(*set));
}

static hpkcs7_status_t hpkcs7_revocation_set_grow(hpkcs7_revocation_set_t *set,size_t *capacity,size_t limit)
{
    if(*capacity >= limit)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    size_t new_capacity=(*capacity==0)?4:(*capacity*2);
    if(new_capacity > limit)
    {
        new_capacity=limit;
    }
    size_t bytes=0;
    if(!hpkcs7_size_mul(new_capacity,sizeof(hpkcs7_revocation_choice_t),&bytes))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_revocation_choice_t *new_items=(hpkcs7_revocation_choice_t *)hmalloc(bytes);
    if(new_items==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    if(set->count>0)
    {
        memcpy(new_items,set->items,set->count*sizeof(hpkcs7_revocation_choice_t));
    }
    if(set->items!=NULL)
    {
        hfree(set->items);
    }
    set->items=new_items;
    *capacity=new_capacity;
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_revocation_set_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_revocation_set_t *set)
{
    if(set==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(set,0,sizeof(*set));
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(der_length > effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t root;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_read_der_shallow(&state,der,der_length,0,&root,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    if(!hpkcs7_tlv_is_context(&root,1,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,root.value,root.value_length,1);
    size_t capacity=0;
    const uint8_t *previous=NULL;
    size_t previous_length=0;
    while(hpkcs7_cursor_has_more(&cursor))
    {
        if(set->count >= effective.max_crls)
        {
            hpkcs7_revocation_set_free(set);
            return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
        }
        hpkcs7_tlv_t choice_tlv;
        status=hpkcs7_cursor_next(&cursor,&choice_tlv);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_revocation_set_free(set);
            return status;
        }
        if(previous!=NULL && hpkcs7_der_compare(previous,previous_length,choice_tlv.raw,choice_tlv.length)>0)
        {
            hpkcs7_revocation_set_free(set);
            return HPKCS7_ERROR_NONCANONICAL;
        }
        status=hpkcs7_validate_der_children(&state,&choice_tlv,1);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_revocation_set_free(set);
            return status;
        }
        hpkcs7_revocation_choice_t choice;
        memset(&choice,0,sizeof(choice));
        status=hpkcs7_classify_revocation_choice(&choice_tlv,&choice.type);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_revocation_set_free(set);
            return status;
        }
        status=hpkcs7_alloc_copy(choice_tlv.raw,choice_tlv.length,&choice.der);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_revocation_set_free(set);
            return status;
        }
        choice.der_length=choice_tlv.length;
        if(set->count >= capacity)
        {
            status=hpkcs7_revocation_set_grow(set,&capacity,effective.max_crls);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_revocation_choice_free(&choice);
                hpkcs7_revocation_set_free(set);
                return status;
            }
        }
        set->items[set->count]=choice;
        set->count++;
        previous=choice_tlv.raw;
        previous_length=choice_tlv.length;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_revocation_set_encode(const hpkcs7_revocation_set_t *set,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((set==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_effective_limits(limits);
    if(set->count > effective.max_crls)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    if(set->count>0 && set->items==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    const uint8_t **items=NULL;
    size_t *lengths=NULL;
    if(set->count>0)
    {
        size_t pointer_bytes=0;
        size_t length_bytes=0;
        if(!hpkcs7_size_mul(set->count,sizeof(uint8_t *),&pointer_bytes)
                || !hpkcs7_size_mul(set->count,sizeof(size_t),&length_bytes))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        items=(const uint8_t **)hmalloc(pointer_bytes);
        lengths=(size_t *)hmalloc(length_bytes);
        if((items==NULL) || (lengths==NULL))
        {
            if(items!=NULL) hfree(items);
            if(lengths!=NULL) hfree(lengths);
            return HPKCS7_ERROR_ALLOCATION;
        }
        for(size_t i=0; i<set->count; i++)
        {
            if((set->items[i].der==NULL) || (set->items[i].der_length==0))
            {
                hfree(items);
                hfree(lengths);
                return HPKCS7_ERROR_INVALID_ARGUMENT;
            }
            hpkcs7_parse_state_t local_state;
            hpkcs7_state_init(&local_state,&effective);
            hpkcs7_tlv_t local_tlv;
            size_t consumed=0;
            hpkcs7_status_t status=hpkcs7_validate_der_prefix(&local_state,set->items[i].der,set->items[i].der_length,0,&local_tlv,&consumed);
            if(status!=HPKCS7_OK || consumed!=set->items[i].der_length)
            {
                hfree(items);
                hfree(lengths);
                return (status!=HPKCS7_OK)?status:HPKCS7_ERROR_TRAILING_DATA;
            }
            hpkcs7_revocation_choice_type_t type;
            status=hpkcs7_classify_revocation_choice(&local_tlv,&type);
            if(status!=HPKCS7_OK || type!=set->items[i].type)
            {
                hfree(items);
                hfree(lengths);
                return (status!=HPKCS7_OK)?status:HPKCS7_ERROR_UNEXPECTED_TAG;
            }
            items[i]=set->items[i].der;
            lengths[i]=set->items[i].der_length;
        }
    }
    hpkcs7_status_t status=hpkcs7_encode_choice_set(0xA1,items,lengths,set->count,effective.max_crls,output,output_capacity,output_length,&effective);
    if(items!=NULL) hfree(items);
    if(lengths!=NULL) hfree(lengths);
    return status;
}
