/***************************************************************
 * Name:      htls_persist.c
 * Purpose:   实现htls 0-RTT持久化序列化与密钥保护框架
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls.c包含,不单独编译。 */
#include "htls_internal.h"

#define HTLS_PERSIST_HEADER_SIZE        52U
#define HTLS_PERSIST_AAD_SIZE           16U
#define HTLS_PERSIST_PREFIX_SIZE        12U
#define HTLS_PERSIST_FORMAT_VERSION     1U

void htls_persist_config_init(htls_persist_config_t *config)
{
    if(config==NULL)
    {
        return;
    }
    memset(config,0,sizeof(*config));
}

void htls_persist_free(void *data,size_t length)
{
    if(data==NULL)
    {
        return;
    }
    if(length>0)
    {
        htls_secure_zero(data,length);
    }
    hfree(data);
}

static bool htls_persist_config_any(const htls_persist_config_t *config)
{
    if(config==NULL)
    {
        return false;
    }
    return (config->store!=NULL)
           || (config->load!=NULL)
           || (config->remove!=NULL)
           || (config->protect!=NULL)
           || (config->unprotect!=NULL)
           || (config->replay_consume!=NULL)
           || (config->generation_check!=NULL);
}

static bool htls_persist_config_storage_valid(const htls_persist_config_t *config)
{
    if(!htls_persist_config_any(config))
    {
        return false;
    }
    return (config->store!=NULL)
           && (config->load!=NULL)
           && (config->remove!=NULL)
           && (config->protect!=NULL)
           && (config->unprotect!=NULL);
}

static void htls_persist_writer_u64(htls_writer_t *writer,uint64_t value)
{
    for(size_t i=0; i<8; i++)
    {
        htls_writer_u8(writer,(uint8_t)(value>>((7-i)*8)));
    }
}

static uint64_t htls_persist_reader_u64(htls_reader_t *reader)
{
    uint64_t value=0;
    for(size_t i=0; i<8; i++)
    {
        value=(value<<8)|htls_reader_u8(reader);
    }
    return value;
}

static void htls_persist_put_u64(uint8_t *output,uint64_t value)
{
    for(size_t i=0; i<8; i++)
    {
        output[i]=(uint8_t)(value>>((7-i)*8));
    }
}

static uint64_t htls_persist_get_u64(const uint8_t *input)
{
    uint64_t value=0;
    for(size_t i=0; i<8; i++)
    {
        value=(value<<8)|input[i];
    }
    return value;
}

static void htls_persist_put_u32(uint8_t *output,uint32_t value)
{
    output[0]=(uint8_t)(value>>24);
    output[1]=(uint8_t)(value>>16);
    output[2]=(uint8_t)(value>>8);
    output[3]=(uint8_t)value;
}

static uint32_t htls_persist_get_u32(const uint8_t *input)
{
    return ((uint32_t)input[0]<<24)|((uint32_t)input[1]<<16)|((uint32_t)input[2]<<8)|input[3];
}

static bool htls_persist_generation_accept(const htls_persist_config_t *config,uint8_t kind,
        uint64_t generation,uint64_t *current)
{
    if((config==NULL) || (current==NULL))
    {
        return false;
    }
    if((generation==0) || (generation<*current))
    {
        return false;
    }
    if((config->generation_check!=NULL)
            && !config->generation_check(config->usr,kind,generation))
    {
        return false;
    }
    if(generation>*current)
    {
        *current=generation;
    }
    return true;
}

static bool htls_persist_encode_blob(const htls_persist_config_t *config,uint8_t kind,
        uint64_t generation,const uint8_t *body,size_t body_length,
        uint8_t **blob,size_t *blob_length)
{
    if((config==NULL) || (config->protect==NULL) || (blob==NULL) || (blob_length==NULL)
            || (generation==0) || ((body==NULL) && (body_length>0))
            || (body_length>(HTLS_PERSIST_MAX_BLOB_SIZE-HTLS_PERSIST_PREFIX_SIZE)))
    {
        return false;
    }
    *blob=NULL;
    *blob_length=0;
    size_t plain_length=HTLS_PERSIST_PREFIX_SIZE+body_length;
    uint8_t *plain=(uint8_t *)hmalloc(plain_length);
    if(plain==NULL)
    {
        return false;
    }
    plain[0]=(uint8_t)HTLS_PERSIST_FORMAT_VERSION;
    plain[1]=kind;
    plain[2]=0;
    plain[3]=0;
    htls_persist_put_u64(plain+4,generation);
    if(body_length>0)
    {
        memcpy(plain+HTLS_PERSIST_PREFIX_SIZE,body,body_length);
    }

    uint8_t header[HTLS_PERSIST_HEADER_SIZE];
    memset(header,0,sizeof(header));
    header[0]='H';
    header[1]='T';
    header[2]='L';
    header[3]='P';
    header[4]=0;
    header[5]=(uint8_t)HTLS_PERSIST_FORMAT_VERSION;
    header[6]=kind;
    header[7]=0;
    htls_persist_put_u64(header+8,generation);

    uint8_t *protected_data=NULL;
    size_t protected_length=0;
    bool ok=config->protect(config->usr,kind,header,HTLS_PERSIST_AAD_SIZE,
                            plain,plain_length,&protected_data,&protected_length);
    htls_persist_free(plain,plain_length);
    if(!ok || (protected_data==NULL) || (protected_length==0)
            || (protected_length>(HTLS_PERSIST_MAX_BLOB_SIZE-HTLS_PERSIST_HEADER_SIZE)))
    {
        if(ok && (protected_data!=NULL))
        {
            htls_persist_free(protected_data,protected_length);
        }
        return false;
    }
    htls_persist_put_u32(header+16,(uint32_t)protected_length);
    size_t total_length=HTLS_PERSIST_HEADER_SIZE+protected_length;
    uint8_t *output=(uint8_t *)hmalloc(total_length);
    if(output==NULL)
    {
        htls_persist_free(protected_data,protected_length);
        return false;
    }
    memcpy(output,header,20);
    hsha2_sha256_context_t hash_context;
    hsha2_sha256_t digest;
    memset(digest,0,sizeof(digest));
    if((hsha2_sha256_starts(&hash_context)!=0)
            || (hsha2_sha256_update(&hash_context,output,20)!=0)
            || (hsha2_sha256_update(&hash_context,protected_data,protected_length)!=0)
            || (hsha2_sha256_finish(&hash_context,digest)!=0))
    {
        htls_persist_free(protected_data,protected_length);
        htls_persist_free(output,total_length);
        return false;
    }
    memcpy(output+20,digest,sizeof(digest));
    memcpy(output+HTLS_PERSIST_HEADER_SIZE,protected_data,protected_length);
    htls_persist_free(protected_data,protected_length);
    *blob=output;
    *blob_length=total_length;
    return true;
}

static bool htls_persist_decode_blob(const htls_persist_config_t *config,uint8_t kind,
        const uint8_t *blob,size_t blob_length,uint64_t *generation,
        uint8_t **plain,size_t *plain_length)
{
    if(plain!=NULL)
    {
        *plain=NULL;
    }
    if(plain_length!=NULL)
    {
        *plain_length=0;
    }
    if((config==NULL) || (config->unprotect==NULL) || (blob==NULL) || (generation==NULL)
            || (plain==NULL) || (plain_length==NULL)
            || (blob_length<HTLS_PERSIST_HEADER_SIZE)
            || (blob_length>HTLS_PERSIST_MAX_BLOB_SIZE))
    {
        return false;
    }
    if((blob[0]!='H') || (blob[1]!='T') || (blob[2]!='L') || (blob[3]!='P')
            || (blob[4]!=0) || (blob[5]!=(uint8_t)HTLS_PERSIST_FORMAT_VERSION)
            || (blob[6]!=kind) || (blob[7]!=0))
    {
        return false;
    }
    uint64_t blob_generation=htls_persist_get_u64(blob+8);
    uint32_t protected_length=htls_persist_get_u32(blob+16);
    if((blob_generation==0) || (protected_length==0)
            || (protected_length!=(blob_length-HTLS_PERSIST_HEADER_SIZE)))
    {
        return false;
    }
    hsha2_sha256_context_t hash_context;
    hsha2_sha256_t digest;
    memset(digest,0,sizeof(digest));
    if((hsha2_sha256_starts(&hash_context)!=0)
            || (hsha2_sha256_update(&hash_context,blob,20)!=0)
            || (hsha2_sha256_update(&hash_context,blob+HTLS_PERSIST_HEADER_SIZE,protected_length)!=0)
            || (hsha2_sha256_finish(&hash_context,digest)!=0))
    {
        return false;
    }
    if(!htls_secure_equal(blob+20,digest,sizeof(digest)))
    {
        return false;
    }
    uint8_t *decoded=NULL;
    size_t decoded_length=0;
    bool ok=config->unprotect(config->usr,kind,blob,HTLS_PERSIST_AAD_SIZE,
                              blob+HTLS_PERSIST_HEADER_SIZE,protected_length,
                              &decoded,&decoded_length);
    if(!ok || (decoded==NULL) || (decoded_length<HTLS_PERSIST_PREFIX_SIZE)
            || (decoded_length>HTLS_PERSIST_MAX_BLOB_SIZE))
    {
        if(ok && (decoded!=NULL))
        {
            htls_persist_free(decoded,decoded_length);
        }
        return false;
    }
    if((decoded[0]!=(uint8_t)HTLS_PERSIST_FORMAT_VERSION)
            || (decoded[1]!=kind) || (decoded[2]!=0) || (decoded[3]!=0)
            || (htls_persist_get_u64(decoded+4)!=blob_generation))
    {
        htls_persist_free(decoded,decoded_length);
        return false;
    }
    *generation=blob_generation;
    *plain=decoded;
    *plain_length=decoded_length;
    return true;
}

static bool htls_persist_store_blob(const htls_persist_config_t *config,uint8_t kind,
        const uint8_t *blob,size_t blob_length)
{
    if(!htls_persist_config_storage_valid(config) || (blob==NULL) || (blob_length==0))
    {
        return false;
    }
    return config->store(config->usr,kind,blob,blob_length);
}

static bool htls_persist_remove_blob(const htls_persist_config_t *config,uint8_t kind)
{
    if(!htls_persist_config_storage_valid(config))
    {
        return false;
    }
    return config->remove(config->usr,kind);
}

static bool htls_persist_load_blob(const htls_persist_config_t *config,uint8_t kind,
        uint8_t **blob,size_t *blob_length,bool *not_found)
{
    if(blob!=NULL)
    {
        *blob=NULL;
    }
    if(blob_length!=NULL)
    {
        *blob_length=0;
    }
    if(not_found!=NULL)
    {
        *not_found=false;
    }
    if(!htls_persist_config_storage_valid(config) || (blob==NULL) || (blob_length==NULL))
    {
        return false;
    }
    size_t required_length=0;
    int result=config->load(config->usr,kind,NULL,0,&required_length);
    if(result==0)
    {
        if(not_found!=NULL)
        {
            *not_found=true;
        }
        return true;
    }
    if((result!=1) || (required_length==0) || (required_length>HTLS_PERSIST_MAX_BLOB_SIZE))
    {
        return false;
    }
    uint8_t *buffer=(uint8_t *)hmalloc(required_length);
    if(buffer==NULL)
    {
        return false;
    }
    size_t actual_length=0;
    result=config->load(config->usr,kind,buffer,required_length,&actual_length);
    if(result==0)
    {
        htls_persist_free(buffer,required_length);
        if(not_found!=NULL)
        {
            *not_found=true;
        }
        return true;
    }
    if((result!=1) || (actual_length==0) || (actual_length>required_length)
            || (actual_length>HTLS_PERSIST_MAX_BLOB_SIZE))
    {
        htls_persist_free(buffer,required_length);
        return false;
    }
    *blob=buffer;
    *blob_length=actual_length;
    return true;
}
