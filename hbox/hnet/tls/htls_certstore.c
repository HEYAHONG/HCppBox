/***************************************************************
 * Name:      htls_certstore.c
 * Purpose:   实现htls证书存储
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls.c包含,不单独编译。 */
#include "htls_internal.h"

typedef struct
{
    htls_server_certificate_t config;
    htls_certificate_t *built_chain;
    size_t built_chain_count;
    uint8_t key_type;
} htls_certificate_store_entry_t;

struct htls_certificate_store
{
    htls_certificate_store_entry_t *entries;
    size_t entry_count;
    size_t entry_capacity;
    htls_certificate_t *ca_pool;
    size_t ca_count;
    size_t ca_capacity;
};

static bool htls_certificate_names_equal(const hasn1_file_pem_slice_t *a,const hasn1_file_pem_slice_t *b)
{
    if((a==NULL) || (b==NULL) || (a->data==NULL) || (b->data==NULL))
    {
        return false;
    }
    return (a->length==b->length) && (memcmp(a->data,b->data,a->length)==0);
}

static bool htls_certificate_names_get(const uint8_t *der,size_t length,hasn1_file_pem_slice_t *subject,hasn1_file_pem_slice_t *issuer)
{
    if((der==NULL) || (length==0) || (subject==NULL) || (issuer==NULL))
    {
        return false;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(der,length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    *subject=object.data.certificate.subject;
    *issuer=object.data.certificate.issuer;
    return true;
}

static uint8_t htls_certificate_key_type_from_config(const htls_server_certificate_t *certificate)
{
    if((certificate==NULL) || (certificate->certificate==NULL) || (certificate->certificate_length==0))
    {
        return 0;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(certificate->certificate,certificate->certificate_length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return 0;
    }
    const hasn1_file_pem_slice_t *spki=&object.data.certificate.subject_public_key_info;
    hasn1_file_pem_object_t key_object;
    if(!hasn1_file_pem_parse_object(spki->data,spki->length,"PUBLIC KEY",&key_object,NULL,NULL)
            || (key_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY))
    {
        return 0;
    }
    hasn1_file_pem_pkey_algorithm_t algorithm_type=key_object.data.pkey.algorithm_type;
    if(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
    {
        htls_rsa_pss_info_t pss;
        memset(&pss,0,sizeof(pss));
        if(htls_pss_info_from_algorithm(&key_object.data.pkey.algorithm,&pss))
        {
            return HTLS_CERTIFICATE_KEY_MASK_RSA_PSS;
        }
        return HTLS_CERTIFICATE_KEY_MASK_RSA;
    }
    if(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_EC)
    {
        return HTLS_CERTIFICATE_KEY_MASK_EC;
    }
    if(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519)
    {
        return HTLS_CERTIFICATE_KEY_MASK_ED25519;
    }
    if(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED448)
    {
        return HTLS_CERTIFICATE_KEY_MASK_ED448;
    }
    return 0;
}

htls_certificate_store_t *htls_certificate_store_create(size_t capacity)
{
    if(capacity==0)
    {
        capacity=4;
    }
    htls_certificate_store_t *store=(htls_certificate_store_t *)hmalloc(sizeof(htls_certificate_store_t));
    if(store==NULL)
    {
        return NULL;
    }
    memset(store,0,sizeof(*store));
    store->entries=(htls_certificate_store_entry_t *)hmalloc(capacity*sizeof(htls_certificate_store_entry_t));
    if(store->entries==NULL)
    {
        hfree(store);
        return NULL;
    }
    memset(store->entries,0,capacity*sizeof(htls_certificate_store_entry_t));
    store->entry_capacity=capacity;
    return store;
}

void htls_certificate_store_free(htls_certificate_store_t *store)
{
    if(store==NULL)
    {
        return;
    }
    if(store->entries!=NULL)
    {
        for(size_t i=0; i<store->entry_count; i++)
        {
            if(store->entries[i].built_chain!=NULL)
            {
                hfree(store->entries[i].built_chain);
                store->entries[i].built_chain=NULL;
            }
        }
        htls_secure_zero(store->entries,store->entry_capacity*sizeof(htls_certificate_store_entry_t));
        hfree(store->entries);
    }
    if(store->ca_pool!=NULL)
    {
        htls_secure_zero(store->ca_pool,store->ca_capacity*sizeof(htls_certificate_t));
        hfree(store->ca_pool);
    }
    htls_secure_zero(store,sizeof(*store));
    hfree(store);
}

bool htls_certificate_store_add_ca(htls_certificate_store_t *store,const uint8_t *ca_certificate,size_t ca_certificate_length)
{
    if((store==NULL) || (ca_certificate==NULL) || (ca_certificate_length==0))
    {
        return false;
    }
    if(store->ca_count>=store->ca_capacity)
    {
        size_t new_capacity=store->ca_capacity+4;
        htls_certificate_t *new_pool=(htls_certificate_t *)hmalloc(new_capacity*sizeof(htls_certificate_t));
        if(new_pool==NULL)
        {
            return false;
        }
        if(store->ca_pool!=NULL)
        {
            memcpy(new_pool,store->ca_pool,store->ca_count*sizeof(htls_certificate_t));
            hfree(store->ca_pool);
        }
        store->ca_pool=new_pool;
        store->ca_capacity=new_capacity;
    }
    store->ca_pool[store->ca_count].der=ca_certificate;
    store->ca_pool[store->ca_count].length=ca_certificate_length;
    store->ca_count++;
    return true;
}

bool htls_certificate_store_add_server_certificate(htls_certificate_store_t *store,const htls_server_certificate_t *certificate)
{
    if((store==NULL) || (certificate==NULL) || (certificate->certificate==NULL) || (certificate->certificate_length==0))
    {
        return false;
    }
    if(store->entry_count>=store->entry_capacity)
    {
        size_t new_capacity=store->entry_capacity+4;
        htls_certificate_store_entry_t *new_entries=(htls_certificate_store_entry_t *)hmalloc(new_capacity*sizeof(htls_certificate_store_entry_t));
        if(new_entries==NULL)
        {
            return false;
        }
        if(store->entries!=NULL)
        {
            memcpy(new_entries,store->entries,store->entry_count*sizeof(htls_certificate_store_entry_t));
            hfree(store->entries);
        }
        store->entries=new_entries;
        store->entry_capacity=new_capacity;
    }
    htls_certificate_store_entry_t *entry=&store->entries[store->entry_count];
    memset(entry,0,sizeof(*entry));
    entry->config=*certificate;
    entry->built_chain=NULL;
    entry->built_chain_count=0;
    entry->key_type=htls_certificate_key_type_from_config(certificate);
    store->entry_count++;
    return true;
}

static bool htls_certificate_store_build_entry_chain(htls_certificate_store_t *store,htls_certificate_store_entry_t *entry)
{
    if((entry->built_chain==NULL)
            && (entry->config.certificate_chain!=NULL)
            && (entry->config.certificate_chain_count>0))
    {
        /* 调用方已提供证书链,直接使用。 */
        return true;
    }
    if(entry->built_chain!=NULL)
    {
        hfree(entry->built_chain);
        entry->built_chain=NULL;
    }
    entry->config.certificate_chain=NULL;
    entry->config.certificate_chain_count=0;
    size_t max_chain=store->ca_count+1;
    if(max_chain>8)
    {
        max_chain=8;
    }
    htls_certificate_t *chain=(htls_certificate_t *)hmalloc(max_chain*sizeof(htls_certificate_t));
    if(chain==NULL)
    {
        return false;
    }
    memset(chain,0,max_chain*sizeof(htls_certificate_t));
    chain[0].der=entry->config.certificate;
    chain[0].length=entry->config.certificate_length;
    size_t chain_count=1;
    const uint8_t *current_der=entry->config.certificate;
    size_t current_length=entry->config.certificate_length;
    for(size_t depth=0; (depth<store->ca_count) && (chain_count<max_chain); depth++)
    {
        hasn1_file_pem_slice_t current_subject;
        hasn1_file_pem_slice_t current_issuer;
        if(!htls_certificate_names_get(current_der,current_length,&current_subject,&current_issuer))
        {
            break;
        }
        if(htls_certificate_names_equal(&current_subject,&current_issuer))
        {
            break;
        }
        const htls_certificate_t *issuer_certificate=NULL;
        for(size_t i=0; i<store->ca_count; i++)
        {
            hasn1_file_pem_slice_t ca_subject;
            hasn1_file_pem_slice_t ca_issuer;
            if(!htls_certificate_names_get(store->ca_pool[i].der,store->ca_pool[i].length,&ca_subject,&ca_issuer))
            {
                continue;
            }
            if(htls_certificate_names_equal(&ca_subject,&current_issuer))
            {
                issuer_certificate=&store->ca_pool[i];
                break;
            }
        }
        if(issuer_certificate==NULL)
        {
            break;
        }
        hasn1_file_pem_slice_t issuer_subject;
        hasn1_file_pem_slice_t issuer_issuer;
        if(!htls_certificate_names_get(issuer_certificate->der,issuer_certificate->length,&issuer_subject,&issuer_issuer))
        {
            break;
        }
        if(htls_certificate_names_equal(&issuer_subject,&issuer_issuer))
        {
            /* 不发送自签名根证书 */
            break;
        }
        chain[chain_count].der=issuer_certificate->der;
        chain[chain_count].length=issuer_certificate->length;
        chain_count++;
        current_der=issuer_certificate->der;
        current_length=issuer_certificate->length;
    }
    entry->built_chain=chain;
    entry->built_chain_count=chain_count;
    entry->config.certificate_chain=chain;
    entry->config.certificate_chain_count=chain_count;
    return true;
}

bool htls_certificate_store_build_chains(htls_certificate_store_t *store)
{
    if(store==NULL)
    {
        return false;
    }
    for(size_t i=0; i<store->entry_count; i++)
    {
        if(!htls_certificate_store_build_entry_chain(store,&store->entries[i]))
        {
            return false;
        }
    }
    return true;
}

size_t htls_certificate_store_count(const htls_certificate_store_t *store)
{
    if(store==NULL)
    {
        return 0;
    }
    return store->entry_count;
}

static bool htls_ascii_case_equal(const char *a,const char *b,size_t length)
{
    for(size_t i=0; i<length; i++)
    {
        char ca=a[i];
        char cb=b[i];
        if((ca>='A') && (ca<='Z'))
        {
            ca=(char)(ca-'A'+'a');
        }
        if((cb>='A') && (cb<='Z'))
        {
            cb=(char)(cb-'A'+'a');
        }
        if(ca!=cb)
        {
            return false;
        }
    }
    return true;
}

static bool htls_certificate_name_matches(const char *pattern,const char *server_name)
{
    if((pattern==NULL) || (server_name==NULL))
    {
        return false;
    }
    size_t pattern_length=strlen(pattern);
    size_t name_length=strlen(server_name);
    if((pattern_length>2) && (pattern[0]=='*') && (pattern[1]=='.'))
    {
        /* 通配符只匹配一个标签。 */
        const char *suffix=pattern+1;
        size_t suffix_length=pattern_length-1;
        if(name_length<=suffix_length)
        {
            return false;
        }
        size_t label_length=name_length-suffix_length;
        if(!htls_ascii_case_equal(server_name+label_length,suffix,suffix_length))
        {
            return false;
        }
        return memchr(server_name,'.',label_length)==NULL;
    }
    return (pattern_length==name_length)
           && htls_ascii_case_equal(pattern,server_name,name_length);
}

static bool htls_certificate_store_entry_matches(const htls_certificate_store_entry_t *entry,uint8_t key_types)
{
    if(key_types==0)
    {
        return true;
    }
    if(entry->key_type==0)
    {
        return false;
    }
    return (entry->key_type & key_types)!=0;
}

const htls_server_certificate_t *htls_certificate_store_select_ex(const htls_certificate_store_t *store,const char *server_name,uint8_t key_types)
{
    if((store==NULL) || (store->entry_count==0))
    {
        return NULL;
    }
    if((server_name!=NULL) && (server_name[0]!='\0'))
    {
        bool has_name_match=false;
        for(size_t i=0; i<store->entry_count; i++)
        {
            if((store->entries[i].config.server_name!=NULL)
                    && htls_certificate_name_matches(store->entries[i].config.server_name,server_name))
            {
                has_name_match=true;
                if(htls_certificate_store_entry_matches(&store->entries[i],key_types))
                {
                    return &store->entries[i].config;
                }
            }
        }
        if(has_name_match)
        {
            /* 有匹配名称但不兼容客户端能力,不再回退到其他名称的默认证书。 */
            return NULL;
        }
    }
    for(size_t i=0; i<store->entry_count; i++)
    {
        if((store->entries[i].config.server_name==NULL)
                && htls_certificate_store_entry_matches(&store->entries[i],key_types))
        {
            return &store->entries[i].config;
        }
    }
    return NULL;
}

const htls_server_certificate_t *htls_certificate_store_select(const htls_certificate_store_t *store,const char *server_name)
{
    return htls_certificate_store_select_ex(store,server_name,0);
}
