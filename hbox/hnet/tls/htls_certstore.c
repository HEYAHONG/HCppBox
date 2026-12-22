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
    htls_server_certificate_t htls_tls_config;
    htls_certificate_t *built_chain;
    size_t built_chain_count;
    uint16_t key_type;
    uint8_t ec_curve_class;
    uint8_t gost_curve;
    uint8_t priority;
    uint16_t pq_scheme;
} htls_certificate_store_entry_t;

struct htls_certificate_store
{
    htls_certificate_store_entry_t **htls_tls_entries;
    size_t entry_count;
    size_t entry_capacity;
    htls_certificate_t *ca_pool;
    size_t ca_count;
    size_t ca_capacity;
    htls_lock_callback_t lock_callback;
    htls_unlock_callback_t unlock_callback;
    void *lock_usr;
};

static int h_htls_certificate_store_lock(const htls_certificate_store_t *store)
{
    if(store==NULL)
    {
        return 0;
    }
    return htls_lock_acquire(store->lock_callback,store->unlock_callback,store->lock_usr);
}

static void h_htls_certificate_store_unlock(int lock_token,const htls_certificate_store_t *store)
{
    if((lock_token==0) || (store==NULL))
    {
        return;
    }
    htls_lock_release(lock_token,store->unlock_callback,store->lock_usr);
}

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

static bool htls_certificate_spki_oid_is_hss_lms(const hasn1_file_pem_slice_t *algorithm)
{
    static const uint8_t hss_lms_oid[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x03,0x11};
    if((algorithm==NULL) || (algorithm->data==NULL) || (algorithm->length<2))
    {
        return false;
    }
    hasn1_ber_type_t type;
    hasn1_ber_length_t ber_length;
    size_t type_length=hasn1_ber_type_get(&type,algorithm->data,algorithm->length);
    size_t length_length=hasn1_ber_length_get(&ber_length,algorithm->data,algorithm->length);
    if((type_length==0) || (length_length==0) || ((type_length+length_length)>algorithm->length))
    {
        return false;
    }
    size_t offset=type_length+length_length;
    hasn1_ber_type_t oid_type;
    hasn1_ber_length_t oid_length;
    size_t oid_type_length=hasn1_ber_type_get(&oid_type,algorithm->data+offset,algorithm->length-offset);
    size_t oid_length_length=hasn1_ber_length_get(&oid_length,algorithm->data+offset,algorithm->length-offset);
    if((oid_type_length==0) || (oid_length_length==0))
    {
        return false;
    }
    size_t oid_header=oid_type_length+oid_length_length;
    if((oid_length.length!=sizeof(hss_lms_oid)) || ((offset+oid_header+sizeof(hss_lms_oid))>algorithm->length))
    {
        return false;
    }
    return memcmp(algorithm->data+offset+oid_header,hss_lms_oid,sizeof(hss_lms_oid))==0;
}

static htls_hsm_stateful_algorithm_t htls_certificate_infer_stateful_algorithm(const hasn1_file_pem_object_t *key_object)
{
    const uint8_t *public_key=NULL;
    size_t public_key_length=0;
    if((key_object==NULL)
            || !htls_bit_string_value(&key_object->data.pkey.public_key,&public_key,&public_key_length)
            || (public_key==NULL) || (public_key_length<4))
    {
        return HTLS_HSM_STATEFUL_NONE;
    }
    uint32_t first=((uint32_t)public_key[0]<<24)|((uint32_t)public_key[1]<<16)
                   |((uint32_t)public_key[2]<<8)|(uint32_t)public_key[3];
    if((public_key_length==(HXMSS_OID_BYTES+64U)) || (public_key_length==(HXMSS_OID_BYTES+128U)))
    {
        if(hxmss_oid_is_supported(first))
        {
            return HTLS_HSM_STATEFUL_XMSS;
        }
    }
    if(public_key_length>=8)
    {
        hlms_params_t lms;
        uint32_t second=((uint32_t)public_key[4]<<24)|((uint32_t)public_key[5]<<16)
                        |((uint32_t)public_key[6]<<8)|public_key[7];
        if(hlms_params_init(&lms,first,second)
                && (hlms_public_key_size(&lms)==public_key_length))
        {
            return HTLS_HSM_STATEFUL_LMS;
        }
        if((public_key_length>=12) && (first>=1U) && (first<=HLMS_MAX_LEVELS)
                && hlms_params_init(&lms,second,
                        ((uint32_t)public_key[8]<<24)|((uint32_t)public_key[9]<<16)|((uint32_t)public_key[10]<<8)|public_key[11]))
        {
            return HTLS_HSM_STATEFUL_HSS;
        }
    }
    return HTLS_HSM_STATEFUL_NONE;
}

static uint16_t htls_certificate_stateful_key_mask(htls_hsm_stateful_algorithm_t algorithm)
{
    switch(algorithm)
    {
    case HTLS_HSM_STATEFUL_LMS:
        return HTLS_CERTIFICATE_KEY_MASK_STATEFUL_LMS;
    case HTLS_HSM_STATEFUL_HSS:
        return HTLS_CERTIFICATE_KEY_MASK_STATEFUL_HSS;
    case HTLS_HSM_STATEFUL_XMSS:
        return HTLS_CERTIFICATE_KEY_MASK_STATEFUL_XMSS;
    default:
        break;
    }
    return HTLS_CERTIFICATE_KEY_MASK_STATEFUL;
}

static uint16_t htls_certificate_key_type_from_config(const htls_server_certificate_t *certificate,uint16_t *pq_scheme,
        htls_hsm_stateful_algorithm_t *stateful_algorithm)
{
    if(pq_scheme!=NULL)
    {
        *pq_scheme=0;
    }
    if(stateful_algorithm!=NULL)
    {
        *stateful_algorithm=HTLS_HSM_STATEFUL_NONE;
    }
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
    if(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_DH)
    {
        return HTLS_CERTIFICATE_KEY_MASK_DH;
    }
    if((algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_256)
            || (algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512))
    {
        return HTLS_CERTIFICATE_KEY_MASK_GOST;
    }
    htls_pq_signature_algorithm_t pq_algorithm=htls_pq_from_asn1_pkey(algorithm_type);
    if(pq_algorithm!=HTLS_PQ_SIGNATURE_ALGORITHM_NONE)
    {
        if(pq_scheme!=NULL)
        {
            *pq_scheme=htls_pq_tls_scheme(pq_algorithm);
        }
        return HTLS_CERTIFICATE_KEY_MASK_PQ;
    }
    bool configured_stateful=(certificate->hsm_key!=NULL) && (certificate->hsm_stateful_algorithm!=HTLS_HSM_STATEFUL_NONE);
    bool spki_stateful=htls_certificate_spki_oid_is_hss_lms(&key_object.data.pkey.algorithm);
    if(configured_stateful || spki_stateful)
    {
        htls_hsm_stateful_algorithm_t algorithm=certificate->hsm_stateful_algorithm;
        if((algorithm!=HTLS_HSM_STATEFUL_LMS) && (algorithm!=HTLS_HSM_STATEFUL_HSS)
                && (algorithm!=HTLS_HSM_STATEFUL_XMSS))
        {
            algorithm=htls_certificate_infer_stateful_algorithm(&key_object);
        }
        if(stateful_algorithm!=NULL)
        {
            *stateful_algorithm=algorithm;
        }
        return htls_certificate_stateful_key_mask(algorithm);
    }
    return 0;
}

static uint8_t htls_certificate_ec_curve_class_from_config(const htls_server_certificate_t *certificate)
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
            || (key_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY)
            || (key_object.data.pkey.algorithm_type!=HASN1_FILE_PEM_PKEY_ALGORITHM_EC))
    {
        return 0;
    }
    static const uint8_t bp256[]={0x2B,0x24,0x03,0x03,0x02,0x08,0x01,0x01,0x07};
    static const uint8_t bp384[]={0x2B,0x24,0x03,0x03,0x02,0x08,0x01,0x01,0x0B};
    static const uint8_t bp512[]={0x2B,0x24,0x03,0x03,0x02,0x08,0x01,0x01,0x0D};
    const uint8_t *algorithm=key_object.data.pkey.algorithm.data;
    size_t algorithm_length=key_object.data.pkey.algorithm.length;
    for(size_t i=0; (algorithm!=NULL) && ((i+sizeof(bp256))<=algorithm_length); i++)
    {
        if(memcmp(algorithm+i,bp256,sizeof(bp256))==0)
        {
            return 1;
        }
        if(memcmp(algorithm+i,bp384,sizeof(bp384))==0)
        {
            return 2;
        }
        if(memcmp(algorithm+i,bp512,sizeof(bp512))==0)
        {
            return 3;
        }
    }
    return 0;
}

static bool htls_certificate_gost_curve_from_config(const htls_server_certificate_t *certificate,uint8_t *gost_curve)
{
    if((certificate==NULL) || (gost_curve==NULL)
            || (certificate->certificate==NULL) || (certificate->certificate_length==0))
    {
        return false;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(certificate->certificate,certificate->certificate_length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    const hasn1_file_pem_slice_t *spki=&object.data.certificate.subject_public_key_info;
    hasn1_file_pem_object_t key_object;
    if(!hasn1_file_pem_parse_object(spki->data,spki->length,"PUBLIC KEY",&key_object,NULL,NULL)
            || (key_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY))
    {
        return false;
    }
    bool is512=false;
    if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_256)
    {
        is512=false;
    }
    else if(key_object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512)
    {
        is512=true;
    }
    else
    {
        return false;
    }
    uint8_t curve=0;
    uint8_t public_key[128];
    size_t public_key_length=0;
    if(!htls_gost_parse_spki(spki->data,spki->length,&curve,public_key,&public_key_length))
    {
        return false;
    }
    const hgost_curve_t *curve_info=htls_gost_curve_from_index(curve);
    if((curve_info==NULL) || (curve_info->bytes!=(is512?64u:32u)))
    {
        return false;
    }
    *gost_curve=curve;
    return true;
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
    store->htls_tls_entries=(htls_certificate_store_entry_t **)hmalloc(capacity*sizeof(htls_certificate_store_entry_t *));
    if(store->htls_tls_entries==NULL)
    {
        hfree(store);
        return NULL;
    }
    memset(store->htls_tls_entries,0,capacity*sizeof(htls_certificate_store_entry_t *));
    store->entry_capacity=capacity;
    return store;
}

static void h_htls_certificate_store_free(htls_certificate_store_t *store)
{
    if(store==NULL)
    {
        return;
    }
    if(store->htls_tls_entries!=NULL)
    {
        for(size_t i=0; i<store->entry_count; i++)
        {
            htls_certificate_store_entry_t *entry=store->htls_tls_entries[i];
            if(entry==NULL)
            {
                continue;
            }
            if(entry->built_chain!=NULL)
            {
                hfree(entry->built_chain);
                entry->built_chain=NULL;
            }
            htls_secure_zero(entry,sizeof(*entry));
            hfree(entry);
            store->htls_tls_entries[i]=NULL;
        }
        htls_secure_zero(store->htls_tls_entries,store->entry_capacity*sizeof(htls_certificate_store_entry_t *));
        hfree(store->htls_tls_entries);
    }
    if(store->ca_pool!=NULL)
    {
        htls_secure_zero(store->ca_pool,store->ca_capacity*sizeof(htls_certificate_t));
        hfree(store->ca_pool);
    }
    htls_secure_zero(store,sizeof(*store));
    hfree(store);
}

void htls_certificate_store_free(htls_certificate_store_t *store)
{
    if(store==NULL)
    {
        return;
    }
    htls_lock_callback_t unlock_callback=store->unlock_callback;
    void *lock_usr=store->lock_usr;
    int lock_token=htls_lock_acquire(store->lock_callback,store->unlock_callback,store->lock_usr);
    h_htls_certificate_store_free(store);
    htls_lock_release(lock_token,unlock_callback,lock_usr);
}

void htls_certificate_store_set_lock(htls_certificate_store_t *store,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr)
{
    if(store==NULL)
    {
        return;
    }
    htls_unlock_callback_t old_unlock=store->unlock_callback;
    void *old_usr=store->lock_usr;
    int lock_token=htls_lock_acquire(store->lock_callback,store->unlock_callback,store->lock_usr);
    store->lock_callback=lock_callback;
    store->unlock_callback=unlock_callback;
    store->lock_usr=usr;
    htls_lock_release(lock_token,old_unlock,old_usr);
}

static bool h_htls_certificate_store_add_ca(htls_certificate_store_t *store,const uint8_t *ca_certificate,size_t ca_certificate_length)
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

bool htls_certificate_store_add_ca(htls_certificate_store_t *store,const uint8_t *ca_certificate,size_t ca_certificate_length)
{
    int lock_token=h_htls_certificate_store_lock(store);
    bool ok=h_htls_certificate_store_add_ca(store,ca_certificate,ca_certificate_length);
    h_htls_certificate_store_unlock(lock_token,store);
    return ok;
}

static bool htls_certificate_store_add_server_certificate_internal(htls_certificate_store_t *store,const htls_server_certificate_t *certificate,uint8_t priority)
{
    if((store==NULL) || (certificate==NULL) || (certificate->certificate==NULL) || (certificate->certificate_length==0))
    {
        return false;
    }
    if(store->entry_count>=store->entry_capacity)
    {
        size_t new_capacity=store->entry_capacity+4;
        htls_certificate_store_entry_t **new_entries=(htls_certificate_store_entry_t **)hmalloc(new_capacity*sizeof(htls_certificate_store_entry_t *));
        if(new_entries==NULL)
        {
            return false;
        }
        memset(new_entries,0,new_capacity*sizeof(htls_certificate_store_entry_t *));
        if(store->htls_tls_entries!=NULL)
        {
            memcpy(new_entries,store->htls_tls_entries,store->entry_count*sizeof(htls_certificate_store_entry_t *));
            hfree(store->htls_tls_entries);
        }
        store->htls_tls_entries=new_entries;
        store->entry_capacity=new_capacity;
    }
    htls_certificate_store_entry_t *entry=(htls_certificate_store_entry_t *)hmalloc(sizeof(htls_certificate_store_entry_t));
    if(entry==NULL)
    {
        return false;
    }
    memset(entry,0,sizeof(*entry));
    entry->htls_tls_config=*certificate;
    entry->built_chain=NULL;
    entry->built_chain_count=0;
    uint16_t pq_scheme=0;
    htls_hsm_stateful_algorithm_t stateful_algorithm=HTLS_HSM_STATEFUL_NONE;
    entry->key_type=htls_certificate_key_type_from_config(certificate,&pq_scheme,&stateful_algorithm);
    if(stateful_algorithm!=HTLS_HSM_STATEFUL_NONE)
    {
        entry->htls_tls_config.hsm_stateful_algorithm=stateful_algorithm;
    }
    entry->ec_curve_class=htls_certificate_ec_curve_class_from_config(certificate);
    entry->gost_curve=0xFF;
    if((entry->key_type&HTLS_CERTIFICATE_KEY_MASK_GOST)!=0)
    {
        uint8_t gost_curve=0;
        if(htls_certificate_gost_curve_from_config(certificate,&gost_curve))
        {
            entry->gost_curve=gost_curve;
        }
    }
    entry->priority=priority;
    entry->pq_scheme=pq_scheme;
    store->htls_tls_entries[store->entry_count]=entry;
    store->entry_count++;
    return true;
}

bool htls_certificate_store_add_server_certificate(htls_certificate_store_t *store,const htls_server_certificate_t *certificate)
{
    int lock_token=h_htls_certificate_store_lock(store);
    bool ok=htls_certificate_store_add_server_certificate_internal(store,certificate,0);
    h_htls_certificate_store_unlock(lock_token,store);
    return ok;
}

static bool htls_certificate_store_build_entry_chain(htls_certificate_store_t *store,htls_certificate_store_entry_t *entry)
{
    if((entry->built_chain==NULL)
            && (entry->htls_tls_config.certificate_chain!=NULL)
            && (entry->htls_tls_config.certificate_chain_count>0))
    {
        /* 调用方已提供证书链,直接使用。 */
        return true;
    }
    if(entry->built_chain!=NULL)
    {
        hfree(entry->built_chain);
        entry->built_chain=NULL;
    }
    entry->htls_tls_config.certificate_chain=NULL;
    entry->htls_tls_config.certificate_chain_count=0;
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
    chain[0].der=entry->htls_tls_config.certificate;
    chain[0].length=entry->htls_tls_config.certificate_length;
    size_t chain_count=1;
    const uint8_t *current_der=entry->htls_tls_config.certificate;
    size_t current_length=entry->htls_tls_config.certificate_length;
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
    entry->htls_tls_config.certificate_chain=chain;
    entry->htls_tls_config.certificate_chain_count=chain_count;
    return true;
}

static bool h_htls_certificate_store_build_chains(htls_certificate_store_t *store)
{
    if(store==NULL)
    {
        return false;
    }
    for(size_t i=0; i<store->entry_count; i++)
    {
        htls_certificate_store_entry_t *entry=store->htls_tls_entries[i];
        if((entry==NULL) || !htls_certificate_store_build_entry_chain(store,entry))
        {
            return false;
        }
    }
    return true;
}

bool htls_certificate_store_build_chains(htls_certificate_store_t *store)
{
    int lock_token=h_htls_certificate_store_lock(store);
    bool ok=h_htls_certificate_store_build_chains(store);
    h_htls_certificate_store_unlock(lock_token,store);
    return ok;
}

size_t htls_certificate_store_count(const htls_certificate_store_t *store)
{
    int lock_token=h_htls_certificate_store_lock(store);
    size_t count=(store!=NULL)?store->entry_count:0;
    h_htls_certificate_store_unlock(lock_token,store);
    return count;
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

static bool htls_certificate_store_entry_matches(const htls_certificate_store_entry_t *entry,uint16_t key_types,uint8_t ec_capabilities,uint8_t gost_capabilities,const uint16_t *pq_schemes,size_t pq_scheme_count)
{
    if((key_types!=0) && ((entry->key_type==0) || ((entry->key_type & key_types)==0)))
    {
        return false;
    }
    if((entry->key_type&HTLS_CERTIFICATE_KEY_MASK_GOST)!=0)
    {
        if((entry->gost_curve>(uint8_t)HGOST_CURVE_GC512_TEST)
                || ((gost_capabilities!=0) && ((gost_capabilities&(uint8_t)(1u<<entry->gost_curve))==0)))
        {
            return false;
        }
    }
    if((pq_schemes!=NULL) && ((entry->key_type & HTLS_CERTIFICATE_KEY_MASK_PQ)!=0))
    {
        bool offered=false;
        for(size_t i=0; i<pq_scheme_count; i++)
        {
            if(pq_schemes[i]==entry->pq_scheme)
            {
                offered=true;
                break;
            }
        }
        if(!offered)
        {
            return false;
        }
    }
    if((ec_capabilities!=0) && ((entry->key_type & HTLS_CERTIFICATE_KEY_MASK_EC)!=0))
    {
        switch(entry->ec_curve_class)
        {
        case 1:
            return (ec_capabilities & HTLS_EC_SIG_CAP_BRAINPOOL256)!=0;
        case 2:
            return (ec_capabilities & HTLS_EC_SIG_CAP_BRAINPOOL384)!=0;
        case 3:
            return (ec_capabilities & HTLS_EC_SIG_CAP_BRAINPOOL512)!=0;
        default:
            return (ec_capabilities & HTLS_EC_SIG_CAP_GENERIC)!=0;
        }
    }
    return true;
}

static const htls_server_certificate_t *htls_certificate_store_select_impl(const htls_certificate_store_t *store,const char *server_name,uint16_t key_types,uint8_t ec_capabilities,uint8_t gost_capabilities,const uint16_t *pq_schemes,size_t pq_scheme_count)
{
    if((store==NULL) || (store->entry_count==0))
    {
        return NULL;
    }
    /* 运行期重载条目优先（最新优先）；普通add仍保持先添加优先。 */
    if((server_name!=NULL) && (server_name[0]!='\0'))
    {
        for(size_t i=store->entry_count; i>0; i--)
        {
            const htls_certificate_store_entry_t *entry=store->htls_tls_entries[i-1];
            if((entry!=NULL) && (entry->priority!=0)
                    && (entry->htls_tls_config.server_name!=NULL)
                    && htls_certificate_name_matches(entry->htls_tls_config.server_name,server_name)
                    && htls_certificate_store_entry_matches(entry,key_types,ec_capabilities,gost_capabilities,pq_schemes,pq_scheme_count))
            {
                return &entry->htls_tls_config;
            }
        }
    }
    for(size_t i=store->entry_count; i>0; i--)
    {
        const htls_certificate_store_entry_t *entry=store->htls_tls_entries[i-1];
        if((entry!=NULL) && (entry->priority!=0)
                && (entry->htls_tls_config.server_name==NULL)
                && htls_certificate_store_entry_matches(entry,key_types,ec_capabilities,gost_capabilities,pq_schemes,pq_scheme_count))
        {
            return &entry->htls_tls_config;
        }
    }
    if((server_name!=NULL) && (server_name[0]!='\0'))
    {
        bool has_name_match=false;
        for(size_t i=0; i<store->entry_count; i++)
        {
            const htls_certificate_store_entry_t *entry=store->htls_tls_entries[i];
            if((entry!=NULL) && (entry->htls_tls_config.server_name!=NULL)
                    && htls_certificate_name_matches(entry->htls_tls_config.server_name,server_name))
            {
                has_name_match=true;
                if(htls_certificate_store_entry_matches(entry,key_types,ec_capabilities,gost_capabilities,pq_schemes,pq_scheme_count))
                {
                    return &entry->htls_tls_config;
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
        const htls_certificate_store_entry_t *entry=store->htls_tls_entries[i];
        if((entry!=NULL) && (entry->htls_tls_config.server_name==NULL)
                && htls_certificate_store_entry_matches(entry,key_types,ec_capabilities,gost_capabilities,pq_schemes,pq_scheme_count))
        {
            return &entry->htls_tls_config;
        }
    }
    return NULL;
}

static const htls_server_certificate_t *h_htls_certificate_store_select_locked(const htls_certificate_store_t *store,const char *server_name,uint16_t key_types,uint8_t ec_capabilities,uint8_t gost_capabilities,const uint16_t *pq_schemes,size_t pq_scheme_count)
{
    int lock_token=h_htls_certificate_store_lock(store);
    const htls_server_certificate_t *selected=htls_certificate_store_select_impl(store,server_name,key_types,ec_capabilities,gost_capabilities,pq_schemes,pq_scheme_count);
    h_htls_certificate_store_unlock(lock_token,store);
    return selected;
}

const htls_server_certificate_t *htls_certificate_store_select_for_signature(const htls_certificate_store_t *store,const char *server_name,uint8_t key_types,uint8_t ec_capabilities)
{
    return h_htls_certificate_store_select_locked(store,server_name,key_types,ec_capabilities,0,NULL,0);
}

static const htls_server_certificate_t *htls_certificate_store_select_for_tls12_signature(const htls_certificate_store_t *store,const char *server_name,uint16_t key_types,uint8_t ec_capabilities,uint8_t gost_capabilities)
{
    return h_htls_certificate_store_select_locked(store,server_name,key_types,ec_capabilities,gost_capabilities,NULL,0);
}

static const htls_server_certificate_t *htls_certificate_store_select_for_tls13_signature(const htls_certificate_store_t *store,const char *server_name,uint16_t key_types,uint8_t ec_capabilities,uint8_t gost_capabilities,const uint16_t *pq_schemes,size_t pq_scheme_count)
{
    return h_htls_certificate_store_select_locked(store,server_name,key_types,ec_capabilities,gost_capabilities,pq_schemes,pq_scheme_count);
}

const htls_server_certificate_t *htls_certificate_store_select_ex(const htls_certificate_store_t *store,const char *server_name,uint8_t key_types)
{
    return h_htls_certificate_store_select_locked(store,server_name,key_types,0,0,NULL,0);
}

const htls_server_certificate_t *htls_certificate_store_select(const htls_certificate_store_t *store,const char *server_name)
{
    return h_htls_certificate_store_select_locked(store,server_name,0,0,0,NULL,0);
}

bool htls_certificate_store_reload_server_certificate(htls_certificate_store_t *store,const htls_server_certificate_t *certificate)
{
    int lock_token=h_htls_certificate_store_lock(store);
    bool ok=htls_certificate_store_add_server_certificate_internal(store,certificate,1);
    h_htls_certificate_store_unlock(lock_token,store);
    return ok;
}
