/***************************************************************
 * Name:      hhsm_store.c
 * Purpose:   实现hhsm存储回调、内存存储与加密封装辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_store_internal.h"

void hhsm_store_ops_init(hhsm_store_ops_t *ops)
{
    if(ops==NULL)
    {
        return;
    }
    memset(ops,0,sizeof(*ops));
    ops->abi_version=HHSM_STORE_ABI_VERSION;
    ops->struct_size=(uint32_t)sizeof(*ops);
}

void hhsm_backup_params_init(hhsm_backup_params_t *params)
{
    if(params==NULL)
    {
        return;
    }
    memset(params,0,sizeof(*params));
    params->struct_size=(uint32_t)sizeof(*params);
}

/* ------------------------------------------------------------------------- */
/* 内存存储 */
/* ------------------------------------------------------------------------- */

typedef struct hhsm_memory_store_entry
{
    bool in_use;
    char key[HHSM_MEMORY_STORE_MAX_KEY_LENGTH+1U];
    uint8_t *value;
    size_t length;
    uint64_t generation;
} hhsm_memory_store_entry_t;

typedef struct hhsm_memory_store
{
    uint32_t magic;
    uint32_t max_entries;
    uint32_t max_value_bytes;
    uint32_t max_key_length;
    hhsm_memory_store_entry_t *entries;
} hhsm_memory_store_t;

#define HHSM_MEMORY_STORE_MAGIC (0x484D5354UL) /* "HMST" */

static hhsm_memory_store_entry_t *hhsm_memory_store_find(hhsm_memory_store_t *store,const char *key)
{
    if((store==NULL) || (key==NULL))
    {
        return NULL;
    }
    for(uint32_t i=0U;i<store->max_entries;i++)
    {
        if((store->entries[i].in_use) && (strcmp(store->entries[i].key,key)==0))
        {
            return &store->entries[i];
        }
    }
    return NULL;
}

void hhsm_memory_store_config_init(hhsm_memory_store_config_t *config)
{
    if(config==NULL)
    {
        return;
    }
    memset(config,0,sizeof(*config));
    config->struct_size=(uint32_t)sizeof(*config);
    config->max_entries=HHSM_MEMORY_STORE_MAX_ENTRIES;
    config->max_value_bytes=HHSM_MEMORY_STORE_MAX_VALUE_BYTES;
    config->max_key_length=HHSM_MEMORY_STORE_MAX_KEY_LENGTH;
}

hhsm_error_t hhsm_memory_store_create(const hhsm_memory_store_config_t *config,hhsm_store_ops_t *out_ops,void **out_usr)
{
    if((out_ops==NULL) || (out_usr==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_usr=NULL;
    hhsm_store_ops_init(out_ops);
    hhsm_memory_store_config_t effective;
    hhsm_memory_store_config_init(&effective);
    if(config!=NULL)
    {
        if(!hhsm_struct_size_ok(config->struct_size,sizeof(hhsm_memory_store_config_t)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        size_t copy_size=sizeof(effective);
        if((config->struct_size>0U) && ((size_t)config->struct_size<copy_size))
        {
            copy_size=config->struct_size;
        }
        memcpy(&effective,config,copy_size);
        effective.struct_size=(uint32_t)sizeof(effective);
    }
    if(effective.max_entries==0U)
    {
        effective.max_entries=HHSM_MEMORY_STORE_MAX_ENTRIES;
    }
    if(effective.max_value_bytes==0U)
    {
        effective.max_value_bytes=HHSM_MEMORY_STORE_MAX_VALUE_BYTES;
    }
    if(effective.max_key_length==0U)
    {
        effective.max_key_length=HHSM_MEMORY_STORE_MAX_KEY_LENGTH;
    }
    if((effective.max_entries>1024U) || (effective.max_key_length>HHSM_MEMORY_STORE_MAX_KEY_LENGTH) ||
            (effective.max_value_bytes==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_memory_store_t *store=(hhsm_memory_store_t *)hdefaults_malloc(sizeof(hhsm_memory_store_t),NULL);
    if(store==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    memset(store,0,sizeof(*store));
    store->entries=(hhsm_memory_store_entry_t *)hdefaults_malloc(
                       (size_t)effective.max_entries*sizeof(hhsm_memory_store_entry_t),NULL);
    if(store->entries==NULL)
    {
        hdefaults_free(store,NULL);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(store->entries,0,(size_t)effective.max_entries*sizeof(hhsm_memory_store_entry_t));
    store->magic=HHSM_MEMORY_STORE_MAGIC;
    store->max_entries=effective.max_entries;
    store->max_value_bytes=effective.max_value_bytes;
    store->max_key_length=effective.max_key_length;
    out_ops->abi_version=HHSM_STORE_ABI_VERSION;
    out_ops->struct_size=(uint32_t)sizeof(*out_ops);
    out_ops->load=hhsm_memory_store_load;
    out_ops->store=hhsm_memory_store_store;
    out_ops->remove=hhsm_memory_store_remove;
    *out_usr=store;
    return HHSM_OK;
}

void hhsm_memory_store_destroy(void *usr)
{
    if(usr==NULL)
    {
        return;
    }
    hhsm_memory_store_t *store=(hhsm_memory_store_t *)usr;
    if(store->magic!=HHSM_MEMORY_STORE_MAGIC)
    {
        return;
    }
    for(uint32_t i=0U;i<store->max_entries;i++)
    {
        if(store->entries[i].value!=NULL)
        {
            hsecure_zero(store->entries[i].value,store->entries[i].length);
            hdefaults_free(store->entries[i].value,NULL);
        }
    }
    if(store->entries!=NULL)
    {
        hsecure_zero(store->entries,(size_t)store->max_entries*sizeof(hhsm_memory_store_entry_t));
        hdefaults_free(store->entries,NULL);
    }
    store->magic=0U;
    hdefaults_free(store,NULL);
}

hhsm_error_t hhsm_memory_store_load(void *usr,const char *key,uint8_t *data,size_t *length,uint64_t *generation)
{
    if((usr==NULL) || (key==NULL) || (length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_memory_store_t *store=(hhsm_memory_store_t *)usr;
    if(store->magic!=HHSM_MEMORY_STORE_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    size_t key_length=hhsm_bounded_string_length(key,store->max_key_length+1U);
    if((key_length==0U) || (key_length>store->max_key_length))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_memory_store_entry_t *entry=hhsm_memory_store_find(store,key);
    if(entry==NULL)
    {
        return HHSM_ERR_NOT_FOUND;
    }
    if(generation!=NULL)
    {
        *generation=entry->generation;
    }
    if(data==NULL)
    {
        *length=entry->length;
        return HHSM_OK;
    }
    if(*length<entry->length)
    {
        *length=entry->length;
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    if(entry->length>0U)
    {
        memcpy(data,entry->value,entry->length);
    }
    *length=entry->length;
    return HHSM_OK;
}

hhsm_error_t hhsm_memory_store_store(void *usr,const char *key,const uint8_t *data,size_t length,
                                     uint64_t expected_generation,uint64_t new_generation)
{
    if((usr==NULL) || (key==NULL) || ((data==NULL) && (length>0U)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_memory_store_t *store=(hhsm_memory_store_t *)usr;
    if(store->magic!=HHSM_MEMORY_STORE_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    size_t key_length=hhsm_bounded_string_length(key,store->max_key_length+1U);
    if((key_length==0U) || (key_length>store->max_key_length))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(length>store->max_value_bytes)
    {
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    if(new_generation<=expected_generation)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_memory_store_entry_t *entry=hhsm_memory_store_find(store,key);
    uint64_t current_generation=(entry!=NULL)?entry->generation:0U;
    if(current_generation!=expected_generation)
    {
        return HHSM_ERR_CONFLICT;
    }
    if(entry==NULL)
    {
        for(uint32_t i=0U;i<store->max_entries;i++)
        {
            if(!store->entries[i].in_use)
            {
                entry=&store->entries[i];
                break;
            }
        }
        if(entry==NULL)
        {
            return HHSM_ERR_NO_MEMORY;
        }
    }
    uint8_t *copy=NULL;
    if(length>0U)
    {
        copy=(uint8_t *)hdefaults_malloc(length,NULL);
        if(copy==NULL)
        {
            return HHSM_ERR_NO_MEMORY;
        }
        memcpy(copy,data,length);
    }
    if(entry->value!=NULL)
    {
        hsecure_zero(entry->value,entry->length);
        hdefaults_free(entry->value,NULL);
    }
    memset(entry,0,sizeof(*entry));
    entry->in_use=true;
    hhsm_copy_string(entry->key,sizeof(entry->key),key);
    entry->value=copy;
    entry->length=length;
    entry->generation=new_generation;
    return HHSM_OK;
}

hhsm_error_t hhsm_memory_store_remove(void *usr,const char *key,uint64_t expected_generation)
{
    if((usr==NULL) || (key==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_memory_store_t *store=(hhsm_memory_store_t *)usr;
    if(store->magic!=HHSM_MEMORY_STORE_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    size_t key_length=hhsm_bounded_string_length(key,store->max_key_length+1U);
    if((key_length==0U) || (key_length>store->max_key_length))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_memory_store_entry_t *entry=hhsm_memory_store_find(store,key);
    if(entry==NULL)
    {
        return HHSM_ERR_NOT_FOUND;
    }
    if(entry->generation!=expected_generation)
    {
        return HHSM_ERR_CONFLICT;
    }
    if(entry->value!=NULL)
    {
        hsecure_zero(entry->value,entry->length);
        hdefaults_free(entry->value,NULL);
    }
    memset(entry,0,sizeof(*entry));
    return HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* 加密持久化封装 */
/* ------------------------------------------------------------------------- */

size_t hhsm_persist_blob_size(size_t plaintext_length)
{
    if(plaintext_length>(SIZE_MAX-HHSM_PERSIST_BLOB_OVERHEAD))
    {
        return 0U;
    }
    return HHSM_PERSIST_BLOB_OVERHEAD+plaintext_length;
}

hhsm_error_t hhsm_persist_derive_key(const uint8_t *passphrase,size_t passphrase_length,
                                     const uint8_t *salt,size_t salt_length,uint32_t iterations,
                                     uint8_t key[32])
{
    if((passphrase==NULL) || (passphrase_length==0U) || (salt==NULL) || (key==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((salt_length==0U) || (iterations==0U) || (iterations>HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    int result=hpbkdf2(HPBKDF2_HASH_SHA256,passphrase,passphrase_length,salt,salt_length,iterations,key,32U);
    if(result!=0)
    {
        return HHSM_ERR_INTERNAL;
    }
    return HHSM_OK;
}

static void hhsm_persist_header_build(uint8_t *header,const uint8_t magic[8],uint32_t version,
                                      uint32_t flags,uint64_t slot_id,uint64_t token_id,
                                      uint64_t store_generation,uint64_t token_generation,
                                      uint32_t kdf_iterations,uint32_t salt_length,
                                      uint32_t nonce_length,uint32_t plaintext_length)
{
    memcpy(header,magic,8U);
    size_t offset=8U;
    hhsm_put_u32_le(header+offset,version); offset+=4U;
    hhsm_put_u32_le(header+offset,flags); offset+=4U;
    hhsm_put_u64_le(header+offset,slot_id); offset+=8U;
    hhsm_put_u64_le(header+offset,token_id); offset+=8U;
    hhsm_put_u64_le(header+offset,store_generation); offset+=8U;
    hhsm_put_u64_le(header+offset,token_generation); offset+=8U;
    hhsm_put_u32_le(header+offset,kdf_iterations); offset+=4U;
    hhsm_put_u32_le(header+offset,salt_length); offset+=4U;
    hhsm_put_u32_le(header+offset,nonce_length); offset+=4U;
    hhsm_put_u32_le(header+offset,plaintext_length); offset+=4U;
}

hhsm_error_t hhsm_persist_seal(const uint8_t magic[8],uint32_t flags,uint64_t slot_id,uint64_t token_id,
                               uint64_t store_generation,uint64_t token_generation,
                               uint32_t kdf_iterations,const uint8_t salt[HHSM_SOFT_PERSIST_SALT_LENGTH],
                               const uint8_t key[32],const uint8_t *plaintext,size_t plaintext_length,
                               uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((magic==NULL) || (salt==NULL) || (key==NULL) || (plaintext==NULL) || (output==NULL) || (output_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(plaintext_length>HHSM_PERSIST_MAX_PLAINTEXT_BYTES)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t total_length=hhsm_persist_blob_size(plaintext_length);
    if(total_length==0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *output_length=total_length;
    if(output_capacity<total_length)
    {
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    uint32_t plaintext_length_u32=(uint32_t)plaintext_length;
    hhsm_persist_header_build(output,magic,HHSM_PERSIST_FORMAT_VERSION,flags,slot_id,token_id,
                              store_generation,token_generation,kdf_iterations,
                              HHSM_SOFT_PERSIST_SALT_LENGTH,HHSM_SOFT_PERSIST_NONCE_LENGTH,plaintext_length_u32);
    uint8_t *salt_out=output+HHSM_PERSIST_HEADER_SIZE;
    memcpy(salt_out,salt,HHSM_SOFT_PERSIST_SALT_LENGTH);
    uint8_t *nonce_out=salt_out+HHSM_SOFT_PERSIST_SALT_LENGTH;
    bool rng_ok=(hgetrandom(nonce_out,HHSM_SOFT_PERSIST_NONCE_LENGTH,0)==(hgetrandom_ssize_t)HHSM_SOFT_PERSIST_NONCE_LENGTH);
    if(!rng_ok)
    {
        memset(output,0,total_length);
        *output_length=0U;
        return HHSM_ERR_INTERNAL;
    }
    uint8_t aad[HHSM_PERSIST_AAD_SIZE];
    memcpy(aad,output,HHSM_PERSIST_HEADER_SIZE+HHSM_SOFT_PERSIST_SALT_LENGTH+HHSM_SOFT_PERSIST_NONCE_LENGTH);
    uint8_t *ciphertext=nonce_out+HHSM_SOFT_PERSIST_NONCE_LENGTH;
    uint8_t *tag=ciphertext+plaintext_length;
    uint8_t local_tag[HHSM_SOFT_PERSIST_TAG_LENGTH];
    memset(local_tag,0,sizeof(local_tag));
    haes_gcm_context_t gcm;
    int key_result=haes_gcm_set_key(&gcm,key,256);
    bool encrypt_ok=false;
    if(key_result==0)
    {
        encrypt_ok=haes_gcm_encrypt(&gcm,nonce_out,HHSM_SOFT_PERSIST_NONCE_LENGTH,
                                    aad,sizeof(aad),plaintext,plaintext_length,ciphertext,local_tag);
    }
    hsecure_zero(&gcm,sizeof(gcm));
    hsecure_zero(aad,sizeof(aad));
    if(!encrypt_ok)
    {
        hsecure_zero(local_tag,sizeof(local_tag));
        memset(output,0,total_length);
        *output_length=0U;
        return HHSM_ERR_INTERNAL;
    }
    memcpy(tag,local_tag,HHSM_SOFT_PERSIST_TAG_LENGTH);
    hsecure_zero(local_tag,sizeof(local_tag));
    return HHSM_OK;
}

hhsm_error_t hhsm_persist_parse(const uint8_t magic[8],uint32_t expected_version,
                                const uint8_t *input,size_t input_length,
                                hhsm_persist_header_t *header,
                                const uint8_t **salt,const uint8_t **nonce,
                                const uint8_t **ciphertext,const uint8_t **tag)
{
    if((magic==NULL) || (input==NULL) || (header==NULL) || (salt==NULL) ||
            (nonce==NULL) || (ciphertext==NULL) || (tag==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(header,0,sizeof(*header));
    if(input_length<HHSM_PERSIST_BLOB_OVERHEAD)
    {
        return HHSM_ERR_INTEGRITY;
    }
    if(memcmp(input,magic,8U)!=0)
    {
        return HHSM_ERR_INTEGRITY;
    }
    size_t offset=8U;
    header->version=hhsm_get_u32_le(input+offset); offset+=4U;
    header->flags=hhsm_get_u32_le(input+offset); offset+=4U;
    header->slot_id=hhsm_get_u64_le(input+offset); offset+=8U;
    header->token_id=hhsm_get_u64_le(input+offset); offset+=8U;
    header->store_generation=hhsm_get_u64_le(input+offset); offset+=8U;
    header->token_generation=hhsm_get_u64_le(input+offset); offset+=8U;
    header->kdf_iterations=hhsm_get_u32_le(input+offset); offset+=4U;
    header->salt_length=hhsm_get_u32_le(input+offset); offset+=4U;
    header->nonce_length=hhsm_get_u32_le(input+offset); offset+=4U;
    header->plaintext_length=hhsm_get_u32_le(input+offset); offset+=4U;
    if(header->version!=expected_version)
    {
        return HHSM_ERR_VERSION;
    }
    if((header->salt_length!=HHSM_SOFT_PERSIST_SALT_LENGTH) ||
            (header->nonce_length!=HHSM_SOFT_PERSIST_NONCE_LENGTH))
    {
        return HHSM_ERR_INTEGRITY;
    }
    if((header->kdf_iterations==0U) || (header->kdf_iterations>HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX))
    {
        return HHSM_ERR_INTEGRITY;
    }
    if(header->plaintext_length>HHSM_PERSIST_MAX_PLAINTEXT_BYTES)
    {
        return HHSM_ERR_INTEGRITY;
    }
    size_t expected_total=hhsm_persist_blob_size(header->plaintext_length);
    if(expected_total!=input_length)
    {
        return HHSM_ERR_INTEGRITY;
    }
    *salt=input+HHSM_PERSIST_HEADER_SIZE;
    *nonce=(*salt)+header->salt_length;
    *ciphertext=(*nonce)+header->nonce_length;
    *tag=(*ciphertext)+header->plaintext_length;
    return HHSM_OK;
}

hhsm_error_t hhsm_persist_open(const uint8_t *input,size_t input_length,
                               const hhsm_persist_header_t *header,const uint8_t *salt,
                               const uint8_t *nonce,const uint8_t *ciphertext,const uint8_t *tag,
                               const uint8_t key[32],uint8_t *plaintext,size_t plaintext_capacity)
{
    (void)input;
    (void)input_length;
    if((header==NULL) || (salt==NULL) || (nonce==NULL) || (ciphertext==NULL) ||
            (tag==NULL) || (key==NULL) || (plaintext==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(plaintext_capacity<header->plaintext_length)
    {
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    uint8_t aad[HHSM_PERSIST_AAD_SIZE];
    memcpy(aad,input,HHSM_PERSIST_HEADER_SIZE);
    memcpy(aad+HHSM_PERSIST_HEADER_SIZE,salt,header->salt_length);
    memcpy(aad+HHSM_PERSIST_HEADER_SIZE+header->salt_length,nonce,header->nonce_length);
    haes_gcm_context_t gcm;
    int key_result=haes_gcm_set_key(&gcm,key,256);
    bool decrypt_ok=false;
    if(key_result==0)
    {
        decrypt_ok=haes_gcm_decrypt(&gcm,nonce,header->nonce_length,
                                    aad,sizeof(aad),ciphertext,header->plaintext_length,tag,plaintext);
    }
    hsecure_zero(&gcm,sizeof(gcm));
    hsecure_zero(aad,sizeof(aad));
    if(!decrypt_ok)
    {
        hsecure_zero(plaintext,header->plaintext_length);
        return HHSM_ERR_AUTHENTICATION;
    }
    return HHSM_OK;
}

void hhsm_writer_init(hhsm_writer_t *writer,uint8_t *buffer,size_t capacity)
{
    if(writer==NULL)
    {
        return;
    }
    writer->buffer=buffer;
    writer->capacity=(buffer==NULL)?0U:capacity;
    writer->offset=0U;
    writer->overflow=false;
}

void hhsm_writer_u8(hhsm_writer_t *writer,uint8_t value)
{
    if((writer==NULL) || writer->overflow)
    {
        return;
    }
    if((writer->offset+1U)>writer->capacity)
    {
        writer->overflow=true;
        return;
    }
    writer->buffer[writer->offset++]=value;
}

void hhsm_writer_u32(hhsm_writer_t *writer,uint32_t value)
{
    uint8_t bytes[4];
    hhsm_put_u32_le(bytes,value);
    hhsm_writer_bytes(writer,bytes,sizeof(bytes));
}

void hhsm_writer_u64(hhsm_writer_t *writer,uint64_t value)
{
    uint8_t bytes[8];
    hhsm_put_u64_le(bytes,value);
    hhsm_writer_bytes(writer,bytes,sizeof(bytes));
}

void hhsm_writer_bytes(hhsm_writer_t *writer,const uint8_t *data,size_t length)
{
    if((writer==NULL) || writer->overflow)
    {
        return;
    }
    if(length==0U)
    {
        return;
    }
    if((data==NULL) || ((writer->offset+length)<writer->offset) ||
            ((writer->offset+length)>writer->capacity))
    {
        writer->overflow=true;
        return;
    }
    memcpy(writer->buffer+writer->offset,data,length);
    writer->offset+=length;
}

void hhsm_reader_init(hhsm_reader_t *reader,const uint8_t *buffer,size_t length)
{
    if(reader==NULL)
    {
        return;
    }
    reader->buffer=buffer;
    reader->length=(buffer==NULL)?0U:length;
    reader->offset=0U;
    reader->overflow=false;
}

bool hhsm_reader_u8(hhsm_reader_t *reader,uint8_t *value)
{
    if((reader==NULL) || (value==NULL) || reader->overflow || ((reader->offset+1U)>reader->length))
    {
        if(reader!=NULL)
        {
            reader->overflow=true;
        }
        return false;
    }
    *value=reader->buffer[reader->offset++];
    return true;
}

bool hhsm_reader_u32(hhsm_reader_t *reader,uint32_t *value)
{
    if((reader==NULL) || (value==NULL) || reader->overflow || ((reader->offset+4U)>reader->length))
    {
        if(reader!=NULL)
        {
            reader->overflow=true;
        }
        return false;
    }
    *value=hhsm_get_u32_le(reader->buffer+reader->offset);
    reader->offset+=4U;
    return true;
}

bool hhsm_reader_u64(hhsm_reader_t *reader,uint64_t *value)
{
    if((reader==NULL) || (value==NULL) || reader->overflow || ((reader->offset+8U)>reader->length))
    {
        if(reader!=NULL)
        {
            reader->overflow=true;
        }
        return false;
    }
    *value=hhsm_get_u64_le(reader->buffer+reader->offset);
    reader->offset+=8U;
    return true;
}

bool hhsm_reader_bytes(hhsm_reader_t *reader,uint8_t *output,size_t length)
{
    if((reader==NULL) || reader->overflow)
    {
        if(reader!=NULL)
        {
            reader->overflow=true;
        }
        return false;
    }
    if(length==0U)
    {
        return true;
    }
    if((output==NULL) || ((reader->offset+length)<reader->offset) ||
            ((reader->offset+length)>reader->length))
    {
        reader->overflow=true;
        return false;
    }
    memcpy(output,reader->buffer+reader->offset,length);
    reader->offset+=length;
    return true;
}
