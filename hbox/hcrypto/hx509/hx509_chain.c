/***************************************************************
 * Name:      hx509_chain.c
 * Purpose:   实现证书链验证
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hx509.h"
#include "../../hdefaults.h"
#include "../hasn1.h"

typedef struct
{
    const uint8_t *der;
    size_t length;
    hasn1_file_pem_slice_t subject;
    hasn1_file_pem_slice_t subject_public_key_info;
}   hx509_chain_candidate_t;

static bool hx509_slice_equals(const hasn1_file_pem_slice_t *left,const hasn1_file_pem_slice_t *right)
{
    if((left==NULL) || (right==NULL))
    {
        return false;
    }
    return (left->length==right->length)
           && (left->data!=NULL)
           && (right->data!=NULL)
           && (memcmp(left->data,right->data,left->length)==0);
}

bool hx509_certificate_verify_chain(const uint8_t *cert_der,size_t cert_length,const hx509_certificate_der_t *ca_certificates,size_t ca_count)
{
    if((cert_der==NULL) || (cert_length==0))
    {
        return false;
    }
    if((ca_certificates==NULL) || (ca_count==0))
    {
        return hx509_certificate_verify_self(cert_der,cert_length);
    }

    hx509_chain_candidate_t *candidates=(hx509_chain_candidate_t *)hmalloc(sizeof(hx509_chain_candidate_t)*ca_count);
    if(candidates==NULL)
    {
        return false;
    }
    memset(candidates,0,sizeof(hx509_chain_candidate_t)*ca_count);

    bool ok=false;
    bool candidates_ok=true;
    for(size_t i=0; i<ca_count; i++)
    {
        candidates[i].der=ca_certificates[i].der;
        candidates[i].length=ca_certificates[i].length;
        if((candidates[i].der==NULL) || (candidates[i].length==0))
        {
            candidates_ok=false;
            break;
        }
        hasn1_file_pem_object_t object;
        if(!hasn1_file_pem_parse_object(candidates[i].der,candidates[i].length,"CERTIFICATE",&object,NULL,NULL)
                || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
        {
            candidates_ok=false;
            break;
        }
        candidates[i].subject=object.data.certificate.subject;
        candidates[i].subject_public_key_info=object.data.certificate.subject_public_key_info;
    }

    if(candidates_ok)
    {
        const uint8_t *current_der=cert_der;
        size_t current_length=cert_length;
        for(size_t depth=0; depth<=ca_count; depth++)
        {
            hasn1_file_pem_object_t current;
            if(!hasn1_file_pem_parse_object(current_der,current_length,"CERTIFICATE",&current,NULL,NULL)
                    || (current.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
            {
                break;
            }

            if(hx509_slice_equals(&current.data.certificate.issuer,&current.data.certificate.subject))
            {
                bool trusted=(depth>0);
                if(depth==0)
                {
                    /*
                     * 叶证书自签名时,需要CA列表为空或叶证书本身在CA列表中。
                     */
                    trusted=(ca_count==0);
                    for(size_t i=0; (i<ca_count) && (!trusted); i++)
                    {
                        trusted=(candidates[i].length==current_length)
                                && (memcmp(candidates[i].der,current_der,current_length)==0);
                    }
                }
                ok=trusted && hx509_certificate_verify_self(current_der,current_length);
                break;
            }

            hx509_chain_candidate_t *issuer=NULL;
            for(size_t i=0; i<ca_count; i++)
            {
                if(hx509_slice_equals(&current.data.certificate.issuer,&candidates[i].subject))
                {
                    issuer=&candidates[i];
                    break;
                }
            }
            if(issuer==NULL)
            {
                break;
            }
            if(!hx509_certificate_verify(current_der,current_length,issuer->subject_public_key_info.data,issuer->subject_public_key_info.length))
            {
                break;
            }
            current_der=issuer->der;
            current_length=issuer->length;
        }
    }

    hfree(candidates);
    return ok;
}

