/***************************************************************
 * Name:      hhsm_object.c
 * Purpose:   实现hhsm对象模型通用规范化、策略与包装辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_object_internal.h"

static const uint8_t hhsm_wrap_magic[8]={'H','H','S','M','K','W','0','1'};

bool hhsm_mechanism_is_valid(hhsm_mechanism_t mechanism)
{
    switch(mechanism)
    {
    case HHSM_MECH_NONE:
    case HHSM_MECH_AES_CBC:
    case HHSM_MECH_AES_GCM:
    case HHSM_MECH_AES_KEY_WRAP:
    case HHSM_MECH_CHACHA20_POLY1305:
    case HHSM_MECH_SHA256:
    case HHSM_MECH_SHA384:
    case HHSM_MECH_SHA512:
    case HHSM_MECH_SHA3_256:
    case HHSM_MECH_HMAC_SHA256:
    case HHSM_MECH_HKDF:
    case HHSM_MECH_PBKDF2:
    case HHSM_MECH_RSA_PKCS1_V15:
    case HHSM_MECH_RSA_PSS:
    case HHSM_MECH_RSA_OAEP:
    case HHSM_MECH_ECDSA:
    case HHSM_MECH_ECDH:
    case HHSM_MECH_EDDSA:
    case HHSM_MECH_SM2:
    case HHSM_MECH_DH:
    case HHSM_MECH_KEM:
    case HHSM_MECH_ML_KEM:
    case HHSM_MECH_ML_DSA:
    case HHSM_MECH_SLH_DSA:
    case HHSM_MECH_LMS:
    case HHSM_MECH_XMSS:
    case HHSM_MECH_RANDOM:
        return true;
    default:
        return false;
    }
}

bool hhsm_object_kind_usage(hhsm_operation_kind_t kind,uint32_t *usage)
{
    uint32_t value=HHSM_OBJECT_USAGE_NONE;
    switch(kind)
    {
    case HHSM_OPERATION_KIND_SIGN:
        value=HHSM_OBJECT_USAGE_SIGN;
        break;
    case HHSM_OPERATION_KIND_VERIFY:
        value=HHSM_OBJECT_USAGE_VERIFY;
        break;
    case HHSM_OPERATION_KIND_ENCRYPT:
        value=HHSM_OBJECT_USAGE_ENCRYPT;
        break;
    case HHSM_OPERATION_KIND_DECRYPT:
        value=HHSM_OBJECT_USAGE_DECRYPT;
        break;
    case HHSM_OPERATION_KIND_DERIVE:
        value=HHSM_OBJECT_USAGE_DERIVE;
        break;
    case HHSM_OPERATION_KIND_WRAP:
        value=HHSM_OBJECT_USAGE_WRAP;
        break;
    case HHSM_OPERATION_KIND_UNWRAP:
        value=HHSM_OBJECT_USAGE_UNWRAP;
        break;
    default:
        return false;
    }
    if(usage!=NULL)
    {
        *usage=value;
    }
    return true;
}

hhsm_error_t hhsm_object_normalize_mechanisms(const hhsm_mechanism_t *input,uint32_t count,
        hhsm_mechanism_t *output,uint32_t *output_count)
{
    if(output==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(output,0,sizeof(hhsm_mechanism_t)*HHSM_OBJECT_MAX_MECHANISMS);
    if(count>HHSM_OBJECT_MAX_MECHANISMS)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((count>0U) && (input==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint32_t normalized_count=0U;
    for(uint32_t i=0U;i<count;i++)
    {
        hhsm_mechanism_t mechanism=input[i];
        if((!hhsm_mechanism_is_valid(mechanism)) || (mechanism==HHSM_MECH_NONE))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        bool duplicate=false;
        for(uint32_t j=0U;j<normalized_count;j++)
        {
            if(output[j]==mechanism)
            {
                duplicate=true;
                break;
            }
        }
        if(duplicate)
        {
            continue;
        }
        uint32_t position=normalized_count;
        while((position>0U) && (output[position-1U]>mechanism))
        {
            output[position]=output[position-1U];
            position--;
        }
        output[position]=mechanism;
        normalized_count++;
    }
    if(output_count!=NULL)
    {
        *output_count=normalized_count;
    }
    return HHSM_OK;
}

static bool hhsm_object_class_valid(hhsm_object_class_t object_class)
{
    return (object_class>=HHSM_OBJECT_CLASS_DATA) && (object_class<=HHSM_OBJECT_CLASS_DOMAIN_PARAMETERS);
}

static bool hhsm_object_class_is_key(hhsm_object_class_t object_class)
{
    return (object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) ||
           (object_class==HHSM_OBJECT_CLASS_SECRET_KEY) ||
           (object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY);
}

static bool hhsm_object_class_usage_allowed(hhsm_object_class_t object_class,uint32_t usage)
{
    if((usage & ~HHSM_OBJECT_USAGE_MASK)!=0U)
    {
        return false;
    }
    switch(object_class)
    {
    case HHSM_OBJECT_CLASS_PRIVATE_KEY:
        return (usage & ~(HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT|HHSM_OBJECT_USAGE_DERIVE))==0U;
    case HHSM_OBJECT_CLASS_PUBLIC_KEY:
        return (usage & ~(HHSM_OBJECT_USAGE_VERIFY|HHSM_OBJECT_USAGE_ENCRYPT))==0U;
    case HHSM_OBJECT_CLASS_SECRET_KEY:
        return true;
    case HHSM_OBJECT_CLASS_CERTIFICATE:
    case HHSM_OBJECT_CLASS_DATA:
    case HHSM_OBJECT_CLASS_DOMAIN_PARAMETERS:
        return usage==HHSM_OBJECT_USAGE_NONE;
    default:
        return false;
    }
}

static hhsm_error_t hhsm_object_validate_label(const char *label,char *output,size_t capacity)
{
    if((label==NULL) || (output==NULL) || (capacity==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t length=0U;
    while((length<capacity) && (label[length]!='\0'))
    {
        length++;
    }
    if(length>=capacity)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_copy_string(output,capacity,label);
    return HHSM_OK;
}

hhsm_error_t hhsm_object_normalize_record(hhsm_object_record_t *record,const uint8_t *material,
        size_t material_length,bool import_requires_material,uint64_t now_ms)
{
    if(record==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_object_class_valid(record->object_class))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((record->flags & ~HHSM_OBJECT_FLAG_MASK)!=0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((record->usage & ~HHSM_OBJECT_USAGE_MASK)!=0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((!hhsm_mechanism_is_valid(record->algorithm)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    bool is_key=hhsm_object_class_is_key(record->object_class);
    bool is_secret_key=(record->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) ||
                       (record->object_class==HHSM_OBJECT_CLASS_SECRET_KEY);
    if(is_key && (record->algorithm==HHSM_MECH_NONE))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_object_class_usage_allowed(record->object_class,record->usage))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(record->id_length>HHSM_OBJECT_ID_MAX)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    char normalized_label[HHSM_OBJECT_LABEL_MAX];
    memset(normalized_label,0,sizeof(normalized_label));
    hhsm_error_t err=hhsm_object_validate_label(record->label,normalized_label,sizeof(normalized_label));
    if(err!=HHSM_OK)
    {
        return err;
    }
    memcpy(record->label,normalized_label,sizeof(record->label));

    hhsm_mechanism_t normalized_mechanisms[HHSM_OBJECT_MAX_MECHANISMS];
    uint32_t normalized_count=0U;
    err=hhsm_object_normalize_mechanisms(record->allowed_mechanisms,record->allowed_mechanism_count,
                                         normalized_mechanisms,&normalized_count);
    if(err!=HHSM_OK)
    {
        return err;
    }
    memset(record->allowed_mechanisms,0,sizeof(record->allowed_mechanisms));
    memcpy(record->allowed_mechanisms,normalized_mechanisms,sizeof(normalized_mechanisms));
    record->allowed_mechanism_count=normalized_count;

    uint32_t flags=record->flags;
    if(is_secret_key)
    {
        flags|=HHSM_OBJECT_FLAG_SENSITIVE|HHSM_OBJECT_FLAG_MODIFIABLE|HHSM_OBJECT_FLAG_DESTROYABLE;
        if((flags&HHSM_OBJECT_FLAG_EXTRACTABLE)!=0U)
        {
            if((flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U)
            {
                flags&=(uint32_t)~HHSM_OBJECT_FLAG_EXTRACTABLE;
            }
        }
        else
        {
            flags|=HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE;
        }
    }
    else
    {
        flags|=HHSM_OBJECT_FLAG_EXTRACTABLE|HHSM_OBJECT_FLAG_MODIFIABLE|
               HHSM_OBJECT_FLAG_COPYABLE|HHSM_OBJECT_FLAG_DESTROYABLE;
        if((flags&HHSM_OBJECT_FLAG_EXTRACTABLE)!=0U)
        {
            if((flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U)
            {
                flags&=(uint32_t)~HHSM_OBJECT_FLAG_EXTRACTABLE;
            }
        }
        else
        {
            flags|=HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE;
        }
    }
    if(is_key && (record->object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY))
    {
        flags|=(HHSM_OBJECT_FLAG_MODIFIABLE|HHSM_OBJECT_FLAG_COPYABLE|HHSM_OBJECT_FLAG_DESTROYABLE);
    }
    record->flags=flags;

    if(material_length>HHSM_SOFT_MAX_OBJECT_BYTES)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((material==NULL) && (material_length>0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((is_key || import_requires_material) && (material_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(material==record->material)
    {
        if(material_length<sizeof(record->material))
        {
            memset(record->material+material_length,0,sizeof(record->material)-material_length);
        }
    }
    else
    {
        memset(record->material,0,sizeof(record->material));
        if(material_length>0U)
        {
            memcpy(record->material,material,material_length);
        }
    }
    record->material_length=material_length;
    if(record->generation==0U)
    {
        record->generation=1U;
    }
    record->created_ms=now_ms;
    record->modified_ms=now_ms;
    return HHSM_OK;
}

hhsm_error_t hhsm_object_apply_update(hhsm_object_record_t *record,const hhsm_object_update_params_t *params,
        uint64_t now_ms)
{
    if((record==NULL) || (params==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->update_mask & ~HHSM_OBJECT_UPDATE_MASK)!=0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((record->flags & HHSM_OBJECT_FLAG_MODIFIABLE)==0U)
    {
        return HHSM_ERR_POLICY;
    }
    if((params->update_mask & HHSM_OBJECT_UPDATE_LABEL)!=0U)
    {
        char normalized_label[HHSM_OBJECT_LABEL_MAX];
        memset(normalized_label,0,sizeof(normalized_label));
        hhsm_error_t err=hhsm_object_validate_label(params->label,normalized_label,sizeof(normalized_label));
        if(err!=HHSM_OK)
        {
            return err;
        }
        memcpy(record->label,normalized_label,sizeof(record->label));
    }
    if((params->update_mask & HHSM_OBJECT_UPDATE_ID)!=0U)
    {
        if(params->id_length>HHSM_OBJECT_ID_MAX)
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        memset(record->id,0,sizeof(record->id));
        if(params->id_length>0U)
        {
            memcpy(record->id,params->id,params->id_length);
        }
        record->id_length=params->id_length;
    }
    if((params->update_mask & HHSM_OBJECT_UPDATE_USAGE)!=0U)
    {
        if(!hhsm_object_class_usage_allowed(record->object_class,params->usage))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        record->usage=params->usage;
    }
    if((params->update_mask & HHSM_OBJECT_UPDATE_MECHANISMS)!=0U)
    {
        hhsm_mechanism_t normalized[HHSM_OBJECT_MAX_MECHANISMS];
        uint32_t normalized_count=0U;
        hhsm_error_t err=hhsm_object_normalize_mechanisms(params->allowed_mechanisms,
                params->allowed_mechanism_count,normalized,&normalized_count);
        if(err!=HHSM_OK)
        {
            return err;
        }
        memset(record->allowed_mechanisms,0,sizeof(record->allowed_mechanisms));
        memcpy(record->allowed_mechanisms,normalized,sizeof(normalized));
        record->allowed_mechanism_count=normalized_count;
    }
    if((params->update_mask & HHSM_OBJECT_UPDATE_FLAGS)!=0U)
    {
        uint32_t new_flags=params->flags;
        if((new_flags & ~HHSM_OBJECT_FLAG_MASK)!=0U)
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(((record->flags & HHSM_OBJECT_FLAG_SENSITIVE)!=0U) &&
                ((new_flags & HHSM_OBJECT_FLAG_SENSITIVE)==0U))
        {
            return HHSM_ERR_POLICY;
        }
        if(((record->flags & HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U) &&
                ((new_flags & HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)==0U))
        {
            return HHSM_ERR_POLICY;
        }
        if(((new_flags & HHSM_OBJECT_FLAG_EXTRACTABLE)!=0U) &&
                ((new_flags & HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U))
        {
            return HHSM_ERR_POLICY;
        }
        if((new_flags & HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U)
        {
            new_flags&=(uint32_t)~HHSM_OBJECT_FLAG_EXTRACTABLE;
        }
        if((record->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) ||
                (record->object_class==HHSM_OBJECT_CLASS_SECRET_KEY))
        {
            new_flags|=HHSM_OBJECT_FLAG_SENSITIVE;
        }
        record->flags=new_flags;
    }
    record->generation++;
    if(record->generation==0U)
    {
        record->generation=1U;
    }
    record->modified_ms=now_ms;
    return HHSM_OK;
}

hhsm_error_t hhsm_object_check_usage(const hhsm_object_record_t *record,hhsm_operation_kind_t kind,
        hhsm_mechanism_t mechanism)
{
    if(record==NULL)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(!record->in_use)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint32_t usage=HHSM_OBJECT_USAGE_NONE;
    if(!hhsm_object_kind_usage(kind,&usage))
    {
        return HHSM_ERR_POLICY;
    }
    if((record->usage & usage)==0U)
    {
        return HHSM_ERR_POLICY;
    }
    if((!hhsm_mechanism_is_valid(mechanism)) || (mechanism==HHSM_MECH_NONE))
    {
        return HHSM_ERR_POLICY;
    }
    bool allowed=false;
    for(uint32_t i=0U;i<record->allowed_mechanism_count;i++)
    {
        if(record->allowed_mechanisms[i]==mechanism)
        {
            allowed=true;
            break;
        }
    }
    if(!allowed)
    {
        return HHSM_ERR_POLICY;
    }
    return HHSM_OK;
}

hhsm_error_t hhsm_object_check_plain_export(const hhsm_object_record_t *record)
{
    if(record==NULL)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(!record->in_use)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if((record->object_class!=HHSM_OBJECT_CLASS_PUBLIC_KEY) &&
            (record->object_class!=HHSM_OBJECT_CLASS_CERTIFICATE) &&
            (record->object_class!=HHSM_OBJECT_CLASS_DATA))
    {
        return HHSM_ERR_POLICY;
    }
    if((record->flags & HHSM_OBJECT_FLAG_SENSITIVE)!=0U)
    {
        return HHSM_ERR_POLICY;
    }
    if((record->flags & HHSM_OBJECT_FLAG_EXTRACTABLE)==0U)
    {
        return HHSM_ERR_POLICY;
    }
    if((record->flags & HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U)
    {
        return HHSM_ERR_POLICY;
    }
    return HHSM_OK;
}

hhsm_error_t hhsm_object_check_wrap_export(const hhsm_object_record_t *record)
{
    if((record==NULL) || (!record->in_use))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if((record->flags & HHSM_OBJECT_FLAG_EXTRACTABLE)==0U)
    {
        return HHSM_ERR_POLICY;
    }
    if((record->flags & HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U)
    {
        return HHSM_ERR_POLICY;
    }
    return HHSM_OK;
}

void hhsm_object_attributes_from_record(const hhsm_object_record_t *record,hhsm_object_attributes_t *attributes)
{
    if((record==NULL) || (attributes==NULL))
    {
        return;
    }
    memset(attributes,0,sizeof(*attributes));
    attributes->struct_size=(uint32_t)sizeof(*attributes);
    attributes->object_id=record->object_id;
    attributes->object_class=record->object_class;
    attributes->flags=record->flags;
    attributes->usage=record->usage;
    attributes->algorithm=record->algorithm;
    attributes->generation=record->generation;
    attributes->allowed_mechanism_count=record->allowed_mechanism_count;
    attributes->id_length=record->id_length;
    attributes->material_length=(uint32_t)record->material_length;
    attributes->created_ms=record->created_ms;
    attributes->modified_ms=record->modified_ms;
    memcpy(attributes->allowed_mechanisms,record->allowed_mechanisms,sizeof(attributes->allowed_mechanisms));
    memcpy(attributes->id,record->id,sizeof(attributes->id));
    hhsm_copy_string(attributes->label,sizeof(attributes->label),record->label);
}

bool hhsm_object_find_match(const hhsm_object_record_t *record,const hhsm_object_find_params_t *filter)
{
    if((record==NULL) || (filter==NULL) || (!record->in_use))
    {
        return false;
    }
    if(((filter->match_flags & HHSM_OBJECT_FIND_MATCH_CLASS)!=0U) &&
            (record->object_class!=filter->object_class))
    {
        return false;
    }
    if((filter->match_flags & HHSM_OBJECT_FIND_MATCH_LABEL)!=0U)
    {
        size_t record_length=hhsm_bounded_string_length(record->label,HHSM_OBJECT_LABEL_MAX);
        size_t filter_length=hhsm_bounded_string_length(filter->label,HHSM_OBJECT_LABEL_MAX);
        if((record_length!=filter_length) ||
                ((record_length>0U) && (memcmp(record->label,filter->label,record_length)!=0)))
        {
            return false;
        }
    }
    if((filter->match_flags & HHSM_OBJECT_FIND_MATCH_ID)!=0U)
    {
        if((record->id_length!=filter->id_length) ||
                ((record->id_length>0U) && (memcmp(record->id,filter->id,record->id_length)!=0)))
        {
            return false;
        }
    }
    return true;
}

uint64_t hhsm_object_handle_encode(hhsm_slot_id_t slot_id,size_t index,uint32_t handle_generation)
{
    uint64_t slot_bits=((uint64_t)slot_id) & HHSM_OBJECT_HANDLE_SLOT_MASK;
    uint64_t index_bits=(((uint64_t)(index+1U)) & HHSM_OBJECT_HANDLE_INDEX_MASK);
    uint64_t generation_bits=((uint64_t)handle_generation) & HHSM_OBJECT_HANDLE_GENERATION_MASK;
    return (slot_bits << HHSM_OBJECT_HANDLE_SLOT_SHIFT) |
           (index_bits << HHSM_OBJECT_HANDLE_INDEX_SHIFT) |
           generation_bits;
}

hhsm_error_t hhsm_object_handle_decode(uint64_t handle,hhsm_slot_id_t *slot_id,size_t *index,uint32_t *handle_generation)
{
    if(handle==0U)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t slot_bits=(handle >> HHSM_OBJECT_HANDLE_SLOT_SHIFT) & HHSM_OBJECT_HANDLE_SLOT_MASK;
    uint64_t index_bits=(handle >> HHSM_OBJECT_HANDLE_INDEX_SHIFT) & HHSM_OBJECT_HANDLE_INDEX_MASK;
    uint64_t generation_bits=handle & HHSM_OBJECT_HANDLE_GENERATION_MASK;
    if((index_bits==0U) || (generation_bits==0U))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(slot_id!=NULL)
    {
        *slot_id=(hhsm_slot_id_t)slot_bits;
    }
    if(index!=NULL)
    {
        *index=(size_t)(index_bits-1U);
    }
    if(handle_generation!=NULL)
    {
        *handle_generation=(uint32_t)generation_bits;
    }
    return HHSM_OK;
}

hhsm_object_record_t *hhsm_object_record_lookup(hhsm_object_record_t *records,size_t capacity,
        hhsm_slot_id_t slot_id,uint64_t handle)
{
    if((records==NULL) || (capacity==0U))
    {
        return NULL;
    }
    hhsm_slot_id_t decoded_slot=0U;
    size_t index=0U;
    uint32_t handle_generation=0U;
    if(hhsm_object_handle_decode(handle,&decoded_slot,&index,&handle_generation)!=HHSM_OK)
    {
        return NULL;
    }
    if((decoded_slot!=slot_id) || (index>=capacity))
    {
        return NULL;
    }
    hhsm_object_record_t *record=&records[index];
    if((!record->in_use) || (record->handle_generation!=handle_generation))
    {
        return NULL;
    }
    return record;
}

hhsm_object_record_t *hhsm_object_record_find_id(hhsm_object_record_t *records,size_t capacity,
        hhsm_object_id_t object_id)
{
    if((records==NULL) || (object_id==0U))
    {
        return NULL;
    }
    for(size_t i=0U;i<capacity;i++)
    {
        if((records[i].in_use) && (records[i].object_id==object_id))
        {
            return &records[i];
        }
    }
    return NULL;
}

hhsm_object_record_t *hhsm_object_record_alloc(hhsm_object_record_t *records,size_t capacity,
        hhsm_slot_id_t slot_id,uint64_t *next_object_id,uint64_t *out_handle,hhsm_error_t *out_error)
{
    if(out_error!=NULL)
    {
        *out_error=HHSM_OK;
    }
    if((records==NULL) || (next_object_id==NULL) || (out_handle==NULL))
    {
        if(out_error!=NULL)
        {
            *out_error=HHSM_ERR_INVALID_ARGUMENT;
        }
        return NULL;
    }
    if(((uint64_t)slot_id > HHSM_OBJECT_HANDLE_SLOT_MASK) || (capacity>=0xFFFFU))
    {
        if(out_error!=NULL)
        {
            *out_error=HHSM_ERR_NO_MEMORY;
        }
        return NULL;
    }
    for(size_t i=0U;i<capacity;i++)
    {
        if(!records[i].in_use)
        {
            uint32_t next_generation=records[i].handle_generation+1U;
            if(next_generation==0U)
            {
                next_generation=1U;
            }
            uint64_t old_generation=records[i].handle_generation;
            memset(&records[i],0,sizeof(records[i]));
            records[i].handle_generation=(old_generation==0U)?1U:next_generation;
            uint64_t id=*next_object_id+1U;
            if(id==0U)
            {
                id=1U;
            }
            *next_object_id=id;
            records[i].in_use=true;
            records[i].object_id=(hhsm_object_id_t)id;
            *out_handle=hhsm_object_handle_encode(slot_id,i,records[i].handle_generation);
            return &records[i];
        }
    }
    if(out_error!=NULL)
    {
        *out_error=HHSM_ERR_NO_MEMORY;
    }
    return NULL;
}

hhsm_state_record_t *hhsm_state_record_lookup(hhsm_state_record_t *states,size_t capacity,
        hhsm_object_id_t object_id)
{
    if((states==NULL) || (object_id==0U))
    {
        return NULL;
    }
    for(size_t i=0U;i<capacity;i++)
    {
        if((states[i].in_use) && (states[i].object_id==object_id))
        {
            return &states[i];
        }
    }
    return NULL;
}

hhsm_state_record_t *hhsm_state_record_alloc(hhsm_state_record_t *states,size_t capacity,
        hhsm_object_id_t object_id)
{
    if((states==NULL) || (object_id==0U))
    {
        return NULL;
    }
    hhsm_state_record_t *existing=hhsm_state_record_lookup(states,capacity,object_id);
    if(existing!=NULL)
    {
        return existing;
    }
    for(size_t i=0U;i<capacity;i++)
    {
        if(!states[i].in_use)
        {
            memset(&states[i],0,sizeof(states[i]));
            states[i].in_use=true;
            states[i].object_id=object_id;
            return &states[i];
        }
    }
    return NULL;
}

static size_t hhsm_object_wrap_plaintext_size(const hhsm_object_record_t *record)
{
    size_t size=0U;
    size+=6U*4U;
    size+=(size_t)record->allowed_mechanism_count*4U;
    size+=4U + (size_t)record->id_length;
    size+=HHSM_OBJECT_LABEL_MAX;
    size+=4U + record->material_length;
    return size;
}

static bool hhsm_object_wrap_key_material_valid(size_t length)
{
    return (length==16U) || (length==24U) || (length==32U);
}

hhsm_error_t hhsm_object_wrap_record(const hhsm_object_record_t *wrapping_key,
        const hhsm_object_record_t *target,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((wrapping_key==NULL) || (target==NULL) || (output_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *output_length=0U;
    if(wrapping_key->object_class!=HHSM_OBJECT_CLASS_SECRET_KEY)
    {
        return HHSM_ERR_POLICY;
    }
    hhsm_error_t err=hhsm_object_check_usage(wrapping_key,HHSM_OPERATION_KIND_WRAP,HHSM_MECH_AES_KEY_WRAP);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(!hhsm_object_wrap_key_material_valid(wrapping_key->material_length))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    err=hhsm_object_check_wrap_export(target);
    if(err!=HHSM_OK)
    {
        return err;
    }
    size_t plaintext_length=hhsm_object_wrap_plaintext_size(target);
    if(plaintext_length>HHSM_OBJECT_WRAP_PLAINTEXT_MAX)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t total_length=8U+4U+HHSM_SOFT_PERSIST_NONCE_LENGTH+4U+plaintext_length+HHSM_SOFT_PERSIST_TAG_LENGTH;
    *output_length=total_length;
    if((output==NULL) || (output_capacity<total_length))
    {
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }

    uint8_t plaintext[HHSM_OBJECT_WRAP_PLAINTEXT_MAX];
    memset(plaintext,0,sizeof(plaintext));
    size_t offset=0U;
    hhsm_put_u32_le(plaintext+offset,(uint32_t)target->object_class); offset+=4U;
    hhsm_put_u32_le(plaintext+offset,target->flags); offset+=4U;
    hhsm_put_u32_le(plaintext+offset,target->usage); offset+=4U;
    hhsm_put_u32_le(plaintext+offset,(uint32_t)target->algorithm); offset+=4U;
    hhsm_put_u32_le(plaintext+offset,target->generation); offset+=4U;
    hhsm_put_u32_le(plaintext+offset,target->allowed_mechanism_count); offset+=4U;
    for(uint32_t i=0U;i<target->allowed_mechanism_count;i++)
    {
        hhsm_put_u32_le(plaintext+offset,(uint32_t)target->allowed_mechanisms[i]);
        offset+=4U;
    }
    hhsm_put_u32_le(plaintext+offset,target->id_length); offset+=4U;
    if(target->id_length>0U)
    {
        memcpy(plaintext+offset,target->id,target->id_length);
        offset+=target->id_length;
    }
    memcpy(plaintext+offset,target->label,HHSM_OBJECT_LABEL_MAX);
    offset+=HHSM_OBJECT_LABEL_MAX;
    hhsm_put_u32_le(plaintext+offset,(uint32_t)target->material_length); offset+=4U;
    if(target->material_length>0U)
    {
        memcpy(plaintext+offset,target->material,target->material_length);
        offset+=target->material_length;
    }

    memcpy(output,hhsm_wrap_magic,8U);
    hhsm_put_u32_le(output+8U,1U);
    uint8_t nonce[HHSM_SOFT_PERSIST_NONCE_LENGTH];
    memset(nonce,0,sizeof(nonce));
    bool rng_ok=(hgetrandom(nonce,sizeof(nonce),0)==(hgetrandom_ssize_t)sizeof(nonce));
    if(!rng_ok)
    {
        hsecure_zero(plaintext,sizeof(plaintext));
        hsecure_zero(nonce,sizeof(nonce));
        *output_length=0U;
        return HHSM_ERR_INTERNAL;
    }
    memcpy(output+12U,nonce,sizeof(nonce));
    hhsm_put_u32_le(output+12U+sizeof(nonce),(uint32_t)plaintext_length);
    size_t ciphertext_offset=12U+sizeof(nonce)+4U;
    uint8_t tag[HHSM_SOFT_PERSIST_TAG_LENGTH];
    memset(tag,0,sizeof(tag));
    haes_gcm_context_t gcm;
    int key_result=haes_gcm_set_key(&gcm,wrapping_key->material,(int)(wrapping_key->material_length*8U));
    bool encrypt_ok=false;
    if(key_result==0)
    {
        encrypt_ok=haes_gcm_encrypt(&gcm,nonce,sizeof(nonce),output,12U,
                                    plaintext,plaintext_length,output+ciphertext_offset,tag);
    }
    hsecure_zero(&gcm,sizeof(gcm));
    if(!encrypt_ok)
    {
        hsecure_zero(plaintext,sizeof(plaintext));
        hsecure_zero(nonce,sizeof(nonce));
        hsecure_zero(tag,sizeof(tag));
        memset(output,0,total_length);
        *output_length=0U;
        return HHSM_ERR_INTERNAL;
    }
    memcpy(output+ciphertext_offset+plaintext_length,tag,sizeof(tag));
    hsecure_zero(plaintext,sizeof(plaintext));
    hsecure_zero(nonce,sizeof(nonce));
    hsecure_zero(tag,sizeof(tag));
    return HHSM_OK;
}

hhsm_error_t hhsm_object_unwrap_record(const hhsm_object_record_t *wrapping_key,
        const uint8_t *wrapped,size_t wrapped_length,hhsm_object_record_t *out_record)
{
    if((wrapping_key==NULL) || (wrapped==NULL) || (out_record==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(out_record,0,sizeof(*out_record));
    if(wrapping_key->object_class!=HHSM_OBJECT_CLASS_SECRET_KEY)
    {
        return HHSM_ERR_POLICY;
    }
    hhsm_error_t err=hhsm_object_check_usage(wrapping_key,HHSM_OPERATION_KIND_UNWRAP,HHSM_MECH_AES_KEY_WRAP);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(!hhsm_object_wrap_key_material_valid(wrapping_key->material_length))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    const size_t header_length=8U+4U+HHSM_SOFT_PERSIST_NONCE_LENGTH+4U;
    if(wrapped_length<(header_length+HHSM_SOFT_PERSIST_TAG_LENGTH))
    {
        return HHSM_ERR_INTEGRITY;
    }
    if(memcmp(wrapped,hhsm_wrap_magic,8U)!=0)
    {
        return HHSM_ERR_INTEGRITY;
    }
    uint32_t version=hhsm_get_u32_le(wrapped+8U);
    if(version!=1U)
    {
        return HHSM_ERR_VERSION;
    }
    const uint8_t *nonce=wrapped+12U;
    uint32_t ciphertext_length=hhsm_get_u32_le(wrapped+12U+HHSM_SOFT_PERSIST_NONCE_LENGTH);
    if((size_t)ciphertext_length!=(wrapped_length-header_length-HHSM_SOFT_PERSIST_TAG_LENGTH))
    {
        return HHSM_ERR_INTEGRITY;
    }
    if((size_t)ciphertext_length>HHSM_OBJECT_WRAP_PLAINTEXT_MAX)
    {
        return HHSM_ERR_INTEGRITY;
    }
    const uint8_t *ciphertext=wrapped+header_length;
    const uint8_t *tag=wrapped+header_length+ciphertext_length;
    uint8_t plaintext[HHSM_OBJECT_WRAP_PLAINTEXT_MAX];
    memset(plaintext,0,sizeof(plaintext));
    haes_gcm_context_t gcm;
    int key_result=haes_gcm_set_key(&gcm,wrapping_key->material,(int)(wrapping_key->material_length*8U));
    bool decrypt_ok=false;
    if(key_result==0)
    {
        decrypt_ok=haes_gcm_decrypt(&gcm,nonce,HHSM_SOFT_PERSIST_NONCE_LENGTH,
                                    wrapped,12U,ciphertext,ciphertext_length,tag,plaintext);
    }
    hsecure_zero(&gcm,sizeof(gcm));
    if(!decrypt_ok)
    {
        hsecure_zero(plaintext,sizeof(plaintext));
        return HHSM_ERR_AUTHENTICATION;
    }

    hhsm_object_record_t candidate;
    memset(&candidate,0,sizeof(candidate));
    size_t offset=0U;
    if(ciphertext_length<6U*4U)
    {
        hsecure_zero(plaintext,sizeof(plaintext));
        return HHSM_ERR_INTEGRITY;
    }
    candidate.object_class=(hhsm_object_class_t)hhsm_get_u32_le(plaintext+offset); offset+=4U;
    candidate.flags=hhsm_get_u32_le(plaintext+offset); offset+=4U;
    candidate.usage=hhsm_get_u32_le(plaintext+offset); offset+=4U;
    candidate.algorithm=(hhsm_mechanism_t)hhsm_get_u32_le(plaintext+offset); offset+=4U;
    candidate.generation=hhsm_get_u32_le(plaintext+offset); offset+=4U;
    uint32_t mechanism_count=hhsm_get_u32_le(plaintext+offset); offset+=4U;
    if((mechanism_count>HHSM_OBJECT_MAX_MECHANISMS) ||
            (offset+(size_t)mechanism_count*4U+4U+HHSM_OBJECT_LABEL_MAX+4U>ciphertext_length))
    {
        hsecure_zero(plaintext,sizeof(plaintext));
        return HHSM_ERR_INTEGRITY;
    }
    candidate.allowed_mechanism_count=mechanism_count;
    for(uint32_t i=0U;i<mechanism_count;i++)
    {
        candidate.allowed_mechanisms[i]=(hhsm_mechanism_t)hhsm_get_u32_le(plaintext+offset);
        offset+=4U;
    }
    candidate.id_length=hhsm_get_u32_le(plaintext+offset); offset+=4U;
    if((candidate.id_length>HHSM_OBJECT_ID_MAX) ||
            (offset+(size_t)candidate.id_length+HHSM_OBJECT_LABEL_MAX+4U>ciphertext_length))
    {
        hsecure_zero(plaintext,sizeof(plaintext));
        return HHSM_ERR_INTEGRITY;
    }
    if(candidate.id_length>0U)
    {
        memcpy(candidate.id,plaintext+offset,candidate.id_length);
        offset+=candidate.id_length;
    }
    memcpy(candidate.label,plaintext+offset,HHSM_OBJECT_LABEL_MAX);
    offset+=HHSM_OBJECT_LABEL_MAX;
    candidate.label[HHSM_OBJECT_LABEL_MAX-1U]='\0';
    uint32_t material_length=hhsm_get_u32_le(plaintext+offset); offset+=4U;
    if((material_length>HHSM_SOFT_MAX_OBJECT_BYTES) ||
            (offset+(size_t)material_length!=ciphertext_length))
    {
        hsecure_zero(plaintext,sizeof(plaintext));
        return HHSM_ERR_INTEGRITY;
    }
    candidate.material_length=material_length;
    if(material_length>0U)
    {
        memcpy(candidate.material,plaintext+offset,material_length);
    }
    err=hhsm_object_normalize_record(&candidate,candidate.material,candidate.material_length,false,0U);
    hsecure_zero(plaintext,sizeof(plaintext));
    if(err!=HHSM_OK)
    {
        hsecure_zero(&candidate,sizeof(candidate));
        return err;
    }
    candidate.created_ms=0U;
    candidate.modified_ms=0U;
    *out_record=candidate;
    hsecure_zero(&candidate,sizeof(candidate));
    return HHSM_OK;
}
