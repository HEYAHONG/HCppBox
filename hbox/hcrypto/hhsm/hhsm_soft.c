/***************************************************************
 * Name:      hhsm_soft.c
 * Purpose:   实现hhsm软件参考后端（令牌/角色/PIN/会话基础）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_internal.h"
#include "hhsm_object_internal.h"
#include "hhsm_store_internal.h"
#include "hhsm_mechanism_internal.h"

typedef struct hhsm_soft_pin
{
    bool initialized;
    bool reserved_bool;
    uint32_t failures;
    uint64_t lock_until_ms;
    uint64_t next_attempt_ms;
    uint32_t iterations;
    uint32_t reserved_u32;
    uint8_t salt[HHSM_SOFT_PIN_SALT_LENGTH];
    uint8_t hash[HHSM_SOFT_PIN_HASH_LENGTH];
} hhsm_soft_pin_t;

typedef struct hhsm_soft_token
{
    bool initialized;
    hhsm_token_id_t token_id;
    char label[HHSM_LABEL_MAX];
    hhsm_soft_pin_t so_pin;
    hhsm_soft_pin_t user_pin;
    uint64_t next_object_id;
    void *extension_usr;
    uint64_t reserved[4];
    hhsm_object_record_t objects[HHSM_SOFT_MAX_OBJECTS];
    hhsm_state_record_t states[HHSM_SOFT_MAX_STATES];
} hhsm_soft_token_t;

typedef struct hhsm_soft_session
{
    bool in_use;
    hhsm_session_state_t state;
    hhsm_role_t role;
    uint32_t flags;
    hhsm_session_id_t session_id;
    hhsm_slot_id_t slot_id;
    hhsm_token_id_t token_id;
    uint64_t opened_ms;
    uint64_t last_activity_ms;
} hhsm_soft_session_t;

typedef struct hhsm_soft_state
{
    uint32_t magic;
    hhsm_services_t services;
    hhsm_soft_config_t config;
    hhsm_soft_token_t tokens[HHSM_SOFT_MAX_SLOTS];
    hhsm_soft_session_t sessions[HHSM_SOFT_MAX_SESSIONS];
    uint64_t next_session_id;
    uint32_t active_sessions;
    uint64_t operation_counter;
    bool reserved_bool;
    bool persistence_enabled;
    bool persist_busy;
    uint8_t persist_kek[32];
    uint8_t persist_salt[HHSM_SOFT_PERSIST_SALT_LENGTH];
    uint32_t persist_iterations;
    uint64_t slot_store_generation[HHSM_SOFT_MAX_SLOTS];
    uint64_t slot_token_generation[HHSM_SOFT_MAX_SLOTS];
    uint64_t slot_min_generation[HHSM_SOFT_MAX_SLOTS];
    hhsm_provider_mech_op_t mech_ops[HHSM_SOFT_MAX_MECHANISM_OPERATIONS];
    hhsm_provider_hpke_op_t hpke_ops[HHSM_SOFT_MAX_HPKE_CONTEXTS];
} hhsm_soft_state_t;

static uint64_t hhsm_soft_capabilities(void)
{
    return HHSM_CAP_TOKEN_INIT|HHSM_CAP_TOKEN_UNINIT|HHSM_CAP_FACTORY_RESET
           |HHSM_CAP_SO_PIN|HHSM_CAP_USER_PIN|HHSM_CAP_USER_PIN_UNBLOCK
           |HHSM_CAP_SESSION_RO|HHSM_CAP_SESSION_RW|HHSM_CAP_PIN_LOCKOUT
           |HHSM_CAP_AUDIT|HHSM_CAP_OBJECT_STORE|HHSM_CAP_SYMMETRIC
           |HHSM_CAP_ASYMMETRIC|HHSM_CAP_RANDOM|HHSM_CAP_KEY_AGREEMENT
           |HHSM_CAP_KEM|HHSM_CAP_HPKE|HHSM_CAP_POST_QUANTUM
           |HHSM_CAP_STATEFUL_SIGNATURE|HHSM_CAP_BACKUP;
}

static void hhsm_soft_lock(hhsm_soft_state_t *state)
{
    state->services.lock(state->services.lock_usr);
}

static void hhsm_soft_unlock(hhsm_soft_state_t *state)
{
    state->services.unlock(state->services.lock_usr);
}

static uint64_t hhsm_soft_now(const hhsm_soft_state_t *state)
{
    if((state==NULL) || (state->services.time_ms==NULL))
    {
        return 0U;
    }
    return state->services.time_ms(state->services.time_usr);
}

static hhsm_error_t hhsm_soft_fill_salt(uint8_t *salt,size_t length)
{
    if((salt==NULL) || (length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(salt,0,length);
    hgetrandom_ssize_t got=hgetrandom(salt,length,0);
    if(got!=(hgetrandom_ssize_t)length)
    {
        hsecure_zero(salt,length);
        return HHSM_ERR_INTERNAL;
    }
    return HHSM_OK;
}

static int hhsm_soft_pin_hash(const uint8_t *pin,size_t pin_length,
                              const uint8_t *salt,size_t salt_length,
                              uint32_t iterations,uint8_t *output,size_t output_length)
{
    if((pin==NULL) || (salt==NULL) || (output==NULL) || (pin_length==0U)
            || (iterations==0U) || (output_length==0U))
    {
        return -1;
    }
    return hpbkdf2(HPBKDF2_HASH_SHA256,pin,pin_length,salt,salt_length,iterations,output,output_length);
}

static void hhsm_soft_lock(hhsm_soft_state_t *state);
static void hhsm_soft_unlock(hhsm_soft_state_t *state);
static hhsm_error_t hhsm_soft_state_compare_and_swap_internal(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle,uint64_t expected_generation,const uint8_t *data,size_t length,
        uint64_t *new_generation,bool allow_stateful_key);
static hhsm_error_t hhsm_soft_stateful_sign_impl(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_operation_request_t *request);
static hhsm_error_t hhsm_soft_stateful_info_impl(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,hhsm_stateful_signature_info_t *info);

#define HHSM_SOFT_SNAPSHOT_MAX (sizeof(hhsm_soft_token_t) + 8192U)

static const uint8_t hhsm_soft_record_magic[8]={'H','H','S','P','R','0','0','1'};
static const uint8_t hhsm_soft_backup_magic[8]={'H','H','S','M','B','K','0','1'};
static const uint8_t hhsm_soft_snapshot_magic[8]={'H','H','S','M','S','N','P','1'};
#define HHSM_SOFT_SNAPSHOT_VERSION (2U)

static bool hhsm_soft_random_bytes(uint8_t *buffer,size_t length)
{
    if((buffer==NULL) || (length==0U))
    {
        return false;
    }
    return hgetrandom(buffer,length,0)==(hgetrandom_ssize_t)length;
}

static hhsm_error_t hhsm_soft_write_store_key(const hhsm_soft_state_t *state,hhsm_slot_id_t slot_id,
        char *output,size_t capacity)
{
    if((state==NULL) || (output==NULL) || (capacity==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    const char *base=state->config.persistence_key;
    size_t base_length=hhsm_bounded_string_length(base,sizeof(state->config.persistence_key));
    if(base_length==0U)
    {
        base="hhsm-soft";
        base_length=hhsm_bounded_string_length(base,HHSM_STORAGE_KEY_MAX);
    }
    size_t offset=0U;
    if(base_length+16U>capacity)
    {
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    for(size_t i=0U;i<base_length;i++)
    {
        output[offset++]=base[i];
    }
    const char suffix[]=".slot";
    for(size_t i=0U;i<sizeof(suffix)-1U;i++)
    {
        output[offset++]=suffix[i];
    }
    char digits[24];
    size_t digit_count=0U;
    uint64_t value=slot_id;
    do
    {
        digits[digit_count++]=(char)('0'+(value%10U));
        value/=10U;
    } while((value>0U) && (digit_count<sizeof(digits)));
    while(digit_count>0U)
    {
        output[offset++]=digits[--digit_count];
    }
    output[offset]='\0';
    return HHSM_OK;
}

static void hhsm_soft_serialize_pin(hhsm_writer_t *writer,const hhsm_soft_pin_t *pin)
{
    hhsm_writer_u8(writer,pin->initialized?1U:0U);
    hhsm_writer_u32(writer,pin->failures);
    hhsm_writer_u64(writer,pin->lock_until_ms);
    hhsm_writer_u64(writer,pin->next_attempt_ms);
    hhsm_writer_u32(writer,pin->iterations);
    hhsm_writer_bytes(writer,pin->salt,sizeof(pin->salt));
    hhsm_writer_bytes(writer,pin->hash,sizeof(pin->hash));
}

static bool hhsm_soft_deserialize_pin(hhsm_reader_t *reader,hhsm_soft_pin_t *pin)
{
    uint8_t initialized=0U;
    uint32_t iterations=0U;
    if(!hhsm_reader_u8(reader,&initialized) || !hhsm_reader_u32(reader,&pin->failures) ||
            !hhsm_reader_u64(reader,&pin->lock_until_ms) || !hhsm_reader_u64(reader,&pin->next_attempt_ms) ||
            !hhsm_reader_u32(reader,&iterations) || !hhsm_reader_bytes(reader,pin->salt,sizeof(pin->salt)) ||
            !hhsm_reader_bytes(reader,pin->hash,sizeof(pin->hash)))
    {
        return false;
    }
    if((initialized>1U) || (iterations>HHSM_SOFT_PIN_HASH_ITERATIONS_MAX))
    {
        return false;
    }
    if(initialized==1U)
    {
        if(iterations==0U)
        {
            return false;
        }
        pin->initialized=true;
        pin->iterations=iterations;
    }
    else
    {
        pin->initialized=false;
        pin->iterations=0U;
    }
    return true;
}

static hhsm_error_t hhsm_soft_serialize_token(const hhsm_soft_token_t *token,bool initialized,
        uint8_t *output,size_t capacity,size_t *output_length)
{
    if((token==NULL) || (output==NULL) || (output_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_writer_t writer;
    hhsm_writer_init(&writer,output,capacity);
    hhsm_writer_bytes(&writer,hhsm_soft_snapshot_magic,sizeof(hhsm_soft_snapshot_magic));
    hhsm_writer_u32(&writer,HHSM_SOFT_SNAPSHOT_VERSION);
    hhsm_writer_u8(&writer,initialized?1U:0U);
    if(initialized)
    {
        hhsm_writer_u64(&writer,token->token_id);
        hhsm_writer_bytes(&writer,(const uint8_t *)token->label,sizeof(token->label));
        hhsm_writer_u64(&writer,token->next_object_id);
        hhsm_soft_serialize_pin(&writer,&token->so_pin);
        hhsm_soft_serialize_pin(&writer,&token->user_pin);
        uint32_t object_count=0U;
        for(size_t i=0U;i<HHSM_SOFT_MAX_OBJECTS;i++)
        {
            if(token->objects[i].in_use)
            {
                object_count++;
            }
        }
        hhsm_writer_u32(&writer,object_count);
        for(size_t i=0U;i<HHSM_SOFT_MAX_OBJECTS;i++)
        {
            const hhsm_object_record_t *record=&token->objects[i];
            if(!record->in_use)
            {
                continue;
            }
            hhsm_writer_u64(&writer,record->object_id);
            hhsm_writer_u32(&writer,(uint32_t)record->object_class);
            hhsm_writer_u32(&writer,record->flags);
            hhsm_writer_u32(&writer,record->usage);
            hhsm_writer_u32(&writer,(uint32_t)record->algorithm);
            hhsm_writer_u32(&writer,record->allowed_mechanism_count);
            for(uint32_t j=0U;j<record->allowed_mechanism_count;j++)
            {
                hhsm_writer_u32(&writer,(uint32_t)record->allowed_mechanisms[j]);
            }
            hhsm_writer_u32(&writer,record->id_length);
            hhsm_writer_bytes(&writer,record->id,record->id_length);
            hhsm_writer_bytes(&writer,(const uint8_t *)record->label,sizeof(record->label));
            hhsm_writer_u32(&writer,record->generation);
            hhsm_writer_u64(&writer,record->created_ms);
            hhsm_writer_u64(&writer,record->modified_ms);
            hhsm_writer_u32(&writer,(uint32_t)record->material_length);
            hhsm_writer_bytes(&writer,record->material,record->material_length);
            hhsm_writer_u8(&writer,record->stateful_failed?1U:0U);
        }
        uint32_t state_count=0U;
        for(size_t i=0U;i<HHSM_SOFT_MAX_STATES;i++)
        {
            if(token->states[i].in_use)
            {
                state_count++;
            }
        }
        hhsm_writer_u32(&writer,state_count);
        for(size_t i=0U;i<HHSM_SOFT_MAX_STATES;i++)
        {
            const hhsm_state_record_t *state=&token->states[i];
            if(!state->in_use)
            {
                continue;
            }
            hhsm_writer_u64(&writer,state->object_id);
            hhsm_writer_u64(&writer,state->generation);
            hhsm_writer_u32(&writer,(uint32_t)state->length);
            hhsm_writer_bytes(&writer,state->data,state->length);
        }
    }
    if(writer.overflow)
    {
        *output_length=0U;
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    *output_length=writer.offset;
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_deserialize_token(hhsm_soft_token_t *token,void *extension_usr,
        const uint8_t *input,size_t length)
{
    if((token==NULL) || (input==NULL) || (length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(token,0,sizeof(*token));
    token->extension_usr=extension_usr;
    hhsm_reader_t reader;
    hhsm_reader_init(&reader,input,length);
    uint8_t magic[8];
    uint32_t version=0U;
    uint8_t initialized=0U;
    if(!hhsm_reader_bytes(&reader,magic,sizeof(magic)) || (memcmp(magic,hhsm_soft_snapshot_magic,8U)!=0) ||
            !hhsm_reader_u32(&reader,&version) ||
            ((version!=HHSM_SOFT_SNAPSHOT_VERSION)&&(version!=1U)) ||
            !hhsm_reader_u8(&reader,&initialized) || (initialized>1U))
    {
        goto integrity_error;
    }
    if(initialized==0U)
    {
        if(reader.offset!=length)
        {
            goto integrity_error;
        }
        return HHSM_OK;
    }
    uint64_t token_id=0U;
    char label[HHSM_LABEL_MAX];
    if(!hhsm_reader_u64(&reader,&token_id) || (token_id==0U) ||
            !hhsm_reader_bytes(&reader,(uint8_t *)label,sizeof(label)) ||
            !hhsm_reader_u64(&reader,&token->next_object_id))
    {
        goto integrity_error;
    }
    label[sizeof(label)-1U]='\0';
    if(hhsm_bounded_string_length(label,sizeof(label))>=sizeof(label))
    {
        goto integrity_error;
    }
    if(!hhsm_soft_deserialize_pin(&reader,&token->so_pin) ||
            !hhsm_soft_deserialize_pin(&reader,&token->user_pin))
    {
        goto integrity_error;
    }
    if(!token->so_pin.initialized)
    {
        goto integrity_error;
    }
    uint32_t object_count=0U;
    if(!hhsm_reader_u32(&reader,&object_count) || (object_count>HHSM_SOFT_MAX_OBJECTS))
    {
        goto integrity_error;
    }
    uint64_t max_object_id=0U;
    for(uint32_t i=0U;i<object_count;i++)
    {
        uint64_t object_id=0U;
        uint32_t object_class=0U;
        uint32_t flags=0U;
        uint32_t usage=0U;
        uint32_t algorithm=0U;
        uint32_t mechanism_count=0U;
        uint32_t id_length=0U;
        uint32_t generation=0U;
        uint64_t created_ms=0U;
        uint64_t modified_ms=0U;
        uint32_t material_length=0U;
        char record_label[HHSM_OBJECT_LABEL_MAX];
        hhsm_object_record_t *record=&token->objects[i];
        memset(record,0,sizeof(*record));
        memset(record_label,0,sizeof(record_label));
        if(!hhsm_reader_u64(&reader,&object_id) || (object_id==0U) ||
                !hhsm_reader_u32(&reader,&object_class) || !hhsm_reader_u32(&reader,&flags) ||
                !hhsm_reader_u32(&reader,&usage) || !hhsm_reader_u32(&reader,&algorithm) ||
                !hhsm_reader_u32(&reader,&mechanism_count) || (mechanism_count>HHSM_OBJECT_MAX_MECHANISMS))
        {
            goto integrity_error;
        }
        record->object_class=(hhsm_object_class_t)object_class;
        record->flags=flags;
        record->usage=usage;
        record->algorithm=(hhsm_mechanism_t)algorithm;
        record->allowed_mechanism_count=mechanism_count;
        for(uint32_t j=0U;j<mechanism_count;j++)
        {
            uint32_t mechanism=0U;
            if(!hhsm_reader_u32(&reader,&mechanism))
            {
                goto integrity_error;
            }
            record->allowed_mechanisms[j]=(hhsm_mechanism_t)mechanism;
        }
        if(!hhsm_reader_u32(&reader,&id_length) || (id_length>HHSM_OBJECT_ID_MAX) ||
                !hhsm_reader_bytes(&reader,record->id,id_length) ||
                !hhsm_reader_bytes(&reader,(uint8_t *)record_label,sizeof(record_label)) ||
                !hhsm_reader_u32(&reader,&generation) ||
                !hhsm_reader_u64(&reader,&created_ms) || !hhsm_reader_u64(&reader,&modified_ms) ||
                !hhsm_reader_u32(&reader,&material_length) || (material_length>HHSM_SOFT_MAX_OBJECT_BYTES) ||
                !hhsm_reader_bytes(&reader,record->material,material_length))
        {
            goto integrity_error;
        }
        /* 旧版v1快照缺少失败标志，按兼容语义视为未失败。 */
        if(version>=HHSM_SOFT_SNAPSHOT_VERSION)
        {
            uint8_t failed=0U;
            if(!hhsm_reader_u8(&reader,&failed) || (failed>1U))
            {
                goto integrity_error;
            }
            record->stateful_failed=(failed!=0U);
        }
        record_label[sizeof(record_label)-1U]='\0';
        memcpy(record->label,record_label,sizeof(record->label));
        record->id_length=id_length;
        record->generation=generation;
        record->material_length=material_length;
        record->handle_generation=1U;
        hhsm_error_t normalize_err=hhsm_object_normalize_record(record,record->material,material_length,false,0U);
        if(normalize_err!=HHSM_OK)
        {
            goto integrity_error;
        }
        record->created_ms=created_ms;
        record->modified_ms=modified_ms;
        record->generation=(generation==0U)?1U:generation;
        record->handle_generation=1U;
        if(hhsm_object_class_is_key(record->object_class))
        {
            hhsm_error_t key_err=hhsm_mech_validate_key(record);
            if(key_err!=HHSM_OK)
            {
                goto integrity_error;
            }
        }
        if(hhsm_object_record_find_id(token->objects,HHSM_SOFT_MAX_OBJECTS,object_id)!=NULL)
        {
            goto integrity_error;
        }
        record->object_id=object_id;
        record->in_use=true;
        if(object_id>max_object_id)
        {
            max_object_id=object_id;
        }
    }
    if(token->next_object_id<max_object_id)
    {
        token->next_object_id=max_object_id;
    }
    uint32_t state_count=0U;
    if(!hhsm_reader_u32(&reader,&state_count) || (state_count>HHSM_SOFT_MAX_STATES))
    {
        goto integrity_error;
    }
    for(uint32_t i=0U;i<state_count;i++)
    {
        uint64_t object_id=0U;
        uint64_t generation=0U;
        uint32_t data_length=0U;
        if(!hhsm_reader_u64(&reader,&object_id) || (object_id==0U) ||
                !hhsm_reader_u64(&reader,&generation) ||
                !hhsm_reader_u32(&reader,&data_length) || (data_length>HHSM_SOFT_MAX_STATE_BYTES))
        {
            goto integrity_error;
        }
        if(hhsm_object_record_find_id(token->objects,HHSM_SOFT_MAX_OBJECTS,object_id)==NULL)
        {
            goto integrity_error;
        }
        if(hhsm_state_record_lookup(token->states,HHSM_SOFT_MAX_STATES,object_id)!=NULL)
        {
            goto integrity_error;
        }
        hhsm_state_record_t *state=hhsm_state_record_alloc(token->states,HHSM_SOFT_MAX_STATES,object_id);
        if(state==NULL)
        {
            goto integrity_error;
        }
        state->generation=generation;
        state->length=data_length;
        if(!hhsm_reader_bytes(&reader,state->data,data_length))
        {
            goto integrity_error;
        }
    }
    if(reader.overflow || (reader.offset!=length))
    {
        goto integrity_error;
    }
    token->initialized=true;
    token->token_id=token_id;
    hhsm_copy_string(token->label,sizeof(token->label),label);
    return HHSM_OK;
integrity_error:
    hsecure_zero(token,sizeof(*token));
    return HHSM_ERR_INTEGRITY;
}

typedef struct hhsm_soft_tx
{
    bool enabled;
    bool busy;
    bool backup_ready;
    bool blob_ready;
    hhsm_slot_id_t slot_id;
    uint64_t expected_store_generation;
    uint64_t new_store_generation;
    uint64_t new_token_generation;
    hhsm_soft_token_t *backup;
    uint8_t *plaintext;
    size_t plaintext_capacity;
    uint8_t *blob;
    size_t blob_capacity;
    size_t blob_length;
} hhsm_soft_tx_t;

static void hhsm_soft_tx_release(hhsm_soft_state_t *state,hhsm_soft_tx_t *tx)
{
    if((state==NULL) || (tx==NULL))
    {
        return;
    }
    if(tx->backup!=NULL)
    {
        hsecure_zero(tx->backup,sizeof(*tx->backup));
        state->services.free(tx->backup,state->services.mem_usr);
    }
    if(tx->plaintext!=NULL)
    {
        hsecure_zero(tx->plaintext,tx->plaintext_capacity);
        state->services.free(tx->plaintext,state->services.mem_usr);
    }
    if(tx->blob!=NULL)
    {
        hsecure_zero(tx->blob,tx->blob_capacity);
        state->services.free(tx->blob,state->services.mem_usr);
    }
    memset(tx,0,sizeof(*tx));
}

static hhsm_error_t hhsm_soft_tx_prepare(hhsm_soft_state_t *state,hhsm_soft_tx_t *tx)
{
    if((state==NULL) || (tx==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(tx,0,sizeof(*tx));
    tx->enabled=state->persistence_enabled;
    if(!tx->enabled)
    {
        return HHSM_OK;
    }
    tx->plaintext_capacity=HHSM_SOFT_SNAPSHOT_MAX;
    tx->blob_capacity=hhsm_persist_blob_size(tx->plaintext_capacity);
    if(tx->blob_capacity==0U)
    {
        return HHSM_ERR_INTERNAL;
    }
    tx->backup=(hhsm_soft_token_t *)state->services.alloc(sizeof(hhsm_soft_token_t),state->services.mem_usr);
    tx->plaintext=(uint8_t *)state->services.alloc(tx->plaintext_capacity,state->services.mem_usr);
    tx->blob=(uint8_t *)state->services.alloc(tx->blob_capacity,state->services.mem_usr);
    if((tx->backup==NULL) || (tx->plaintext==NULL) || (tx->blob==NULL))
    {
        hhsm_soft_tx_release(state,tx);
        return HHSM_ERR_NO_MEMORY;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_tx_enter(hhsm_soft_state_t *state,hhsm_soft_tx_t *tx)
{
    if((state==NULL) || (tx==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(tx->enabled)
    {
        if(state->persist_busy)
        {
            return HHSM_ERR_BUSY;
        }
        state->persist_busy=true;
        tx->busy=true;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_tx_checkpoint(hhsm_soft_state_t *state,hhsm_soft_tx_t *tx,
        hhsm_slot_id_t slot_id,const hhsm_soft_token_t *token,bool bump_generation)
{
    if((state==NULL) || (tx==NULL) || (token==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    tx->slot_id=slot_id;
    uint64_t old_store_generation=state->slot_store_generation[slot_id];
    if(old_store_generation==UINT64_MAX)
    {
        return HHSM_ERR_INTERNAL;
    }
    tx->expected_store_generation=old_store_generation;
    tx->new_store_generation=old_store_generation+1U;
    uint64_t old_token_generation=state->slot_token_generation[slot_id];
    if(bump_generation)
    {
        if(old_token_generation==UINT64_MAX)
        {
            return HHSM_ERR_INTERNAL;
        }
        tx->new_token_generation=old_token_generation+1U;
    }
    else
    {
        tx->new_token_generation=old_token_generation;
    }
    if(tx->enabled)
    {
        memcpy(tx->backup,token,sizeof(*token));
        tx->backup_ready=true;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_tx_serialize(hhsm_soft_state_t *state,hhsm_soft_tx_t *tx,
        const hhsm_soft_token_t *token,bool initialized)
{
    if(!tx->enabled)
    {
        return HHSM_OK;
    }
    size_t plaintext_length=0U;
    hhsm_error_t err=hhsm_soft_serialize_token(token,initialized,tx->plaintext,tx->plaintext_capacity,&plaintext_length);
    if(err!=HHSM_OK)
    {
        return err;
    }
    uint64_t token_id=initialized?token->token_id:(tx->backup_ready?tx->backup->token_id:0U);
    size_t blob_length=0U;
    err=hhsm_persist_seal(hhsm_soft_record_magic,initialized?1U:0U,
                          (uint64_t)tx->slot_id,token_id,tx->new_store_generation,tx->new_token_generation,
                          state->persist_iterations,state->persist_salt,state->persist_kek,
                          tx->plaintext,plaintext_length,tx->blob,tx->blob_capacity,&blob_length);
    hsecure_zero(tx->plaintext,tx->plaintext_capacity);
    if(err!=HHSM_OK)
    {
        return err;
    }
    tx->blob_length=blob_length;
    tx->blob_ready=true;
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_tx_commit(hhsm_soft_state_t *state,hhsm_soft_tx_t *tx,hhsm_error_t mutation_error)
{
    if((state==NULL) || (tx==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t final_error=mutation_error;
    if(tx->enabled && (mutation_error==HHSM_OK) && tx->busy)
    {
        if(!tx->blob_ready)
        {
            final_error=HHSM_ERR_INTERNAL;
        }
        else
        {
            char store_key[HHSM_STORAGE_KEY_MAX+24U];
            hhsm_error_t key_error=hhsm_soft_write_store_key(state,tx->slot_id,store_key,sizeof(store_key));
            if(key_error!=HHSM_OK)
            {
                final_error=key_error;
            }
            else
            {
                final_error=state->config.store_ops.store(state->config.store_usr,store_key,
                              tx->blob,tx->blob_length,tx->expected_store_generation,tx->new_store_generation);
                hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                                HHSM_AUDIT_EVENT_PERSISTENCE_STORE,final_error,HHSM_ROLE_SO,
                                tx->slot_id,0U,0U,0U,hhsm_soft_now(state));
            }
        }
    }
    hhsm_soft_lock(state);
    if(tx->enabled)
    {
        if(final_error!=HHSM_OK)
        {
            if(tx->backup_ready)
            {
                memcpy(&state->tokens[tx->slot_id],tx->backup,sizeof(hhsm_soft_token_t));
            }
        }
        else if(tx->blob_ready)
        {
            state->slot_store_generation[tx->slot_id]=tx->new_store_generation;
            state->slot_token_generation[tx->slot_id]=tx->new_token_generation;
            if(state->slot_min_generation[tx->slot_id]<tx->new_token_generation)
            {
                state->slot_min_generation[tx->slot_id]=tx->new_token_generation;
            }
        }
        if(tx->busy)
        {
            state->persist_busy=false;
            tx->busy=false;
        }
    }
    else if(final_error==HHSM_OK)
    {
        state->slot_token_generation[tx->slot_id]=tx->new_token_generation;
        if(state->slot_min_generation[tx->slot_id]<tx->new_token_generation)
        {
            state->slot_min_generation[tx->slot_id]=tx->new_token_generation;
        }
    }
    hhsm_soft_unlock(state);
    return final_error;
}

static hhsm_error_t hhsm_soft_pin_policy_error(const hhsm_soft_state_t *state,
        const uint8_t *pin,size_t pin_length)
{
    if(pin==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(pin_length==0U)
    {
        return HHSM_ERR_PIN_INVALID;
    }
    if(pin_length<(size_t)state->config.pin_min_length)
    {
        return HHSM_ERR_PIN_TOO_SHORT;
    }
    if(pin_length>(size_t)state->config.pin_max_length)
    {
        return HHSM_ERR_PIN_TOO_LONG;
    }
    return HHSM_OK;
}

static void hhsm_soft_pin_expire_locked(hhsm_soft_pin_t *pin,uint64_t now)
{
    if((pin->lock_until_ms!=0U) && (now>=pin->lock_until_ms))
    {
        pin->lock_until_ms=0U;
        pin->failures=0U;
        pin->next_attempt_ms=0U;
    }
    if((pin->next_attempt_ms!=0U) && (now>=pin->next_attempt_ms))
    {
        pin->next_attempt_ms=0U;
    }
}

static hhsm_error_t hhsm_soft_pin_install_locked(hhsm_soft_state_t *state,hhsm_soft_pin_t *pin,
        const uint8_t *pin_value,size_t pin_length,const uint8_t *salt,uint32_t iterations)
{
    uint8_t computed[HHSM_SOFT_PIN_HASH_LENGTH];
    memset(computed,0,sizeof(computed));
    int hash_result=hhsm_soft_pin_hash(pin_value,pin_length,salt,HHSM_SOFT_PIN_SALT_LENGTH,
                                       iterations,computed,sizeof(computed));
    if(hash_result!=0)
    {
        hsecure_zero(computed,sizeof(computed));
        return HHSM_ERR_INTERNAL;
    }
    memset(pin,0,sizeof(*pin));
    pin->initialized=true;
    pin->iterations=iterations;
    memcpy(pin->salt,salt,HHSM_SOFT_PIN_SALT_LENGTH);
    memcpy(pin->hash,computed,sizeof(computed));
    hsecure_zero(computed,sizeof(computed));
    (void)state;
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_pin_verify_locked(hhsm_soft_state_t *state,hhsm_soft_pin_t *pin,
        const uint8_t *pin_value,size_t pin_length,uint64_t now)
{
    if(pin==NULL)
    {
        return HHSM_ERR_INTERNAL;
    }
    if(!pin->initialized)
    {
        return HHSM_ERR_PIN_NOT_INITIALIZED;
    }
    if((pin_value==NULL) || (pin_length==0U)
            || (pin_length>(size_t)state->config.pin_max_length)
            || (pin_length>(size_t)HHSM_SOFT_PIN_MAX_LENGTH))
    {
        return HHSM_ERR_PIN_INVALID;
    }
    hhsm_soft_pin_expire_locked(pin,now);
    if(pin->lock_until_ms!=0U)
    {
        return HHSM_ERR_PIN_LOCKED;
    }
    if(pin->next_attempt_ms!=0U)
    {
        return HHSM_ERR_PIN_DELAY;
    }
    uint8_t computed[HHSM_SOFT_PIN_HASH_LENGTH];
    memset(computed,0,sizeof(computed));
    int hash_result=hhsm_soft_pin_hash(pin_value,pin_length,pin->salt,HHSM_SOFT_PIN_SALT_LENGTH,
                                       pin->iterations,computed,sizeof(computed));
    if(hash_result!=0)
    {
        hsecure_zero(computed,sizeof(computed));
        return HHSM_ERR_INTERNAL;
    }
    bool match=hhsm_constant_time_equal(computed,pin->hash,sizeof(computed));
    hsecure_zero(computed,sizeof(computed));
    if(match)
    {
        pin->failures=0U;
        pin->lock_until_ms=0U;
        pin->next_attempt_ms=0U;
        return HHSM_OK;
    }
    if(pin->failures<UINT32_MAX)
    {
        pin->failures++;
    }
    if(pin->failures>=state->config.pin_max_tries)
    {
        pin->lock_until_ms=hhsm_time_add_saturate(now,state->config.pin_lockout_ms);
        pin->next_attempt_ms=0U;
        return HHSM_ERR_PIN_LOCKED;
    }
    if(state->config.pin_failure_delay_ms>0U)
    {
        uint64_t delay=state->config.pin_failure_delay_ms;
        uint64_t factor=(uint64_t)pin->failures;
        if((factor!=0U) && (delay>(UINT64_MAX/factor)))
        {
            delay=UINT64_MAX;
        }
        else
        {
            delay*=factor;
        }
        pin->next_attempt_ms=hhsm_time_add_saturate(now,delay);
    }
    return HHSM_ERR_PIN_INCORRECT;
}

static uint32_t hhsm_soft_pin_retries_left(hhsm_soft_pin_t *pin,uint32_t max_tries,uint64_t now)
{
    if(pin==NULL)
    {
        return 0U;
    }
    hhsm_soft_pin_expire_locked(pin,now);
    if((!pin->initialized) || (pin->lock_until_ms!=0U))
    {
        return 0U;
    }
    if(pin->failures>=max_tries)
    {
        return 0U;
    }
    return max_tries-pin->failures;
}

static bool hhsm_soft_slot_valid(const hhsm_soft_state_t *state,hhsm_slot_id_t slot_id)
{
    return slot_id<(hhsm_slot_id_t)state->config.slot_count;
}

static hhsm_soft_session_t *hhsm_soft_session_in_range(hhsm_soft_state_t *state,void *session_usr)
{
    if((state==NULL) || (session_usr==NULL))
    {
        return NULL;
    }
    uintptr_t base=(uintptr_t)(void *)&state->sessions[0];
    uintptr_t address=(uintptr_t)session_usr;
    size_t total=sizeof(state->sessions);
    if((address<base) || ((address-base)>=total))
    {
        return NULL;
    }
    size_t offset=(size_t)(address-base);
    if((offset%sizeof(hhsm_soft_session_t))!=0U)
    {
        return NULL;
    }
    return (hhsm_soft_session_t *)session_usr;
}

static hhsm_soft_session_t *hhsm_soft_session_lookup_locked(hhsm_soft_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,bool *out_in_range)
{
    if(out_in_range!=NULL)
    {
        *out_in_range=false;
    }
    hhsm_soft_session_t *session=hhsm_soft_session_in_range(state,session_usr);
    if(session==NULL)
    {
        return NULL;
    }
    if(out_in_range!=NULL)
    {
        *out_in_range=true;
    }
    if((session->in_use) && (session->session_id==session_id))
    {
        return session;
    }
    return NULL;
}

static void hhsm_soft_cleanup_session_resources_locked(hhsm_soft_state_t *state,void *session_usr,
        hhsm_session_id_t session_id)
{
    if((state==NULL)||(session_usr==NULL))
    {
        return;
    }
    for(size_t i=0U;i<HHSM_SOFT_MAX_MECHANISM_OPERATIONS;i++)
    {
        hhsm_provider_mech_op_t *slot=&state->mech_ops[i];
        if(slot->in_use&&(slot->session_usr==session_usr)&&(slot->session_id==session_id)&&(!slot->busy))
        {
            hhsm_mech_context_cleanup(&slot->context);
            memset(slot,0,sizeof(*slot));
        }
    }
    for(size_t i=0U;i<HHSM_SOFT_MAX_HPKE_CONTEXTS;i++)
    {
        hhsm_provider_hpke_op_t *slot=&state->hpke_ops[i];
        if(slot->in_use&&(slot->session_usr==session_usr)&&(slot->session_id==session_id)&&(!slot->busy))
        {
            hhpke_cleanup_ex(&slot->context);
            hsecure_zero(slot,sizeof(*slot));
        }
    }
}

static bool hhsm_soft_session_expire_locked(hhsm_soft_state_t *state,hhsm_soft_session_t *session,uint64_t now)
{
    if((session->state!=HHSM_SESSION_STATE_OPEN) && (session->state!=HHSM_SESSION_STATE_LOGGED_IN))
    {
        return false;
    }
    if(now<session->last_activity_ms)
    {
        return false;
    }
    if((now-session->last_activity_ms)<state->config.session_timeout_ms)
    {
        return false;
    }
    hhsm_soft_cleanup_session_resources_locked(state,session,session->session_id);
    session->state=HHSM_SESSION_STATE_EXPIRED;
    session->role=HHSM_ROLE_PUBLIC;
    return true;
}

static hhsm_error_t hhsm_soft_session_require_locked(hhsm_soft_state_t *state,hhsm_soft_session_t *session,uint64_t now)
{
    if(session==NULL)
    {
        return HHSM_ERR_SESSION_CLOSED;
    }
    if(session->state==HHSM_SESSION_STATE_CLOSED)
    {
        return HHSM_ERR_SESSION_CLOSED;
    }
    if(session->state==HHSM_SESSION_STATE_EXPIRED)
    {
        return HHSM_ERR_SESSION_EXPIRED;
    }
    if(hhsm_soft_session_expire_locked(state,session,now))
    {
        return HHSM_ERR_SESSION_EXPIRED;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_session_require_role_locked(hhsm_soft_state_t *state,hhsm_soft_session_t *session,
        hhsm_role_t role,uint64_t now)
{
    hhsm_error_t err=hhsm_soft_session_require_locked(state,session,now);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(session->state!=HHSM_SESSION_STATE_LOGGED_IN)
    {
        return HHSM_ERR_NOT_LOGGED_IN;
    }
    if(session->role!=role)
    {
        return HHSM_ERR_ACCESS_DENIED;
    }
    if((session->flags&HHSM_SESSION_FLAG_READ_WRITE)==0U)
    {
        return HHSM_ERR_READ_ONLY;
    }
    return HHSM_OK;
}

static void hhsm_soft_session_to_info(const hhsm_soft_session_t *session,hhsm_session_info_t *info)
{
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    info->state=session->state;
    info->role=session->role;
    info->flags=session->flags;
    info->session_id=session->session_id;
    info->slot_id=session->slot_id;
    info->token_id=session->token_id;
}

static void hhsm_soft_close_sessions_for_slot_locked(hhsm_soft_state_t *state,hhsm_slot_id_t slot_id)
{
    for(size_t i=0;i<HHSM_SOFT_MAX_SESSIONS;i++)
    {
        hhsm_soft_session_t *session=&state->sessions[i];
        if((session->in_use) && (session->slot_id==slot_id))
        {
            hhsm_soft_cleanup_session_resources_locked(state,session,session->session_id);
            if(state->active_sessions>0U)
            {
                state->active_sessions--;
            }
            hsecure_zero(session,sizeof(*session));
        }
    }
}

static hhsm_error_t hhsm_soft_get_info(void *usr,hhsm_provider_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    info->abi_version=HHSM_PROVIDER_ABI_VERSION;
    info->capabilities=hhsm_soft_capabilities();
    info->slot_count=state->config.slot_count;
    hhsm_copy_string(info->name,sizeof(info->name),"soft");
    hhsm_copy_string(info->manufacturer,sizeof(info->manufacturer),"HBox");
    hhsm_copy_string(info->model,sizeof(info->model),"Software HSM");
    hhsm_copy_string(info->version,sizeof(info->version),"1");
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_get_slot_list(void *usr,hhsm_slot_id_t *slots,size_t *count)
{
    if((usr==NULL) || (count==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    size_t slot_count=(size_t)state->config.slot_count;
    if(slots==NULL)
    {
        *count=slot_count;
        return HHSM_OK;
    }
    if(*count<slot_count)
    {
        *count=slot_count;
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    for(size_t i=0;i<slot_count;i++)
    {
        slots[i]=(hhsm_slot_id_t)i;
    }
    *count=slot_count;
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_get_slot_info(void *usr,hhsm_slot_id_t slot_id,hhsm_slot_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(!hhsm_soft_slot_valid(state,slot_id))
    {
        return HHSM_ERR_SLOT_NOT_FOUND;
    }
    hhsm_soft_lock(state);
    bool token_present=state->tokens[slot_id].initialized;
    hhsm_soft_unlock(state);
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    info->slot_id=slot_id;
    info->flags=token_present?HHSM_SLOT_FLAG_TOKEN_PRESENT:0U;
    hhsm_copy_string(info->description,sizeof(info->description),"Software HSM slot");
    hhsm_copy_string(info->manufacturer,sizeof(info->manufacturer),"HBox");
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_get_token_info(void *usr,hhsm_slot_id_t slot_id,hhsm_token_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_lock(state);
    hhsm_error_t err=HHSM_OK;
    if(!hhsm_soft_slot_valid(state,slot_id))
    {
        err=HHSM_ERR_SLOT_NOT_FOUND;
    }
    else if(!state->tokens[slot_id].initialized)
    {
        err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
    }
    else
    {
        hhsm_soft_token_t *token=&state->tokens[slot_id];
        hhsm_soft_pin_expire_locked(&token->user_pin,now);
        hhsm_soft_pin_expire_locked(&token->so_pin,now);
        memset(info,0,sizeof(*info));
        info->struct_size=(uint32_t)sizeof(*info);
        info->slot_id=slot_id;
        info->token_id=token->token_id;
        info->capabilities=hhsm_soft_capabilities();
        info->flags=HHSM_TOKEN_FLAG_INITIALIZED|HHSM_TOKEN_FLAG_LOGIN_REQUIRED;
        if(token->user_pin.initialized)
        {
            info->flags|=HHSM_TOKEN_FLAG_USER_PIN_INITIALIZED;
        }
        if(token->user_pin.lock_until_ms!=0U)
        {
            info->flags|=HHSM_TOKEN_FLAG_USER_PIN_LOCKED;
        }
        if(token->so_pin.lock_until_ms!=0U)
        {
            info->flags|=HHSM_TOKEN_FLAG_SO_PIN_LOCKED;
        }
        info->min_pin_length=state->config.pin_min_length;
        info->max_pin_length=state->config.pin_max_length;
        info->pin_max_tries=state->config.pin_max_tries;
        info->user_pin_retries_left=hhsm_soft_pin_retries_left(&token->user_pin,state->config.pin_max_tries,now);
        info->so_pin_retries_left=hhsm_soft_pin_retries_left(&token->so_pin,state->config.pin_max_tries,now);
        hhsm_copy_string(info->label,sizeof(info->label),token->label);
        hhsm_copy_string(info->manufacturer,sizeof(info->manufacturer),"HBox");
        hhsm_copy_string(info->model,sizeof(info->model),"Software HSM");
    }
    hhsm_soft_unlock(state);
    return err;
}

static hhsm_error_t hhsm_soft_open_session(void *usr,const hhsm_session_open_params_t *params,
        void **out_session_usr,hhsm_session_info_t *info)
{
    if((usr==NULL) || (params==NULL) || (out_session_usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if((params->flags&~HHSM_SESSION_FLAG_MASK)!=0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_soft_now(state);
    hhsm_error_t err=HHSM_OK;
    hhsm_soft_session_t *session=NULL;
    hhsm_slot_id_t slot_id=params->slot_id;
    hhsm_token_id_t token_id=0U;
    hhsm_session_id_t session_id=0U;
    hhsm_soft_lock(state);
    if(!hhsm_soft_slot_valid(state,slot_id))
    {
        err=HHSM_ERR_SLOT_NOT_FOUND;
    }
    else if(!state->tokens[slot_id].initialized)
    {
        err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
    }
    else if(state->active_sessions>=state->config.max_sessions)
    {
        err=HHSM_ERR_SESSION_LIMIT;
    }
    else
    {
        for(size_t i=0;i<HHSM_SOFT_MAX_SESSIONS;i++)
        {
            if(!state->sessions[i].in_use)
            {
                session=&state->sessions[i];
                break;
            }
        }
        if(session==NULL)
        {
            err=HHSM_ERR_SESSION_LIMIT;
        }
        else
        {
            state->next_session_id++;
            if(state->next_session_id==0U)
            {
                state->next_session_id=1U;
            }
            session_id=state->next_session_id;
            token_id=state->tokens[slot_id].token_id;
            memset(session,0,sizeof(*session));
            session->in_use=true;
            session->state=HHSM_SESSION_STATE_OPEN;
            session->role=HHSM_ROLE_PUBLIC;
            session->flags=params->flags;
            session->session_id=session_id;
            session->slot_id=slot_id;
            session->token_id=token_id;
            session->opened_ms=now;
            session->last_activity_ms=now;
            state->active_sessions++;
            hhsm_soft_session_to_info(session,info);
            *out_session_usr=session;
        }
    }
    hhsm_soft_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_SESSION_OPEN,err,HHSM_ROLE_PUBLIC,
                    slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_soft_close_session(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_session_t *session=hhsm_soft_session_in_range(state,session_usr);
    if(session==NULL)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    bool emit_audit=false;
    hhsm_soft_lock(state);
    if((session->in_use) && (session->session_id==session_id))
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        role=session->role;
        emit_audit=true;
        hhsm_soft_cleanup_session_resources_locked(state,session,session->session_id);
        if(state->active_sessions>0U)
        {
            state->active_sessions--;
        }
        hsecure_zero(session,sizeof(*session));
    }
    hhsm_soft_unlock(state);
    if(emit_audit)
    {
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_SESSION_CLOSE,HHSM_OK,role,
                        slot_id,token_id,session_id,0U,now);
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_get_session_info(void *usr,void *session_usr,hhsm_session_id_t session_id,
        hhsm_session_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    bool expired_now=false;
    hhsm_soft_session_t *session=NULL;
    hhsm_soft_lock(state);
    session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    hhsm_error_t err=HHSM_OK;
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        expired_now=hhsm_soft_session_expire_locked(state,session,now);
        if(!expired_now)
        {
            session->last_activity_ms=now;
        }
        hhsm_soft_session_to_info(session,info);
    }
    hhsm_soft_unlock(state);
    if(expired_now)
    {
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_SESSION_EXPIRED,HHSM_ERR_SESSION_EXPIRED,HHSM_ROLE_PUBLIC,
                        info->slot_id,info->token_id,session_id,0U,now);
    }
    return err;
}

static hhsm_error_t hhsm_soft_login(void *usr,void *session_usr,hhsm_session_id_t session_id,
        hhsm_role_t role,const uint8_t *pin,size_t pin_length)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_tx_t tx;
    hhsm_error_t err=hhsm_soft_tx_prepare(state,&tx);
    if(err!=HHSM_OK)
    {
        return err;
    }
    bool in_range=false;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    bool credential_checked=false;
    bool verify_succeeded=false;
    bool token_changed=false;
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            err=hhsm_soft_session_require_locked(state,session,now);
            if(err==HHSM_OK)
            {
                if(session->state==HHSM_SESSION_STATE_LOGGED_IN)
                {
                    err=HHSM_ERR_ALREADY_LOGGED_IN;
                }
                else if((role!=HHSM_ROLE_USER) && (role!=HHSM_ROLE_SO))
                {
                    err=HHSM_ERR_ROLE_INVALID;
                }
                else if((pin==NULL) || (pin_length==0U))
                {
                    err=HHSM_ERR_PIN_INVALID;
                }
                else if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    hhsm_soft_pin_t *credential=(role==HHSM_ROLE_SO)?&token->so_pin:&token->user_pin;
                    hhsm_soft_pin_t credential_before=*credential;
                    err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                    if(err==HHSM_OK)
                    {
                        hhsm_error_t verify_error=hhsm_soft_pin_verify_locked(state,credential,pin,pin_length,now);
                        token_changed=(memcmp(&credential_before,credential,sizeof(credential_before))!=0);
                        if(token_changed)
                        {
                            hhsm_error_t serialize_error=hhsm_soft_tx_serialize(state,&tx,token,true);
                            if(serialize_error!=HHSM_OK)
                            {
                                err=serialize_error;
                            }
                            else
                            {
                                credential_checked=true;
                                verify_succeeded=(verify_error==HHSM_OK);
                                err=verify_error;
                            }
                        }
                        else
                        {
                            if(tx.busy)
                            {
                                state->persist_busy=false;
                                tx.busy=false;
                            }
                            verify_succeeded=(verify_error==HHSM_OK);
                            err=verify_error;
                        }
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    if(credential_checked)
    {
        hhsm_error_t commit_error=hhsm_soft_tx_commit(state,&tx,HHSM_OK);
        if(commit_error!=HHSM_OK)
        {
            err=commit_error;
            verify_succeeded=false;
        }
    }
    else if(tx.busy || (!token_changed))
    {
        if(tx.busy)
        {
            err=hhsm_soft_tx_commit(state,&tx,err);
        }
    }
    if(verify_succeeded && (err==HHSM_OK))
    {
        hhsm_soft_lock(state);
        bool session_in_range=false;
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&session_in_range);
        if(session==NULL)
        {
            err=session_in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            err=hhsm_soft_session_require_locked(state,session,now);
            if(err==HHSM_OK)
            {
                if(session->state==HHSM_SESSION_STATE_LOGGED_IN)
                {
                    err=HHSM_ERR_ALREADY_LOGGED_IN;
                }
                else
                {
                    session->state=HHSM_SESSION_STATE_LOGGED_IN;
                    session->role=role;
                    session->last_activity_ms=now;
                }
            }
        }
        hhsm_soft_unlock(state);
    }
    hhsm_soft_tx_release(state,&tx);
    if((err==HHSM_OK) && verify_succeeded)
    {
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_SESSION_LOGIN,HHSM_OK,role,
                        slot_id,token_id,session_id,0U,now);
    }
    else
    {
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_AUTH_FAILURE,err,role,
                        slot_id,token_id,session_id,0U,now);
    }
    return err;
}

static hhsm_error_t hhsm_soft_logout(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t previous_role=HHSM_ROLE_PUBLIC;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        err=hhsm_soft_session_require_locked(state,session,now);
        if(err==HHSM_OK)
        {
            if(session->state!=HHSM_SESSION_STATE_LOGGED_IN)
            {
                err=HHSM_ERR_NOT_LOGGED_IN;
            }
            else
            {
                previous_role=session->role;
                session->state=HHSM_SESSION_STATE_OPEN;
                session->role=HHSM_ROLE_PUBLIC;
                session->last_activity_ms=now;
            }
        }
    }
    hhsm_soft_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_SESSION_LOGOUT,err,previous_role,
                    slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_soft_token_init(void *usr,hhsm_slot_id_t slot_id,
        const uint8_t *so_pin,size_t so_pin_length,const char *label)
{
    if((usr==NULL) || (so_pin==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    uint8_t salt[HHSM_SOFT_PIN_SALT_LENGTH];
    memset(salt,0,sizeof(salt));
    hhsm_error_t salt_error=hhsm_soft_fill_salt(salt,sizeof(salt));
    if(salt_error!=HHSM_OK)
    {
        hsecure_zero(salt,sizeof(salt));
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_TOKEN_INIT,salt_error,HHSM_ROLE_SO,
                        slot_id,0U,0U,0U,now);
        return salt_error;
    }
    const char *effective_label=(label==NULL)?"Software HSM":label;
    size_t label_length=hhsm_bounded_string_length(effective_label,HHSM_LABEL_MAX);
    hhsm_soft_tx_t tx;
    hhsm_error_t err=hhsm_soft_tx_prepare(state,&tx);
    if(err!=HHSM_OK)
    {
        hsecure_zero(salt,sizeof(salt));
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_TOKEN_INIT,err,HHSM_ROLE_SO,
                        slot_id,0U,0U,0U,now);
        return err;
    }
    hhsm_token_id_t token_id=0U;
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        if(!hhsm_soft_slot_valid(state,slot_id))
        {
            err=HHSM_ERR_SLOT_NOT_FOUND;
        }
        else if(state->tokens[slot_id].initialized)
        {
            err=HHSM_ERR_TOKEN_ALREADY_INITIALIZED;
        }
        else if(label_length>=HHSM_LABEL_MAX)
        {
            err=HHSM_ERR_INVALID_ARGUMENT;
        }
        else
        {
            err=hhsm_soft_pin_policy_error(state,so_pin,so_pin_length);
            if(err==HHSM_OK)
            {
                hhsm_soft_token_t *token=&state->tokens[slot_id];
                err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                if(err==HHSM_OK)
                {
                    hsecure_zero(token,sizeof(*token));
                    err=hhsm_soft_pin_install_locked(state,&token->so_pin,so_pin,so_pin_length,
                                                      salt,state->config.pin_hash_iterations);
                    if(err==HHSM_OK)
                    {
                        token->initialized=true;
                        token->token_id=slot_id+1U;
                        token->extension_usr=state->config.extension_usr;
                        token_id=token->token_id;
                        hhsm_copy_string(token->label,sizeof(token->label),effective_label);
                        err=hhsm_soft_tx_serialize(state,&tx,token,true);
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    err=hhsm_soft_tx_commit(state,&tx,err);
    hhsm_soft_tx_release(state,&tx);
    hsecure_zero(salt,sizeof(salt));
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_TOKEN_INIT,err,HHSM_ROLE_SO,
                    slot_id,token_id,0U,0U,now);
    return err;
}

static hhsm_error_t hhsm_soft_token_wipe(void *usr,void *session_usr,hhsm_session_id_t session_id,
        bool factory_reset)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_soft_tx_t tx;
    err=hhsm_soft_tx_prepare(state,&tx);
    if(err!=HHSM_OK)
    {
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        factory_reset?HHSM_AUDIT_EVENT_TOKEN_FACTORY_RESET:HHSM_AUDIT_EVENT_TOKEN_UNINIT,
                        err,HHSM_ROLE_SO,slot_id,token_id,session_id,0U,now);
        return err;
    }
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            err=hhsm_soft_session_require_role_locked(state,session,HHSM_ROLE_SO,now);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    /* 注销/工厂重置不推进逻辑generation，使最新备份可在重置后恢复；持久化tombstone仍防止旧备份回滚。 */
                    err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,false);
                    if(err==HHSM_OK)
                    {
                        hhsm_soft_close_sessions_for_slot_locked(state,slot_id);
                        hsecure_zero(token,sizeof(*token));
                        err=hhsm_soft_tx_serialize(state,&tx,token,false);
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    err=hhsm_soft_tx_commit(state,&tx,err);
    hhsm_soft_tx_release(state,&tx);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    factory_reset?HHSM_AUDIT_EVENT_TOKEN_FACTORY_RESET:HHSM_AUDIT_EVENT_TOKEN_UNINIT,
                    err,HHSM_ROLE_SO,slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_soft_token_uninit(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    return hhsm_soft_token_wipe(usr,session_usr,session_id,false);
}

static hhsm_error_t hhsm_soft_token_factory_reset(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    return hhsm_soft_token_wipe(usr,session_usr,session_id,true);
}

static hhsm_error_t hhsm_soft_so_pin_change(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const uint8_t *old_pin,size_t old_pin_length,const uint8_t *new_pin,size_t new_pin_length)
{
    if((usr==NULL) || (old_pin==NULL) || (new_pin==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    uint8_t salt[HHSM_SOFT_PIN_SALT_LENGTH];
    memset(salt,0,sizeof(salt));
    bool in_range=false;
    bool credential_checked=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_soft_tx_t tx;
    err=hhsm_soft_fill_salt(salt,sizeof(salt));
    if(err==HHSM_OK)
    {
        err=hhsm_soft_tx_prepare(state,&tx);
    }
    if(err!=HHSM_OK)
    {
        hsecure_zero(salt,sizeof(salt));
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_SO_PIN_CHANGE,err,HHSM_ROLE_SO,
                        slot_id,token_id,session_id,0U,now);
        return err;
    }
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            err=hhsm_soft_session_require_role_locked(state,session,HHSM_ROLE_SO,now);
            if(err==HHSM_OK)
            {
                err=hhsm_soft_pin_policy_error(state,new_pin,new_pin_length);
                if(err==HHSM_OK)
                {
                    if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                    {
                        err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                    }
                    else
                    {
                        hhsm_soft_token_t *token=&state->tokens[slot_id];
                        hhsm_soft_pin_t *credential=&token->so_pin;
                        hhsm_soft_pin_t credential_before=*credential;
                        err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                        if(err==HHSM_OK)
                        {
                            hhsm_error_t verify_error=hhsm_soft_pin_verify_locked(state,credential,
                                    old_pin,old_pin_length,now);
                            if(verify_error==HHSM_OK)
                            {
                                err=hhsm_soft_pin_install_locked(state,credential,new_pin,new_pin_length,
                                                                 salt,state->config.pin_hash_iterations);
                                if(err==HHSM_OK)
                                {
                                    err=hhsm_soft_tx_serialize(state,&tx,token,true);
                                    if(err==HHSM_OK)
                                    {
                                        credential_checked=true;
                                    }
                                }
                            }
                            else
                            {
                                bool changed=(memcmp(&credential_before,credential,sizeof(credential_before))!=0);
                                if(changed)
                                {
                                    hhsm_error_t serialize_error=hhsm_soft_tx_serialize(state,&tx,token,true);
                                    if(serialize_error!=HHSM_OK)
                                    {
                                        err=serialize_error;
                                    }
                                    else
                                    {
                                        credential_checked=true;
                                        err=verify_error;
                                    }
                                }
                                else
                                {
                                    err=verify_error;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    hhsm_error_t result=err;
    if(credential_checked)
    {
        hhsm_error_t commit_error=hhsm_soft_tx_commit(state,&tx,HHSM_OK);
        if(commit_error!=HHSM_OK)
        {
            result=commit_error;
        }
    }
    else
    {
        result=hhsm_soft_tx_commit(state,&tx,err);
    }
    hhsm_soft_tx_release(state,&tx);
    hsecure_zero(salt,sizeof(salt));
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_SO_PIN_CHANGE,result,HHSM_ROLE_SO,
                    slot_id,token_id,session_id,0U,now);
    return result;
}

static hhsm_error_t hhsm_soft_user_pin_set(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const uint8_t *user_pin,size_t user_pin_length)
{
    if((usr==NULL) || (user_pin==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    uint8_t salt[HHSM_SOFT_PIN_SALT_LENGTH];
    memset(salt,0,sizeof(salt));
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_soft_tx_t tx;
    err=hhsm_soft_fill_salt(salt,sizeof(salt));
    if(err==HHSM_OK)
    {
        err=hhsm_soft_tx_prepare(state,&tx);
    }
    if(err!=HHSM_OK)
    {
        hsecure_zero(salt,sizeof(salt));
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_USER_PIN_SET,err,HHSM_ROLE_SO,
                        slot_id,token_id,session_id,0U,now);
        return err;
    }
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            err=hhsm_soft_session_require_role_locked(state,session,HHSM_ROLE_SO,now);
            if(err==HHSM_OK)
            {
                err=hhsm_soft_pin_policy_error(state,user_pin,user_pin_length);
                if(err==HHSM_OK)
                {
                    if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                    {
                        err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                    }
                    else
                    {
                        hhsm_soft_token_t *token=&state->tokens[slot_id];
                        err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                        if(err==HHSM_OK)
                        {
                            err=hhsm_soft_pin_install_locked(state,&token->user_pin,
                                                             user_pin,user_pin_length,salt,
                                                             state->config.pin_hash_iterations);
                            if(err==HHSM_OK)
                            {
                                err=hhsm_soft_tx_serialize(state,&tx,token,true);
                            }
                        }
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    err=hhsm_soft_tx_commit(state,&tx,err);
    hhsm_soft_tx_release(state,&tx);
    hsecure_zero(salt,sizeof(salt));
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_USER_PIN_SET,err,HHSM_ROLE_SO,
                    slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_soft_user_pin_change(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const uint8_t *old_pin,size_t old_pin_length,const uint8_t *new_pin,size_t new_pin_length)
{
    if((usr==NULL) || (old_pin==NULL) || (new_pin==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    uint8_t salt[HHSM_SOFT_PIN_SALT_LENGTH];
    memset(salt,0,sizeof(salt));
    bool in_range=false;
    bool credential_checked=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_soft_tx_t tx;
    err=hhsm_soft_fill_salt(salt,sizeof(salt));
    if(err==HHSM_OK)
    {
        err=hhsm_soft_tx_prepare(state,&tx);
    }
    if(err!=HHSM_OK)
    {
        hsecure_zero(salt,sizeof(salt));
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_USER_PIN_CHANGE,err,HHSM_ROLE_USER,
                        slot_id,token_id,session_id,0U,now);
        return err;
    }
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            err=hhsm_soft_session_require_role_locked(state,session,HHSM_ROLE_USER,now);
            if(err==HHSM_OK)
            {
                err=hhsm_soft_pin_policy_error(state,new_pin,new_pin_length);
                if(err==HHSM_OK)
                {
                    if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                    {
                        err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                    }
                    else
                    {
                        hhsm_soft_token_t *token=&state->tokens[slot_id];
                        hhsm_soft_pin_t *credential=&token->user_pin;
                        hhsm_soft_pin_t credential_before=*credential;
                        err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                        if(err==HHSM_OK)
                        {
                            hhsm_error_t verify_error=hhsm_soft_pin_verify_locked(state,credential,
                                    old_pin,old_pin_length,now);
                            if(verify_error==HHSM_OK)
                            {
                                err=hhsm_soft_pin_install_locked(state,credential,new_pin,new_pin_length,
                                                                 salt,state->config.pin_hash_iterations);
                                if(err==HHSM_OK)
                                {
                                    err=hhsm_soft_tx_serialize(state,&tx,token,true);
                                    if(err==HHSM_OK)
                                    {
                                        credential_checked=true;
                                    }
                                }
                            }
                            else
                            {
                                bool changed=(memcmp(&credential_before,credential,sizeof(credential_before))!=0);
                                if(changed)
                                {
                                    hhsm_error_t serialize_error=hhsm_soft_tx_serialize(state,&tx,token,true);
                                    if(serialize_error!=HHSM_OK)
                                    {
                                        err=serialize_error;
                                    }
                                    else
                                    {
                                        credential_checked=true;
                                        err=verify_error;
                                    }
                                }
                                else
                                {
                                    err=verify_error;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    hhsm_error_t result=err;
    if(credential_checked)
    {
        hhsm_error_t commit_error=hhsm_soft_tx_commit(state,&tx,HHSM_OK);
        if(commit_error!=HHSM_OK)
        {
            result=commit_error;
        }
    }
    else
    {
        result=hhsm_soft_tx_commit(state,&tx,err);
    }
    hhsm_soft_tx_release(state,&tx);
    hsecure_zero(salt,sizeof(salt));
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_USER_PIN_CHANGE,result,HHSM_ROLE_USER,
                    slot_id,token_id,session_id,0U,now);
    return result;
}

static hhsm_error_t hhsm_soft_user_pin_unblock(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_soft_tx_t tx;
    err=hhsm_soft_tx_prepare(state,&tx);
    if(err!=HHSM_OK)
    {
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_USER_PIN_UNBLOCK,err,HHSM_ROLE_SO,
                        slot_id,token_id,session_id,0U,now);
        return err;
    }
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            err=hhsm_soft_session_require_role_locked(state,session,HHSM_ROLE_SO,now);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    if(!token->user_pin.initialized)
                    {
                        err=HHSM_ERR_PIN_NOT_INITIALIZED;
                    }
                    else
                    {
                        err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                        if(err==HHSM_OK)
                        {
                            token->user_pin.failures=0U;
                            token->user_pin.lock_until_ms=0U;
                            token->user_pin.next_attempt_ms=0U;
                            err=hhsm_soft_tx_serialize(state,&tx,token,true);
                        }
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    err=hhsm_soft_tx_commit(state,&tx,err);
    hhsm_soft_tx_release(state,&tx);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                    HHSM_AUDIT_EVENT_USER_PIN_UNBLOCK,err,HHSM_ROLE_SO,
                    slot_id,token_id,session_id,0U,now);
    return err;
}


static hhsm_error_t hhsm_soft_session_require_user_locked(hhsm_soft_state_t *state,hhsm_soft_session_t *session,
        uint64_t now,bool require_rw)
{
    hhsm_error_t err=hhsm_soft_session_require_locked(state,session,now);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(session->state!=HHSM_SESSION_STATE_LOGGED_IN)
    {
        return HHSM_ERR_NOT_LOGGED_IN;
    }
    if((session->role!=HHSM_ROLE_USER) && (session->role!=HHSM_ROLE_SO))
    {
        return HHSM_ERR_ACCESS_DENIED;
    }
    if(require_rw && ((session->flags&HHSM_SESSION_FLAG_READ_WRITE)==0U))
    {
        return HHSM_ERR_READ_ONLY;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_object_lookup_locked(hhsm_soft_token_t *token,hhsm_slot_id_t slot_id,
        uint64_t handle,hhsm_object_record_t **out_record,size_t *out_index,uint64_t *out_object_id)
{
    if((token==NULL) || (out_record==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_object_record_t *record=hhsm_object_record_lookup(token->objects,HHSM_SOFT_MAX_OBJECTS,slot_id,handle);
    if(record==NULL)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(out_index!=NULL)
    {
        *out_index=(size_t)(record-&token->objects[0]);
    }
    if(out_object_id!=NULL)
    {
        *out_object_id=record->object_id;
    }
    *out_record=record;
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_object_create_common(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const hhsm_object_template_t *params,uint64_t *out_handle,hhsm_object_attributes_t *out_attributes,
        bool generate_mode)
{
    if((usr==NULL) || (params==NULL) || (out_handle==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    if(!hhsm_struct_size_ok(params->struct_size,offsetof(hhsm_object_template_t,parameters)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_object_template_t local;
    memset(&local,0,sizeof(local));
    size_t copy_size=sizeof(local);
    if((params->struct_size!=0U) && ((size_t)params->struct_size<copy_size))
    {
        copy_size=params->struct_size;
    }
    memcpy(&local,params,copy_size);
    local.struct_size=(uint32_t)sizeof(local);
    if((local.material==NULL) && (local.material_length!=0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_soft_now(state);
    bool audit_import=(local.create_flags&HHSM_OBJECT_CREATE_FLAG_IMPORT)!=0U;
    uint32_t audit_event=generate_mode?HHSM_AUDIT_EVENT_OBJECT_CREATE:
                          (audit_import?HHSM_AUDIT_EVENT_OBJECT_IMPORT:HHSM_AUDIT_EVENT_OBJECT_CREATE);
    hhsm_object_record_t record;
    memset(&record,0,sizeof(record));
    record.object_class=local.object_class;
    record.flags=local.flags;
    record.usage=local.usage;
    record.algorithm=local.algorithm;
    record.allowed_mechanism_count=local.allowed_mechanism_count;
    memcpy(record.allowed_mechanisms,local.allowed_mechanisms,sizeof(record.allowed_mechanisms));
    record.id_length=local.id_length;
    if(local.id_length<=HHSM_OBJECT_ID_MAX)
    {
        memcpy(record.id,local.id,local.id_length);
    }
    memcpy(record.label,local.label,sizeof(record.label));
    if(generate_mode && ((local.material!=NULL) || (local.material_length!=0U)))
    {
        hsecure_zero(&record,sizeof(record));
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=HHSM_OK;
    if(generate_mode)
    {
        if(!hhsm_mech_lookup_info(record.algorithm,NULL))
        {
            hsecure_zero(&record,sizeof(record));
            return HHSM_ERR_NOT_SUPPORTED;
        }
        if(!hhsm_mech_policy_allows(record.algorithm,state->config.mechanism_flags))
        {
            hsecure_zero(&record,sizeof(record));
            return HHSM_ERR_POLICY;
        }
        err=hhsm_mech_generate_key(&record,local.parameters,&state->services);
        if(err!=HHSM_OK)
        {
            hsecure_zero(&record,sizeof(record));
            return err;
        }
        err=hhsm_object_normalize_record(&record,record.material,record.material_length,false,now);
    }
    else
    {
        uint8_t *prepared=NULL;
        const uint8_t *input_material=local.material;
        size_t input_length=local.material_length;
        if((input_material!=NULL)&&(input_length>0U)&&(!hhsm_asym_is_blob(input_material,input_length))&&
                (hhsm_mech_pq_handles(record.algorithm)||hhsm_mech_stateful_handles(record.algorithm)))
        {
            prepared=(uint8_t *)state->services.alloc(HHSM_SOFT_MAX_OBJECT_BYTES,state->services.mem_usr);
            if(prepared==NULL)
            {
                hsecure_zero(&record,sizeof(record));
                return HHSM_ERR_NO_MEMORY;
            }
            memset(prepared,0,HHSM_SOFT_MAX_OBJECT_BYTES);
            size_t prepared_length=0U;
            if(hhsm_mech_pq_handles(record.algorithm))
            {
                err=hhsm_mech_pq_prepare_import(record.object_class,record.algorithm,
                        input_material,input_length,local.parameters,
                        prepared,HHSM_SOFT_MAX_OBJECT_BYTES,&prepared_length);
            }
            else
            {
                err=hhsm_mech_stateful_prepare_import(record.object_class,record.algorithm,
                        input_material,input_length,local.parameters,
                        prepared,HHSM_SOFT_MAX_OBJECT_BYTES,&prepared_length);
            }
            if(err==HHSM_OK)
            {
                input_material=prepared;
                input_length=prepared_length;
            }
        }
        if(err==HHSM_OK)
        {
            err=hhsm_object_normalize_record(&record,input_material,input_length,
                    audit_import,now);
        }
        if(prepared!=NULL)
        {
            hsecure_zero(prepared,HHSM_SOFT_MAX_OBJECT_BYTES);
            state->services.free(prepared,state->services.mem_usr);
        }
    }
    if(err!=HHSM_OK)
    {
        hsecure_zero(&record,sizeof(record));
        return err;
    }
    if((record.object_class==HHSM_OBJECT_CLASS_SECRET_KEY)||
            (record.object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY)||
            (record.object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY))
    {
        err=hhsm_mech_validate_key(&record);
        if(err!=HHSM_OK)
        {
            hsecure_zero(&record,sizeof(record));
            return err;
        }
    }
    hhsm_soft_tx_t tx;
    err=hhsm_soft_tx_prepare(state,&tx);
    if(err!=HHSM_OK)
    {
        hsecure_zero(&record,sizeof(record));
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,audit_event,err,
                        HHSM_ROLE_PUBLIC,0U,0U,session_id,0U,now);
        return err;
    }
    uint64_t backend_handle=0U;
    uint64_t object_id=0U;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_attributes_t attributes;
    memset(&attributes,0,sizeof(attributes));
    bool in_range=false;
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            role=session->role;
            err=hhsm_soft_session_require_user_locked(state,session,now,true);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                    if(err==HHSM_OK)
                    {
                        hhsm_error_t alloc_error=HHSM_OK;
                        hhsm_object_record_t *stored=hhsm_object_record_alloc(token->objects,
                                HHSM_SOFT_MAX_OBJECTS,slot_id,&token->next_object_id,&backend_handle,&alloc_error);
                        if(stored==NULL)
                        {
                            err=alloc_error;
                        }
                        else
                        {
                            uint64_t stored_id=stored->object_id;
                            uint32_t stored_handle_generation=stored->handle_generation;
                            *stored=record;
                            stored->in_use=true;
                            stored->object_id=stored_id;
                            stored->handle_generation=stored_handle_generation;
                            stored->handle_refs=1U;
                            stored->state_refs=0U;
                            object_id=stored->object_id;
                            err=hhsm_soft_tx_serialize(state,&tx,token,true);
                            if(err==HHSM_OK)
                            {
                                hhsm_object_attributes_from_record(stored,&attributes);
                            }
                        }
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    err=hhsm_soft_tx_commit(state,&tx,err);
    hhsm_soft_tx_release(state,&tx);
    hsecure_zero(&record,sizeof(record));
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,audit_event,err,
                    role,slot_id,token_id,session_id,object_id,now);
    if(err==HHSM_OK)
    {
        *out_handle=backend_handle;
        *out_attributes=attributes;
    }
    return err;
}

static hhsm_error_t hhsm_soft_object_create(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const hhsm_object_template_t *params,uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    return hhsm_soft_object_create_common(usr,session_usr,session_id,params,out_handle,out_attributes,false);
}

static hhsm_error_t hhsm_soft_object_generate(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const hhsm_object_template_t *params,uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    return hhsm_soft_object_create_common(usr,session_usr,session_id,params,out_handle,out_attributes,true);
}

static hhsm_error_t hhsm_soft_object_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        hhsm_object_id_t object_id,uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (out_handle==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_soft_session_require_user_locked(state,session,now,false);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_soft_token_t *token=&state->tokens[slot_id];
                hhsm_object_record_t *record=hhsm_object_record_find_id(token->objects,
                        HHSM_SOFT_MAX_OBJECTS,object_id);
                if(record==NULL)
                {
                    err=HHSM_ERR_NOT_FOUND;
                }
                else
                {
                    size_t index=(size_t)(record-&token->objects[0]);
                    record->handle_refs++;
                    *out_handle=hhsm_object_handle_encode(slot_id,index,record->handle_generation);
                    hhsm_object_attributes_from_record(record,out_attributes);
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    return err;
}

static hhsm_error_t hhsm_soft_object_get_attributes(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    memset(out_attributes,0,sizeof(*out_attributes));
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_soft_session_require_user_locked(state,session,now,false);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,handle,&record,NULL,NULL);
                if(err==HHSM_OK)
                {
                    hhsm_object_attributes_from_record(record,out_attributes);
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    return err;
}

static hhsm_error_t hhsm_soft_object_update_attributes(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_update_params_t *params,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (params==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_object_update_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(out_attributes,0,sizeof(*out_attributes));
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_tx_t tx;
    hhsm_error_t err=hhsm_soft_tx_prepare(state,&tx);
    if(err!=HHSM_OK)
    {
        return err;
    }
    bool in_range=false;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t object_id=0U;
    hhsm_object_attributes_t attributes;
    memset(&attributes,0,sizeof(attributes));
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            role=session->role;
            err=hhsm_soft_session_require_user_locked(state,session,now,true);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    hhsm_object_record_t *record=NULL;
                    err=hhsm_soft_object_lookup_locked(token,slot_id,handle,&record,NULL,&object_id);
                    if(err==HHSM_OK)
                    {
                        err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                        if(err==HHSM_OK)
                        {
                            err=hhsm_object_apply_update(record,params,now);
                            if(err==HHSM_OK)
                            {
                                err=hhsm_soft_tx_serialize(state,&tx,token,true);
                                if(err==HHSM_OK)
                                {
                                    hhsm_object_attributes_from_record(record,&attributes);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    err=hhsm_soft_tx_commit(state,&tx,err);
    hhsm_soft_tx_release(state,&tx);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_OBJECT_UPDATE,err,
                    role,slot_id,token_id,session_id,object_id,now);
    if(err==HHSM_OK)
    {
        *out_attributes=attributes;
    }
    return err;
}

static hhsm_error_t hhsm_soft_object_find(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const hhsm_object_find_params_t *filter,hhsm_object_id_t *object_ids,size_t *count)
{
    if((usr==NULL) || (filter==NULL) || (count==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(!hhsm_struct_size_ok(filter->struct_size,sizeof(hhsm_object_find_params_t)) ||
            ((filter->match_flags&~HHSM_OBJECT_FIND_MATCH_MASK)!=0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_soft_session_require_user_locked(state,session,now,false);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_soft_token_t *token=&state->tokens[slot_id];
                size_t total=0U;
                for(size_t i=0U;i<HHSM_SOFT_MAX_OBJECTS;i++)
                {
                    if(hhsm_object_find_match(&token->objects[i],filter))
                    {
                        total++;
                    }
                }
                if(object_ids==NULL)
                {
                    *count=total;
                }
                else if(*count<total)
                {
                    *count=total;
                    err=HHSM_ERR_BUFFER_TOO_SMALL;
                }
                else
                {
                    size_t position=0U;
                    for(size_t i=0U;i<HHSM_SOFT_MAX_OBJECTS;i++)
                    {
                        if(hhsm_object_find_match(&token->objects[i],filter))
                        {
                            object_ids[position++]=token->objects[i].object_id;
                        }
                    }
                    *count=total;
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    return err;
}

static hhsm_error_t hhsm_soft_object_release(void *usr,uint64_t handle)
{
    if((usr==NULL) || (handle==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_slot_id_t slot_id=0U;
    size_t index=0U;
    uint32_t handle_generation=0U;
    if(hhsm_object_handle_decode(handle,&slot_id,&index,&handle_generation)!=HHSM_OK)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_soft_lock(state);
    if(hhsm_soft_slot_valid(state,slot_id))
    {
        hhsm_object_record_t *record=hhsm_object_record_lookup(state->tokens[slot_id].objects,
                HHSM_SOFT_MAX_OBJECTS,slot_id,handle);
        if((record!=NULL) && (record->handle_refs>0U))
        {
            record->handle_refs--;
        }
    }
    hhsm_soft_unlock(state);
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_object_destroy(void *usr,void *session_usr,hhsm_session_id_t session_id,uint64_t handle)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_tx_t tx;
    hhsm_error_t err=hhsm_soft_tx_prepare(state,&tx);
    if(err!=HHSM_OK)
    {
        return err;
    }
    bool in_range=false;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t object_id=0U;
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            role=session->role;
            err=hhsm_soft_session_require_user_locked(state,session,now,true);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    hhsm_object_record_t *record=NULL;
                    err=hhsm_soft_object_lookup_locked(token,slot_id,handle,&record,NULL,&object_id);
                    if(err==HHSM_OK)
                    {
                        if((record->handle_refs>1U) || (record->state_refs>0U))
                        {
                            err=HHSM_ERR_BUSY;
                        }
                        else if((record->flags&HHSM_OBJECT_FLAG_DESTROYABLE)==0U)
                        {
                            err=HHSM_ERR_POLICY;
                        }
                        else
                        {
                            err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                            if(err==HHSM_OK)
                            {
                                hhsm_state_record_t *state_record=hhsm_state_record_lookup(token->states,
                                        HHSM_SOFT_MAX_STATES,record->object_id);
                                if(state_record!=NULL)
                                {
                                    hsecure_zero(state_record,sizeof(*state_record));
                                }
                                hsecure_zero(record,sizeof(*record));
                                err=hhsm_soft_tx_serialize(state,&tx,token,true);
                            }
                        }
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    err=hhsm_soft_tx_commit(state,&tx,err);
    hhsm_soft_tx_release(state,&tx);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_OBJECT_DESTROY,err,
                    role,slot_id,token_id,session_id,object_id,now);
    return err;
}

static hhsm_error_t hhsm_soft_object_copy(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_copy_params_t *params,uint64_t *out_handle,
        hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (params==NULL) || (out_handle==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_object_copy_params_t)) ||
            ((params->flags&~HHSM_OBJECT_COPY_FLAG_MASK)!=0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_tx_t tx;
    hhsm_error_t err=hhsm_soft_tx_prepare(state,&tx);
    if(err!=HHSM_OK)
    {
        return err;
    }
    bool in_range=false;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t new_object_id=0U;
    uint64_t new_handle=0U;
    hhsm_object_attributes_t attributes;
    memset(&attributes,0,sizeof(attributes));
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            role=session->role;
            err=hhsm_soft_session_require_user_locked(state,session,now,true);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    hhsm_object_record_t *source=NULL;
                    err=hhsm_soft_object_lookup_locked(token,slot_id,handle,&source,NULL,NULL);
                    if(err==HHSM_OK)
                    {
                        if(((source->flags&HHSM_OBJECT_FLAG_COPYABLE)==0U)||
                                ((source->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY)&&
                                 hhsm_mech_stateful_handles(source->algorithm)))
                        {
                            err=HHSM_ERR_POLICY;
                        }
                        else
                        {
                            hhsm_object_record_t copy_record=*source;
                            copy_record.object_id=0U;
                            copy_record.handle_refs=0U;
                            copy_record.state_refs=0U;
                            copy_record.handle_generation=0U;
                            copy_record.generation=1U;
                            if((params->flags&HHSM_OBJECT_COPY_FLAG_SET_LABEL)!=0U)
                            {
                                memset(copy_record.label,0,sizeof(copy_record.label));
                                memcpy(copy_record.label,params->label,sizeof(copy_record.label));
                            }
                            if((params->flags&HHSM_OBJECT_COPY_FLAG_SET_ID)!=0U)
                            {
                                if(params->id_length>HHSM_OBJECT_ID_MAX)
                                {
                                    hsecure_zero(&copy_record,sizeof(copy_record));
                                    err=HHSM_ERR_INVALID_ARGUMENT;
                                }
                                else
                                {
                                    memset(copy_record.id,0,sizeof(copy_record.id));
                                    memcpy(copy_record.id,params->id,params->id_length);
                                    copy_record.id_length=params->id_length;
                                }
                            }
                            if(err==HHSM_OK)
                            {
                                err=hhsm_object_normalize_record(&copy_record,copy_record.material,
                                        copy_record.material_length,false,now);
                            }
                            if(err==HHSM_OK)
                            {
                                if((copy_record.object_class==HHSM_OBJECT_CLASS_SECRET_KEY)||
                                        (copy_record.object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY)||
                                        (copy_record.object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY))
                                {
                                    err=hhsm_mech_validate_key(&copy_record);
                                }
                            }
                            if(err==HHSM_OK)
                            {
                                err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                            }
                            if(err==HHSM_OK)
                            {
                                hhsm_error_t alloc_error=HHSM_OK;
                                hhsm_object_record_t *stored=hhsm_object_record_alloc(token->objects,
                                        HHSM_SOFT_MAX_OBJECTS,slot_id,&token->next_object_id,&new_handle,&alloc_error);
                                if(stored==NULL)
                                {
                                    err=alloc_error;
                                }
                                else
                                {
                                    uint64_t stored_id=stored->object_id;
                                    uint32_t stored_handle_generation=stored->handle_generation;
                                    *stored=copy_record;
                                    stored->in_use=true;
                                    stored->object_id=stored_id;
                                    stored->handle_generation=stored_handle_generation;
                                    stored->handle_refs=1U;
                                    stored->state_refs=0U;
                                    new_object_id=stored->object_id;
                                    err=hhsm_soft_tx_serialize(state,&tx,token,true);
                                    if(err==HHSM_OK)
                                    {
                                        hhsm_object_attributes_from_record(stored,&attributes);
                                    }
                                }
                            }
                            hsecure_zero(&copy_record,sizeof(copy_record));
                        }
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    err=hhsm_soft_tx_commit(state,&tx,err);
    hhsm_soft_tx_release(state,&tx);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_OBJECT_COPY,err,
                    role,slot_id,token_id,session_id,new_object_id,now);
    if(err==HHSM_OK)
    {
        *out_handle=new_handle;
        *out_attributes=attributes;
    }
    return err;
}

static hhsm_error_t hhsm_soft_object_rotate(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_rotate_params_t *params,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (params==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if((!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_object_rotate_params_t))) ||
            (params->new_material==NULL) || (params->new_material_length==0U) ||
            (params->new_material_length>HHSM_SOFT_MAX_OBJECT_BYTES))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(out_attributes,0,sizeof(*out_attributes));
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_tx_t tx;
    hhsm_error_t err=hhsm_soft_tx_prepare(state,&tx);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_object_record_t *candidate=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    if(candidate==NULL)
    {
        hhsm_soft_tx_release(state,&tx);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(candidate,0,sizeof(*candidate));
    bool in_range=false;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t object_id=0U;
    hhsm_object_attributes_t attributes;
    memset(&attributes,0,sizeof(attributes));
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            role=session->role;
            err=hhsm_soft_session_require_user_locked(state,session,now,true);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    hhsm_object_record_t *record=NULL;
                    err=hhsm_soft_object_lookup_locked(token,slot_id,handle,&record,NULL,&object_id);
                    if(err==HHSM_OK)
                    {
                        bool key_class=(record->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) ||
                                       (record->object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY) ||
                                       (record->object_class==HHSM_OBJECT_CLASS_SECRET_KEY);
                        if((!key_class)||
                                ((record->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY)&&
                                 hhsm_mech_stateful_handles(record->algorithm)))
                        {
                            err=HHSM_ERR_POLICY;
                        }
                        else if(record->generation!=params->expected_generation)
                        {
                            err=HHSM_ERR_CONFLICT;
                        }
                        else
                        {
                            *candidate=*record;
                            memset(candidate->material,0,sizeof(candidate->material));
                            memcpy(candidate->material,params->new_material,params->new_material_length);
                            candidate->material_length=params->new_material_length;
                            if((candidate->object_class==HHSM_OBJECT_CLASS_SECRET_KEY)||
                                    (candidate->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY)||
                                    (candidate->object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY))
                            {
                                err=hhsm_mech_validate_key(candidate);
                            }
                            if(err==HHSM_OK)
                            {
                                err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                            }
                            if(err==HHSM_OK)
                            {
                                candidate->generation++;
                                if(candidate->generation==0U)
                                {
                                    candidate->generation=1U;
                                }
                                candidate->modified_ms=now;
                                *record=*candidate;
                                err=hhsm_soft_tx_serialize(state,&tx,token,true);
                            }
                            if(err==HHSM_OK)
                            {
                                hhsm_object_attributes_from_record(record,&attributes);
                            }
                        }
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    err=hhsm_soft_tx_commit(state,&tx,err);
    hhsm_soft_tx_release(state,&tx);
    hsecure_zero(candidate,sizeof(*candidate));
    state->services.free(candidate,state->services.mem_usr);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_OBJECT_ROTATE,err,
                    role,slot_id,token_id,session_id,object_id,now);
    if(err==HHSM_OK)
    {
        *out_attributes=attributes;
    }
    return err;
}

static hhsm_error_t hhsm_soft_object_export(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL) || (output_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *output_length=0U;
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t object_id=0U;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        role=session->role;
        err=hhsm_soft_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,handle,
                                                   &record,NULL,&object_id);
                if(err==HHSM_OK)
                {
                    err=hhsm_object_check_plain_export(record);
                    if(err==HHSM_OK)
                    {
                        *output_length=record->material_length;
                        if((output==NULL) || (output_capacity<record->material_length))
                        {
                            err=HHSM_ERR_BUFFER_TOO_SMALL;
                        }
                        else
                        {
                            if(record->material_length>0U)
                            {
                                memcpy(output,record->material,record->material_length);
                            }
                            *output_length=record->material_length;
                        }
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_OBJECT_EXPORT,err,
                    role,slot_id,token_id,session_id,object_id,now);
    return err;
}

static hhsm_error_t hhsm_soft_object_policy_check(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,hhsm_operation_kind_t kind,hhsm_mechanism_t mechanism)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_soft_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,handle,&record,NULL,NULL);
                if(err==HHSM_OK)
                {
                    err=hhsm_object_check_usage(record,kind,mechanism);
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    return err;
}

static hhsm_error_t hhsm_soft_object_export_public_key(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL)||(output_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *output_length=0U;
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_lock(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_object_record_t snapshot;
    memset(&snapshot,0,sizeof(snapshot));
    bool have_snapshot=false;
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        err=hhsm_soft_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            hhsm_slot_id_t slot_id=session->slot_id;
            if(!hhsm_soft_slot_valid(state,slot_id)||!state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,handle,&record,NULL,NULL);
                if(err==HHSM_OK)
                {
                    snapshot=*record;
                    have_snapshot=true;
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    if(err==HHSM_OK&&have_snapshot)
    {
        err=hhsm_mech_export_public_key(&snapshot,output,output_capacity,output_length,&state->services);
    }
    if(have_snapshot) hsecure_zero(&snapshot,sizeof(snapshot));
    return err;
}

static hhsm_error_t hhsm_soft_resolve_stateful_request(const hhsm_object_operation_request_t *request,
        hhsm_mechanism_params_t *out_params,hhsm_mechanism_t *out_mechanism)
{
    if((request==NULL)||(out_params==NULL)||(out_mechanism==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    bool has_parameters=(request->struct_size==0U)||
            ((size_t)request->struct_size>=offsetof(hhsm_object_operation_request_t,parameters)+sizeof(request->parameters));
    if(has_parameters && (request->parameters!=NULL))
    {
        const hhsm_mechanism_params_t *provided=request->parameters;
        if(!hhsm_struct_size_ok(provided->struct_size,sizeof(hhsm_mechanism_params_t)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        size_t copy_size=sizeof(params);
        if((provided->struct_size!=0U)&&((size_t)provided->struct_size<copy_size))
        {
            copy_size=provided->struct_size;
        }
        memcpy(&params,provided,copy_size);
        params.struct_size=(uint32_t)sizeof(params);
    }
    if(params.mechanism==HHSM_MECH_NONE)
    {
        params.mechanism=request->mechanism;
    }
    else if((request->mechanism!=HHSM_MECH_NONE)&&(params.mechanism!=request->mechanism))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(params.kind==HHSM_OPERATION_KIND_NONE)
    {
        params.kind=request->kind;
    }
    else if((request->kind!=HHSM_OPERATION_KIND_NONE)&&(params.kind!=request->kind))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=hhsm_mech_validate_params(&params);
    if(err!=HHSM_OK) return err;
    *out_params=params;
    *out_mechanism=params.mechanism;
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_stateful_snapshot_locked(hhsm_soft_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,uint64_t handle,uint64_t now,bool require_sign,
        hhsm_object_class_t expected_class,int32_t expected_kind,
        hhsm_mechanism_t expected_mechanism,
        hhsm_object_record_t *record_snapshot,uint8_t *state_copy,size_t *state_length,
        uint64_t *state_generation,hhsm_slot_id_t *out_slot,hhsm_token_id_t *out_token,
        hhsm_role_t *out_role,hhsm_object_id_t *out_object_id)
{
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        return in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_slot_id_t slot_id=session->slot_id;
    if(out_slot!=NULL) *out_slot=slot_id;
    if(out_token!=NULL) *out_token=session->token_id;
    if(out_role!=NULL) *out_role=session->role;
    err=hhsm_soft_session_require_user_locked(state,session,now,true);
    if(err!=HHSM_OK) return err;
    if(!hhsm_soft_slot_valid(state,slot_id)||!state->tokens[slot_id].initialized)
    {
        return HHSM_ERR_TOKEN_NOT_INITIALIZED;
    }
    hhsm_soft_token_t *token=&state->tokens[slot_id];
    hhsm_object_record_t *record=NULL;
    err=hhsm_soft_object_lookup_locked(token,slot_id,handle,&record,NULL,out_object_id);
    if(err!=HHSM_OK) return err;
    if(expected_class!=HHSM_OBJECT_CLASS_NONE && record->object_class!=expected_class)
    {
        return HHSM_ERR_POLICY;
    }
    if(expected_kind>=0)
    {
        err=hhsm_object_check_usage(record,(hhsm_operation_kind_t)expected_kind,expected_mechanism);
        if(err!=HHSM_OK) return err;
    }
    if((expected_mechanism!=HHSM_MECH_NONE)&&(record->algorithm!=expected_mechanism)) return HHSM_ERR_POLICY;
    if(!hhsm_mech_stateful_handles(record->algorithm)) return HHSM_ERR_NOT_SUPPORTED;
    if(require_sign)
    {
        if(record->stateful_failed) return HHSM_ERR_INVALID_STATE;
        if(!hhsm_mech_policy_allows(record->algorithm,state->config.mechanism_flags)) return HHSM_ERR_POLICY;
    }
    *record_snapshot=*record;
    hhsm_state_record_t *state_record=hhsm_state_record_lookup(token->states,HHSM_SOFT_MAX_STATES,record->object_id);
    if(state_record!=NULL)
    {
        *state_generation=state_record->generation;
        *state_length=state_record->length;
        if(state_copy!=NULL && state_record->length>0U)
        {
            memcpy(state_copy,state_record->data,state_record->length);
        }
    }
    else
    {
        *state_generation=0U;
        *state_length=0U;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_stateful_persist_failed(hhsm_soft_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,uint64_t handle,bool mark_failed)
{
    if((state==NULL)||(state->magic!=HHSM_SOFT_MAGIC))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_soft_tx_t tx;
    hhsm_error_t err=hhsm_soft_tx_prepare(state,&tx);
    if(err!=HHSM_OK)
    {
        if(mark_failed)
        {
            hhsm_soft_lock(state);
            bool in_range=false;
            hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
            if(session!=NULL)
            {
                hhsm_slot_id_t slot_id=session->slot_id;
                if(hhsm_soft_slot_valid(state,slot_id)&&state->tokens[slot_id].initialized)
                {
                    hhsm_object_record_t *record=NULL;
                    if(hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,handle,
                            &record,NULL,NULL)==HHSM_OK)
                    {
                        record->stateful_failed=true;
                        record->stateful_failed_dirty=true;
                    }
                }
            }
            hhsm_soft_unlock(state);
        }
        return err;
    }
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_slot_id_t slot_id=0U;
    bool need_serialize=false;
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            err=hhsm_soft_session_require_user_locked(state,session,now,true);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id)||!state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    hhsm_object_record_t *record=NULL;
                    err=hhsm_soft_object_lookup_locked(token,slot_id,handle,&record,NULL,NULL);
                    if(err==HHSM_OK)
                    {
                        if(mark_failed&&!record->stateful_failed)
                        {
                            record->stateful_failed=true;
                            record->stateful_failed_dirty=true;
                            need_serialize=true;
                        }
                        if(record->stateful_failed&&record->stateful_failed_dirty)
                        {
                            need_serialize=true;
                        }
                        if(need_serialize)
                        {
                            err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                            if(err==HHSM_OK)
                            {
                                err=hhsm_soft_tx_serialize(state,&tx,token,true);
                            }
                        }
                    }
                }
            }
        }
    }
    if(!need_serialize&&tx.busy)
    {
        state->persist_busy=false;
        tx.busy=false;
    }
    hhsm_soft_unlock(state);
    if(need_serialize)
    {
        if(err==HHSM_OK)
        {
            hhsm_error_t commit_error=hhsm_soft_tx_commit(state,&tx,HHSM_OK);
            if(commit_error!=HHSM_OK)
            {
                err=commit_error;
            }
            else
            {
                hhsm_soft_lock(state);
                if(hhsm_soft_slot_valid(state,slot_id)&&state->tokens[slot_id].initialized)
                {
                    hhsm_object_record_t *record=NULL;
                    if(hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,handle,
                            &record,NULL,NULL)==HHSM_OK)
                    {
                        record->stateful_failed_dirty=false;
                    }
                }
                hhsm_soft_unlock(state);
            }
        }
        if(err!=HHSM_OK)
        {
            (void)hhsm_soft_tx_commit(state,&tx,err);
            hhsm_soft_lock(state);
            if(hhsm_soft_slot_valid(state,slot_id)&&state->tokens[slot_id].initialized)
            {
                hhsm_object_record_t *record=NULL;
                if(hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,handle,
                        &record,NULL,NULL)==HHSM_OK)
                {
                    record->stateful_failed=true;
                    record->stateful_failed_dirty=true;
                }
            }
            hhsm_soft_unlock(state);
        }
    }
    hhsm_soft_tx_release(state,&tx);
    return err;
}

static hhsm_error_t hhsm_soft_stateful_sign_impl(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_operation_request_t *request)
{
    if((usr==NULL)||(request==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if((request->output==NULL)&&(request->output_capacity>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    if((request->input==NULL)&&(request->input_length>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    if(request->input_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_t mechanism=HHSM_MECH_NONE;
    hhsm_error_t err=hhsm_soft_resolve_stateful_request(request,&params,&mechanism);
    if(err!=HHSM_OK) return err;
    if((params.kind!=HHSM_OPERATION_KIND_SIGN)||(!hhsm_mech_stateful_handles(mechanism)))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    size_t sig_capacity=(request->output_length!=NULL)?0U:0U;
    (void)sig_capacity;
    uint64_t now=hhsm_soft_now(state);
    hhsm_object_record_t *record_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    uint8_t *state_copy=(uint8_t *)state->services.alloc(HHSM_SOFT_MAX_STATE_BYTES,state->services.mem_usr);
    uint8_t *new_state=(uint8_t *)state->services.alloc(HHSM_SOFT_MAX_STATE_BYTES,state->services.mem_usr);
    if((record_snapshot==NULL)||(state_copy==NULL)||(new_state==NULL))
    {
        if(record_snapshot!=NULL) { hsecure_zero(record_snapshot,sizeof(*record_snapshot)); state->services.free(record_snapshot,state->services.mem_usr); }
        if(state_copy!=NULL) { hsecure_zero(state_copy,HHSM_SOFT_MAX_STATE_BYTES); state->services.free(state_copy,state->services.mem_usr); }
        if(new_state!=NULL) { hsecure_zero(new_state,HHSM_SOFT_MAX_STATE_BYTES); state->services.free(new_state,state->services.mem_usr); }
        return HHSM_ERR_NO_MEMORY;
    }
    memset(record_snapshot,0,sizeof(*record_snapshot));
    memset(state_copy,0,HHSM_SOFT_MAX_STATE_BYTES);
    memset(new_state,0,HHSM_SOFT_MAX_STATE_BYTES);
    size_t state_len=0U;
    uint64_t state_gen=0U;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t object_id=0U;
    hhsm_soft_lock(state);
    err=hhsm_soft_stateful_snapshot_locked(state,session_usr,session_id,handle,now,true,
            HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_OPERATION_KIND_SIGN,mechanism,
            record_snapshot,state_copy,&state_len,&state_gen,&slot_id,&token_id,&role,&object_id);
    hhsm_soft_unlock(state);
    if((err==HHSM_ERR_INVALID_STATE)&&record_snapshot->stateful_failed_dirty)
    {
        (void)hhsm_soft_stateful_persist_failed(state,session_usr,session_id,handle,false);
    }
    size_t signature_length=0U;
    size_t new_state_length=0U;
    if(err==HHSM_OK)
    {
        err=hhsm_mech_stateful_sign_core(record_snapshot,&params,
                request->input,request->input_length,state_gen,state_copy,state_len,
                request->output,request->output_capacity,&signature_length,
                new_state,HHSM_SOFT_MAX_STATE_BYTES,&new_state_length);
    }
    if(err==HHSM_OK)
    {
        uint64_t new_generation=0U;
        err=hhsm_soft_state_compare_and_swap_internal(state,session_usr,session_id,handle,
                state_gen,new_state,new_state_length,&new_generation,true);
        if(err==HHSM_OK)
        {
            if(request->output_length!=NULL) *request->output_length=signature_length;
        }
        else
        {
            if((request->output!=NULL)&&(request->output_capacity>0U))
            {
                hsecure_zero(request->output,request->output_capacity);
            }
            if(request->output_length!=NULL) *request->output_length=0U;
            if(err!=HHSM_ERR_CONFLICT)
            {
                /* 失败关闭：持久化/CAS写入失败后禁止复用旧状态继续签名。 */
                (void)hhsm_soft_stateful_persist_failed(state,session_usr,session_id,handle,true);
            }
        }
    }
    else
    {
        if((request->output!=NULL)&&(request->output_capacity>0U))
        {
            hsecure_zero(request->output,request->output_capacity);
        }
        if(request->output_length!=NULL) *request->output_length=0U;
    }
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_OBJECT_USE,err,
            role,slot_id,token_id,session_id,object_id,now);
    hsecure_zero(record_snapshot,sizeof(*record_snapshot));
    hsecure_zero(state_copy,HHSM_SOFT_MAX_STATE_BYTES);
    hsecure_zero(new_state,HHSM_SOFT_MAX_STATE_BYTES);
    state->services.free(record_snapshot,state->services.mem_usr);
    state->services.free(state_copy,state->services.mem_usr);
    state->services.free(new_state,state->services.mem_usr);
    return err;
}

static hhsm_error_t hhsm_soft_stateful_info_impl(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,hhsm_stateful_signature_info_t *info)
{
    if((usr==NULL)||(info==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    memset(info,0,sizeof(*info));
    uint64_t now=hhsm_soft_now(state);
    hhsm_object_record_t *record_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    uint8_t *state_copy=(uint8_t *)state->services.alloc(HHSM_SOFT_MAX_STATE_BYTES,state->services.mem_usr);
    if((record_snapshot==NULL)||(state_copy==NULL))
    {
        if(record_snapshot!=NULL) { hsecure_zero(record_snapshot,sizeof(*record_snapshot)); state->services.free(record_snapshot,state->services.mem_usr); }
        if(state_copy!=NULL) { hsecure_zero(state_copy,HHSM_SOFT_MAX_STATE_BYTES); state->services.free(state_copy,state->services.mem_usr); }
        return HHSM_ERR_NO_MEMORY;
    }
    memset(record_snapshot,0,sizeof(*record_snapshot));
    memset(state_copy,0,HHSM_SOFT_MAX_STATE_BYTES);
    size_t state_len=0U;
    uint64_t state_gen=0U;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t object_id=0U;
    /* 不提前拒绝failed状态，info需返回failed标志 */
    hhsm_soft_lock(state);
    hhsm_error_t err=hhsm_soft_stateful_snapshot_locked(state,session_usr,session_id,handle,now,false,
            HHSM_OBJECT_CLASS_PRIVATE_KEY,-1,HHSM_MECH_NONE,
            record_snapshot,state_copy,&state_len,&state_gen,&slot_id,&token_id,&role,&object_id);
    hhsm_soft_unlock(state);
    if((err==HHSM_OK)&&record_snapshot->stateful_failed&&record_snapshot->stateful_failed_dirty)
    {
        (void)hhsm_soft_stateful_persist_failed(state,session_usr,session_id,handle,false);
    }
    if(err==HHSM_OK)
    {
        err=hhsm_mech_stateful_check_state(record_snapshot,object_id,state_gen,state_copy,state_len,info);
    }
    (void)slot_id; (void)token_id; (void)role;
    hsecure_zero(record_snapshot,sizeof(*record_snapshot));
    hsecure_zero(state_copy,HHSM_SOFT_MAX_STATE_BYTES);
    state->services.free(record_snapshot,state->services.mem_usr);
    state->services.free(state_copy,state->services.mem_usr);
    return err;
}

static hhsm_error_t hhsm_soft_object_use(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_operation_request_t *request)
{
    if((usr==NULL) || (request==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    {
        hhsm_mechanism_t detect_mech=request->mechanism;
        hhsm_operation_kind_t detect_kind=request->kind;
        bool has_parameters=(request->struct_size==0U)||
                ((size_t)request->struct_size>=offsetof(hhsm_object_operation_request_t,parameters)+sizeof(request->parameters));
        if(has_parameters && (request->parameters!=NULL))
        {
            if(request->parameters->mechanism!=HHSM_MECH_NONE) detect_mech=request->parameters->mechanism;
            if(request->parameters->kind!=HHSM_OPERATION_KIND_NONE) detect_kind=request->parameters->kind;
        }
        if((detect_kind==HHSM_OPERATION_KIND_SIGN)&&hhsm_mech_stateful_handles(detect_mech))
        {
            return hhsm_soft_stateful_sign_impl(usr,session_usr,session_id,handle,request);
        }
    }
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t object_id=0U;
    hhsm_object_record_t snapshot;
    memset(&snapshot,0,sizeof(snapshot));
    bool have_snapshot=false;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        role=session->role;
        err=hhsm_soft_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,handle,
                                                   &record,NULL,&object_id);
                if(err==HHSM_OK)
                {
                    err=hhsm_object_check_usage(record,request->kind,request->mechanism);
                    if(err==HHSM_OK)
                    {
                        if(!hhsm_mech_lookup_info(request->mechanism,NULL))
                        {
                            err=HHSM_ERR_NOT_SUPPORTED;
                        }
                        else
                        {
                            const hhsm_mechanism_params_t *provided=NULL;
                            bool has_parameters_field=(request->struct_size==0U) ||
                                    ((size_t)request->struct_size>=offsetof(hhsm_object_operation_request_t,parameters)+
                                     sizeof(request->parameters));
                            if(has_parameters_field)
                            {
                                provided=request->parameters;
                            }
                            if((provided!=NULL)&&
                                    (!hhsm_struct_size_ok(provided->struct_size,sizeof(hhsm_mechanism_params_t))))
                            {
                                err=HHSM_ERR_INVALID_ARGUMENT;
                            }
                            else
                            {
                                bool policy_ok=hhsm_mech_policy_allows(request->mechanism,state->config.mechanism_flags);
                                if(policy_ok&&provided!=NULL)
                                {
                                    policy_ok=hhsm_mech_hash_policy_allows(provided->hash,state->config.mechanism_flags)&&
                                              hhsm_mech_hash_policy_allows(provided->mgf_hash,state->config.mechanism_flags)&&
                                              hhsm_mech_hash_policy_allows(provided->prf_hash,state->config.mechanism_flags);
                                }
                                if(!policy_ok)
                                {
                                    err=HHSM_ERR_POLICY;
                                }
                                else
                                {
                                    snapshot=*record;
                                    have_snapshot=true;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    if(err==HHSM_OK&&have_snapshot)
    {
        err=hhsm_mech_execute_once(&snapshot,request,&state->services);
    }
    if(have_snapshot) hsecure_zero(&snapshot,sizeof(snapshot));
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_OBJECT_USE,err,
                    role,slot_id,token_id,session_id,object_id,now);
    return err;
}

static hhsm_provider_mech_op_t *hhsm_soft_mech_op_in_range(hhsm_soft_state_t *state,void *operation_usr)
{
    if((state==NULL)||(operation_usr==NULL)) return NULL;
    uintptr_t base=(uintptr_t)(void *)&state->mech_ops[0];
    uintptr_t address=(uintptr_t)operation_usr;
    if((address<base)||((address-base)>=sizeof(state->mech_ops))) return NULL;
    size_t offset=(size_t)(address-base);
    if((offset%sizeof(hhsm_provider_mech_op_t))!=0U) return NULL;
    return (hhsm_provider_mech_op_t *)operation_usr;
}

static hhsm_error_t hhsm_soft_mechanism_get_info(void *usr,hhsm_mechanism_t mechanism,hhsm_mechanism_info_t *info)
{
    if((usr==NULL)||(info==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_mech_lookup_info(mechanism,info)) return HHSM_ERR_NOT_SUPPORTED;
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_mechanism_operation_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_mechanism_params_t *params,void **out_operation_usr)
{
    if((usr==NULL)||(params==NULL)||(out_operation_usr==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *out_operation_usr=NULL;
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_mechanism_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->flags&~HHSM_PARAM_FLAG_MASK)!=0U) return HHSM_ERR_INVALID_ARGUMENT;
    if(!hhsm_mech_lookup_info(params->mechanism,NULL)) return HHSM_ERR_NOT_SUPPORTED;
    if(!hhsm_mech_params_policy_allows(params,state->config.mechanism_flags)) return HHSM_ERR_POLICY;
    if(!hhsm_mech_is_supported_kind(params->mechanism,params->kind)) return HHSM_ERR_INVALID_ARGUMENT;
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_soft_lock(state);
    hhsm_error_t err=HHSM_OK;
    hhsm_object_record_t snapshot;
    memset(&snapshot,0,sizeof(snapshot));
    bool have_snapshot=false;
    hhsm_provider_mech_op_t *slot=NULL;
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_soft_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id)||!state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else if(handle!=0U)
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,handle,&record,NULL,NULL);
                if(err==HHSM_OK)
                {
                    err=hhsm_object_check_usage(record,params->kind,params->mechanism);
                    if(err==HHSM_OK)
                    {
                        snapshot=*record;
                        have_snapshot=true;
                    }
                }
            }
            else if(hhsm_mech_requires_key(params->mechanism))
            {
                err=HHSM_ERR_INVALID_ARGUMENT;
            }
            if(err==HHSM_OK)
            {
                for(size_t i=0;i<HHSM_SOFT_MAX_MECHANISM_OPERATIONS;i++)
                {
                    if(!state->mech_ops[i].in_use)
                    {
                        slot=&state->mech_ops[i];
                        break;
                    }
                }
                if(slot==NULL)
                {
                    err=HHSM_ERR_BUSY;
                }
                else
                {
                    memset(slot,0,sizeof(*slot));
                    slot->in_use=true;
                    slot->busy=true;
                    slot->session_usr=session_usr;
                    slot->session_id=session_id;
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    if(err==HHSM_OK&&slot!=NULL)
    {
        err=hhsm_mech_context_init(&slot->context,have_snapshot?&snapshot:NULL,params,&state->services);
        if(err!=HHSM_OK)
        {
            hhsm_soft_lock(state);
            slot->in_use=false;
            slot->busy=false;
            hhsm_soft_unlock(state);
        }
        else
        {
            hhsm_soft_lock(state);
            slot->busy=false;
            hhsm_soft_unlock(state);
            *out_operation_usr=slot;
        }
    }
    if(have_snapshot) hsecure_zero(&snapshot,sizeof(snapshot));
    return err;
}

static hhsm_error_t hhsm_soft_mechanism_operation_update(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *operation_usr,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL)||(operation_usr==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_soft_lock(state);
    hhsm_provider_mech_op_t *slot=hhsm_soft_mech_op_in_range(state,operation_usr);
    hhsm_error_t err=HHSM_OK;
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(slot==NULL)
    {
        err=HHSM_ERR_INVALID_HANDLE;
    }
    else if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else if((!slot->in_use)||(slot->session_usr!=session_usr)||(slot->session_id!=session_id))
    {
        err=HHSM_ERR_INVALID_HANDLE;
    }
    else if(slot->busy)
    {
        err=HHSM_ERR_BUSY;
    }
    else
    {
        err=hhsm_soft_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            slot->busy=true;
        }
    }
    hhsm_soft_unlock(state);
    if(err!=HHSM_OK) return err;
    err=hhsm_mech_context_update(&slot->context,input,input_length,output,output_capacity,output_length);
    hhsm_soft_lock(state);
    slot->busy=false;
    hhsm_soft_unlock(state);
    return err;
}

static hhsm_error_t hhsm_soft_mechanism_operation_final(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *operation_usr,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL)||(operation_usr==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_soft_lock(state);
    hhsm_provider_mech_op_t *slot=hhsm_soft_mech_op_in_range(state,operation_usr);
    hhsm_error_t err=HHSM_OK;
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(slot==NULL)
    {
        err=HHSM_ERR_INVALID_HANDLE;
    }
    else if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else if((!slot->in_use)||(slot->session_usr!=session_usr)||(slot->session_id!=session_id))
    {
        err=HHSM_ERR_INVALID_HANDLE;
    }
    else if(slot->busy)
    {
        err=HHSM_ERR_BUSY;
    }
    else
    {
        err=hhsm_soft_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            slot->busy=true;
        }
    }
    hhsm_soft_unlock(state);
    if(err!=HHSM_OK) return err;
    err=hhsm_mech_context_final(&slot->context,output,output_capacity,output_length);
    hhsm_mech_context_cleanup(&slot->context);
    hhsm_soft_lock(state);
    slot->in_use=false;
    slot->busy=false;
    slot->session_usr=NULL;
    slot->session_id=0U;
    hhsm_soft_unlock(state);
    return err;
}

static hhsm_error_t hhsm_soft_mechanism_operation_abort(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *operation_usr)
{
    (void)session_usr; (void)session_id;
    if((usr==NULL)||(operation_usr==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    hhsm_soft_lock(state);
    hhsm_provider_mech_op_t *slot=hhsm_soft_mech_op_in_range(state,operation_usr);
    hhsm_error_t err=HHSM_OK;
    if(slot==NULL)
    {
        err=HHSM_ERR_INVALID_HANDLE;
    }
    else if(!slot->in_use)
    {
        err=HHSM_OK;
    }
    else if(slot->busy)
    {
        err=HHSM_ERR_BUSY;
    }
    else
    {
        slot->busy=true;
    }
    if(err==HHSM_OK&&slot!=NULL&&!slot->in_use)
    {
        hhsm_soft_unlock(state);
        return HHSM_OK;
    }
    hhsm_soft_unlock(state);
    if(err!=HHSM_OK) return err;
    hhsm_mech_context_cleanup(&slot->context);
    hhsm_soft_lock(state);
    slot->in_use=false;
    slot->busy=false;
    slot->session_usr=NULL;
    slot->session_id=0U;
    hhsm_soft_unlock(state);
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_object_wrap(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,uint64_t target_handle,uint8_t *output,size_t output_capacity,
        size_t *output_length)
{
    if((usr==NULL) || (output_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *output_length=0U;
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t object_id=0U;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        role=session->role;
        err=hhsm_soft_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_soft_token_t *token=&state->tokens[slot_id];
                hhsm_object_record_t *wrapping_key=NULL;
                hhsm_object_record_t *target=NULL;
                err=hhsm_soft_object_lookup_locked(token,slot_id,wrapping_key_handle,&wrapping_key,NULL,NULL);
                if(err==HHSM_OK)
                {
                    err=hhsm_soft_object_lookup_locked(token,slot_id,target_handle,&target,NULL,&object_id);
                }
                if(err==HHSM_OK)
                {
                    err=hhsm_object_wrap_record(wrapping_key,target,output,output_capacity,output_length);
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_OBJECT_WRAP,err,
                    role,slot_id,token_id,session_id,object_id,now);
    return err;
}

static hhsm_error_t hhsm_soft_object_unwrap(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,const hhsm_object_template_t *params,const uint8_t *wrapped,
        size_t wrapped_length,uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (wrapped==NULL) || (out_handle==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_tx_t tx;
    hhsm_error_t err=hhsm_soft_tx_prepare(state,&tx);
    if(err!=HHSM_OK)
    {
        return err;
    }
    bool in_range=false;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t new_object_id=0U;
    uint64_t new_handle=0U;
    hhsm_object_attributes_t attributes;
    memset(&attributes,0,sizeof(attributes));
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            role=session->role;
            err=hhsm_soft_session_require_user_locked(state,session,now,true);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    hhsm_object_record_t *wrapping_key=NULL;
                    err=hhsm_soft_object_lookup_locked(token,slot_id,wrapping_key_handle,&wrapping_key,NULL,NULL);
                    if(err==HHSM_OK)
                    {
                        hhsm_object_record_t unwrapped;
                        memset(&unwrapped,0,sizeof(unwrapped));
                        err=hhsm_object_unwrap_record(wrapping_key,wrapped,wrapped_length,&unwrapped);
                        if(err==HHSM_OK)
                        {
                            if((params!=NULL) &&
                                    ((params->object_class!=HHSM_OBJECT_CLASS_NONE) &&
                                     (params->object_class!=unwrapped.object_class)))
                            {
                                err=HHSM_ERR_INVALID_ARGUMENT;
                            }
                            if((err==HHSM_OK) && (params!=NULL))
                            {
                                if(params->label[0]!='\0')
                                {
                                    memset(unwrapped.label,0,sizeof(unwrapped.label));
                                    memcpy(unwrapped.label,params->label,sizeof(unwrapped.label));
                                }
                                if(params->id_length>0U)
                                {
                                    if(params->id_length>HHSM_OBJECT_ID_MAX)
                                    {
                                        err=HHSM_ERR_INVALID_ARGUMENT;
                                    }
                                    else
                                    {
                                        memset(unwrapped.id,0,sizeof(unwrapped.id));
                                        memcpy(unwrapped.id,params->id,params->id_length);
                                        unwrapped.id_length=params->id_length;
                                    }
                                }
                            }
                            if(err==HHSM_OK)
                            {
                                unwrapped.generation=1U;
                                err=hhsm_object_normalize_record(&unwrapped,unwrapped.material,
                                        unwrapped.material_length,false,now);
                            }
                            if(err==HHSM_OK)
                            {
                                if((unwrapped.object_class==HHSM_OBJECT_CLASS_SECRET_KEY)||
                                        (unwrapped.object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY)||
                                        (unwrapped.object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY))
                                {
                                    err=hhsm_mech_validate_key(&unwrapped);
                                }
                            }
                            if(err==HHSM_OK)
                            {
                                err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                            }
                            if(err==HHSM_OK)
                            {
                                hhsm_error_t alloc_error=HHSM_OK;
                                hhsm_object_record_t *stored=hhsm_object_record_alloc(token->objects,
                                        HHSM_SOFT_MAX_OBJECTS,slot_id,&token->next_object_id,&new_handle,&alloc_error);
                                if(stored==NULL)
                                {
                                    err=alloc_error;
                                }
                                else
                                {
                                    uint64_t stored_id=stored->object_id;
                                    uint32_t stored_handle_generation=stored->handle_generation;
                                    *stored=unwrapped;
                                    stored->in_use=true;
                                    stored->object_id=stored_id;
                                    stored->handle_generation=stored_handle_generation;
                                    stored->handle_refs=1U;
                                    stored->state_refs=0U;
                                    new_object_id=stored->object_id;
                                    err=hhsm_soft_tx_serialize(state,&tx,token,true);
                                    if(err==HHSM_OK)
                                    {
                                        hhsm_object_attributes_from_record(stored,&attributes);
                                    }
                                }
                            }
                            hsecure_zero(&unwrapped,sizeof(unwrapped));
                        }
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    err=hhsm_soft_tx_commit(state,&tx,err);
    hhsm_soft_tx_release(state,&tx);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_OBJECT_UNWRAP,err,
                    role,slot_id,token_id,session_id,new_object_id,now);
    if(err==HHSM_OK)
    {
        *out_handle=new_handle;
        *out_attributes=attributes;
    }
    return err;
}

static hhsm_error_t hhsm_soft_state_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_soft_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,object_handle,&record,NULL,NULL);
                if(err==HHSM_OK)
                {
                    if(hhsm_object_class_is_key(record->object_class))
                    {
                        err=HHSM_ERR_POLICY;
                    }
                    else
                    {
                        record->state_refs++;
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    return err;
}

static hhsm_error_t hhsm_soft_state_read(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle,uint8_t *data,size_t *length,uint64_t *generation)
{
    if((usr==NULL) || (length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_soft_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_soft_token_t *token=&state->tokens[slot_id];
                hhsm_object_record_t *record=NULL;
                err=hhsm_soft_object_lookup_locked(token,slot_id,object_handle,&record,NULL,NULL);
                if((err==HHSM_OK)&&hhsm_object_class_is_key(record->object_class))
                {
                    err=HHSM_ERR_POLICY;
                }
                if(err==HHSM_OK)
                {
                    hhsm_state_record_t *state_record=hhsm_state_record_lookup(token->states,
                            HHSM_SOFT_MAX_STATES,record->object_id);
                    size_t current_length=(state_record!=NULL)?state_record->length:0U;
                    uint64_t current_generation=(state_record!=NULL)?state_record->generation:0U;
                    if(generation!=NULL)
                    {
                        *generation=current_generation;
                    }
                    if(data==NULL)
                    {
                        *length=current_length;
                    }
                    else if(*length<current_length)
                    {
                        *length=current_length;
                        err=HHSM_ERR_BUFFER_TOO_SMALL;
                    }
                    else
                    {
                        if(current_length>0U)
                        {
                            memcpy(data,state_record->data,current_length);
                        }
                        *length=current_length;
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    return err;
}

static hhsm_error_t hhsm_soft_state_compare_and_swap_internal(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle,uint64_t expected_generation,const uint8_t *data,size_t length,
        uint64_t *new_generation,bool allow_stateful_key)
{
    if((usr==NULL) || ((data==NULL) && (length>0U)) || (length>HHSM_SOFT_MAX_STATE_BYTES))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_tx_t tx;
    hhsm_error_t err=hhsm_soft_tx_prepare(state,&tx);
    if(err!=HHSM_OK)
    {
        return err;
    }
    bool in_range=false;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t object_id=0U;
    uint64_t updated_generation=0U;
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            role=session->role;
            err=hhsm_soft_session_require_user_locked(state,session,now,true);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id) || !state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    hhsm_object_record_t *record=NULL;
                    err=hhsm_soft_object_lookup_locked(token,slot_id,object_handle,&record,NULL,&object_id);
                    if(err==HHSM_OK)
                    {
                        if((!allow_stateful_key)&&hhsm_object_class_is_key(record->object_class))
                        {
                            err=HHSM_ERR_POLICY;
                        }
                        else if(allow_stateful_key&&record->stateful_failed)
                        {
                            err=HHSM_ERR_INVALID_STATE;
                        }
                    }
                    if(err==HHSM_OK)
                    {
                        hhsm_state_record_t *state_record=hhsm_state_record_lookup(token->states,
                                HHSM_SOFT_MAX_STATES,record->object_id);
                        uint64_t current_generation=(state_record!=NULL)?state_record->generation:0U;
                        if(expected_generation!=current_generation)
                        {
                            err=HHSM_ERR_CONFLICT;
                        }
                        else if(current_generation==UINT64_MAX)
                        {
                            err=HHSM_ERR_INTERNAL;
                        }
                        else
                        {
                            err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                            if(err==HHSM_OK)
                            {
                                if(state_record==NULL)
                                {
                                    state_record=hhsm_state_record_alloc(token->states,HHSM_SOFT_MAX_STATES,
                                                                          record->object_id);
                                }
                                if(state_record==NULL)
                                {
                                    err=HHSM_ERR_NO_MEMORY;
                                }
                                else
                                {
                                    state_record->generation=current_generation+1U;
                                    state_record->length=length;
                                    memset(state_record->data,0,sizeof(state_record->data));
                                    if(length>0U)
                                    {
                                        memcpy(state_record->data,data,length);
                                    }
                                    updated_generation=state_record->generation;
                                    err=hhsm_soft_tx_serialize(state,&tx,token,true);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    err=hhsm_soft_tx_commit(state,&tx,err);
    hhsm_soft_tx_release(state,&tx);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_STATE_UPDATE,err,
                    role,slot_id,token_id,session_id,object_id,now);
    if((err==HHSM_OK) && (new_generation!=NULL))
    {
        *new_generation=updated_generation;
    }
    return err;
}

static hhsm_error_t hhsm_soft_state_compare_and_swap(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle,uint64_t expected_generation,const uint8_t *data,size_t length,
        uint64_t *new_generation)
{
    return hhsm_soft_state_compare_and_swap_internal(usr,session_usr,session_id,object_handle,
            expected_generation,data,length,new_generation,false);
}

static hhsm_error_t hhsm_soft_state_release(void *usr,uint64_t object_handle)
{
    if((usr==NULL) || (object_handle==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_slot_id_t slot_id=0U;
    size_t index=0U;
    uint32_t handle_generation=0U;
    if(hhsm_object_handle_decode(object_handle,&slot_id,&index,&handle_generation)!=HHSM_OK)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_soft_lock(state);
    if(hhsm_soft_slot_valid(state,slot_id))
    {
        hhsm_object_record_t *record=hhsm_object_record_lookup(state->tokens[slot_id].objects,
                HHSM_SOFT_MAX_OBJECTS,slot_id,object_handle);
        if((record!=NULL) && (record->state_refs>0U))
        {
            record->state_refs--;
        }
    }
    hhsm_soft_unlock(state);
    return HHSM_OK;
}


static hhsm_error_t hhsm_soft_session_backup_export(void *usr,void *session_usr,hhsm_session_id_t session_id,
        hhsm_slot_id_t slot_id,const hhsm_backup_params_t *params,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL) || (params==NULL) || (output_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *output_length=0U;
    if((!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_backup_params_t))) ||
            ((params->flags&~HHSM_BACKUP_FLAG_MASK)!=0U) ||
            (params->passphrase==NULL) || (params->passphrase_length==0U) ||
            (params->passphrase_length>HHSM_SOFT_PERSIST_PASSPHRASE_MAX))
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint32_t iterations=(params->kdf_iterations!=0U)?params->kdf_iterations:state->config.persistence_kdf_iterations;
    if((iterations==0U) || (iterations>HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX))
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_soft_now(state);
    uint8_t salt[HHSM_SOFT_PERSIST_SALT_LENGTH];
    uint8_t key[32];
    memset(salt,0,sizeof(salt));
    memset(key,0,sizeof(key));
    if(!hhsm_soft_random_bytes(salt,sizeof(salt)))
    {
        hsecure_zero(salt,sizeof(salt));
        hsecure_zero(key,sizeof(key));
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_INTERNAL;
    }
    hhsm_error_t err=hhsm_persist_derive_key(params->passphrase,params->passphrase_length,
                                            salt,sizeof(salt),iterations,key);
    if(err!=HHSM_OK)
    {
        hsecure_zero(salt,sizeof(salt));
        hsecure_zero(key,sizeof(key));
        hhsm_fail_output(output,output_capacity,output_length);
        return err;
    }
    uint8_t *plaintext=(uint8_t *)state->services.alloc(HHSM_SOFT_SNAPSHOT_MAX,state->services.mem_usr);
    if(plaintext==NULL)
    {
        hsecure_zero(salt,sizeof(salt));
        hsecure_zero(key,sizeof(key));
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(plaintext,0,HHSM_SOFT_SNAPSHOT_MAX);
    size_t plaintext_length=0U;
    uint64_t token_id=0U;
    uint64_t token_generation=0U;
    hhsm_role_t role=HHSM_ROLE_SO;
    bool in_range=false;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        role=session->role;
        err=hhsm_soft_session_require_role_locked(state,session,HHSM_ROLE_SO,now);
        if(err==HHSM_OK)
        {
            if(session->slot_id!=slot_id)
            {
                err=HHSM_ERR_ACCESS_DENIED;
            }
            else if(!hhsm_soft_slot_valid(state,slot_id))
            {
                err=HHSM_ERR_SLOT_NOT_FOUND;
            }
            else if(!state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                token_id=state->tokens[slot_id].token_id;
                token_generation=state->slot_token_generation[slot_id];
                err=hhsm_soft_serialize_token(&state->tokens[slot_id],true,plaintext,
                                              HHSM_SOFT_SNAPSHOT_MAX,&plaintext_length);
            }
        }
    }
    hhsm_soft_unlock(state);
    if(err==HHSM_OK)
    {
        size_t total_length=hhsm_persist_blob_size(plaintext_length);
        if((output==NULL) || (output_capacity<total_length))
        {
            *output_length=total_length;
            err=HHSM_ERR_BUFFER_TOO_SMALL;
        }
        else
        {
            err=hhsm_persist_seal(hhsm_soft_backup_magic,params->flags,slot_id,token_id,0U,
                                  token_generation,iterations,salt,key,plaintext,plaintext_length,
                                  output,output_capacity,output_length);
        }
    }
    hsecure_zero(plaintext,HHSM_SOFT_SNAPSHOT_MAX);
    state->services.free(plaintext,state->services.mem_usr);
    hsecure_zero(salt,sizeof(salt));
    hsecure_zero(key,sizeof(key));
    if((err!=HHSM_OK) && (err!=HHSM_ERR_BUFFER_TOO_SMALL))
    {
        hhsm_fail_output(output,output_capacity,output_length);
    }
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_BACKUP_EXPORT,err,
                    role,slot_id,token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_soft_session_backup_restore(void *usr,void *session_usr,hhsm_session_id_t session_id,
        hhsm_slot_id_t slot_id,const hhsm_backup_params_t *params,
        const uint8_t *input,size_t input_length)
{
    if((usr==NULL) || (params==NULL) || (input==NULL) || (input_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if((!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_backup_params_t))) ||
            ((params->flags&~HHSM_BACKUP_FLAG_MASK)!=0U) ||
            (params->passphrase==NULL) || (params->passphrase_length==0U) ||
            (params->passphrase_length>HHSM_SOFT_PERSIST_PASSPHRASE_MAX))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->kdf_iterations!=0U) &&
            (params->kdf_iterations>HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_soft_now(state);
    hhsm_role_t role=HHSM_ROLE_SO;
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        role=session->role;
        err=hhsm_soft_session_require_role_locked(state,session,HHSM_ROLE_SO,now);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id))
            {
                err=HHSM_ERR_SLOT_NOT_FOUND;
            }
            else if(state->tokens[slot_id].initialized)
            {
                if((params->flags&HHSM_BACKUP_FLAG_OVERWRITE)==0U)
                {
                    err=HHSM_ERR_ALREADY_EXISTS;
                }
                else if(session->slot_id!=slot_id)
                {
                    err=HHSM_ERR_ACCESS_DENIED;
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    if(err!=HHSM_OK)
    {
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_BACKUP_RESTORE,
                        err,role,slot_id,0U,session_id,0U,now);
        return err;
    }
    hhsm_persist_header_t header;
    const uint8_t *salt=NULL;
    const uint8_t *nonce=NULL;
    const uint8_t *ciphertext=NULL;
    const uint8_t *tag=NULL;
    err=hhsm_persist_parse(hhsm_soft_backup_magic,HHSM_PERSIST_FORMAT_VERSION,
                           input,input_length,&header,&salt,&nonce,&ciphertext,&tag);
    if(err!=HHSM_OK)
    {
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_BACKUP_RESTORE,
                        err,role,slot_id,0U,session_id,0U,now);
        return err;
    }
    if((header.flags&~HHSM_BACKUP_FLAG_MASK)!=0U)
    {
        err=HHSM_ERR_INTEGRITY;
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_BACKUP_RESTORE,
                        err,role,slot_id,0U,session_id,0U,now);
        return err;
    }
    if(((params->flags&HHSM_BACKUP_FLAG_ALLOW_MIGRATION)==0U) && (header.slot_id!=(uint64_t)slot_id))
    {
        err=HHSM_ERR_INTEGRITY;
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_BACKUP_RESTORE,
                        err,role,slot_id,0U,session_id,0U,now);
        return err;
    }
    if((header.token_id==0U) || (header.token_generation==0U))
    {
        err=HHSM_ERR_INTEGRITY;
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_BACKUP_RESTORE,
                        err,role,slot_id,0U,session_id,0U,now);
        return err;
    }
    uint8_t key[32];
    memset(key,0,sizeof(key));
    err=hhsm_persist_derive_key(params->passphrase,params->passphrase_length,
                                salt,header.salt_length,header.kdf_iterations,key);
    if(err!=HHSM_OK)
    {
        hsecure_zero(key,sizeof(key));
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_BACKUP_RESTORE,
                        err,role,slot_id,header.token_id,session_id,0U,now);
        return err;
    }
    uint8_t *plaintext=(uint8_t *)state->services.alloc(header.plaintext_length,state->services.mem_usr);
    if(plaintext==NULL)
    {
        hsecure_zero(key,sizeof(key));
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_BACKUP_RESTORE,
                        HHSM_ERR_NO_MEMORY,role,slot_id,header.token_id,session_id,0U,now);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(plaintext,0,header.plaintext_length);
    err=hhsm_persist_open(input,input_length,&header,salt,nonce,ciphertext,tag,key,
                          plaintext,header.plaintext_length);
    hsecure_zero(key,sizeof(key));
    if(err!=HHSM_OK)
    {
        hsecure_zero(plaintext,header.plaintext_length);
        state->services.free(plaintext,state->services.mem_usr);
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_BACKUP_RESTORE,
                        err,role,slot_id,0U,session_id,0U,now);
        return err;
    }
    hhsm_soft_token_t *restored=(hhsm_soft_token_t *)state->services.alloc(sizeof(hhsm_soft_token_t),
                                                                           state->services.mem_usr);
    if(restored==NULL)
    {
        hsecure_zero(plaintext,header.plaintext_length);
        state->services.free(plaintext,state->services.mem_usr);
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_BACKUP_RESTORE,
                        HHSM_ERR_NO_MEMORY,role,slot_id,header.token_id,session_id,0U,now);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(restored,0,sizeof(*restored));
    err=hhsm_soft_deserialize_token(restored,state->config.extension_usr,plaintext,header.plaintext_length);
    hsecure_zero(plaintext,header.plaintext_length);
    state->services.free(plaintext,state->services.mem_usr);
    if((err==HHSM_OK) && ((!restored->initialized) || (restored->token_id!=header.token_id)))
    {
        err=HHSM_ERR_INTEGRITY;
    }
    hhsm_soft_tx_t tx;
    if(err==HHSM_OK)
    {
        err=hhsm_soft_tx_prepare(state,&tx);
    }
    else
    {
        memset(&tx,0,sizeof(tx));
    }
    if(err!=HHSM_OK)
    {
        hsecure_zero(restored,sizeof(*restored));
        state->services.free(restored,state->services.mem_usr);
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_BACKUP_RESTORE,
                        err,role,slot_id,header.token_id,session_id,0U,now);
        return err;
    }
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *current=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(current==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            role=current->role;
            err=hhsm_soft_session_require_role_locked(state,current,HHSM_ROLE_SO,now);
            if((err==HHSM_OK) && (!hhsm_soft_slot_valid(state,slot_id)))
            {
                err=HHSM_ERR_SLOT_NOT_FOUND;
            }
            else if((err==HHSM_OK) && state->tokens[slot_id].initialized)
            {
                if((params->flags&HHSM_BACKUP_FLAG_OVERWRITE)==0U)
                {
                    err=HHSM_ERR_ALREADY_EXISTS;
                }
                else if(current->slot_id!=slot_id)
                {
                    err=HHSM_ERR_ACCESS_DENIED;
                }
            }
            if(err==HHSM_OK)
            {
                if(header.token_generation<state->slot_min_generation[slot_id])
                {
                    err=HHSM_ERR_ROLLBACK;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,false);
                    if(err==HHSM_OK)
                    {
                        if(state->tokens[slot_id].initialized)
                        {
                            for(size_t oi=0U;oi<HHSM_SOFT_MAX_OBJECTS;oi++)
                            {
                                if(!token->objects[oi].in_use||!token->objects[oi].stateful_failed)
                                {
                                    continue;
                                }
                                hhsm_object_record_t *restored_record=hhsm_object_record_find_id(
                                        restored->objects,HHSM_SOFT_MAX_OBJECTS,token->objects[oi].object_id);
                                if(restored_record!=NULL)
                                {
                                    restored_record->stateful_failed=true;
                                }
                            }
                            hhsm_soft_close_sessions_for_slot_locked(state,slot_id);
                        }
                        *token=*restored;
                        tx.new_token_generation=header.token_generation;
                        err=hhsm_soft_tx_serialize(state,&tx,token,true);
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    err=hhsm_soft_tx_commit(state,&tx,err);
    hhsm_soft_tx_release(state,&tx);
    hsecure_zero(restored,sizeof(*restored));
    state->services.free(restored,state->services.mem_usr);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_BACKUP_RESTORE,err,
                    role,slot_id,header.token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_soft_backup_export(void *usr,hhsm_slot_id_t slot_id,
        const hhsm_backup_params_t *params,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    (void)usr;
    (void)slot_id;
    (void)params;
    hhsm_fail_output(output,output_capacity,output_length);
    return HHSM_ERR_ACCESS_DENIED;
}

static hhsm_error_t hhsm_soft_backup_restore(void *usr,hhsm_slot_id_t slot_id,
        const hhsm_backup_params_t *params,const uint8_t *input,size_t input_length)
{
    (void)usr;
    (void)slot_id;
    (void)params;
    (void)input;
    (void)input_length;
    return HHSM_ERR_ACCESS_DENIED;
}

static hhsm_error_t hhsm_soft_has_mechanism(void *usr,hhsm_mechanism_t mechanism,bool *supported)
{
    if((usr==NULL) || (supported==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *supported=hhsm_mech_policy_allows(mechanism,state->config.mechanism_flags);
    return HHSM_OK;
}


static hhsm_provider_hpke_op_t *hhsm_soft_hpke_in_range(hhsm_soft_state_t *state,void *context)
{
    if((state==NULL)||(context==NULL)) return NULL;
    uintptr_t base=(uintptr_t)(void *)&state->hpke_ops[0];
    uintptr_t address=(uintptr_t)context;
    if((address<base)||((address-base)>=sizeof(state->hpke_ops))) return NULL;
    size_t offset=(size_t)(address-base);
    if((offset%sizeof(hhsm_provider_hpke_op_t))!=0U) return NULL;
    return (hhsm_provider_hpke_op_t *)context;
}

static hhsm_provider_hpke_op_t *hhsm_soft_hpke_slot_alloc_locked(hhsm_soft_state_t *state,
        void *session_usr,hhsm_session_id_t session_id,bool sender)
{
    for(size_t i=0;i<HHSM_SOFT_MAX_HPKE_CONTEXTS;i++)
    {
        if(!state->hpke_ops[i].in_use)
        {
            hhsm_provider_hpke_op_t *slot=&state->hpke_ops[i];
            memset(slot,0,sizeof(*slot));
            slot->in_use=true;
            slot->busy=true;
            slot->sender=sender;
            slot->session_usr=session_usr;
            slot->session_id=session_id;
            return slot;
        }
    }
    return NULL;
}

static hhsm_error_t hhsm_soft_hpke_sender_setup(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t recipient_handle,uint64_t sender_handle,const hhsm_hpke_params_t *params,
        uint8_t *enc,size_t enc_capacity,size_t *enc_length,void **out_context)
{
    if((usr==NULL)||(params==NULL)||(enc_length==NULL)||(out_context==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_context=NULL;
    *enc_length=0U;
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_object_record_t *recipient_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    hhsm_object_record_t *sender_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    if((recipient_snapshot==NULL)||(sender_snapshot==NULL))
    {
        if(recipient_snapshot!=NULL) { hsecure_zero(recipient_snapshot,sizeof(*recipient_snapshot)); state->services.free(recipient_snapshot,state->services.mem_usr); }
        if(sender_snapshot!=NULL) { hsecure_zero(sender_snapshot,sizeof(*sender_snapshot)); state->services.free(sender_snapshot,state->services.mem_usr); }
        return HHSM_ERR_NO_MEMORY;
    }
    memset(recipient_snapshot,0,sizeof(*recipient_snapshot));
    memset(sender_snapshot,0,sizeof(*sender_snapshot));
    bool have_sender=false;
    hhsm_provider_hpke_op_t *slot=NULL;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_soft_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id)||!state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else if(!hhsm_mech_policy_allows(HHSM_MECH_HPKE,state->config.mechanism_flags))
            {
                err=HHSM_ERR_POLICY;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,recipient_handle,&record,NULL,NULL);
                if(err==HHSM_OK)
                {
                    err=hhsm_object_check_usage(record,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_HPKE);
                    if(err==HHSM_OK)
                    {
                        *recipient_snapshot=*record;
                    }
                }
                if((err==HHSM_OK)&&(sender_handle!=0U))
                {
                    err=hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,sender_handle,&record,NULL,NULL);
                    if(err==HHSM_OK)
                    {
                        err=hhsm_object_check_usage(record,HHSM_OPERATION_KIND_DERIVE,HHSM_MECH_HPKE);
                        if(err==HHSM_OK)
                        {
                            *sender_snapshot=*record;
                            have_sender=true;
                        }
                    }
                }
                if(err==HHSM_OK)
                {
                    slot=hhsm_soft_hpke_slot_alloc_locked(state,session_usr,session_id,true);
                    if(slot==NULL) err=HHSM_ERR_BUSY;
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    if(err==HHSM_OK)
    {
        err=hhsm_mech_hpke_sender_setup(&slot->context,recipient_snapshot,have_sender?sender_snapshot:NULL,
                params,enc,enc_capacity,enc_length);
        if(err!=HHSM_OK)
        {
            hhpke_cleanup_ex(&slot->context);
            hhsm_soft_lock(state);
            hsecure_zero(slot,sizeof(*slot));
            hhsm_soft_unlock(state);
        }
        else
        {
            hhsm_soft_lock(state);
            slot->busy=false;
            hhsm_soft_unlock(state);
            *out_context=slot;
        }
    }
    hsecure_zero(recipient_snapshot,sizeof(*recipient_snapshot));
    hsecure_zero(sender_snapshot,sizeof(*sender_snapshot));
    state->services.free(recipient_snapshot,state->services.mem_usr);
    state->services.free(sender_snapshot,state->services.mem_usr);
    return err;
}

static hhsm_error_t hhsm_soft_hpke_receiver_setup(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t recipient_handle,uint64_t sender_handle,const hhsm_hpke_params_t *params,
        const uint8_t *enc,size_t enc_length,void **out_context)
{
    if((usr==NULL)||(params==NULL)||(out_context==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *out_context=NULL;
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_object_record_t *recipient_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    hhsm_object_record_t *sender_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    if((recipient_snapshot==NULL)||(sender_snapshot==NULL))
    {
        if(recipient_snapshot!=NULL) { hsecure_zero(recipient_snapshot,sizeof(*recipient_snapshot)); state->services.free(recipient_snapshot,state->services.mem_usr); }
        if(sender_snapshot!=NULL) { hsecure_zero(sender_snapshot,sizeof(*sender_snapshot)); state->services.free(sender_snapshot,state->services.mem_usr); }
        return HHSM_ERR_NO_MEMORY;
    }
    memset(recipient_snapshot,0,sizeof(*recipient_snapshot));
    memset(sender_snapshot,0,sizeof(*sender_snapshot));
    bool have_sender=false;
    hhsm_provider_hpke_op_t *slot=NULL;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        hhsm_slot_id_t slot_id=session->slot_id;
        err=hhsm_soft_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id)||!state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else if(!hhsm_mech_policy_allows(HHSM_MECH_HPKE,state->config.mechanism_flags))
            {
                err=HHSM_ERR_POLICY;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,recipient_handle,&record,NULL,NULL);
                if(err==HHSM_OK)
                {
                    err=hhsm_object_check_usage(record,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_HPKE);
                    if(err==HHSM_OK)
                    {
                        *recipient_snapshot=*record;
                    }
                }
                if((err==HHSM_OK)&&(sender_handle!=0U))
                {
                    err=hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,sender_handle,&record,NULL,NULL);
                    if(err==HHSM_OK)
                    {
                        err=hhsm_object_check_usage(record,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_HPKE);
                        if(err==HHSM_OK)
                        {
                            *sender_snapshot=*record;
                            have_sender=true;
                        }
                    }
                }
                if(err==HHSM_OK)
                {
                    slot=hhsm_soft_hpke_slot_alloc_locked(state,session_usr,session_id,false);
                    if(slot==NULL) err=HHSM_ERR_BUSY;
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    if(err==HHSM_OK)
    {
        err=hhsm_mech_hpke_receiver_setup(&slot->context,recipient_snapshot,
                have_sender?sender_snapshot:NULL,params,enc,enc_length);
        if(err!=HHSM_OK)
        {
            hhpke_cleanup_ex(&slot->context);
            hhsm_soft_lock(state);
            hsecure_zero(slot,sizeof(*slot));
            hhsm_soft_unlock(state);
        }
        else
        {
            hhsm_soft_lock(state);
            slot->busy=false;
            hhsm_soft_unlock(state);
            *out_context=slot;
        }
    }
    hsecure_zero(recipient_snapshot,sizeof(*recipient_snapshot));
    hsecure_zero(sender_snapshot,sizeof(*sender_snapshot));
    state->services.free(recipient_snapshot,state->services.mem_usr);
    state->services.free(sender_snapshot,state->services.mem_usr);
    return err;
}

static hhsm_error_t hhsm_soft_hpke_lookup_locked(hhsm_soft_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,void *context,uint64_t now,hhsm_provider_hpke_op_t **out_slot)
{
    if((state==NULL)||(context==NULL)||(out_slot==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *out_slot=NULL;
    bool in_range=false;
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL) return in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    hhsm_error_t err=hhsm_soft_session_require_user_locked(state,session,now,true);
    if(err!=HHSM_OK) return err;
    hhsm_provider_hpke_op_t *slot=hhsm_soft_hpke_in_range(state,context);
    if(slot==NULL) return HHSM_ERR_INVALID_HANDLE;
    if((!slot->in_use)||(slot->session_usr!=session_usr)||(slot->session_id!=session_id))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(slot->busy) return HHSM_ERR_BUSY;
    slot->busy=true;
    *out_slot=slot;
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_hpke_seal(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *context,const uint8_t *aad,size_t aad_length,
        const uint8_t *plaintext,size_t plaintext_length,
        uint8_t *ciphertext,size_t ciphertext_capacity,size_t *ciphertext_length)
{
    if((usr==NULL)||(context==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_lock(state);
    hhsm_provider_hpke_op_t *slot=NULL;
    hhsm_error_t err=hhsm_soft_hpke_lookup_locked(state,session_usr,session_id,context,now,&slot);
    if((err==HHSM_OK)&&(!slot->sender)) err=HHSM_ERR_INVALID_STATE;
    hhsm_soft_unlock(state);
    if(err!=HHSM_OK) return err;
    err=hhsm_mech_hpke_seal(&slot->context,aad,aad_length,plaintext,plaintext_length,
            ciphertext,ciphertext_capacity,ciphertext_length);
    hhsm_soft_lock(state);
    slot->busy=false;
    hhsm_soft_unlock(state);
    return err;
}

static hhsm_error_t hhsm_soft_hpke_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *context,const uint8_t *aad,size_t aad_length,
        const uint8_t *ciphertext,size_t ciphertext_length,
        uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length)
{
    if((usr==NULL)||(context==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_lock(state);
    hhsm_provider_hpke_op_t *slot=NULL;
    hhsm_error_t err=hhsm_soft_hpke_lookup_locked(state,session_usr,session_id,context,now,&slot);
    if((err==HHSM_OK)&&(slot->sender)) err=HHSM_ERR_INVALID_STATE;
    hhsm_soft_unlock(state);
    if(err!=HHSM_OK) return err;
    err=hhsm_mech_hpke_open(&slot->context,aad,aad_length,ciphertext,ciphertext_length,
            plaintext,plaintext_capacity,plaintext_length);
    hhsm_soft_lock(state);
    slot->busy=false;
    hhsm_soft_unlock(state);
    return err;
}

static hhsm_error_t hhsm_soft_hpke_export(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *context,const uint8_t *exporter_context,size_t exporter_context_length,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL)||(context==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_lock(state);
    hhsm_provider_hpke_op_t *slot=NULL;
    hhsm_error_t err=hhsm_soft_hpke_lookup_locked(state,session_usr,session_id,context,now,&slot);
    hhsm_soft_unlock(state);
    if(err!=HHSM_OK) return err;
    err=hhsm_mech_hpke_export(&slot->context,exporter_context,exporter_context_length,
            output,output_capacity,output_length);
    hhsm_soft_lock(state);
    slot->busy=false;
    hhsm_soft_unlock(state);
    return err;
}

static hhsm_error_t hhsm_soft_hpke_release(void *usr,void *context)
{
    if(usr==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    hhsm_soft_lock(state);
    hhsm_provider_hpke_op_t *slot=hhsm_soft_hpke_in_range(state,context);
    hhsm_error_t err=HHSM_OK;
    if(slot==NULL)
    {
        err=HHSM_ERR_INVALID_HANDLE;
    }
    else if(!slot->in_use)
    {
        hhsm_soft_unlock(state);
        return HHSM_OK;
    }
    else if(slot->busy)
    {
        err=HHSM_ERR_BUSY;
    }
    else
    {
        slot->busy=true;
    }
    hhsm_soft_unlock(state);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhpke_cleanup_ex(&slot->context);
    hhsm_soft_lock(state);
    hsecure_zero(slot,sizeof(*slot));
    hhsm_soft_unlock(state);
    return HHSM_OK;
}

static hhsm_error_t hhsm_soft_object_wrap_ex(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,uint64_t target_handle,
        const hhsm_mechanism_params_t *mechanism_params,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL)||(output_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=0U;
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_soft_now(state);
    bool in_range=false;
    hhsm_error_t err=HHSM_OK;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t object_id=0U;
    hhsm_object_record_t *wrapping_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    hhsm_object_record_t *target_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    if((wrapping_snapshot==NULL)||(target_snapshot==NULL))
    {
        if(wrapping_snapshot!=NULL) { hsecure_zero(wrapping_snapshot,sizeof(*wrapping_snapshot)); state->services.free(wrapping_snapshot,state->services.mem_usr); }
        if(target_snapshot!=NULL) { hsecure_zero(target_snapshot,sizeof(*target_snapshot)); state->services.free(target_snapshot,state->services.mem_usr); }
        return HHSM_ERR_NO_MEMORY;
    }
    memset(wrapping_snapshot,0,sizeof(*wrapping_snapshot));
    memset(target_snapshot,0,sizeof(*target_snapshot));
    bool have_snapshots=false;
    hhsm_soft_lock(state);
    hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
    if(session==NULL)
    {
        err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        slot_id=session->slot_id;
        token_id=session->token_id;
        role=session->role;
        err=hhsm_soft_session_require_user_locked(state,session,now,true);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot_id)||!state->tokens[slot_id].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_object_record_t *record=NULL;
                err=hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,
                        wrapping_key_handle,&record,NULL,NULL);
                if(err==HHSM_OK)
                {
                    *wrapping_snapshot=*record;
                    err=hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,
                            target_handle,&record,NULL,&object_id);
                }
                if(err==HHSM_OK)
                {
                    *target_snapshot=*record;
                    have_snapshots=true;
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    if(err==HHSM_OK&&have_snapshots)
    {
        err=hhsm_object_wrap_record_ex(wrapping_snapshot,target_snapshot,mechanism_params,
                output,output_capacity,output_length,&state->services,state->config.mechanism_flags);
    }
    hsecure_zero(wrapping_snapshot,sizeof(*wrapping_snapshot));
    hsecure_zero(target_snapshot,sizeof(*target_snapshot));
    state->services.free(wrapping_snapshot,state->services.mem_usr);
    state->services.free(target_snapshot,state->services.mem_usr);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_OBJECT_WRAP,err,
            role,slot_id,token_id,session_id,object_id,now);
    return err;
}

static hhsm_error_t hhsm_soft_object_unwrap_ex(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,const hhsm_mechanism_params_t *mechanism_params,
        const hhsm_object_template_t *params,const uint8_t *wrapped,size_t wrapped_length,
        uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL)||(wrapped==NULL)||(out_handle==NULL)||(out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_tx_t tx;
    hhsm_error_t err=hhsm_soft_tx_prepare(state,&tx);
    if(err!=HHSM_OK) return err;
    bool in_range=false;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t new_object_id=0U;
    uint64_t new_handle=0U;
    hhsm_object_attributes_t attributes;
    memset(&attributes,0,sizeof(attributes));
    hhsm_object_record_t *wrapping_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    hhsm_object_record_t *unwrapped=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    if((wrapping_snapshot==NULL)||(unwrapped==NULL))
    {
        if(wrapping_snapshot!=NULL) { hsecure_zero(wrapping_snapshot,sizeof(*wrapping_snapshot)); state->services.free(wrapping_snapshot,state->services.mem_usr); }
        if(unwrapped!=NULL) { hsecure_zero(unwrapped,sizeof(*unwrapped)); state->services.free(unwrapped,state->services.mem_usr); }
        hhsm_soft_tx_release(state,&tx);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(wrapping_snapshot,0,sizeof(*wrapping_snapshot));
    memset(unwrapped,0,sizeof(*unwrapped));
    bool have_key=false;
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            role=session->role;
            err=hhsm_soft_session_require_user_locked(state,session,now,true);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id)||!state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_object_record_t *record=NULL;
                    err=hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,
                            wrapping_key_handle,&record,NULL,NULL);
                    if(err==HHSM_OK)
                    {
                        *wrapping_snapshot=*record;
                        have_key=true;
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    if(err==HHSM_OK&&have_key)
    {
        err=hhsm_object_unwrap_record_ex(wrapping_snapshot,wrapped,wrapped_length,mechanism_params,
                unwrapped,&state->services,state->config.mechanism_flags);
        if(err==HHSM_OK)
        {
            err=hhsm_object_prepare_unwrapped_record(unwrapped,params,now);
        }
    }
    if(err==HHSM_OK)
    {
        hhsm_soft_lock(state);
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            err=hhsm_soft_session_require_user_locked(state,session,now,true);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id)||!state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                    if(err==HHSM_OK)
                    {
                        hhsm_error_t alloc_error=HHSM_OK;
                        hhsm_object_record_t *stored=hhsm_object_record_alloc(token->objects,
                                HHSM_SOFT_MAX_OBJECTS,slot_id,&token->next_object_id,&new_handle,&alloc_error);
                        if(stored==NULL) err=alloc_error;
                        else
                        {
                            uint64_t stored_id=stored->object_id;
                            uint32_t stored_handle_generation=stored->handle_generation;
                            *stored=*unwrapped;
                            stored->in_use=true;
                            stored->object_id=stored_id;
                            stored->handle_generation=stored_handle_generation;
                            stored->handle_refs=1U;
                            stored->state_refs=0U;
                            new_object_id=stored->object_id;
                            err=hhsm_soft_tx_serialize(state,&tx,token,true);
                            if(err==HHSM_OK)
                            {
                                hhsm_object_attributes_from_record(stored,&attributes);
                            }
                        }
                    }
                }
            }
        }
        hhsm_soft_unlock(state);
    }
    err=hhsm_soft_tx_commit(state,&tx,err);
    hhsm_soft_tx_release(state,&tx);
    if(err==HHSM_OK)
    {
        *out_handle=new_handle;
        *out_attributes=attributes;
    }
    hsecure_zero(wrapping_snapshot,sizeof(*wrapping_snapshot));
    hsecure_zero(unwrapped,sizeof(*unwrapped));
    state->services.free(wrapping_snapshot,state->services.mem_usr);
    state->services.free(unwrapped,state->services.mem_usr);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_OBJECT_UNWRAP,err,
            role,slot_id,token_id,session_id,new_object_id,now);
    return err;
}

static hhsm_error_t hhsm_soft_object_derive(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t base_handle,const hhsm_object_operation_request_t *request,
        const hhsm_object_template_t *derived_template,
        uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL)||(request==NULL)||(derived_template==NULL)||(out_handle==NULL)||(out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    uint64_t now=hhsm_soft_now(state);
    hhsm_soft_tx_t tx;
    hhsm_error_t err=hhsm_soft_tx_prepare(state,&tx);
    if(err!=HHSM_OK) return err;
    bool in_range=false;
    hhsm_slot_id_t slot_id=0U;
    hhsm_token_id_t token_id=0U;
    hhsm_role_t role=HHSM_ROLE_PUBLIC;
    hhsm_object_id_t new_object_id=0U;
    uint64_t new_handle=0U;
    hhsm_object_attributes_t attributes;
    memset(&attributes,0,sizeof(attributes));
    hhsm_object_record_t *base_snapshot=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    hhsm_object_record_t *derived=(hhsm_object_record_t *)state->services.alloc(
            sizeof(hhsm_object_record_t),state->services.mem_usr);
    if((base_snapshot==NULL)||(derived==NULL))
    {
        if(base_snapshot!=NULL) { hsecure_zero(base_snapshot,sizeof(*base_snapshot)); state->services.free(base_snapshot,state->services.mem_usr); }
        if(derived!=NULL) { hsecure_zero(derived,sizeof(*derived)); state->services.free(derived,state->services.mem_usr); }
        hhsm_soft_tx_release(state,&tx);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(base_snapshot,0,sizeof(*base_snapshot));
    memset(derived,0,sizeof(*derived));
    bool have_base=false;
    hhsm_soft_lock(state);
    err=hhsm_soft_tx_enter(state,&tx);
    if(err==HHSM_OK)
    {
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            role=session->role;
            err=hhsm_soft_session_require_user_locked(state,session,now,true);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id)||!state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_object_record_t *record=NULL;
                    err=hhsm_soft_object_lookup_locked(&state->tokens[slot_id],slot_id,
                            base_handle,&record,NULL,NULL);
                    if(err==HHSM_OK)
                    {
                        const hhsm_mechanism_params_t *provided=NULL;
                        bool has_parameters=(request->struct_size==0U)||
                                ((size_t)request->struct_size>=offsetof(hhsm_object_operation_request_t,parameters)+
                                 sizeof(request->parameters));
                        if(has_parameters) provided=request->parameters;
                        hhsm_mechanism_t mechanism=request->mechanism;
                        if((mechanism==HHSM_MECH_NONE)&&(provided!=NULL)) mechanism=provided->mechanism;
                        bool policy_ok=hhsm_mech_lookup_info(mechanism,NULL)&&
                                hhsm_mech_policy_allows(mechanism,state->config.mechanism_flags);
                        if(policy_ok&&(provided!=NULL))
                        {
                            if(!hhsm_struct_size_ok(provided->struct_size,sizeof(hhsm_mechanism_params_t)))
                            {
                                err=HHSM_ERR_INVALID_ARGUMENT;
                                policy_ok=false;
                            }
                            else
                            {
                                policy_ok=hhsm_mech_hash_policy_allows(provided->hash,state->config.mechanism_flags)&&
                                          hhsm_mech_hash_policy_allows(provided->mgf_hash,state->config.mechanism_flags)&&
                                          hhsm_mech_hash_policy_allows(provided->prf_hash,state->config.mechanism_flags);
                            }
                        }
                        if(err==HHSM_OK&&!policy_ok) err=HHSM_ERR_POLICY;
                        if(err==HHSM_OK)
                        {
                            *base_snapshot=*record;
                            have_base=true;
                        }
                    }
                }
            }
        }
    }
    hhsm_soft_unlock(state);
    if(err==HHSM_OK&&have_base)
    {
        err=hhsm_mech_derive_to_record(base_snapshot,request,derived_template,derived,now,&state->services);
    }
    if(err==HHSM_OK)
    {
        hhsm_soft_lock(state);
        hhsm_soft_session_t *session=hhsm_soft_session_lookup_locked(state,session_usr,session_id,&in_range);
        if(session==NULL)
        {
            err=in_range?HHSM_ERR_SESSION_CLOSED:HHSM_ERR_INVALID_HANDLE;
        }
        else
        {
            slot_id=session->slot_id;
            token_id=session->token_id;
            err=hhsm_soft_session_require_user_locked(state,session,now,true);
            if(err==HHSM_OK)
            {
                if(!hhsm_soft_slot_valid(state,slot_id)||!state->tokens[slot_id].initialized)
                {
                    err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
                }
                else
                {
                    hhsm_soft_token_t *token=&state->tokens[slot_id];
                    err=hhsm_soft_tx_checkpoint(state,&tx,slot_id,token,true);
                    if(err==HHSM_OK)
                    {
                        hhsm_error_t alloc_error=HHSM_OK;
                        hhsm_object_record_t *stored=hhsm_object_record_alloc(token->objects,
                                HHSM_SOFT_MAX_OBJECTS,slot_id,&token->next_object_id,&new_handle,&alloc_error);
                        if(stored==NULL) err=alloc_error;
                        else
                        {
                            uint64_t stored_id=stored->object_id;
                            uint32_t stored_handle_generation=stored->handle_generation;
                            *stored=*derived;
                            stored->in_use=true;
                            stored->object_id=stored_id;
                            stored->handle_generation=stored_handle_generation;
                            stored->handle_refs=1U;
                            stored->state_refs=0U;
                            new_object_id=stored->object_id;
                            err=hhsm_soft_tx_serialize(state,&tx,token,true);
                            if(err==HHSM_OK)
                            {
                                hhsm_object_attributes_from_record(stored,&attributes);
                            }
                        }
                    }
                }
            }
        }
        hhsm_soft_unlock(state);
    }
    err=hhsm_soft_tx_commit(state,&tx,err);
    hhsm_soft_tx_release(state,&tx);
    if(err==HHSM_OK)
    {
        *out_handle=new_handle;
        *out_attributes=attributes;
    }
    hsecure_zero(base_snapshot,sizeof(*base_snapshot));
    hsecure_zero(derived,sizeof(*derived));
    state->services.free(base_snapshot,state->services.mem_usr);
    state->services.free(derived,state->services.mem_usr);
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,HHSM_AUDIT_EVENT_OBJECT_CREATE,err,
            role,slot_id,token_id,session_id,new_object_id,now);
    return err;
}

static void hhsm_soft_flush_stateful_failed(hhsm_soft_state_t *state)
{
    if((state==NULL)||(state->magic!=HHSM_SOFT_MAGIC))
    {
        return;
    }
    for(hhsm_slot_id_t slot=0U;slot<(hhsm_slot_id_t)state->config.slot_count;slot++)
    {
        bool dirty=false;
        hhsm_soft_lock(state);
        if(hhsm_soft_slot_valid(state,slot)&&state->tokens[slot].initialized)
        {
            for(size_t i=0U;i<HHSM_SOFT_MAX_OBJECTS;i++)
            {
                const hhsm_object_record_t *record=&state->tokens[slot].objects[i];
                if(record->in_use&&record->stateful_failed&&record->stateful_failed_dirty)
                {
                    dirty=true;
                    break;
                }
            }
        }
        hhsm_soft_unlock(state);
        if(!dirty)
        {
            continue;
        }
        hhsm_soft_tx_t tx;
        if(hhsm_soft_tx_prepare(state,&tx)!=HHSM_OK)
        {
            continue;
        }
        hhsm_error_t err=HHSM_OK;
        hhsm_soft_lock(state);
        err=hhsm_soft_tx_enter(state,&tx);
        if(err==HHSM_OK)
        {
            if(!hhsm_soft_slot_valid(state,slot)||!state->tokens[slot].initialized)
            {
                err=HHSM_ERR_TOKEN_NOT_INITIALIZED;
            }
            else
            {
                hhsm_soft_token_t *token=&state->tokens[slot];
                err=hhsm_soft_tx_checkpoint(state,&tx,slot,token,true);
                if(err==HHSM_OK)
                {
                    err=hhsm_soft_tx_serialize(state,&tx,token,true);
                }
            }
        }
        if(err!=HHSM_OK&&tx.busy)
        {
            state->persist_busy=false;
            tx.busy=false;
        }
        hhsm_soft_unlock(state);
        if(err==HHSM_OK)
        {
            err=hhsm_soft_tx_commit(state,&tx,HHSM_OK);
            if(err==HHSM_OK)
            {
                hhsm_soft_lock(state);
                if(hhsm_soft_slot_valid(state,slot)&&state->tokens[slot].initialized)
                {
                    for(size_t i=0U;i<HHSM_SOFT_MAX_OBJECTS;i++)
                    {
                        hhsm_object_record_t *record=&state->tokens[slot].objects[i];
                        if(record->in_use&&record->stateful_failed)
                        {
                            record->stateful_failed_dirty=false;
                        }
                    }
                }
                hhsm_soft_unlock(state);
            }
        }
        hhsm_soft_tx_release(state,&tx);
    }
}

static void hhsm_soft_destroy(void *usr)
{
    if(usr==NULL)
    {
        return;
    }
    hhsm_soft_state_t *state=(hhsm_soft_state_t *)usr;
    if(state->magic!=HHSM_SOFT_MAGIC)
    {
        return;
    }
    for(size_t i=0;i<HHSM_SOFT_MAX_MECHANISM_OPERATIONS;i++)
    {
        if(state->mech_ops[i].in_use)
        {
            hhsm_mech_context_cleanup(&state->mech_ops[i].context);
            state->mech_ops[i].in_use=false;
        }
    }
    for(size_t i=0;i<HHSM_SOFT_MAX_HPKE_CONTEXTS;i++)
    {
        if(state->hpke_ops[i].in_use)
        {
            hhpke_cleanup_ex(&state->hpke_ops[i].context);
            hsecure_zero(&state->hpke_ops[i],sizeof(state->hpke_ops[i]));
        }
    }
    hhsm_soft_flush_stateful_failed(state);
    hhsm_free_callback_t free_callback=state->services.free;
    void *mem_usr=state->services.mem_usr;
    state->magic=0U;
    hsecure_zero(state,sizeof(*state));
    if(free_callback!=NULL)
    {
        free_callback(state,mem_usr);
    }
}

static hhsm_error_t hhsm_soft_object_stateful_sign(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_operation_request_t *request)
{
    return hhsm_soft_stateful_sign_impl(usr,session_usr,session_id,handle,request);
}

static hhsm_error_t hhsm_soft_object_stateful_info(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,hhsm_stateful_signature_info_t *info)
{
    return hhsm_soft_stateful_info_impl(usr,session_usr,session_id,handle,info);
}

static const hhsm_provider_ops_t hhsm_soft_ops=
{
    HHSM_PROVIDER_ABI_VERSION,
    (uint32_t)sizeof(hhsm_provider_ops_t),
    hhsm_soft_get_info,
    hhsm_soft_get_slot_list,
    hhsm_soft_get_slot_info,
    hhsm_soft_get_token_info,
    hhsm_soft_open_session,
    hhsm_soft_close_session,
    hhsm_soft_get_session_info,
    hhsm_soft_login,
    hhsm_soft_logout,
    hhsm_soft_token_init,
    hhsm_soft_token_uninit,
    hhsm_soft_token_factory_reset,
    hhsm_soft_so_pin_change,
    hhsm_soft_user_pin_set,
    hhsm_soft_user_pin_change,
    hhsm_soft_user_pin_unblock,
    hhsm_soft_has_mechanism,
    NULL,
    NULL,
    NULL,
    NULL,
    hhsm_soft_destroy,
    hhsm_soft_object_create,
    hhsm_soft_object_generate,
    hhsm_soft_object_open,
    hhsm_soft_object_get_attributes,
    hhsm_soft_object_update_attributes,
    hhsm_soft_object_find,
    hhsm_soft_object_release,
    hhsm_soft_object_destroy,
    hhsm_soft_object_copy,
    hhsm_soft_object_rotate,
    hhsm_soft_object_export,
    hhsm_soft_object_policy_check,
    hhsm_soft_object_use,
    hhsm_soft_object_wrap,
    hhsm_soft_object_unwrap,
    hhsm_soft_state_open,
    hhsm_soft_state_read,
    hhsm_soft_state_compare_and_swap,
    hhsm_soft_state_release,
    hhsm_soft_backup_export,
    hhsm_soft_backup_restore,
    hhsm_soft_mechanism_get_info,
    hhsm_soft_object_export_public_key,
    hhsm_soft_mechanism_operation_open,
    hhsm_soft_mechanism_operation_update,
    hhsm_soft_mechanism_operation_final,
    hhsm_soft_mechanism_operation_abort,
    hhsm_soft_object_derive,
    hhsm_soft_object_wrap_ex,
    hhsm_soft_object_unwrap_ex,
    hhsm_soft_hpke_sender_setup,
    hhsm_soft_hpke_receiver_setup,
    hhsm_soft_hpke_seal,
    hhsm_soft_hpke_open,
    hhsm_soft_hpke_export,
    hhsm_soft_hpke_release,
    hhsm_soft_object_stateful_sign,
    hhsm_soft_object_stateful_info
#if HHSM_PKCS11_ENABLE
    ,NULL
#endif
    ,hhsm_soft_session_backup_export,
    hhsm_soft_session_backup_restore
};

void hhsm_soft_config_init(hhsm_soft_config_t *config)
{
    if(config==NULL)
    {
        return;
    }
    memset(config,0,sizeof(*config));
    config->struct_size=(uint32_t)sizeof(*config);
    config->slot_count=1U;
    config->max_sessions=HHSM_SOFT_MAX_SESSIONS;
    config->pin_min_length=HHSM_SOFT_PIN_MIN_LENGTH;
    config->pin_max_length=HHSM_SOFT_PIN_MAX_LENGTH;
    config->pin_max_tries=HHSM_SOFT_PIN_MAX_TRIES;
    config->pin_hash_iterations=HHSM_SOFT_PIN_HASH_ITERATIONS;
    config->pin_lockout_ms=HHSM_SOFT_PIN_LOCKOUT_MS;
    config->pin_failure_delay_ms=HHSM_SOFT_PIN_FAILURE_DELAY_MS;
    config->session_timeout_ms=HHSM_SOFT_SESSION_TIMEOUT_MS;
    config->persistence_kdf_iterations=HHSM_SOFT_PERSIST_KDF_ITERATIONS;
    config->mechanism_flags=HHSM_MECHANISM_POLICY_DEFAULT;
    hhsm_store_ops_init(&config->store_ops);
    hhsm_copy_string(config->persistence_key,sizeof(config->persistence_key),"hhsm-soft");
}

static void hhsm_soft_normalize_config(const hhsm_soft_config_t *input,hhsm_soft_config_t *output)
{
    hhsm_soft_config_init(output);
    if(input!=NULL)
    {
        size_t copy_size=sizeof(*output);
        if((input->struct_size!=0U) && ((size_t)input->struct_size<copy_size))
        {
            copy_size=input->struct_size;
        }
        /* 保留追加字段的默认初始化（例如store_ops abi_version），仅覆盖调用方声明的前缀。 */
        if(copy_size>0U)
        {
            memcpy(output,input,copy_size);
        }
        output->struct_size=(uint32_t)sizeof(*output);
    }
    if(output->slot_count==0U)
    {
        output->slot_count=1U;
    }
    if(output->max_sessions==0U)
    {
        output->max_sessions=HHSM_SOFT_MAX_SESSIONS;
    }
    if(output->pin_min_length==0U)
    {
        output->pin_min_length=HHSM_SOFT_PIN_MIN_LENGTH;
    }
    if(output->pin_max_length==0U)
    {
        output->pin_max_length=HHSM_SOFT_PIN_MAX_LENGTH;
    }
    if(output->pin_max_tries==0U)
    {
        output->pin_max_tries=HHSM_SOFT_PIN_MAX_TRIES;
    }
    if(output->pin_hash_iterations==0U)
    {
        output->pin_hash_iterations=HHSM_SOFT_PIN_HASH_ITERATIONS;
    }
    if(output->pin_lockout_ms==0U)
    {
        output->pin_lockout_ms=HHSM_SOFT_PIN_LOCKOUT_MS;
    }
    if(output->session_timeout_ms==0U)
    {
        output->session_timeout_ms=HHSM_SOFT_SESSION_TIMEOUT_MS;
    }
    if(output->persistence_kdf_iterations==0U)
    {
        output->persistence_kdf_iterations=HHSM_SOFT_PERSIST_KDF_ITERATIONS;
    }
    size_t key_length=hhsm_bounded_string_length(output->persistence_key,sizeof(output->persistence_key));
    if(key_length==0U)
    {
        hhsm_copy_string(output->persistence_key,sizeof(output->persistence_key),"hhsm-soft");
    }
}

static hhsm_error_t hhsm_soft_persistence_init(hhsm_soft_state_t *state)
{
    if(state==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_soft_config_t *config=&state->config;
    bool enabled=(config->store_ops.store!=NULL) || (config->store_ops.load!=NULL) ||
                 (config->store_ops.remove!=NULL);
    if(!enabled)
    {
        hsecure_zero(config->persistence_passphrase,sizeof(config->persistence_passphrase));
        config->persistence_passphrase_length=0U;
        return HHSM_OK;
    }
    if((config->store_ops.load==NULL) || (config->store_ops.store==NULL) ||
            (config->store_ops.abi_version!=HHSM_STORE_ABI_VERSION) ||
            (!hhsm_struct_size_ok(config->store_ops.struct_size,sizeof(hhsm_store_ops_t))))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((config->persistence_passphrase_length==0U) ||
            (config->persistence_passphrase_length>HHSM_SOFT_PERSIST_PASSPHRASE_MAX) ||
            (config->persistence_kdf_iterations==0U) ||
            (config->persistence_kdf_iterations>HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t key_length=hhsm_bounded_string_length(config->persistence_key,sizeof(config->persistence_key));
    if((key_length==0U) || (key_length>=sizeof(config->persistence_key)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    state->persistence_enabled=true;
    state->persist_iterations=config->persistence_kdf_iterations;
    bool have_record=false;
    hhsm_error_t result=HHSM_OK;
    for(hhsm_slot_id_t slot=0U;slot<(hhsm_slot_id_t)config->slot_count;slot++)
    {
        state->slot_min_generation[slot]=config->persistence_min_generation;
        char store_key[HHSM_STORAGE_KEY_MAX+24U];
        hhsm_error_t err=hhsm_soft_write_store_key(state,slot,store_key,sizeof(store_key));
        if(err!=HHSM_OK)
        {
            result=err;
            goto done;
        }
        size_t blob_length=0U;
        uint64_t store_generation=0U;
        err=config->store_ops.load(config->store_usr,store_key,NULL,&blob_length,&store_generation);
        if(err==HHSM_ERR_NOT_FOUND)
        {
            continue;
        }
        if(err!=HHSM_OK)
        {
            result=err;
            goto done;
        }
        if((blob_length==0U) || (blob_length>HHSM_PERSIST_MAX_PLAINTEXT_BYTES+HHSM_PERSIST_BLOB_OVERHEAD))
        {
            result=HHSM_ERR_INTEGRITY;
            goto done;
        }
        uint8_t *blob=(uint8_t *)state->services.alloc(blob_length,state->services.mem_usr);
        if(blob==NULL)
        {
            result=HHSM_ERR_NO_MEMORY;
            goto done;
        }
        memset(blob,0,blob_length);
        size_t loaded_length=blob_length;
        uint64_t loaded_generation=0U;
        err=config->store_ops.load(config->store_usr,store_key,blob,&loaded_length,&loaded_generation);
        if((err!=HHSM_OK) || (loaded_length!=blob_length) || (loaded_generation!=store_generation))
        {
            hsecure_zero(blob,blob_length);
            state->services.free(blob,state->services.mem_usr);
            result=(err==HHSM_OK)?HHSM_ERR_CONFLICT:err;
            goto done;
        }
        hhsm_persist_header_t header;
        const uint8_t *salt=NULL;
        const uint8_t *nonce=NULL;
        const uint8_t *ciphertext=NULL;
        const uint8_t *tag=NULL;
        err=hhsm_persist_parse(hhsm_soft_record_magic,HHSM_PERSIST_FORMAT_VERSION,
                               blob,blob_length,&header,&salt,&nonce,&ciphertext,&tag);
        if(err!=HHSM_OK)
        {
            hsecure_zero(blob,blob_length);
            state->services.free(blob,state->services.mem_usr);
            result=err;
            goto done;
        }
        if((header.slot_id!=(uint64_t)slot) || (header.store_generation!=store_generation) ||
                ((header.flags&~1U)!=0U))
        {
            hsecure_zero(blob,blob_length);
            state->services.free(blob,state->services.mem_usr);
            result=HHSM_ERR_INTEGRITY;
            goto done;
        }
        if(header.token_generation<config->persistence_min_generation)
        {
            hsecure_zero(blob,blob_length);
            state->services.free(blob,state->services.mem_usr);
            result=HHSM_ERR_ROLLBACK;
            goto done;
        }
        if(have_record)
        {
            if((memcmp(state->persist_salt,salt,HHSM_SOFT_PERSIST_SALT_LENGTH)!=0) ||
                    (state->persist_iterations!=header.kdf_iterations))
            {
                hsecure_zero(blob,blob_length);
                state->services.free(blob,state->services.mem_usr);
                result=HHSM_ERR_INTEGRITY;
                goto done;
            }
        }
        else
        {
            memcpy(state->persist_salt,salt,HHSM_SOFT_PERSIST_SALT_LENGTH);
            state->persist_iterations=header.kdf_iterations;
            err=hhsm_persist_derive_key(config->persistence_passphrase,config->persistence_passphrase_length,
                                        state->persist_salt,HHSM_SOFT_PERSIST_SALT_LENGTH,
                                        state->persist_iterations,state->persist_kek);
            if(err!=HHSM_OK)
            {
                hsecure_zero(blob,blob_length);
                state->services.free(blob,state->services.mem_usr);
                result=err;
                goto done;
            }
            have_record=true;
        }
        uint8_t *plaintext=(uint8_t *)state->services.alloc(header.plaintext_length,state->services.mem_usr);
        if(plaintext==NULL)
        {
            hsecure_zero(blob,blob_length);
            state->services.free(blob,state->services.mem_usr);
            result=HHSM_ERR_NO_MEMORY;
            goto done;
        }
        memset(plaintext,0,header.plaintext_length);
        err=hhsm_persist_open(blob,blob_length,&header,salt,nonce,ciphertext,tag,state->persist_kek,
                              plaintext,header.plaintext_length);
        if(err==HHSM_OK)
        {
            err=hhsm_soft_deserialize_token(&state->tokens[slot],config->extension_usr,
                                            plaintext,header.plaintext_length);
        }
        hsecure_zero(plaintext,header.plaintext_length);
        state->services.free(plaintext,state->services.mem_usr);
        hsecure_zero(blob,blob_length);
        state->services.free(blob,state->services.mem_usr);
        if(err!=HHSM_OK)
        {
            result=err;
            goto done;
        }
        state->slot_store_generation[slot]=header.store_generation;
        state->slot_token_generation[slot]=header.token_generation;
        if(state->slot_min_generation[slot]<header.token_generation)
        {
            state->slot_min_generation[slot]=header.token_generation;
        }
        if(header.flags&1U)
        {
            state->tokens[slot].initialized=true;
            if(state->tokens[slot].token_id==0U)
            {
                state->tokens[slot].token_id=slot+1U;
            }
        }
        hhsm_audit_emit(state->services.audit,state->services.audit_usr,
                        HHSM_AUDIT_EVENT_PERSISTENCE_LOAD,HHSM_OK,HHSM_ROLE_SO,
                        slot,state->tokens[slot].token_id,0U,0U,hhsm_soft_now(state));
    }
    if(!have_record)
    {
        if(!hhsm_soft_random_bytes(state->persist_salt,sizeof(state->persist_salt)))
        {
            result=HHSM_ERR_INTERNAL;
            goto done;
        }
        result=hhsm_persist_derive_key(config->persistence_passphrase,config->persistence_passphrase_length,
                                       state->persist_salt,sizeof(state->persist_salt),
                                       state->persist_iterations,state->persist_kek);
    }
done:
    hsecure_zero(config->persistence_passphrase,sizeof(config->persistence_passphrase));
    config->persistence_passphrase_length=0U;
    state->config.persistence_passphrase_length=config->persistence_passphrase_length;
    return result;
}

hhsm_error_t hhsm_soft_provider_create(hhsm_context_t *context,const hhsm_soft_config_t *config,hhsm_provider_t **out_provider)
{
    if(out_provider==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_provider=NULL;
    if(!hhsm_context_valid(context))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(config!=NULL)
    {
        size_t base_size=offsetof(hhsm_soft_config_t,persistence_passphrase);
        if((config->struct_size!=0U) && ((size_t)config->struct_size<base_size))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
    }
    hhsm_services_t services;
    hhsm_error_t err=hhsm_context_copy_services(context,&services);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_soft_config_t effective;
    hhsm_soft_normalize_config(config,&effective);
    if((effective.slot_count==0U) || (effective.slot_count>HHSM_SOFT_MAX_SLOTS)
            || (effective.max_sessions==0U) || (effective.max_sessions>HHSM_SOFT_MAX_SESSIONS)
            || (effective.pin_min_length==0U) || (effective.pin_max_length<effective.pin_min_length)
            || (effective.pin_max_length>HHSM_SOFT_PIN_MAX_LENGTH)
            || (effective.pin_max_tries==0U) || (effective.pin_hash_iterations==0U)
            || (effective.pin_hash_iterations>HHSM_SOFT_PIN_HASH_ITERATIONS_MAX)
            || (effective.pin_lockout_ms==0U) || (effective.session_timeout_ms==0U)
            || (effective.persistence_kdf_iterations>HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX)
            || ((effective.mechanism_flags&~HHSM_MECHANISM_POLICY_MASK)!=0U))
    {
        hsecure_zero(&effective,sizeof(effective));
        return HHSM_ERR_INVALID_ARGUMENT;
    }

    hhsm_soft_state_t *state=(hhsm_soft_state_t *)services.alloc(sizeof(hhsm_soft_state_t),services.mem_usr);
    if(state==NULL)
    {
        hsecure_zero(&effective,sizeof(effective));
        return HHSM_ERR_NO_MEMORY;
    }
    memset(state,0,sizeof(*state));
    state->magic=HHSM_SOFT_MAGIC;
    memcpy(&state->services,&services,sizeof(state->services));
    memcpy(&state->config,&effective,sizeof(state->config));
    err=hhsm_soft_persistence_init(state);
    if(err!=HHSM_OK)
    {
        state->magic=0U;
        hsecure_zero(state,sizeof(*state));
        services.free(state,services.mem_usr);
        hsecure_zero(&effective,sizeof(effective));
        return err;
    }
    hsecure_zero(&effective,sizeof(effective));

    err=hhsm_context_register_provider(context,"soft",&hhsm_soft_ops,state,out_provider);
    if(err!=HHSM_OK)
    {
        state->magic=0U;
        hsecure_zero(state,sizeof(*state));
        services.free(state,services.mem_usr);
    }
    return err;
}
