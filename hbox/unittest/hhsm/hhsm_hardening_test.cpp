/*
 * hbox 单元测试
 * HSM安全加固：秘密零化、审计脱敏、失败关闭、长度/资源上限、内存失败注入与策略绕过。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vector>

#include "hbox.h"

#define CHECK(cond) \
    do \
    { \
        if(!(cond)) \
        { \
            fprintf(stderr,"hhsm_hardening_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
            return false; \
        } \
    } while(0)

struct AllocationRecord
{
    void *ptr;
    size_t size;
};

struct TrackAlloc
{
    size_t allocation_calls=0;
    size_t fail_at=0;
    size_t nonzero_frees=0;
    size_t bad_frees=0;
    std::vector<AllocationRecord> live;
};

static void *tracked_alloc(size_t size,void *usr)
{
    TrackAlloc *tracker=(TrackAlloc *)usr;
    tracker->allocation_calls++;
    if((tracker->fail_at!=0U) && (tracker->allocation_calls==tracker->fail_at))
    {
        return NULL;
    }
    size_t bytes=(size==0U)?1U:size;
    void *ptr=malloc(bytes);
    if(ptr!=NULL)
    {
        tracker->live.push_back({ptr,bytes});
    }
    return ptr;
}

static void tracked_free(void *ptr,void *usr)
{
    TrackAlloc *tracker=(TrackAlloc *)usr;
    if(ptr==NULL)
    {
        return;
    }
    bool found=false;
    for(size_t i=0;i<tracker->live.size();i++)
    {
        if(tracker->live[i].ptr==ptr)
        {
            found=true;
            const volatile uint8_t *bytes=(const volatile uint8_t *)ptr;
            for(size_t j=0;j<tracker->live[i].size;j++)
            {
                if(bytes[j]!=0U)
                {
                    tracker->nonzero_frees++;
                    break;
                }
            }
            tracker->live.erase(tracker->live.begin()+(long)i);
            break;
        }
    }
    if(!found)
    {
        tracker->bad_frees++;
    }
    free(ptr);
}

struct AuditCapture
{
    std::vector<hhsm_audit_event_t> events;
};

static void audit_callback(void *usr,const hhsm_audit_event_t *event)
{
    AuditCapture *capture=(AuditCapture *)usr;
    if((capture==NULL) || (event==NULL))
    {
        return;
    }
    capture->events.push_back(*event);
}

static bool contains_bytes(const uint8_t *haystack,size_t haystack_length,
        const uint8_t *needle,size_t needle_length)
{
    if((haystack==NULL) || (needle==NULL) || (needle_length==0U) || (haystack_length<needle_length))
    {
        return false;
    }
    for(size_t i=0;i+needle_length<=haystack_length;i++)
    {
        if(memcmp(haystack+i,needle,needle_length)==0)
        {
            return true;
        }
    }
    return false;
}

static bool all_zero(const uint8_t *data,size_t length)
{
    for(size_t i=0;i<length;i++)
    {
        if(data[i]!=0U)
        {
            return false;
        }
    }
    return true;
}

static bool open_user_session(hhsm_provider_t *provider,hhsm_session_t **session,
        const uint8_t *pin,size_t pin_length)
{
    hhsm_session_open_params_t open;
    hhsm_session_open_params_init(&open);
    open.slot_id=0U;
    open.flags=HHSM_SESSION_FLAG_READ_WRITE;
    if(hhsm_session_open(provider,&open,session)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_login(*session,HHSM_ROLE_USER,pin,pin_length)!=HHSM_OK)
    {
        (void)hhsm_session_close(*session);
        *session=NULL;
        return false;
    }
    return true;
}

static bool test_secure_zero_and_audit_redaction(void)
{
    uint8_t zero_buffer[64];
    memset(zero_buffer,0xA5,sizeof(zero_buffer));
    hhsm_secure_zero(zero_buffer,sizeof(zero_buffer));
    CHECK(all_zero(zero_buffer,sizeof(zero_buffer)));

    TrackAlloc tracker;
    AuditCapture capture;
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    runtime.mem_usr=&tracker;
    runtime.alloc=tracked_alloc;
    runtime.free=tracked_free;
    runtime.audit_usr=&capture;
    runtime.audit=audit_callback;

    hhsm_context_t *context=NULL;
    CHECK(hhsm_context_create(&runtime,&context)==HHSM_OK);
    CHECK(context!=NULL);

    const uint8_t config_passphrase[]={'P','A','S','S','-','S','E','C','R','E','T','-','7','c','1','b'};
    hhsm_soft_config_t soft_config;
    hhsm_soft_config_init(&soft_config);
    soft_config.pin_hash_iterations=1000U;
    memcpy(soft_config.persistence_passphrase,config_passphrase,sizeof(config_passphrase));
    soft_config.persistence_passphrase_length=(uint32_t)sizeof(config_passphrase);
    hhsm_provider_t *provider=NULL;
    CHECK(hhsm_soft_provider_create(context,&soft_config,&provider)==HHSM_OK);
    CHECK(provider!=NULL);

    const uint8_t so_pin[]={'P','I','N','-','S','E','C','R','E','T','-','9','f','3','a'};
    const uint8_t user_pin[]={'U','S','E','R','-','P','I','N','-','4','a','2','c'};
    CHECK(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"HardeningTok")==HHSM_OK);

    hhsm_session_open_params_t open;
    hhsm_session_open_params_init(&open);
    open.slot_id=0U;
    open.flags=HHSM_SESSION_FLAG_READ_WRITE;
    hhsm_session_t *session=NULL;
    CHECK(hhsm_session_open(provider,&open,&session)==HHSM_OK);
    CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_user_pin_set(session,user_pin,sizeof(user_pin))==HHSM_OK);
    CHECK(hhsm_session_logout(session)==HHSM_OK);
    CHECK(hhsm_session_close(session)==HHSM_OK);
    session=NULL;
    CHECK(open_user_session(provider,&session,user_pin,sizeof(user_pin)));

    uint8_t target_material[32];
    uint8_t wrap_material[32];
    for(size_t i=0;i<sizeof(target_material);i++)
    {
        target_material[i]=(uint8_t)(0x31U+i);
        wrap_material[i]=(uint8_t)(0x71U+i);
    }
    const uint8_t key_marker[]={'T','A','R','G','E','T','-','K','E','Y','-','S','E','C','R','E','T'};
    memcpy(target_material,key_marker,sizeof(key_marker));

    hhsm_object_template_t target_tmpl;
    hhsm_object_template_init(&target_tmpl);
    target_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    target_tmpl.flags=HHSM_OBJECT_FLAG_EXTRACTABLE;
    target_tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
    target_tmpl.algorithm=HHSM_MECH_AES_GCM;
    target_tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_GCM;
    target_tmpl.allowed_mechanism_count=1U;
    snprintf(target_tmpl.label,sizeof(target_tmpl.label),"HardeningTarget");
    target_tmpl.material=target_material;
    target_tmpl.material_length=sizeof(target_material);
    hhsm_object_t *target=NULL;
    CHECK(hhsm_object_import(session,&target_tmpl,&target)==HHSM_OK);

    hhsm_object_template_t wrap_tmpl;
    hhsm_object_template_init(&wrap_tmpl);
    wrap_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    wrap_tmpl.usage=HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP;
    wrap_tmpl.algorithm=HHSM_MECH_AES_KEY_WRAP;
    wrap_tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_KEY_WRAP;
    wrap_tmpl.allowed_mechanism_count=1U;
    snprintf(wrap_tmpl.label,sizeof(wrap_tmpl.label),"HardeningWrapper");
    wrap_tmpl.material=wrap_material;
    wrap_tmpl.material_length=sizeof(wrap_material);
    hhsm_object_t *wrapper=NULL;
    CHECK(hhsm_object_import(session,&wrap_tmpl,&wrapper)==HHSM_OK);

    const uint8_t plaintext_marker[]={'P','L','A','I','N','-','S','E','C','R','E','T','-','2','d','4','e'};
    uint8_t plaintext[32];
    memset(plaintext,0x5AU,sizeof(plaintext));
    memcpy(plaintext,plaintext_marker,sizeof(plaintext_marker));

    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_GCM;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    const uint8_t nonce[12]={1,2,3,4,5,6,7,8,9,10,11,12};
    params.nonce=nonce;
    params.nonce_length=sizeof(nonce);
    uint8_t ciphertext[64];
    memset(ciphertext,0xAA,sizeof(ciphertext));
    size_t ciphertext_length=0U;
    hhsm_object_operation_request_t request;
    hhsm_object_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_ENCRYPT;
    request.mechanism=HHSM_MECH_AES_GCM;
    request.parameters=&params;
    request.input=plaintext;
    request.input_length=sizeof(plaintext);
    request.output=ciphertext;
    request.output_capacity=sizeof(ciphertext);
    request.output_length=&ciphertext_length;
    CHECK(hhsm_object_use(target,&request)==HHSM_OK);
    CHECK(ciphertext_length>sizeof(plaintext));

    params.kind=HHSM_OPERATION_KIND_DECRYPT;
    params.tag=ciphertext+sizeof(plaintext);
    params.tag_length=ciphertext_length-sizeof(plaintext);
    request.kind=HHSM_OPERATION_KIND_DECRYPT;
    uint8_t decrypted[64];
    memset(decrypted,0xAA,sizeof(decrypted));
    size_t decrypted_length=0U;
    request.input=ciphertext;
    request.input_length=sizeof(plaintext);
    request.output=decrypted;
    request.output_capacity=sizeof(decrypted);
    request.output_length=&decrypted_length;
    CHECK(hhsm_object_use(target,&request)==HHSM_OK);
    CHECK(decrypted_length==sizeof(plaintext));
    CHECK(memcmp(decrypted,plaintext,sizeof(plaintext))==0);

    uint8_t wrapped[2048];
    size_t wrapped_length=0U;
    CHECK(hhsm_object_wrap_key(wrapper,target,wrapped,sizeof(wrapped),&wrapped_length)==HHSM_OK);
    CHECK(wrapped_length>64U);
    CHECK(!contains_bytes(wrapped,wrapped_length,target_material,sizeof(target_material)));
    hhsm_object_template_t unwrap_tmpl;
    hhsm_object_template_init(&unwrap_tmpl);
    unwrap_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    snprintf(unwrap_tmpl.label,sizeof(unwrap_tmpl.label),"HardeningUnwrapped");
    hhsm_object_t *unwrapped=NULL;
    CHECK(hhsm_object_unwrap_key(wrapper,&unwrap_tmpl,wrapped,wrapped_length,&unwrapped)==HHSM_OK);

    const uint8_t backup_pass[]={'B','A','C','K','U','P','-','P','A','S','S','-','5','e','6','d'};
    hhsm_backup_params_t backup;
    hhsm_backup_params_init(&backup);
    backup.passphrase=backup_pass;
    backup.passphrase_length=sizeof(backup_pass);
    backup.kdf_iterations=1000U;
    hhsm_session_t *so_session=NULL;
    CHECK(hhsm_session_open(provider,&open,&so_session)==HHSM_OK);
    CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    size_t backup_length=0U;
    CHECK(hhsm_session_backup_export(so_session,0U,&backup,NULL,0U,&backup_length)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(backup_length>64U);
    std::vector<uint8_t> backup_blob(backup_length);
    CHECK(hhsm_session_backup_export(so_session,0U,&backup,backup_blob.data(),backup_blob.size(),&backup_length)==HHSM_OK);
    CHECK(hhsm_session_close(so_session)==HHSM_OK);
    CHECK(!contains_bytes(backup_blob.data(),backup_length,target_material,sizeof(target_material)));
    CHECK(!contains_bytes(backup_blob.data(),backup_length,plaintext_marker,sizeof(plaintext_marker)));
    CHECK(!contains_bytes(backup_blob.data(),backup_length,so_pin,sizeof(so_pin)));
    CHECK(!contains_bytes(backup_blob.data(),backup_length,config_passphrase,sizeof(config_passphrase)));
    CHECK(!contains_bytes(backup_blob.data(),backup_length,backup_pass,sizeof(backup_pass)));

    CHECK(hhsm_object_close(unwrapped)==HHSM_OK);
    CHECK(hhsm_object_close(wrapper)==HHSM_OK);
    CHECK(hhsm_object_close(target)==HHSM_OK);
    CHECK(hhsm_session_close(session)==HHSM_OK);
    hhsm_context_destroy(context);
    CHECK(tracker.live.empty());
    CHECK(tracker.nonzero_frees==0U);
    CHECK(tracker.bad_frees==0U);
    CHECK(tracker.allocation_calls>0U);

    CHECK(!capture.events.empty());
    const uint8_t *markers[]={so_pin,user_pin,target_material,plaintext_marker,config_passphrase,backup_pass};
    const size_t marker_lengths[]={sizeof(so_pin),sizeof(user_pin),sizeof(target_material),
                                   sizeof(plaintext_marker),sizeof(config_passphrase),sizeof(backup_pass)};
    for(size_t i=0;i<capture.events.size();i++)
    {
        const hhsm_audit_event_t *event=&capture.events[i];
        CHECK(event->struct_size==sizeof(hhsm_audit_event_t));
        CHECK(event->event<=HHSM_AUDIT_EVENT_POLICY_DENIED);
        const uint8_t *raw=(const uint8_t *)event;
        for(size_t m=0;m<sizeof(markers)/sizeof(markers[0]);m++)
        {
            CHECK(!contains_bytes(raw,sizeof(*event),markers[m],marker_lengths[m]));
        }
    }
    return true;
}

static bool run_rotate_validation_case(hhsm_provider_t *provider,hhsm_session_t *session)
{
    (void)provider;
    uint8_t key_a[32];
    uint8_t key_b[32];
    for(size_t i=0;i<sizeof(key_a);i++)
    {
        key_a[i]=(uint8_t)(0x10U+i);
        key_b[i]=(uint8_t)(0x60U+i);
    }
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
    tmpl.algorithm=HHSM_MECH_AES_GCM;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_GCM;
    tmpl.allowed_mechanism_count=1U;
    snprintf(tmpl.label,sizeof(tmpl.label),"RotateKey");
    tmpl.material=key_a;
    tmpl.material_length=sizeof(key_a);
    hhsm_object_t *key=NULL;
    CHECK(hhsm_object_import(session,&tmpl,&key)==HHSM_OK);

    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(key,&attrs)==HHSM_OK);
    uint32_t original_generation=attrs.generation;

    const uint8_t nonce[12]={9,8,7,6,5,4,3,2,1,0,0xA,0xB};
    const uint8_t plaintext[]="rotate validation payload";
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_GCM;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.nonce=nonce;
    params.nonce_length=sizeof(nonce);
    hhsm_object_operation_request_t request;
    hhsm_object_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_ENCRYPT;
    request.mechanism=HHSM_MECH_AES_GCM;
    request.parameters=&params;
    request.input=plaintext;
    request.input_length=sizeof(plaintext)-1U;
    uint8_t cipher_before[64];
    uint8_t cipher_after_invalid[64];
    uint8_t cipher_after_valid[64];
    size_t before_len=0U,invalid_len=0U,valid_len=0U;
    request.output=cipher_before;
    request.output_capacity=sizeof(cipher_before);
    request.output_length=&before_len;
    CHECK(hhsm_object_use(key,&request)==HHSM_OK);

    const uint8_t bad_material[15]={0};
    hhsm_object_rotate_params_t rotate;
    hhsm_object_rotate_params_init(&rotate);
    rotate.expected_generation=original_generation;
    rotate.new_material=bad_material;
    rotate.new_material_length=sizeof(bad_material);
    hhsm_object_attributes_t out_attrs;
    CHECK(hhsm_object_rotate(key,&rotate,&out_attrs)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_object_get_attributes(key,&attrs)==HHSM_OK);
    CHECK(attrs.generation==original_generation);
    request.output=cipher_after_invalid;
    request.output_capacity=sizeof(cipher_after_invalid);
    request.output_length=&invalid_len;
    CHECK(hhsm_object_use(key,&request)==HHSM_OK);
    CHECK(invalid_len==before_len);
    CHECK(memcmp(cipher_before,cipher_after_invalid,before_len)==0);

    rotate.new_material=key_b;
    rotate.new_material_length=sizeof(key_b);
    CHECK(hhsm_object_rotate(key,&rotate,&out_attrs)==HHSM_OK);
    CHECK(out_attrs.generation==original_generation+1U);
    request.output=cipher_after_valid;
    request.output_capacity=sizeof(cipher_after_valid);
    request.output_length=&valid_len;
    CHECK(hhsm_object_use(key,&request)==HHSM_OK);
    CHECK(valid_len==before_len);
    CHECK(memcmp(cipher_before,cipher_after_valid,before_len)!=0);

    CHECK(hhsm_object_close(key)==HHSM_OK);
    return true;
}

static bool test_rotate_validation_preserves_key(void)
{
    const uint8_t user_pin[]={'U','S','E','R','1'};
    const uint8_t so_pin[]={'S','O','P','I','N','1'};
    {
        hhsm_runtime_config_t runtime;
        hhsm_runtime_config_init(&runtime);
        hhsm_context_t *context=NULL;
        CHECK(hhsm_context_create(&runtime,&context)==HHSM_OK);
        hhsm_soft_config_t cfg;
        hhsm_soft_config_init(&cfg);
        cfg.pin_hash_iterations=1000U;
        hhsm_provider_t *provider=NULL;
        CHECK(hhsm_soft_provider_create(context,&cfg,&provider)==HHSM_OK);
        CHECK(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"RotateTok")==HHSM_OK);
        hhsm_session_open_params_t open;
        hhsm_session_open_params_init(&open);
        open.slot_id=0U;
        open.flags=HHSM_SESSION_FLAG_READ_WRITE;
        hhsm_session_t *session=NULL;
        CHECK(hhsm_session_open(provider,&open,&session)==HHSM_OK);
        CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
        CHECK(hhsm_user_pin_set(session,user_pin,sizeof(user_pin))==HHSM_OK);
        CHECK(hhsm_session_logout(session)==HHSM_OK);
        CHECK(hhsm_session_close(session)==HHSM_OK);
        session=NULL;
        CHECK(open_user_session(provider,&session,user_pin,sizeof(user_pin)));
        bool ok=run_rotate_validation_case(provider,session);
        CHECK(hhsm_session_close(session)==HHSM_OK);
        hhsm_context_destroy(context);
        CHECK(ok);
    }
    {
        hhsm_runtime_config_t runtime;
        hhsm_runtime_config_init(&runtime);
        hhsm_context_t *context=NULL;
        CHECK(hhsm_context_create(&runtime,&context)==HHSM_OK);
        hhsm_mock_config_t cfg;
        hhsm_mock_config_init(&cfg);
        hhsm_provider_t *provider=NULL;
        CHECK(hhsm_mock_provider_create(context,&cfg,&provider)==HHSM_OK);
        hhsm_session_t *session=NULL;
        CHECK(open_user_session(provider,&session,cfg.pin,cfg.pin_length));
        bool ok=run_rotate_validation_case(provider,session);
        CHECK(hhsm_session_close(session)==HHSM_OK);
        hhsm_context_destroy(context);
        CHECK(ok);
    }
    return true;
}

static bool test_lengths_limits_and_policy(void)
{
    const uint8_t pin[]={ '1','2','3','4' };
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    hhsm_context_t *context=NULL;
    CHECK(hhsm_context_create(&runtime,&context)==HHSM_OK);
    hhsm_mock_config_t cfg;
    hhsm_mock_config_init(&cfg);
    hhsm_provider_t *provider=NULL;
    CHECK(hhsm_mock_provider_create(context,&cfg,&provider)==HHSM_OK);
    hhsm_session_t *session=NULL;
    CHECK(open_user_session(provider,&session,pin,sizeof(pin)));

    uint8_t key_material[32];
    uint8_t wrap_material[32];
    memset(key_material,0x42,sizeof(key_material));
    memset(wrap_material,0x24,sizeof(wrap_material));
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
    tmpl.algorithm=HHSM_MECH_AES_GCM;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_GCM;
    tmpl.allowed_mechanism_count=1U;
    snprintf(tmpl.label,sizeof(tmpl.label),"LimitKey");
    tmpl.material=key_material;
    tmpl.material_length=sizeof(key_material);
    hhsm_object_t *key=NULL;
    CHECK(hhsm_object_import(session,&tmpl,&key)==HHSM_OK);

    hhsm_object_template_t wrap_tmpl;
    hhsm_object_template_init(&wrap_tmpl);
    wrap_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    wrap_tmpl.usage=HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP;
    wrap_tmpl.algorithm=HHSM_MECH_AES_KEY_WRAP;
    wrap_tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_KEY_WRAP;
    wrap_tmpl.allowed_mechanism_count=1U;
    snprintf(wrap_tmpl.label,sizeof(wrap_tmpl.label),"LimitWrapper");
    wrap_tmpl.material=wrap_material;
    wrap_tmpl.material_length=sizeof(wrap_material);
    hhsm_object_t *wrapper=NULL;
    CHECK(hhsm_object_import(session,&wrap_tmpl,&wrapper)==HHSM_OK);

    const uint8_t one_byte=0U;
    uint8_t output[64];
    size_t output_length=0U;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_GCM;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    const uint8_t nonce[12]={0};
    params.nonce=nonce;
    params.nonce_length=sizeof(nonce);
    hhsm_object_operation_request_t request;
    hhsm_object_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_ENCRYPT;
    request.mechanism=HHSM_MECH_AES_GCM;
    request.parameters=&params;
    request.input=&one_byte;
    request.input_length=1U;
    request.output=output;
    request.output_capacity=sizeof(output);
    request.output_length=&output_length;

    memset(output,0xAA,sizeof(output));
    output_length=0U;
    params.aad=&one_byte;
    params.aad_length=HHSM_MECHANISM_MAX_AAD_LENGTH+1U;
    CHECK(hhsm_object_use(key,&request)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    params.aad=NULL;
    params.aad_length=0U;

    memset(output,0xAA,sizeof(output));
    output_length=0U;
    params.nonce_length=HHSM_MECHANISM_MAX_INPUT_LENGTH+1U;
    CHECK(hhsm_object_use(key,&request)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    params.nonce_length=sizeof(nonce);

    memset(output,0xAA,sizeof(output));
    output_length=0U;
    params.output_length=HHSM_MECHANISM_MAX_OUTPUT_LENGTH+1U;
    CHECK(hhsm_object_use(key,&request)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    params.output_length=0U;

    memset(output,0xAA,sizeof(output));
    output_length=0U;
    request.input_length=HHSM_MECHANISM_MAX_INPUT_LENGTH+1U;
    CHECK(hhsm_object_use(key,&request)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    request.input_length=1U;

    memset(output,0xAA,sizeof(output));
    output_length=0U;
    params.mechanism=HHSM_MECH_AES_CBC;
    request.mechanism=HHSM_MECH_AES_CBC;
    CHECK(hhsm_object_use(key,&request)==HHSM_ERR_POLICY);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    params.mechanism=HHSM_MECH_AES_GCM;
    request.mechanism=HHSM_MECH_AES_GCM;

    memset(output,0xAA,sizeof(output));
    output_length=0U;
    request.kind=HHSM_OPERATION_KIND_SIGN;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    CHECK(hhsm_object_use(key,&request)==HHSM_ERR_POLICY);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    request.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;

    memset(output,0xAA,sizeof(output));
    output_length=0U;
    CHECK(hhsm_object_export(key,output,sizeof(output),&output_length)==HHSM_ERR_POLICY);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));

    memset(output,0xAA,sizeof(output));
    output_length=0U;
    CHECK(hhsm_object_wrap_key(wrapper,key,output,sizeof(output),&output_length)==HHSM_ERR_POLICY);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));

    hhsm_object_update_params_t update;
    hhsm_object_update_params_init(&update);
    update.update_mask=HHSM_OBJECT_UPDATE_FLAGS;
    update.flags=0U;
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_update_attributes(key,&update,&attrs)==HHSM_ERR_POLICY);
    CHECK(hhsm_object_get_attributes(key,&attrs)==HHSM_OK);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);

    hhsm_object_template_t data_tmpl;
    hhsm_object_template_init(&data_tmpl);
    data_tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(data_tmpl.label,sizeof(data_tmpl.label),"LimitData");
    data_tmpl.material=&one_byte;
    data_tmpl.material_length=HHSM_SOFT_MAX_OBJECT_BYTES+1U;
    hhsm_object_t *data_object=NULL;
    CHECK(hhsm_object_import(session,&data_tmpl,&data_object)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(data_object==NULL);

    hhsm_atomic_state_t *state=NULL;
    CHECK(hhsm_atomic_state_open(key,&state)==HHSM_ERR_POLICY);
    CHECK(state==NULL);
    hhsm_object_template_t state_data_tmpl;
    hhsm_object_template_init(&state_data_tmpl);
    state_data_tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(state_data_tmpl.label,sizeof(state_data_tmpl.label),"LimitStateData");
    state_data_tmpl.material=&one_byte;
    state_data_tmpl.material_length=1U;
    hhsm_object_t *state_data=NULL;
    CHECK(hhsm_object_import(session,&state_data_tmpl,&state_data)==HHSM_OK);
    CHECK(hhsm_atomic_state_open(state_data,&state)==HHSM_OK);
    uint64_t new_generation=0U;
    CHECK(hhsm_atomic_state_compare_and_swap(state,0U,&one_byte,HHSM_SOFT_MAX_STATE_BYTES+1U,&new_generation)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hhsm_atomic_state_close(state)==HHSM_OK);
    CHECK(hhsm_object_close(state_data)==HHSM_OK);

    hhsm_mechanism_params_t hash_params;
    hhsm_mechanism_params_init(&hash_params);
    hash_params.mechanism=HHSM_MECH_SHA256;
    hash_params.kind=HHSM_OPERATION_KIND_DIGEST;
    hhsm_mechanism_operation_t *operation=NULL;
    CHECK(hhsm_mechanism_operation_open(session,NULL,&hash_params,&operation)==HHSM_OK);
    std::vector<uint8_t> chunk(HHSM_MECHANISM_MAX_INPUT_LENGTH,0x61U);
    CHECK(hhsm_mechanism_operation_update(operation,chunk.data(),chunk.size(),NULL,0U,NULL)==HHSM_OK);
    const uint8_t extra=0x62U;
    memset(output,0xAA,sizeof(output));
    output_length=0U;
    CHECK(hhsm_mechanism_operation_update(operation,&extra,1U,output,sizeof(output),&output_length)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(output_length==0U && all_zero(output,sizeof(output)));
    CHECK(hhsm_mechanism_operation_abort(operation)==HHSM_OK);

    CHECK(hhsm_object_close(wrapper)==HHSM_OK);
    CHECK(hhsm_object_close(key)==HHSM_OK);
    CHECK(hhsm_session_close(session)==HHSM_OK);
    hhsm_context_destroy(context);
    return true;
}

static bool fib_iteration(size_t fail_at,bool *saw_failure)
{
    TrackAlloc tracker;
    tracker.fail_at=fail_at;
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    runtime.mem_usr=&tracker;
    runtime.alloc=tracked_alloc;
    runtime.free=tracked_free;
    hhsm_context_t *context=NULL;
    hhsm_error_t err=hhsm_context_create(&runtime,&context);
    if(err!=HHSM_OK)
    {
        *saw_failure=true;
        CHECK(context==NULL);
    }
    else
    {
        hhsm_soft_config_t cfg;
        hhsm_soft_config_init(&cfg);
        cfg.pin_hash_iterations=100U;
        hhsm_provider_t *provider=NULL;
        err=hhsm_soft_provider_create(context,&cfg,&provider);
        if(err!=HHSM_OK)
        {
            *saw_failure=true;
        }
        if(provider!=NULL)
        {
            const uint8_t so_pin[]={'S','O','P','I','N','1'};
            const uint8_t user_pin[]={'U','S','E','R','1'};
            err=hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"FibTok");
            if(err!=HHSM_OK) *saw_failure=true;
            if(err==HHSM_OK)
            {
                hhsm_session_open_params_t open;
                hhsm_session_open_params_init(&open);
                open.slot_id=0U;
                open.flags=HHSM_SESSION_FLAG_READ_WRITE;
                hhsm_session_t *so_session=NULL;
                err=hhsm_session_open(provider,&open,&so_session);
                if(err!=HHSM_OK) *saw_failure=true;
                if(so_session!=NULL)
                {
                    if(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK)
                    {
                        if(hhsm_user_pin_set(so_session,user_pin,sizeof(user_pin))!=HHSM_OK) *saw_failure=true;
                    }
                    else
                    {
                        *saw_failure=true;
                    }
                    (void)hhsm_session_close(so_session);
                }
                hhsm_session_t *session=NULL;
                if(open_user_session(provider,&session,user_pin,sizeof(user_pin)))
                {
                    uint8_t key_material[32];
                    memset(key_material,0x5A,sizeof(key_material));
                    hhsm_object_template_t tmpl;
                    hhsm_object_template_init(&tmpl);
                    tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
                    tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
                    tmpl.algorithm=HHSM_MECH_AES_GCM;
                    tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_GCM;
                    tmpl.allowed_mechanism_count=1U;
                    snprintf(tmpl.label,sizeof(tmpl.label),"FibKey");
                    tmpl.material=key_material;
                    tmpl.material_length=sizeof(key_material);
                    hhsm_object_t *key=NULL;
                    err=hhsm_object_import(session,&tmpl,&key);
                    if(err!=HHSM_OK) *saw_failure=true;
                    if(err==HHSM_OK)
                    {
                        const uint8_t nonce[12]={1,0};
                        const uint8_t plaintext[]="fib payload";
                        hhsm_mechanism_params_t params;
                        hhsm_mechanism_params_init(&params);
                        params.mechanism=HHSM_MECH_AES_GCM;
                        params.kind=HHSM_OPERATION_KIND_ENCRYPT;
                        params.nonce=nonce;
                        params.nonce_length=sizeof(nonce);
                        hhsm_object_operation_request_t request;
                        hhsm_object_operation_request_init(&request);
                        request.kind=HHSM_OPERATION_KIND_ENCRYPT;
                        request.mechanism=HHSM_MECH_AES_GCM;
                        request.parameters=&params;
                        request.input=plaintext;
                        request.input_length=sizeof(plaintext)-1U;
                        uint8_t output[64];
                        size_t output_length=0U;
                        request.output=output;
                        request.output_capacity=sizeof(output);
                        request.output_length=&output_length;
                        err=hhsm_object_use(key,&request);
                        if(err!=HHSM_OK)
                        {
                            *saw_failure=true;
                            CHECK(all_zero(output,sizeof(output)));
                        }
                        (void)hhsm_object_close(key);
                    }
                    (void)hhsm_session_close(session);
                }
                else
                {
                    *saw_failure=true;
                }
            }
        }
        hhsm_context_destroy(context);
    }
    CHECK(tracker.live.empty());
    CHECK(tracker.nonzero_frees==0U);
    CHECK(tracker.bad_frees==0U);
    return true;
}

static bool test_memory_failure_injection(void)
{
    bool saw_failure=false;
    for(size_t fail_at=1U; fail_at<=96U; fail_at++)
    {
        CHECK(fib_iteration(fail_at,&saw_failure));
    }
    CHECK(saw_failure);
    return true;
}

int main(void)
{
    bool ok=true;
    ok=(test_secure_zero_and_audit_redaction()&&ok);
    ok=(test_rotate_validation_preserves_key()&&ok);
    ok=(test_lengths_limits_and_policy()&&ok);
    ok=(test_memory_failure_injection()&&ok);
    printf("hhsm_hardening_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
