/***************************************************************
 * Name:      hx509_path.c
 * Purpose:   实现证书路径验证第三阶段
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hx509.h"
#include "../../hdefaults.h"
#include "../hasn1.h"
#include "hx509_time.h"

typedef struct
{
    const uint8_t *der;
    size_t length;
    bool anchor;
} hx509_path_node_t;

static int hx509_policy_process_path(const hx509_path_node_t *chain,size_t count,const hx509_path_validation_params_t *params);
static bool hx509_path_extension_get(const uint8_t *der,size_t length,const uint8_t *oid,size_t oid_length,const uint8_t **value,size_t *value_length);
static bool hx509_path_extension_get_ex(const uint8_t *der,size_t length,const uint8_t *oid,size_t oid_length,const uint8_t **value,size_t *value_length,bool *found);

static bool hx509_path_der_equal(const uint8_t *left,size_t left_length,const uint8_t *right,size_t right_length)
{
    return (left!=NULL) && (right!=NULL) && (left_length==right_length) && (memcmp(left,right,left_length)==0);
}

static bool hx509_path_is_anchor(const uint8_t *der,size_t length,const hx509_path_validation_params_t *params)
{
    for(size_t i=0; i<params->trust_anchor_count; i++)
    {
        if(hx509_path_der_equal(der,length,params->trust_anchors[i].der,params->trust_anchors[i].length))
        {
            return true;
        }
    }
    return false;
}

static bool hx509_path_certificate_get(const uint8_t *der,size_t length,hasn1_file_pem_object_t *object)
{
    return (der!=NULL)
           && hasn1_file_pem_parse_object(der,length,"CERTIFICATE",object,NULL,NULL)
           && (object->type==HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE);
}

static bool hx509_path_extension_get_ex(const uint8_t *der,size_t length,const uint8_t *oid,size_t oid_length,const uint8_t **value,size_t *value_length,bool *found)
{
    if(found!=NULL)
    {
        *found=false;
    }
    hasn1_file_pem_object_t object;
    if(!hx509_path_certificate_get(der,length,&object))
    {
        return false;
    }
    bool critical=false;
    return hx509_extension_get_ex(&object.data.certificate.extensions,oid,oid_length,value,value_length,&critical,found);
}

static bool hx509_path_extension_get(const uint8_t *der,size_t length,const uint8_t *oid,size_t oid_length,const uint8_t **value,size_t *value_length)
{
    bool found=false;
    if(!hx509_path_extension_get_ex(der,length,oid,oid_length,value,value_length,&found))
    {
        return false;
    }
    return found;
}

static bool hx509_path_get_aki(const uint8_t *der,size_t length,const uint8_t **key_identifier,size_t *key_identifier_length)
{
    static const uint8_t oid[]={0x55,0x1D,0x23};
    const uint8_t *value=NULL;
    size_t value_length=0;
    if(!hx509_path_extension_get(der,length,oid,sizeof(oid),&value,&value_length))
    {
        return false;
    }
    return hasn1_x509_authority_key_identifier_parse(value,value_length,key_identifier,key_identifier_length);
}

static bool hx509_path_get_ski(const uint8_t *der,size_t length,const uint8_t **key_identifier,size_t *key_identifier_length)
{
    static const uint8_t oid[]={0x55,0x1D,0x0E};
    const uint8_t *value=NULL;
    size_t value_length=0;
    if(!hx509_path_extension_get(der,length,oid,sizeof(oid),&value,&value_length))
    {
        return false;
    }
    return hasn1_x509_subject_key_identifier_parse(value,value_length,key_identifier,key_identifier_length);
}

static bool hx509_path_is_self_issued(const uint8_t *der,size_t length)
{
    hasn1_file_pem_object_t object;
    if(!hx509_path_certificate_get(der,length,&object))
    {
        return false;
    }
    return (object.data.certificate.issuer.length==object.data.certificate.subject.length)
           && (memcmp(object.data.certificate.issuer.data,object.data.certificate.subject.data,object.data.certificate.issuer.length)==0);
}

static bool hx509_path_issuer_ski_matches(const uint8_t *current_der,size_t current_length,const uint8_t *candidate_der,size_t candidate_length)
{
    const uint8_t *aki=NULL;
    size_t aki_length=0;
    if(!hx509_path_get_aki(current_der,current_length,&aki,&aki_length))
    {
        return true;
    }
    const uint8_t *ski=NULL;
    size_t ski_length=0;
    if(!hx509_path_get_ski(candidate_der,candidate_length,&ski,&ski_length))
    {
        return true;
    }
    return (aki_length==ski_length) && (memcmp(aki,ski,aki_length)==0);
}

static bool hx509_path_verify_signature(const uint8_t *cert_der,size_t cert_length,const uint8_t *issuer_der,size_t issuer_length)
{
    hasn1_file_pem_object_t issuer;
    if(!hx509_path_certificate_get(issuer_der,issuer_length,&issuer))
    {
        return false;
    }
    return hx509_certificate_verify(cert_der,cert_length,issuer.data.certificate.subject_public_key_info.data,issuer.data.certificate.subject_public_key_info.length);
}

static bool hx509_path_certificate_time_status(const uint8_t *der,size_t length,int64_t now,int *status)
{
    hx509_time_t not_before;
    hx509_time_t not_after;
    if(!hx509_certificate_validity_get(der,length,&not_before,&not_after))
    {
        return false;
    }
    int64_t before=hx509_time_to_unix(&not_before);
    int64_t after=hx509_time_to_unix(&not_after);
    if(now<before)
    {
        *status=HX509_PATH_VALIDATION_ERROR_NOT_YET_VALID;
    }
    else if(now>after)
    {
        *status=HX509_PATH_VALIDATION_ERROR_EXPIRED;
    }
    else
    {
        *status=HX509_PATH_VALIDATION_OK;
    }
    return true;
}

static bool hx509_path_node_in_chain(const hx509_path_node_t *chain,size_t count,const uint8_t *der,size_t length)
{
    for(size_t i=0; i<count; i++)
    {
        if(hx509_path_der_equal(chain[i].der,chain[i].length,der,length))
        {
            return true;
        }
    }
    return false;
}

static int hx509_path_check_purpose(const uint8_t *der,size_t length,bool is_leaf,hx509_key_purpose_t purpose)
{
    if(purpose==HX509_PURPOSE_ANY)
    {
        return HX509_PATH_VALIDATION_OK;
    }
    bool eku_present=false;
    uint32_t eku_flags=0;
    if(!hx509_extended_key_usage_get_status(der,length,&eku_present,&eku_flags))
    {
        return HX509_PATH_VALIDATION_ERROR_PURPOSE;
    }
    bool key_usage_present=false;
    uint16_t key_usage=0;
    bool key_usage_critical=false;
    if(!hx509_key_usage_get_status(der,length,&key_usage_present,&key_usage,&key_usage_critical))
    {
        return HX509_PATH_VALIDATION_ERROR_KEY_USAGE;
    }
    switch(purpose)
    {
    case HX509_PURPOSE_SERVER_AUTH:
        if(eku_present && ((eku_flags&(HX509_EKU_SERVER_AUTH|HX509_EKU_SGC))==0))
        {
            return HX509_PATH_VALIDATION_ERROR_PURPOSE;
        }
        if(is_leaf && key_usage_present
                && ((key_usage&(HX509_KEY_USAGE_DIGITAL_SIGNATURE|HX509_KEY_USAGE_KEY_ENCIPHERMENT|HX509_KEY_USAGE_KEY_AGREEMENT))==0))
        {
            return HX509_PATH_VALIDATION_ERROR_KEY_USAGE;
        }
        return HX509_PATH_VALIDATION_OK;
    case HX509_PURPOSE_CLIENT_AUTH:
        if(eku_present && ((eku_flags&HX509_EKU_CLIENT_AUTH)==0))
        {
            return HX509_PATH_VALIDATION_ERROR_PURPOSE;
        }
        if(is_leaf && key_usage_present
                && ((key_usage&(HX509_KEY_USAGE_DIGITAL_SIGNATURE|HX509_KEY_USAGE_KEY_AGREEMENT))==0))
        {
            return HX509_PATH_VALIDATION_ERROR_KEY_USAGE;
        }
        return HX509_PATH_VALIDATION_OK;
    case HX509_PURPOSE_EMAIL_PROTECTION:
        if(eku_present && ((eku_flags&HX509_EKU_EMAIL_PROTECTION)==0))
        {
            return HX509_PATH_VALIDATION_ERROR_PURPOSE;
        }
        if(is_leaf && key_usage_present
                && ((key_usage&(HX509_KEY_USAGE_DIGITAL_SIGNATURE|HX509_KEY_USAGE_NON_REPUDIATION|HX509_KEY_USAGE_KEY_ENCIPHERMENT))==0))
        {
            return HX509_PATH_VALIDATION_ERROR_KEY_USAGE;
        }
        return HX509_PATH_VALIDATION_OK;
    case HX509_PURPOSE_CODE_SIGNING:
        if(!is_leaf)
        {
            return HX509_PATH_VALIDATION_OK;
        }
        if(!eku_present || ((eku_flags&HX509_EKU_CODE_SIGNING)==0)
                || ((eku_flags&(HX509_EKU_ANY|HX509_EKU_SERVER_AUTH))!=0))
        {
            return HX509_PATH_VALIDATION_ERROR_PURPOSE;
        }
        if(!key_usage_present || !key_usage_critical
                || ((key_usage&HX509_KEY_USAGE_DIGITAL_SIGNATURE)==0)
                || ((key_usage&(HX509_KEY_USAGE_KEY_CERT_SIGN|HX509_KEY_USAGE_CRL_SIGN))!=0))
        {
            return HX509_PATH_VALIDATION_ERROR_KEY_USAGE;
        }
        return HX509_PATH_VALIDATION_OK;
    case HX509_PURPOSE_OCSP_SIGNING:
        if(!is_leaf)
        {
            return HX509_PATH_VALIDATION_OK;
        }
        if(key_usage_present
                && ((key_usage&(HX509_KEY_USAGE_DIGITAL_SIGNATURE|HX509_KEY_USAGE_NON_REPUDIATION))==0))
        {
            return HX509_PATH_VALIDATION_ERROR_KEY_USAGE;
        }
        if(eku_present && ((eku_flags&HX509_EKU_OCSP_SIGNING)==0))
        {
            return HX509_PATH_VALIDATION_ERROR_PURPOSE;
        }
        return HX509_PATH_VALIDATION_OK;
    default:
        break;
    }
    return HX509_PATH_VALIDATION_ERROR_PURPOSE;
}

static int hx509_path_validate_nodes(hx509_path_node_t *chain,size_t count,int64_t now,const hx509_path_validation_params_t *params)
{
    static const uint8_t oid_name_constraints[] = {0x55,0x1D,0x1E};
    static const uint8_t oid_subject_alt_name[] = {0x55,0x1D,0x11};
    for(size_t i=0; i<count; i++)
    {
        int status=HX509_PATH_VALIDATION_OK;
        if(!hx509_path_certificate_time_status(chain[i].der,chain[i].length,now,&status))
        {
            return HX509_PATH_VALIDATION_ERROR_INVALID;
        }
        if(status!=HX509_PATH_VALIDATION_OK)
        {
            return status;
        }
        if(i>0)
        {
            bool key_usage_present=false;
            uint16_t key_usage=0;
            if(!hx509_key_usage_get_status(chain[i].der,chain[i].length,&key_usage_present,&key_usage,NULL)
                    || (key_usage_present && ((key_usage&HX509_KEY_USAGE_KEY_CERT_SIGN)==0)))
            {
                return HX509_PATH_VALIDATION_ERROR_KEY_USAGE;
            }
        }
        if(!hx509_extensions_check_critical(chain[i].der,chain[i].length))
        {
            return HX509_PATH_VALIDATION_ERROR_CRITICAL_EXTENSION;
        }
        {
            const uint8_t *san=NULL;
            size_t san_length=0;
            bool has_san=false;
            if(!hx509_path_extension_get_ex(chain[i].der,chain[i].length,oid_subject_alt_name,sizeof(oid_subject_alt_name),&san,&san_length,&has_san))
            {
                return HX509_PATH_VALIDATION_ERROR_NAME_CONSTRAINTS;
            }
            if(has_san)
            {
                static const uint8_t empty_constraints[]={0x30,0x00};
                if(!hasn1_x509_name_constraints_check_ex(empty_constraints,sizeof(empty_constraints),san,san_length,NULL,0))
                {
                    return HX509_PATH_VALIDATION_ERROR_NAME_CONSTRAINTS;
                }
            }
        }
        if(params->purpose!=HX509_PURPOSE_ANY)
        {
            int purpose_status=hx509_path_check_purpose(chain[i].der,chain[i].length,(i==0),params->purpose);
            if(purpose_status!=HX509_PATH_VALIDATION_OK)
            {
                return purpose_status;
            }
        }
        if(i==0)
        {
            continue;
        }
        static const uint8_t oid_basic_constraints[] = {0x55,0x1D,0x13};
        bool is_ca=false;
        int path_length=-1;
        bool is_anchor=chain[i].anchor || hx509_path_is_anchor(chain[i].der,chain[i].length,params);
        if(is_anchor)
        {
            const uint8_t *basic_constraints=NULL;
            size_t basic_constraints_length=0;
            bool has_basic_constraints=false;
            if(!hx509_path_extension_get_ex(chain[i].der,chain[i].length,oid_basic_constraints,sizeof(oid_basic_constraints),
                                            &basic_constraints,&basic_constraints_length,&has_basic_constraints))
            {
                return HX509_PATH_VALIDATION_ERROR_INVALID;
            }
            if(has_basic_constraints
                    && !hx509_certificate_basic_constraints_get(chain[i].der,chain[i].length,&is_ca,&path_length))
            {
                return HX509_PATH_VALIDATION_ERROR_INVALID;
            }
        }
        else if(!hx509_certificate_basic_constraints_get(chain[i].der,chain[i].length,&is_ca,&path_length) || !is_ca)
        {
            return HX509_PATH_VALIDATION_ERROR_NOT_CA;
        }
        size_t ca_below=0;
        for(size_t j=1; j<i; j++)
        {
            if(!hx509_path_is_self_issued(chain[j].der,chain[j].length))
            {
                ca_below++;
            }
        }
        if((path_length>=0) && (path_length<(int)ca_below))
        {
            return HX509_PATH_VALIDATION_ERROR_PATH_LEN;
        }
        const uint8_t *constraints=NULL;
        size_t constraints_length=0;
        bool has_constraints=false;
        if(!hx509_path_extension_get_ex(chain[i].der,chain[i].length,oid_name_constraints,sizeof(oid_name_constraints),&constraints,&constraints_length,&has_constraints))
        {
            return HX509_PATH_VALIDATION_ERROR_NAME_CONSTRAINTS;
        }
        if(!has_constraints)
        {
            continue;
        }
        if(constraints_length==0)
        {
            return HX509_PATH_VALIDATION_ERROR_NAME_CONSTRAINTS;
        }
        for(size_t j=0; j<i; j++)
        {
            const uint8_t *alt_names=NULL;
            size_t alt_names_length=0;
            bool has_alt_names=false;
            if(!hx509_path_extension_get_ex(chain[j].der,chain[j].length,oid_subject_alt_name,sizeof(oid_subject_alt_name),&alt_names,&alt_names_length,&has_alt_names))
            {
                return HX509_PATH_VALIDATION_ERROR_NAME_CONSTRAINTS;
            }
            if(has_alt_names && (alt_names_length==0))
            {
                return HX509_PATH_VALIDATION_ERROR_NAME_CONSTRAINTS;
            }
            hasn1_file_pem_object_t subject_object;
            if(!hx509_path_certificate_get(chain[j].der,chain[j].length,&subject_object))
            {
                return HX509_PATH_VALIDATION_ERROR_INVALID;
            }
            if(!hasn1_x509_name_constraints_check_ex(constraints,constraints_length,
                    has_alt_names?alt_names:NULL,has_alt_names?alt_names_length:0,
                    subject_object.data.certificate.subject.data,subject_object.data.certificate.subject.length))
            {
                return HX509_PATH_VALIDATION_ERROR_NAME_CONSTRAINTS;
            }
        }
    }
    return HX509_PATH_VALIDATION_OK;
}

static bool hx509_path_get_spki(const uint8_t *der,size_t length,const uint8_t **spki,size_t *spki_length)
{
    hasn1_file_pem_object_t object;
    if(!hx509_path_certificate_get(der,length,&object))
    {
        return false;
    }
    *spki=object.data.certificate.subject_public_key_info.data;
    *spki_length=object.data.certificate.subject_public_key_info.length;
    return (*spki!=NULL) && (*spki_length>0);
}

static int hx509_path_check_revocation(const hx509_path_node_t *chain,size_t count,const hx509_path_validation_params_t *params)
{
    if(params->revocation_mode==HX509_REVOCATION_MODE_NONE)
    {
        return HX509_PATH_VALIDATION_OK;
    }
    int64_t validation_time=(params->validation_time!=0)?params->validation_time:hx509_time_now();
    for(size_t i=0; (i+1)<count; i++)
    {
        const uint8_t *issuer_spki=NULL;
        size_t issuer_spki_length=0;
        if(!hx509_path_get_spki(chain[i+1].der,chain[i+1].length,&issuer_spki,&issuer_spki_length))
        {
            return HX509_PATH_VALIDATION_ERROR_INVALID;
        }
        bool found=false;
        bool good=false;
        if((params->revocation_mode==HX509_REVOCATION_MODE_CRL) || (params->revocation_mode==HX509_REVOCATION_MODE_CRL_OR_OCSP))
        {
            for(size_t j=0; j<params->crl_count; j++)
            {
                bool revoked=false;
                bool base_checked=false;
                for(size_t k=0; k<params->delta_crl_count; k++)
                {
                    if(hx509_certificate_check_crl_delta_at(chain[i].der,chain[i].length,params->crls[j].der,params->crls[j].length,params->delta_crls[k].der,params->delta_crls[k].length,issuer_spki,issuer_spki_length,validation_time,&revoked))
                    {
                        found=true;
                        base_checked=true;
                        if(revoked)
                        {
                            return HX509_PATH_VALIDATION_ERROR_REVOKED;
                        }
                        good=true;
                        break;
                    }
                }
                if(good)
                {
                    break;
                }
                if(!base_checked && hx509_certificate_check_crl_at(chain[i].der,chain[i].length,params->crls[j].der,params->crls[j].length,issuer_spki,issuer_spki_length,validation_time,&revoked))
                {
                    found=true;
                    if(revoked)
                    {
                        return HX509_PATH_VALIDATION_ERROR_REVOKED;
                    }
                    good=true;
                    break;
                }
            }
        }
        if((!good) && ((params->revocation_mode==HX509_REVOCATION_MODE_OCSP) || (params->revocation_mode==HX509_REVOCATION_MODE_CRL_OR_OCSP)))
        {
            for(size_t j=0; j<params->ocsp_response_count; j++)
            {
                hx509_ocsp_cert_status_t status=HX509_OCSP_STATUS_UNKNOWN;
                if(hx509_certificate_check_ocsp_at(chain[i].der,chain[i].length,chain[i+1].der,chain[i+1].length,params->ocsp_responses[j].der,params->ocsp_responses[j].length,validation_time,&status))
                {
                    found=true;
                    if(status==HX509_OCSP_STATUS_REVOKED)
                    {
                        return HX509_PATH_VALIDATION_ERROR_REVOKED;
                    }
                    if(status==HX509_OCSP_STATUS_GOOD)
                    {
                        good=true;
                        break;
                    }
                }
            }
        }
        if((!found) || (!good))
        {
            if(!params->revocation_soft_fail)
            {
                return HX509_PATH_VALIDATION_ERROR_REVOCATION_UNKNOWN;
            }
        }
    }
    return HX509_PATH_VALIDATION_OK;
}

typedef struct
{
    const uint8_t *leaf;
    size_t leaf_length;
    const hx509_certificate_der_t *intermediates;
    size_t intermediate_count;
    const hx509_path_validation_params_t *params;
    hx509_path_node_t *chain;
    size_t max_depth;
} hx509_path_search_context_t;

static int hx509_path_try_chain(hx509_path_search_context_t *context,size_t count)
{
    if(count>(context->max_depth+1))
    {
        return HX509_PATH_VALIDATION_ERROR_DEPTH;
    }
    const uint8_t *current=context->chain[count-1].der;
    size_t current_length=context->chain[count-1].length;
    if(hx509_path_is_anchor(current,current_length,context->params))
    {
        int64_t now=(context->params->validation_time==0)?hx509_time_now():context->params->validation_time;
        int result=hx509_path_validate_nodes(context->chain,count,now,context->params);
        if(result!=HX509_PATH_VALIDATION_OK)
        {
            return result;
        }
        result=hx509_path_check_revocation(context->chain,count,context->params);
        if(result!=HX509_PATH_VALIDATION_OK)
        {
            return result;
        }
        return hx509_policy_process_path(context->chain,count,context->params);
    }

    hasn1_file_pem_object_t current_object;
    if(!hx509_path_certificate_get(current,current_length,&current_object))
    {
        return HX509_PATH_VALIDATION_ERROR_INVALID;
    }
    int best=HX509_PATH_VALIDATION_ERROR_ISSUER_NOT_FOUND;
    for(size_t i=0; i<context->intermediate_count; i++)
    {
        if(hx509_path_node_in_chain(context->chain,count,context->intermediates[i].der,context->intermediates[i].length))
        {
            continue;
        }
        hasn1_file_pem_object_t candidate;
        if(!hx509_path_certificate_get(context->intermediates[i].der,context->intermediates[i].length,&candidate))
        {
            continue;
        }
        if((candidate.data.certificate.subject.length!=current_object.data.certificate.issuer.length)
                || (memcmp(candidate.data.certificate.subject.data,current_object.data.certificate.issuer.data,current_object.data.certificate.issuer.length)!=0))
        {
            continue;
        }
        if(!hx509_path_issuer_ski_matches(current,current_length,context->intermediates[i].der,context->intermediates[i].length))
        {
            continue;
        }
        if(!hx509_path_verify_signature(current,current_length,context->intermediates[i].der,context->intermediates[i].length))
        {
            best=HX509_PATH_VALIDATION_ERROR_BAD_SIGNATURE;
            continue;
        }
        context->chain[count].der=context->intermediates[i].der;
        context->chain[count].length=context->intermediates[i].length;
        context->chain[count].anchor=false;
        int result=hx509_path_try_chain(context,count+1);
        if(result==HX509_PATH_VALIDATION_OK)
        {
            return HX509_PATH_VALIDATION_OK;
        }
        best=result;
    }
    for(size_t i=0; i<context->params->trust_anchor_count; i++)
    {
        const hx509_certificate_der_t *anchor=&context->params->trust_anchors[i];
        if(hx509_path_node_in_chain(context->chain,count,anchor->der,anchor->length))
        {
            continue;
        }
        hasn1_file_pem_object_t candidate;
        if(!hx509_path_certificate_get(anchor->der,anchor->length,&candidate))
        {
            continue;
        }
        if((candidate.data.certificate.subject.length!=current_object.data.certificate.issuer.length)
                || (memcmp(candidate.data.certificate.subject.data,current_object.data.certificate.issuer.data,current_object.data.certificate.issuer.length)!=0))
        {
            continue;
        }
        if(!hx509_path_issuer_ski_matches(current,current_length,anchor->der,anchor->length))
        {
            continue;
        }
        if(!hx509_path_verify_signature(current,current_length,anchor->der,anchor->length))
        {
            best=HX509_PATH_VALIDATION_ERROR_BAD_SIGNATURE;
            continue;
        }
        context->chain[count].der=anchor->der;
        context->chain[count].length=anchor->length;
        context->chain[count].anchor=true;
        int result=hx509_path_try_chain(context,count+1);
        if(result==HX509_PATH_VALIDATION_OK)
        {
            return HX509_PATH_VALIDATION_OK;
        }
        best=result;
    }
    return best;
}

hx509_path_validation_result_t hx509_path_validate(const uint8_t *cert_der,size_t cert_length,const hx509_certificate_der_t *intermediates,size_t intermediate_count,const hx509_path_validation_params_t *params)
{
    if((cert_der==NULL) || (params==NULL) || (params->trust_anchors==NULL) || (params->trust_anchor_count==0))
    {
        return HX509_PATH_VALIDATION_ERROR_INVALID;
    }
    size_t max_depth=(params->max_depth==0)?16:params->max_depth;
    hx509_path_node_t *chain=(hx509_path_node_t *)hmalloc(sizeof(hx509_path_node_t)*(max_depth+2));
    if(chain==NULL)
    {
        return HX509_PATH_VALIDATION_ERROR_INVALID;
    }
    memset(chain,0,sizeof(hx509_path_node_t)*(max_depth+2));
    hx509_path_search_context_t context;
    memset(&context,0,sizeof(context));
    context.leaf=cert_der;
    context.leaf_length=cert_length;
    context.intermediates=intermediates;
    context.intermediate_count=intermediate_count;
    context.params=params;
    context.chain=chain;
    context.max_depth=max_depth;
    chain[0].der=cert_der;
    chain[0].length=cert_length;
    chain[0].anchor=hx509_path_is_anchor(cert_der,cert_length,params);
    int result=hx509_path_try_chain(&context,1);
    hfree(chain);
    return (hx509_path_validation_result_t)result;
}
