/***************************************************************
 * Name:      htls_ech.c
 * Purpose:   实现TLS ECH配置与HPKE载荷（RFC 9849）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-07
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls_tls.c包含,不单独编译。 */
#include "htls_ech.h"
#include "htls_internal.h"

static bool htls_ech_kem_supported(uint16_t kem_id)
{
    return hhpke_kem_enc_length(kem_id)>0;
}

static bool htls_ech_kdf_supported(uint16_t kdf_id)
{
    return (kdf_id==HTLS_ECH_KDF_SHA256)
           || (kdf_id==HTLS_ECH_KDF_SHA384)
           || (kdf_id==HTLS_ECH_KDF_SHA512);
}

static bool htls_ech_aead_supported(uint16_t aead_id)
{
    /* ExportOnly无法封装ECH内层ClientHello，不作为可用ECH AEAD。 */
    return (aead_id==HTLS_ECH_AEAD_AES128_GCM)
           || (aead_id==HTLS_ECH_AEAD_AES256_GCM)
           || (aead_id==HTLS_ECH_AEAD_CHACHA20_POLY1305);
}

#define HTLS_ECH_EXTENSION_REGISTRY_MAX 8

typedef struct
{
    uint16_t type;
    htls_ech_config_extension_validator_t validator;
    void *usr;
}   htls_ech_extension_registry_entry_t;

static htls_ech_extension_registry_entry_t htls_ech_extension_registry[HTLS_ECH_EXTENSION_REGISTRY_MAX];

bool htls_ech_config_extension_is_reserved(uint16_t type)
{
    if(type==0)
    {
        return true;
    }
    uint8_t high=(uint8_t)(type>>8);
    uint8_t low=(uint8_t)(type&0xFF);
    return (high==low) && ((high&0xF0)!=0) && ((low&0x0F)==0x0A);
}

static const htls_ech_extension_registry_entry_t *htls_ech_extension_find(uint16_t type)
{
    for(size_t i=0; i<HTLS_ECH_EXTENSION_REGISTRY_MAX; i++)
    {
        if((htls_ech_extension_registry[i].type!=0) && (htls_ech_extension_registry[i].type==type))
        {
            return &htls_ech_extension_registry[i];
        }
    }
    return NULL;
}

bool htls_ech_config_extension_register(uint16_t type,htls_ech_config_extension_validator_t validator,void *usr)
{
    if((type==0) || htls_ech_config_extension_is_reserved(type) || (validator==NULL))
    {
        return false;
    }
    for(size_t i=0; i<HTLS_ECH_EXTENSION_REGISTRY_MAX; i++)
    {
        if(htls_ech_extension_registry[i].type==type)
        {
            htls_ech_extension_registry[i].validator=validator;
            htls_ech_extension_registry[i].usr=usr;
            return true;
        }
    }
    for(size_t i=0; i<HTLS_ECH_EXTENSION_REGISTRY_MAX; i++)
    {
        if(htls_ech_extension_registry[i].type==0)
        {
            htls_ech_extension_registry[i].type=type;
            htls_ech_extension_registry[i].validator=validator;
            htls_ech_extension_registry[i].usr=usr;
            return true;
        }
    }
    return false;
}

void htls_ech_config_extension_unregister(uint16_t type)
{
    for(size_t i=0; i<HTLS_ECH_EXTENSION_REGISTRY_MAX; i++)
    {
        if((htls_ech_extension_registry[i].type!=0) && (htls_ech_extension_registry[i].type==type))
        {
            htls_ech_extension_registry[i].type=0;
            htls_ech_extension_registry[i].validator=NULL;
            htls_ech_extension_registry[i].usr=NULL;
        }
    }
}

static bool htls_ech_extension_validate(uint16_t type,const uint8_t *data,size_t length)
{
    if((type&HTLS_ECH_EXTENSION_MANDATORY)!=0)
    {
        if(htls_ech_extension_find(type)==NULL)
        {
            /* 未知强制扩展：拒绝该ECHConfig。 */
            return false;
        }
    }
    const htls_ech_extension_registry_entry_t *entry=htls_ech_extension_find(type);
    if((entry!=NULL) && !entry->validator(type,data,length,entry->usr))
    {
        return false;
    }
    return true;
}

static bool htls_ech_extensions_validate(const uint8_t *data,size_t length)
{
    if((data==NULL) && (length>0))
    {
        return false;
    }
    size_t offset=0;
    while(offset<length)
    {
        if((offset+4)>length)
        {
            return false;
        }
        uint16_t type=(uint16_t)(((uint16_t)data[offset]<<8)|data[offset+1]);
        uint16_t ext_length=(uint16_t)(((uint16_t)data[offset+2]<<8)|data[offset+3]);
        if((offset+4+ext_length)>length)
        {
            return false;
        }
        for(size_t i=0; i<offset; )
        {
            uint16_t previous_type=(uint16_t)(((uint16_t)data[i]<<8)|data[i+1]);
            uint16_t previous_length=(uint16_t)(((uint16_t)data[i+2]<<8)|data[i+3]);
            if(previous_type==type)
            {
                return false;
            }
            i+=4+previous_length;
        }
        if(!htls_ech_extension_validate(type,data+offset+4,ext_length))
        {
            return false;
        }
        offset+=4+ext_length;
    }
    return true;
}

static bool htls_ech_parse_extensions(const uint8_t *data,size_t length,htls_ech_config_t *config)
{
    if((data==NULL) && (length>0))
    {
        return false;
    }
    if(length>sizeof(config->extensions))
    {
        return false;
    }
    if(!htls_ech_extensions_validate(data,length))
    {
        return false;
    }
    if(length>0)
    {
        memcpy(config->extensions,data,length);
    }
    config->extensions_length=length;
    return true;
}

bool htls_ech_config_extension_add(htls_ech_config_t *config,uint16_t type,const uint8_t *data,size_t length)
{
    if((config==NULL) || ((data==NULL) && (length>0)) || (length>0xFFFF)
            || (config->extensions_length>sizeof(config->extensions)))
    {
        return false;
    }
    if(!htls_ech_extensions_validate(config->extensions,config->extensions_length))
    {
        return false;
    }
    for(size_t i=0; i<config->extensions_length; )
    {
        uint16_t previous_type=(uint16_t)(((uint16_t)config->extensions[i]<<8)|config->extensions[i+1]);
        uint16_t previous_length=(uint16_t)(((uint16_t)config->extensions[i+2]<<8)|config->extensions[i+3]);
        if(previous_type==type)
        {
            return false;
        }
        i+=4+previous_length;
    }
    if(!htls_ech_extension_validate(type,data,length))
    {
        return false;
    }
    size_t extension_length=4+length;
    if((extension_length>(sizeof(config->extensions)-config->extensions_length)))
    {
        return false;
    }
    uint8_t *destination=config->extensions+config->extensions_length;
    destination[0]=(uint8_t)(type>>8);
    destination[1]=(uint8_t)type;
    destination[2]=(uint8_t)(length>>8);
    destination[3]=(uint8_t)length;
    if(length>0)
    {
        memcpy(destination+4,data,length);
    }
    config->extensions_length+=extension_length;
    return true;
}

bool htls_ech_config_extension_get(const htls_ech_config_t *config,uint16_t type,const uint8_t **data,size_t *length)
{
    if((config==NULL) || (config->extensions_length>sizeof(config->extensions)))
    {
        return false;
    }
    size_t offset=0;
    while(offset<config->extensions_length)
    {
        if((offset+4)>config->extensions_length)
        {
            return false;
        }
        uint16_t current_type=(uint16_t)(((uint16_t)config->extensions[offset]<<8)|config->extensions[offset+1]);
        uint16_t current_length=(uint16_t)(((uint16_t)config->extensions[offset+2]<<8)|config->extensions[offset+3]);
        if((offset+4+current_length)>config->extensions_length)
        {
            return false;
        }
        if(current_type==type)
        {
            if(data!=NULL) *data=config->extensions+offset+4;
            if(length!=NULL) *length=current_length;
            return true;
        }
        offset+=4+current_length;
    }
    return false;
}

static bool htls_ech_parse_contents(const uint8_t *contents,size_t contents_length,htls_ech_config_t *config)
{
    htls_reader_t reader;
    htls_reader_init(&reader,contents,contents_length);
    config->config_id=htls_reader_u8(&reader);
    config->kem_id=htls_reader_u16(&reader);
    if(!reader.flags.ok || !htls_ech_kem_supported(config->kem_id))
    {
        return false;
    }
    size_t expected_public_key_length=hhpke_kem_enc_length(config->kem_id);
    uint16_t public_key_length=htls_reader_u16(&reader);
    const uint8_t *public_key=htls_reader_bytes(&reader,public_key_length);
    if(!reader.flags.ok || (public_key==NULL)
            || (public_key_length!=expected_public_key_length)
            || (public_key_length>sizeof(config->public_key)))
    {
        return false;
    }
    memcpy(config->public_key,public_key,public_key_length);
    config->public_key_length=public_key_length;
    uint16_t cipher_suites_length=htls_reader_u16(&reader);
    if(!reader.flags.ok || (cipher_suites_length<4) || ((cipher_suites_length%4)!=0))
    {
        return false;
    }
    size_t cipher_suite_count=cipher_suites_length/4;
    config->cipher_suite_count=0;
    for(size_t i=0; i<cipher_suite_count; i++)
    {
        uint16_t kdf_id=htls_reader_u16(&reader);
        uint16_t aead_id=htls_reader_u16(&reader);
        if(!reader.flags.ok)
        {
            return false;
        }
        if(!htls_ech_kdf_supported(kdf_id) || !htls_ech_aead_supported(aead_id))
        {
            /* RFC 9849 4：忽略不支持的套件，保留后续支持项。 */
            continue;
        }
        if(config->cipher_suite_count<HTLS_ECH_CIPHER_SUITE_MAX)
        {
            config->cipher_suites[config->cipher_suite_count].kdf_id=kdf_id;
            config->cipher_suites[config->cipher_suite_count].aead_id=aead_id;
            config->cipher_suite_count++;
        }
    }
    if(config->cipher_suite_count==0)
    {
        return false;
    }
    config->maximum_name_length=htls_reader_u8(&reader);
    uint8_t public_name_length=htls_reader_u8(&reader);
    const uint8_t *public_name=htls_reader_bytes(&reader,public_name_length);
    if(!reader.flags.ok || (public_name==NULL) || (public_name_length==0))
    {
        return false;
    }
    for(size_t i=0; i<public_name_length; i++)
    {
        if(public_name[i]==0)
        {
            return false;
        }
    }
    memcpy(config->public_name,public_name,public_name_length);
    config->public_name[public_name_length]='\0';
    config->public_name_length=public_name_length;
    uint16_t extensions_length=htls_reader_u16(&reader);
    const uint8_t *extensions=htls_reader_bytes(&reader,extensions_length);
    if(!reader.flags.ok || ((extensions==NULL) && (extensions_length>0)))
    {
        return false;
    }
    if(!htls_ech_parse_extensions(extensions,extensions_length,config))
    {
        return false;
    }
    return reader.htls_tls_offset==reader.htls_tls_length;
}

bool htls_ech_config_parse(const uint8_t *data,size_t length,htls_ech_config_t *config)
{
    if((data==NULL) || (config==NULL) || (length>HTLS_ECH_RAW_MAX))
    {
        return false;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,data,length);
    uint16_t version=htls_reader_u16(&reader);
    uint16_t contents_length=htls_reader_u16(&reader);
    if(!reader.flags.ok || (version!=HTLS_ECH_VERSION))
    {
        return false;
    }
    const uint8_t *contents=htls_reader_bytes(&reader,contents_length);
    if(!reader.flags.ok || (contents==NULL) || (reader.htls_tls_offset!=reader.htls_tls_length))
    {
        return false;
    }
    memset(config,0,sizeof(*config));
    if(!htls_ech_parse_contents(contents,contents_length,config))
    {
        return false;
    }
    memcpy(config->raw,data,length);
    config->raw_length=length;
    return true;
}

bool htls_ech_config_list_parse(const uint8_t *data,size_t length,htls_ech_config_t *configs,size_t capacity,size_t *count)
{
    if((data==NULL) || (configs==NULL) || (count==NULL) || (capacity==0))
    {
        return false;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,data,length);
    uint16_t list_length=htls_reader_u16(&reader);
    const uint8_t *list=htls_reader_bytes(&reader,list_length);
    if(!reader.flags.ok || (list==NULL) || (reader.htls_tls_offset!=reader.htls_tls_length))
    {
        return false;
    }
    size_t parsed=0;
    size_t offset=0;
    while(offset<list_length)
    {
        if((offset+4)>list_length)
        {
            return false;
        }
        uint16_t contents_length=(uint16_t)(((uint16_t)list[offset+2]<<8)|list[offset+3]);
        size_t config_length=4+contents_length;
        if((offset+config_length)>list_length)
        {
            return false;
        }
        if(parsed>=capacity)
        {
            return false;
        }
        if(!htls_ech_config_parse(list+offset,config_length,&configs[parsed]))
        {
            /* 跳过损坏/不支持配置；外层length仍可继续定位下一项。 */
            offset+=config_length;
            continue;
        }
        parsed++;
        offset+=config_length;
    }
    *count=parsed;
    return parsed>0;
}

bool htls_ech_config_init_kem(htls_ech_config_t *config,uint8_t config_id,uint16_t kem_id,
                              const uint8_t *public_key,size_t public_key_length,
                              const char *public_name,uint8_t maximum_name_length)
{
    if((config==NULL) || (public_key==NULL) || (public_name==NULL))
    {
        return false;
    }
    if(!htls_ech_kem_supported(kem_id) || (public_key_length!=hhpke_kem_enc_length(kem_id))
            || (public_key_length>sizeof(config->public_key)))
    {
        return false;
    }
    if(!htls_ech_public_name_valid(public_name))
    {
        return false;
    }
    size_t public_name_length=strlen(public_name);
    memset(config,0,sizeof(*config));
    config->config_id=config_id;
    config->kem_id=kem_id;
    memcpy(config->public_key,public_key,public_key_length);
    config->public_key_length=public_key_length;
    config->cipher_suites[0].kdf_id=HTLS_ECH_KDF_SHA256;
    config->cipher_suites[0].aead_id=HTLS_ECH_AEAD_AES128_GCM;
    config->cipher_suites[1].kdf_id=HTLS_ECH_KDF_SHA256;
    config->cipher_suites[1].aead_id=HTLS_ECH_AEAD_AES256_GCM;
    config->cipher_suites[2].kdf_id=HTLS_ECH_KDF_SHA256;
    config->cipher_suites[2].aead_id=HTLS_ECH_AEAD_CHACHA20_POLY1305;
    config->cipher_suite_count=3;
    config->maximum_name_length=maximum_name_length;
    memcpy(config->public_name,public_name,public_name_length);
    config->public_name[public_name_length]='\0';
    config->public_name_length=public_name_length;
    config->extensions_length=0;
    config->raw_length=0;
    return true;
}

bool htls_ech_config_init(htls_ech_config_t *config,uint8_t config_id,const uint8_t public_key[32],const char *public_name,uint8_t maximum_name_length)
{
    return htls_ech_config_init_kem(config,config_id,HTLS_ECH_KEM_X25519,public_key,32,public_name,maximum_name_length);
}

bool htls_ech_config_encode(htls_ech_config_t *config,uint8_t *output,size_t capacity,size_t *output_length)
{
    if((config==NULL) || (output==NULL) || (output_length==NULL))
    {
        return false;
    }
    if(!htls_ech_kem_supported(config->kem_id)
            || (config->public_key_length!=hhpke_kem_enc_length(config->kem_id))
            || (config->public_key_length>sizeof(config->public_key))
            || (config->cipher_suite_count==0)
            || (config->cipher_suite_count>HTLS_ECH_CIPHER_SUITE_MAX)
            || (config->public_name_length==0)
            || (config->public_name_length>HTLS_ECH_PUBLIC_NAME_MAX)
            || (memchr(config->public_name,'\0',sizeof(config->public_name))==NULL)
            || (strlen(config->public_name)!=config->public_name_length)
            || !htls_ech_public_name_valid(config->public_name)
            || (config->extensions_length>sizeof(config->extensions)))
    {
        return false;
    }
    uint8_t contents[HTLS_ECH_RAW_MAX];
    htls_writer_t writer;
    htls_writer_init(&writer,contents,sizeof(contents));
    htls_writer_u8(&writer,config->config_id);
    htls_writer_u16(&writer,config->kem_id);
    htls_writer_u16(&writer,(uint16_t)config->public_key_length);
    htls_writer_bytes(&writer,config->public_key,config->public_key_length);
    htls_writer_u16(&writer,(uint16_t)(config->cipher_suite_count*4));
    for(size_t i=0; i<config->cipher_suite_count; i++)
    {
        if(!htls_ech_kdf_supported(config->cipher_suites[i].kdf_id)
                || !htls_ech_aead_supported(config->cipher_suites[i].aead_id))
        {
            return false;
        }
        htls_writer_u16(&writer,config->cipher_suites[i].kdf_id);
        htls_writer_u16(&writer,config->cipher_suites[i].aead_id);
    }
    htls_writer_u8(&writer,config->maximum_name_length);
    htls_writer_u8(&writer,(uint8_t)config->public_name_length);
    htls_writer_bytes(&writer,(const uint8_t *)config->public_name,config->public_name_length);
    htls_writer_u16(&writer,(uint16_t)config->extensions_length);
    if(config->extensions_length>0)
    {
        htls_writer_bytes(&writer,config->extensions,config->extensions_length);
    }
    if(!writer.flags.ok)
    {
        return false;
    }
    size_t config_length=4+writer.htls_tls_length;
    if((config_length>capacity) || (config_length>sizeof(config->raw)))
    {
        return false;
    }
    output[0]=(uint8_t)(HTLS_ECH_VERSION>>8);
    output[1]=(uint8_t)HTLS_ECH_VERSION;
    output[2]=(uint8_t)(writer.htls_tls_length>>8);
    output[3]=(uint8_t)writer.htls_tls_length;
    memcpy(output+4,contents,writer.htls_tls_length);
    memcpy(config->raw,output,config_length);
    config->raw_length=config_length;
    *output_length=config_length;
    return true;
}

bool htls_ech_config_list_encode(htls_ech_config_t *configs,size_t count,uint8_t *output,size_t capacity,size_t *output_length)
{
    if((configs==NULL) || (count==0) || (count>HTLS_ECH_CONFIG_MAX)
            || (output==NULL) || (output_length==NULL) || (capacity<2))
    {
        return false;
    }
    size_t offset=2;
    for(size_t i=0; i<count; i++)
    {
        size_t config_length=0;
        if(!htls_ech_config_encode(&configs[i],output+offset,capacity-offset,&config_length))
        {
            return false;
        }
        offset+=config_length;
    }
    size_t list_length=offset-2;
    if(list_length>0xFFFF)
    {
        return false;
    }
    output[0]=(uint8_t)(list_length>>8);
    output[1]=(uint8_t)list_length;
    *output_length=offset;
    return true;
}

bool htls_ech_config_suite_supported(const htls_ech_config_t *config,uint16_t kdf_id,uint16_t aead_id)
{
    if((config==NULL) || (config->cipher_suite_count==0)
            || !htls_ech_kdf_supported(kdf_id) || !htls_ech_aead_supported(aead_id))
    {
        return false;
    }
    for(size_t i=0; i<config->cipher_suite_count; i++)
    {
        if((config->cipher_suites[i].kdf_id==kdf_id) && (config->cipher_suites[i].aead_id==aead_id))
        {
            return true;
        }
    }
    return false;
}

bool htls_ech_config_select_suite(const htls_ech_config_t *config,uint16_t *kdf_id,uint16_t *aead_id)
{
    if((config==NULL) || (config->cipher_suite_count==0))
    {
        return false;
    }
    for(size_t i=0; i<config->cipher_suite_count; i++)
    {
        if(htls_ech_config_suite_supported(config,config->cipher_suites[i].kdf_id,config->cipher_suites[i].aead_id))
        {
            if(kdf_id!=NULL) *kdf_id=config->cipher_suites[i].kdf_id;
            if(aead_id!=NULL) *aead_id=config->cipher_suites[i].aead_id;
            return true;
        }
    }
    return false;
}

static bool htls_ech_hpke_info(const htls_ech_config_t *config,uint8_t *info,size_t capacity,size_t *info_length)
{
    static const char prefix[]="tls ech";
    if((config==NULL) || (config->raw_length==0) || (info==NULL) || (info_length==NULL))
    {
        return false;
    }
    size_t required=sizeof(prefix)+config->raw_length; /* sizeof含NUL，正好是"tls ech"||0x00 */
    if(required>capacity)
    {
        return false;
    }
    memcpy(info,prefix,sizeof(prefix));
    memcpy(info+sizeof(prefix),config->raw,config->raw_length);
    *info_length=required;
    return true;
}

bool htls_ech_hpke_sender_init(hhpke_context_ex_t *context,const htls_ech_config_t *config,
                               const uint8_t *ephemeral_private_key,size_t ephemeral_private_key_length,
                               uint8_t *enc,size_t enc_capacity,size_t *enc_length,
                               uint16_t *kdf_id,uint16_t *aead_id)
{
    if((context==NULL) || (config==NULL) || (enc==NULL) || (enc_length==NULL))
    {
        return false;
    }
    if(!htls_ech_kem_supported(config->kem_id)
            || (config->public_key_length!=hhpke_kem_enc_length(config->kem_id))
            || (config->public_key_length>sizeof(config->public_key)))
    {
        return false;
    }
    uint16_t selected_kdf=0;
    uint16_t selected_aead=0;
    if(!htls_ech_config_select_suite(config,&selected_kdf,&selected_aead))
    {
        return false;
    }
    uint8_t info[16+HTLS_ECH_RAW_MAX];
    size_t info_length=0;
    if(!htls_ech_hpke_info(config,info,sizeof(info),&info_length))
    {
        return false;
    }
    size_t kem_enc_length=hhpke_kem_enc_length(config->kem_id);
    if((kem_enc_length==0) || (enc_capacity<kem_enc_length))
    {
        return false;
    }
    memset(context,0,sizeof(*context));
    bool ok;
    if(ephemeral_private_key!=NULL)
    {
        ok=hhpke_setup_sender_kem_derand_ex(context,enc,kem_enc_length,
                                            config->public_key,config->public_key_length,
                                            ephemeral_private_key,ephemeral_private_key_length,
                                            config->kem_id,HHPKE_MODE_BASE,selected_kdf,selected_aead,
                                            NULL,0,NULL,0,info,info_length,NULL,0);
    }
    else
    {
        ok=hhpke_setup_sender_kem_ex(context,enc,kem_enc_length,
                                     config->public_key,config->public_key_length,
                                     config->kem_id,HHPKE_MODE_BASE,selected_kdf,selected_aead,
                                     NULL,0,NULL,0,info,info_length,NULL,0);
    }
    if(!ok)
    {
        hhpke_cleanup_ex(context);
        return false;
    }
    *enc_length=kem_enc_length;
    if(kdf_id!=NULL)
    {
        *kdf_id=selected_kdf;
    }
    if(aead_id!=NULL)
    {
        *aead_id=selected_aead;
    }
    return true;
}

bool htls_ech_hpke_receiver_init(hhpke_context_ex_t *context,const htls_ech_config_t *config,
                                 const uint8_t *private_key,size_t private_key_length,
                                 const uint8_t *enc,size_t enc_length,
                                 uint16_t kdf_id,uint16_t aead_id)
{
    if((context==NULL) || (config==NULL) || (private_key==NULL) || (enc==NULL))
    {
        return false;
    }
    if(!htls_ech_kem_supported(config->kem_id)
            || (config->public_key_length!=hhpke_kem_enc_length(config->kem_id))
            || (config->public_key_length>sizeof(config->public_key)))
    {
        return false;
    }
    uint16_t selected_kdf=kdf_id;
    uint16_t selected_aead=aead_id;
    if((selected_kdf==0) && (selected_aead==0))
    {
        if(!htls_ech_config_select_suite(config,&selected_kdf,&selected_aead))
        {
            return false;
        }
    }
    else if(!htls_ech_config_suite_supported(config,selected_kdf,selected_aead))
    {
        return false;
    }
    if((private_key_length!=hhpke_kem_private_key_length(config->kem_id))
            || (enc_length!=hhpke_kem_enc_length(config->kem_id)))
    {
        return false;
    }
    uint8_t info[16+HTLS_ECH_RAW_MAX];
    size_t info_length=0;
    if(!htls_ech_hpke_info(config,info,sizeof(info),&info_length))
    {
        return false;
    }
    memset(context,0,sizeof(*context));
    if(!hhpke_setup_receiver_kem_ex(context,enc,enc_length,private_key,private_key_length,
                                    config->kem_id,HHPKE_MODE_BASE,selected_kdf,selected_aead,
                                    NULL,0,NULL,0,info,info_length,NULL,0))
    {
        hhpke_cleanup_ex(context);
        return false;
    }
    return true;
}

bool htls_ech_hpke_seal_ex(const htls_ech_config_t *config,const uint8_t *inner,size_t inner_length,
                           const uint8_t *aad,size_t aad_length,
                           uint8_t *enc,size_t enc_capacity,size_t *enc_length,
                           uint8_t *payload,size_t capacity,size_t *payload_length)
{
    return htls_ech_hpke_seal_derand_ex(config,inner,inner_length,aad,aad_length,NULL,0,
                                        enc,enc_capacity,enc_length,payload,capacity,payload_length);
}

bool htls_ech_hpke_seal_derand_ex(const htls_ech_config_t *config,const uint8_t *inner,size_t inner_length,
                                  const uint8_t *aad,size_t aad_length,
                                  const uint8_t *ephemeral_private_key,size_t ephemeral_private_key_length,
                                  uint8_t *enc,size_t enc_capacity,size_t *enc_length,
                                  uint8_t *payload,size_t capacity,size_t *payload_length)
{
    if((config==NULL) || (inner==NULL) || (enc==NULL) || (payload==NULL) || (payload_length==NULL))
    {
        return false;
    }
    if(inner_length>(SIZE_MAX-16))
    {
        return false;
    }
    if((ephemeral_private_key==NULL) && (ephemeral_private_key_length!=0))
    {
        return false;
    }
    if(capacity<(inner_length+16))
    {
        return false;
    }
    hhpke_context_ex_t context;
    memset(&context,0,sizeof(context));
    if(!htls_ech_hpke_sender_init(&context,config,ephemeral_private_key,ephemeral_private_key_length,
                                  enc,enc_capacity,enc_length,NULL,NULL))
    {
        return false;
    }
    bool ok=hhpke_seal_ex(&context,aad,aad_length,inner,inner_length,payload);
    hhpke_cleanup_ex(&context);
    if(!ok)
    {
        return false;
    }
    *payload_length=inner_length+16;
    return true;
}

bool htls_ech_hpke_seal(const htls_ech_config_t *config,const uint8_t *inner,size_t inner_length,
                        const uint8_t *aad,size_t aad_length,
                        uint8_t enc[32],uint8_t *payload,size_t capacity,size_t *payload_length)
{
    size_t enc_length=0;
    if(!htls_ech_hpke_seal_ex(config,inner,inner_length,aad,aad_length,enc,32,&enc_length,
                              payload,capacity,payload_length))
    {
        return false;
    }
    return enc_length==32;
}

bool htls_ech_hpke_seal_derand(const htls_ech_config_t *config,const uint8_t *inner,size_t inner_length,
                               const uint8_t *aad,size_t aad_length,const uint8_t ephemeral_private_key[32],
                               uint8_t enc[32],uint8_t *payload,size_t capacity,size_t *payload_length)
{
    size_t enc_length=0;
    if(!htls_ech_hpke_seal_derand_ex(config,inner,inner_length,aad,aad_length,
                                     ephemeral_private_key,32,enc,32,&enc_length,payload,capacity,payload_length))
    {
        return false;
    }
    return enc_length==32;
}

bool htls_ech_hpke_open_ex(const htls_ech_config_t *config,
                           const uint8_t *private_key,size_t private_key_length,
                           const uint8_t *enc,size_t enc_length,
                           const uint8_t *aad,size_t aad_length,
                           const uint8_t *payload,size_t payload_length,
                           uint8_t *inner,size_t capacity,size_t *inner_length)
{
    if((config==NULL) || (private_key==NULL) || (enc==NULL) || (payload==NULL)
            || (inner==NULL) || (inner_length==NULL) || (payload_length<16))
    {
        return false;
    }
    size_t plain_length=payload_length-16;
    if(plain_length>capacity)
    {
        return false;
    }
    hhpke_context_ex_t context;
    memset(&context,0,sizeof(context));
    if(!htls_ech_hpke_receiver_init(&context,config,private_key,private_key_length,enc,enc_length,0,0))
    {
        return false;
    }
    bool ok=hhpke_open_ex(&context,aad,aad_length,payload,payload_length,inner);
    hhpke_cleanup_ex(&context);
    if(!ok)
    {
        return false;
    }
    *inner_length=plain_length;
    return true;
}

bool htls_ech_hpke_open(const htls_ech_config_t *config,const uint8_t private_key[32],
                        const uint8_t enc[32],const uint8_t *aad,size_t aad_length,
                        const uint8_t *payload,size_t payload_length,
                        uint8_t *inner,size_t capacity,size_t *inner_length)
{
    return htls_ech_hpke_open_ex(config,private_key,32,enc,32,aad,aad_length,payload,payload_length,inner,capacity,inner_length);
}

bool htls_ech_public_name_valid(const char *public_name)
{
    if(public_name==NULL)
    {
        return false;
    }
    size_t length=strlen(public_name);
    if((length==0) || (length>HTLS_ECH_PUBLIC_NAME_MAX))
    {
        return false;
    }
    if((public_name[0]=='.') || (public_name[length-1]=='.'))
    {
        return false;
    }
    size_t label_start=0;
    size_t label_count=0;
    for(size_t i=0; i<=length; i++)
    {
        if((i==length) || (public_name[i]=='.'))
        {
            size_t label_length=i-label_start;
            if((label_length==0) || (label_length>63))
            {
                return false;
            }
            if((public_name[label_start]=='-') || (public_name[i-1]=='-'))
            {
                return false;
            }
            for(size_t j=label_start; j<i; j++)
            {
                char c=public_name[j];
                bool ldh=((c>='a') && (c<='z')) || ((c>='A') && (c<='Z'))
                         || ((c>='0') && (c<='9')) || (c=='-');
                if(!ldh)
                {
                    return false;
                }
            }
            label_count++;
            label_start=i+1;
        }
    }
    if(label_count<2)
    {
        /* 单标签名不适合作为public_name（避免内部名/裸主机名歧义）。 */
        return false;
    }
    /* 拒绝IPv4字面量：最后标签全数字，或0x/0X+十六进制。 */
    size_t last_start=0;
    for(size_t i=0; i<length; i++)
    {
        if(public_name[i]=='.')
        {
            last_start=i+1;
        }
    }
    size_t last_length=length-last_start;
    bool all_digits=true;
    for(size_t i=last_start; i<length; i++)
    {
        if((public_name[i]<'0') || (public_name[i]>'9'))
        {
            all_digits=false;
            break;
        }
    }
    if(all_digits)
    {
        return false;
    }
    if((last_length>=2) && (public_name[last_start]=='0')
            && ((public_name[last_start+1]=='x') || (public_name[last_start+1]=='X')))
    {
        bool all_hex=true;
        for(size_t i=last_start+2; i<length; i++)
        {
            char c=public_name[i];
            bool hex=((c>='0') && (c<='9')) || ((c>='a') && (c<='f')) || ((c>='A') && (c<='F'));
            if(!hex)
            {
                all_hex=false;
                break;
            }
        }
        if(all_hex)
        {
            return false;
        }
    }
    return true;
}

bool htls_ech_client_config_parse(const uint8_t *data,size_t length,htls_ech_client_config_t *config)
{
    if((data==NULL) || (config==NULL))
    {
        return false;
    }
    htls_ech_config_t parsed[HTLS_ECH_CONFIG_MAX];
    size_t parsed_count=0;
    if(!htls_ech_config_list_parse(data,length,parsed,HTLS_ECH_CONFIG_MAX,&parsed_count))
    {
        return false;
    }
    memset(config,0,sizeof(*config));
    for(size_t i=0; i<parsed_count; i++)
    {
        if(!htls_ech_public_name_valid(parsed[i].public_name))
        {
            continue;
        }
        config->configs[config->count++]=parsed[i];
    }
    return config->count>0;
}

bool htls_ech_server_config_add_ex(htls_ech_server_config_t *config,const htls_ech_config_t *entry,
                                   const uint8_t *private_key,size_t private_key_length)
{
    if((config==NULL) || (entry==NULL) || (private_key==NULL))
    {
        return false;
    }
    if((config->count>=HTLS_ECH_CONFIG_MAX)
            || !htls_ech_kem_supported(entry->kem_id)
            || (entry->public_key_length!=hhpke_kem_enc_length(entry->kem_id))
            || (entry->public_key_length>sizeof(entry->public_key))
            || !htls_ech_public_name_valid(entry->public_name))
    {
        return false;
    }
    if(private_key_length!=hhpke_kem_private_key_length(entry->kem_id)
            || (private_key_length>sizeof(config->entries[0].private_key)))
    {
        return false;
    }
    for(size_t i=0; i<config->count; i++)
    {
        if(config->entries[i].config.config_id==entry->config_id)
        {
            return false;
        }
    }
    uint8_t derived_public_key[HTLS_ECH_PUBLIC_KEY_MAX];
    memset(derived_public_key,0,sizeof(derived_public_key));
    if(!hhpke_kem_public_key_from_private(entry->kem_id,private_key,private_key_length,
                                          derived_public_key,entry->public_key_length))
    {
        return false;
    }
    if(memcmp(derived_public_key,entry->public_key,entry->public_key_length)!=0)
    {
        return false;
    }
    config->entries[config->count].config=*entry;
    memcpy(config->entries[config->count].private_key,private_key,private_key_length);
    config->entries[config->count].private_key_length=private_key_length;
    config->count++;
    return true;
}

bool htls_ech_server_config_add(htls_ech_server_config_t *config,const htls_ech_config_t *entry,const uint8_t private_key[32])
{
    return htls_ech_server_config_add_ex(config,entry,private_key,32);
}

const htls_ech_server_config_entry_t *htls_ech_server_config_find(const htls_ech_server_config_t *config,uint8_t config_id)
{
    if(config==NULL)
    {
        return NULL;
    }
    for(size_t i=0; i<config->count; i++)
    {
        if(config->entries[i].config.config_id==config_id)
        {
            return &config->entries[i];
        }
    }
    return NULL;
}
