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

static bool htls_ech_kdf_supported(uint16_t kdf_id)
{
    return kdf_id==HTLS_ECH_KDF_SHA256;
}

static bool htls_ech_aead_supported(uint16_t aead_id)
{
    return (aead_id==HTLS_ECH_AEAD_AES128_GCM)
           || (aead_id==HTLS_ECH_AEAD_AES256_GCM)
           || (aead_id==HTLS_ECH_AEAD_CHACHA20_POLY1305);
}

static bool htls_ech_extension_is_known(uint16_t type)
{
    (void)type;
    /* 当前未实现任何ECHConfig扩展。 */
    return false;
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
    uint16_t seen[16];
    size_t seen_count=0;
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
        if((type&0x8000)!=0 && !htls_ech_extension_is_known(type))
        {
            /* 未知强制扩展：拒绝该ECHConfig。 */
            return false;
        }
        for(size_t i=0; i<seen_count; i++)
        {
            if(seen[i]==type)
            {
                return false;
            }
        }
        if(seen_count<sizeof(seen)/sizeof(seen[0]))
        {
            seen[seen_count++]=type;
        }
        offset+=4+ext_length;
    }
    memcpy(config->extensions,data,length);
    config->extensions_length=length;
    return true;
}

static bool htls_ech_parse_contents(const uint8_t *contents,size_t contents_length,htls_ech_config_t *config)
{
    htls_reader_t reader;
    htls_reader_init(&reader,contents,contents_length);
    config->config_id=htls_reader_u8(&reader);
    config->kem_id=htls_reader_u16(&reader);
    if(!reader.flags.ok || (config->kem_id!=HTLS_ECH_KEM_X25519))
    {
        return false;
    }
    uint16_t public_key_length=htls_reader_u16(&reader);
    const uint8_t *public_key=htls_reader_bytes(&reader,public_key_length);
    if(!reader.flags.ok || (public_key==NULL) || (public_key_length!=HTLS_ECH_PUBLIC_KEY_MAX))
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
    if(!reader.flags.ok || (public_name==NULL) || (public_name_length==0)
            || (public_name_length>HTLS_ECH_PUBLIC_NAME_MAX))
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

bool htls_ech_config_init(htls_ech_config_t *config,uint8_t config_id,const uint8_t public_key[32],const char *public_name,uint8_t maximum_name_length)
{
    if((config==NULL) || (public_key==NULL) || (public_name==NULL))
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
    config->kem_id=HTLS_ECH_KEM_X25519;
    memcpy(config->public_key,public_key,HTLS_ECH_PUBLIC_KEY_MAX);
    config->public_key_length=HTLS_ECH_PUBLIC_KEY_MAX;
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

bool htls_ech_config_encode(htls_ech_config_t *config,uint8_t *output,size_t capacity,size_t *output_length)
{
    if((config==NULL) || (output==NULL) || (output_length==NULL))
    {
        return false;
    }
    if((config->kem_id!=HTLS_ECH_KEM_X25519)
            || (config->public_key_length!=HTLS_ECH_PUBLIC_KEY_MAX)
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

bool htls_ech_config_select_suite(const htls_ech_config_t *config,uint16_t *kdf_id,uint16_t *aead_id)
{
    if((config==NULL) || (config->cipher_suite_count==0))
    {
        return false;
    }
    for(size_t i=0; i<config->cipher_suite_count; i++)
    {
        if(htls_ech_kdf_supported(config->cipher_suites[i].kdf_id)
                && htls_ech_aead_supported(config->cipher_suites[i].aead_id))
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

bool htls_ech_hpke_sender_init(hhpke_context_t *context,const htls_ech_config_t *config,
                               const uint8_t ephemeral_private_key[32],uint8_t enc[32],
                               uint16_t *kdf_id,uint16_t *aead_id)
{
    if((context==NULL) || (config==NULL) || (ephemeral_private_key==NULL) || (enc==NULL))
    {
        return false;
    }
    if(config->public_key_length!=HTLS_ECH_PUBLIC_KEY_MAX)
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
    static const uint8_t basepoint[32]={9};
    hx25519_scalarmult(enc,ephemeral_private_key,basepoint);
    memset(context,0,sizeof(*context));
    if(!hhpke_setup_sender_derand(context,enc,config->public_key,ephemeral_private_key,
                                  HHPKE_MODE_BASE,NULL,0,NULL,0,info,info_length,selected_aead))
    {
        return false;
    }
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

bool htls_ech_hpke_receiver_init(hhpke_context_t *context,const htls_ech_config_t *config,
                                 const uint8_t private_key[32],const uint8_t enc[32],
                                 uint16_t *kdf_id,uint16_t *aead_id)
{
    if((context==NULL) || (config==NULL) || (private_key==NULL) || (enc==NULL))
    {
        return false;
    }
    if(config->public_key_length!=HTLS_ECH_PUBLIC_KEY_MAX)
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
    memset(context,0,sizeof(*context));
    if(!hhpke_setup_receiver(context,enc,private_key,HHPKE_MODE_BASE,NULL,0,NULL,0,info,info_length,selected_aead))
    {
        return false;
    }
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

bool htls_ech_hpke_seal(const htls_ech_config_t *config,const uint8_t *inner,size_t inner_length,
                        const uint8_t *aad,size_t aad_length,
                        uint8_t enc[32],uint8_t *payload,size_t capacity,size_t *payload_length)
{
    if((config==NULL) || (inner==NULL) || (enc==NULL) || (payload==NULL) || (payload_length==NULL))
    {
        return false;
    }
    if((config->public_key_length!=HTLS_ECH_PUBLIC_KEY_MAX) || (inner_length> (SIZE_MAX-16)))
    {
        return false;
    }
    uint16_t kdf_id=0;
    uint16_t aead_id=0;
    if(!htls_ech_config_select_suite(config,&kdf_id,&aead_id))
    {
        return false;
    }
    (void)kdf_id;
    if(capacity<(inner_length+16))
    {
        return false;
    }
    uint8_t info[16+HTLS_ECH_RAW_MAX];
    size_t info_length=0;
    if(!htls_ech_hpke_info(config,info,sizeof(info),&info_length))
    {
        return false;
    }
    hhpke_context_t context;
    memset(&context,0,sizeof(context));
    if(!hhpke_setup_sender(&context,enc,config->public_key,HHPKE_MODE_BASE,NULL,0,NULL,0,info,info_length,aead_id))
    {
        return false;
    }
    bool ok=hhpke_seal(&context,aad,aad_length,inner,inner_length,payload);
    hhpke_cleanup(&context);
    if(!ok)
    {
        return false;
    }
    *payload_length=inner_length+16;
    return true;
}

bool htls_ech_hpke_seal_derand(const htls_ech_config_t *config,const uint8_t *inner,size_t inner_length,
                               const uint8_t *aad,size_t aad_length,const uint8_t ephemeral_private_key[32],
                               uint8_t enc[32],uint8_t *payload,size_t capacity,size_t *payload_length)
{
    if((config==NULL) || (inner==NULL) || (ephemeral_private_key==NULL) || (enc==NULL)
            || (payload==NULL) || (payload_length==NULL))
    {
        return false;
    }
    if((config->public_key_length!=HTLS_ECH_PUBLIC_KEY_MAX) || (inner_length>(SIZE_MAX-16)))
    {
        return false;
    }
    uint16_t kdf_id=0;
    uint16_t aead_id=0;
    if(!htls_ech_config_select_suite(config,&kdf_id,&aead_id))
    {
        return false;
    }
    (void)kdf_id;
    if(capacity<(inner_length+16))
    {
        return false;
    }
    uint8_t info[16+HTLS_ECH_RAW_MAX];
    size_t info_length=0;
    if(!htls_ech_hpke_info(config,info,sizeof(info),&info_length))
    {
        return false;
    }
    static const uint8_t basepoint[32]={9};
    hx25519_scalarmult(enc,ephemeral_private_key,basepoint);
    hhpke_context_t context;
    memset(&context,0,sizeof(context));
    if(!hhpke_setup_sender_derand(&context,enc,config->public_key,ephemeral_private_key,
                                  HHPKE_MODE_BASE,NULL,0,NULL,0,info,info_length,aead_id))
    {
        return false;
    }
    bool ok=hhpke_seal(&context,aad,aad_length,inner,inner_length,payload);
    hhpke_cleanup(&context);
    if(!ok)
    {
        return false;
    }
    *payload_length=inner_length+16;
    return true;
}

bool htls_ech_hpke_open(const htls_ech_config_t *config,const uint8_t private_key[32],
                        const uint8_t enc[32],const uint8_t *aad,size_t aad_length,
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
    uint16_t kdf_id=0;
    uint16_t aead_id=0;
    if(!htls_ech_config_select_suite(config,&kdf_id,&aead_id))
    {
        return false;
    }
    (void)kdf_id;
    uint8_t info[16+HTLS_ECH_RAW_MAX];
    size_t info_length=0;
    if(!htls_ech_hpke_info(config,info,sizeof(info),&info_length))
    {
        return false;
    }
    hhpke_context_t context;
    memset(&context,0,sizeof(context));
    if(!hhpke_setup_receiver(&context,enc,private_key,HHPKE_MODE_BASE,NULL,0,NULL,0,info,info_length,aead_id))
    {
        return false;
    }
    bool ok=hhpke_open(&context,aad,aad_length,payload,payload_length,inner);
    hhpke_cleanup(&context);
    if(!ok)
    {
        return false;
    }
    *inner_length=plain_length;
    return true;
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

bool htls_ech_server_config_add(htls_ech_server_config_t *config,const htls_ech_config_t *entry,const uint8_t private_key[32])
{
    if((config==NULL) || (entry==NULL) || (private_key==NULL))
    {
        return false;
    }
    if((config->count>=HTLS_ECH_CONFIG_MAX)
            || (entry->public_key_length!=HTLS_ECH_PUBLIC_KEY_MAX)
            || !htls_ech_public_name_valid(entry->public_name))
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
    uint8_t base_point[32];
    memset(base_point,0,sizeof(base_point));
    base_point[0]=9;
    uint8_t derived_public_key[32];
    hx25519_scalarmult(derived_public_key,private_key,base_point);
    if(memcmp(derived_public_key,entry->public_key,HTLS_ECH_PUBLIC_KEY_MAX)!=0)
    {
        return false;
    }
    config->entries[config->count].config=*entry;
    memcpy(config->entries[config->count].private_key,private_key,HTLS_ECH_PUBLIC_KEY_MAX);
    config->count++;
    return true;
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
