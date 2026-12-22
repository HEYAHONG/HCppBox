/*
 * hbox 单元测试
 * HSM可选PKCS#11适配层：真实PKCS#11模块（SoftHSM2/OpenSC/指定模块）可选互操作测试。
 * 无模块、无可用令牌或无初始化权限时明确跳过（退出码77）。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vector>

#include "hbox.h"

#if defined(_WIN32)
#include <process.h>
static unsigned long real_test_pid(void)
{
    return (unsigned long)_getpid();
}
#else
#include <unistd.h>
static unsigned long real_test_pid(void)
{
    return (unsigned long)getpid();
}
#endif

static const char *g_stage="startup";

#define CHECK(cond) \
    do \
    { \
        if(!(cond)) \
        { \
            fprintf(stderr,"hhsm_pkcs11_real_test: FAIL stage=%s %s:%d: %s\r\n", \
                    g_stage,__FILE__,__LINE__,#cond); \
            return false; \
        } \
    } while(0)

#define CHECK_MAIN(cond) \
    do \
    { \
        if(!(cond)) \
        { \
            fprintf(stderr,"hhsm_pkcs11_real_test: FAIL stage=%s %s:%d: %s\r\n", \
                    g_stage,__FILE__,__LINE__,#cond); \
            return 1; \
        } \
    } while(0)

#if !HHSM_PKCS11_ENABLE

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    printf("hhsm_pkcs11_real_test: SKIP (HHSM_PKCS11_ENABLE=0)\r\n");
    return 77;
}

#else

static bool file_readable(const char *path)
{
    if(path==NULL || path[0]=='\0') return false;
    FILE *fp=fopen(path,"rb");
    if(fp==NULL) return false;
    fclose(fp);
    return true;
}

static bool contains_case_insensitive(const char *text,const char *needle)
{
    if(text==NULL || needle==NULL || needle[0]=='\0') return false;
    size_t needle_len=strlen(needle);
    for(const char *p=text;*p!='\0';p++)
    {
        size_t i=0U;
        while(i<needle_len)
        {
            char a=p[i];
            char b=needle[i];
            if(a>='A' && a<='Z') a=(char)(a-'A'+'a');
            if(b>='A' && b<='Z') b=(char)(b-'A'+'a');
            if(a=='\0' || a!=b) break;
            i++;
        }
        if(i==needle_len) return true;
    }
    return false;
}

static const char *env_or_null(const char *name)
{
    const char *value=getenv(name);
    if(value==NULL || value[0]=='\0') return NULL;
    return value;
}

static const char *env_or_default(const char *name,const char *fallback)
{
    const char *value=env_or_null(name);
    return (value!=NULL)?value:fallback;
}

static bool env_flag(const char *name)
{
    const char *value=env_or_null(name);
    if(value==NULL) return false;
    return strcmp(value,"1")==0 || strcmp(value,"true")==0 || strcmp(value,"TRUE")==0 ||
           strcmp(value,"yes")==0 || strcmp(value,"on")==0;
}

static void make_label(char *dst,size_t capacity,const char *prefix,const char *suffix)
{
    if(dst==NULL || capacity==0U) return;
    size_t out=0U;
    if(prefix!=NULL)
    {
        size_t len=strlen(prefix);
        if(len>capacity-1U) len=capacity-1U;
        memcpy(dst,prefix,len);
        out=len;
    }
    if(suffix!=NULL && out<capacity-1U)
    {
        size_t len=strlen(suffix);
        if(len>capacity-1U-out) len=capacity-1U-out;
        memcpy(dst+out,suffix,len);
        out+=len;
    }
    dst[out]='\0';
}

static const char *select_module_path(void)
{
    const char *env=env_or_null("HHSM_PKCS11_REAL_MODULE");
    if(env!=NULL) return env;
    env=env_or_null("PKCS11_MODULE_PATH");
    if(env!=NULL) return env;
#ifdef HHSM_PKCS11_REAL_MODULE_DEFAULT
    if(file_readable(HHSM_PKCS11_REAL_MODULE_DEFAULT)) return HHSM_PKCS11_REAL_MODULE_DEFAULT;
#endif
    static const char *candidates[]={
        "/usr/lib/softhsm/libsofthsm2.so",
        "/usr/lib/x86_64-linux-gnu/softhsm/libsofthsm2.so",
        "/usr/lib64/softhsm/libsofthsm2.so",
        "/usr/local/lib/softhsm/libsofthsm2.so",
        "/usr/lib/x86_64-linux-gnu/opensc-pkcs11.so",
        "/usr/lib/aarch64-linux-gnu/opensc-pkcs11.so",
        "/usr/lib/opensc-pkcs11.so",
        "/usr/lib64/opensc-pkcs11.so",
        "/usr/lib/x86_64-linux-gnu/pkcs11/opensc-pkcs11.so",
        "/usr/lib/pkcs11/opensc-pkcs11.so"
    };
    for(size_t i=0U;i<sizeof(candidates)/sizeof(candidates[0]);i++)
    {
        if(file_readable(candidates[i])) return candidates[i];
    }
    return NULL;
}

struct RealEnv
{
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    hhsm_session_t *session;
    RealEnv():context(NULL),provider(NULL),session(NULL)
    {
    }
    void close_session()
    {
        if(session!=NULL)
        {
            (void)hhsm_session_close(session);
            session=NULL;
        }
    }
    void destroy()
    {
        close_session();
        if(provider!=NULL && context!=NULL)
        {
            (void)hhsm_context_unregister_provider(context,provider);
            provider=NULL;
        }
        if(context!=NULL)
        {
            hhsm_context_destroy(context);
            context=NULL;
        }
    }
    ~RealEnv()
    {
        destroy();
    }
    bool create_provider(const char *module_path)
    {
        destroy();
        hhsm_runtime_config_t runtime;
        hhsm_runtime_config_init(&runtime);
        hhsm_error_t err=hhsm_context_create(&runtime,&context);
        if(err!=HHSM_OK) return false;
        hhsm_pkcs11_config_t config;
        hhsm_pkcs11_config_init(&config);
        config.module_path=module_path;
        err=hhsm_pkcs11_provider_create(context,&config,&provider);
        if(err!=HHSM_OK)
        {
            hhsm_context_destroy(context);
            context=NULL;
            return false;
        }
        return true;
    }
};

static bool open_session_slot(hhsm_provider_t *provider,hhsm_slot_id_t slot_id,bool rw,hhsm_session_t **out_session)
{
    hhsm_session_open_params_t params;
    hhsm_session_open_params_init(&params);
    params.slot_id=slot_id;
    params.flags=rw?HHSM_SESSION_FLAG_READ_WRITE:0U;
    return hhsm_session_open(provider,&params,out_session)==HHSM_OK;
}

static bool login_user(hhsm_session_t *session,const char *pin)
{
    return hhsm_session_login(session,HHSM_ROLE_USER,(const uint8_t *)pin,strlen(pin))==HHSM_OK;
}

static bool login_so(hhsm_session_t *session,const char *pin)
{
    return hhsm_session_login(session,HHSM_ROLE_SO,(const uint8_t *)pin,strlen(pin))==HHSM_OK;
}

static hhsm_error_t import_secret(hhsm_session_t *session,hhsm_mechanism_t algorithm,uint32_t usage,
        const hhsm_mechanism_t *allowed,uint32_t allowed_count,const char *label,
        const uint8_t *material,size_t material_length,uint32_t flags,hhsm_object_t **out_object)
{
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    tmpl.flags=flags;
    tmpl.allowed_mechanism_count=allowed_count;
    for(uint32_t i=0U;i<allowed_count;i++) tmpl.allowed_mechanisms[i]=allowed[i];
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.material=material;
    tmpl.material_length=material_length;
    return hhsm_object_import(session,&tmpl,out_object);
}

static hhsm_error_t generate_object(hhsm_session_t *session,hhsm_object_class_t object_class,hhsm_mechanism_t algorithm,
        uint32_t usage,const hhsm_mechanism_t *allowed,uint32_t allowed_count,const char *label,
        const hhsm_mechanism_params_t *parameters,uint32_t flags,hhsm_object_t **out_object)
{
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=object_class;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    tmpl.flags=flags;
    tmpl.allowed_mechanism_count=allowed_count;
    for(uint32_t i=0U;i<allowed_count;i++) tmpl.allowed_mechanisms[i]=allowed[i];
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.parameters=parameters;
    return hhsm_object_generate(session,&tmpl,out_object);
}

static hhsm_error_t use_simple(hhsm_object_t *object,hhsm_operation_kind_t kind,hhsm_mechanism_t mechanism,
        const hhsm_mechanism_params_t *parameters,
        const uint8_t *input,size_t input_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    if(parameters!=NULL) params=*parameters;
    params.mechanism=mechanism;
    params.kind=kind;
    hhsm_object_operation_request_t request;
    hhsm_object_operation_request_init(&request);
    request.kind=kind;
    request.mechanism=mechanism;
    request.parameters=&params;
    request.input=input;
    request.input_length=input_length;
    request.output=output;
    request.output_capacity=output_capacity;
    request.output_length=output_length;
    return hhsm_object_use(object,&request);
}

static bool destroy_object(hhsm_object_t **object)
{
    if(object==NULL || *object==NULL) return true;
    hhsm_error_t destroy_err=hhsm_object_destroy(*object);
    hhsm_error_t close_err=hhsm_object_close(*object);
    *object=NULL;
    return destroy_err==HHSM_OK && close_err==HHSM_OK;
}

static bool has_mechanism(hhsm_provider_t *provider,hhsm_mechanism_t mechanism)
{
    bool supported=false;
    if(hhsm_provider_has_mechanism(provider,mechanism,&supported)!=HHSM_OK) return false;
    return supported;
}

static void report_mechanism(hhsm_provider_t *provider,hhsm_mechanism_t mechanism,const char *name)
{
    bool supported=false;
    hhsm_error_t err=hhsm_provider_has_mechanism(provider,mechanism,&supported);
    printf("  mechanism %-22s : %s (err=%d)\r\n",name,
            (err==HHSM_OK && supported)?"supported":"not-supported",(int)err);
}

static bool test_objects(RealEnv &env,const char *suffix)
{
    g_stage="objects";
    char label[64];
    make_label(label,sizeof(label),"RealData_",suffix);
    const uint8_t material[]="pkcs11 real data object";
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.id[0]=0x51U;
    tmpl.id[1]=0x52U;
    tmpl.id_length=2U;
    tmpl.material=material;
    tmpl.material_length=sizeof(material);
    hhsm_object_t *data_object=NULL;
    CHECK(hhsm_object_create(env.session,&tmpl,&data_object)==HHSM_OK);
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(data_object,&attrs)==HHSM_OK);
    CHECK(attrs.object_id!=0U);
    CHECK(attrs.object_class==HHSM_OBJECT_CLASS_DATA);
    CHECK(attrs.material_length==sizeof(material));
    CHECK(strcmp(attrs.label,label)==0);
    CHECK(attrs.id_length==2U && attrs.id[0]==0x51U && attrs.id[1]==0x52U);
    uint8_t exported[64];
    size_t exported_len=0U;
    CHECK(hhsm_object_export(data_object,exported,sizeof(exported),&exported_len)==HHSM_OK);
    CHECK(exported_len==sizeof(material));
    CHECK(memcmp(exported,material,sizeof(material))==0);

    hhsm_object_find_params_t filter;
    hhsm_object_find_params_init(&filter);
    filter.match_flags=HHSM_OBJECT_FIND_MATCH_CLASS|HHSM_OBJECT_FIND_MATCH_LABEL|HHSM_OBJECT_FIND_MATCH_ID;
    filter.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(filter.label,sizeof(filter.label),"%s",label);
    filter.id[0]=0x51U;
    filter.id[1]=0x52U;
    filter.id_length=2U;
    hhsm_object_id_t ids[8]={0};
    size_t count=8U;
    CHECK(hhsm_object_find(env.session,&filter,ids,&count)==HHSM_OK);
    CHECK(count==1U && ids[0]==attrs.object_id);
    filter.label[0]='X';
    count=8U;
    CHECK(hhsm_object_find(env.session,&filter,ids,&count)==HHSM_OK);
    CHECK(count==0U);

    hhsm_object_t *opened=NULL;
    CHECK(hhsm_object_open(env.session,attrs.object_id,&opened)==HHSM_OK);
    CHECK(opened!=NULL && opened!=data_object);
    CHECK(hhsm_object_export(opened,exported,sizeof(exported),&exported_len)==HHSM_OK);
    CHECK(exported_len==sizeof(material) && memcmp(exported,material,sizeof(material))==0);
    CHECK(hhsm_object_close(opened)==HHSM_OK);

    hhsm_object_update_params_t update;
    hhsm_object_update_params_init(&update);
    update.update_mask=HHSM_OBJECT_UPDATE_LABEL;
    make_label(update.label,sizeof(update.label),"RealDataRenamed_",suffix);
    CHECK(hhsm_object_update_attributes(data_object,&update,&attrs)==HHSM_OK);
    CHECK(strcmp(attrs.label,update.label)==0);
    CHECK(attrs.generation>=2U);
    CHECK(hhsm_object_destroy(data_object)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(data_object,&attrs)==HHSM_ERR_INVALID_HANDLE);
    CHECK(hhsm_object_close(data_object)==HHSM_OK);
    opened=NULL;
    CHECK(hhsm_object_open(env.session,attrs.object_id,&opened)==HHSM_ERR_INVALID_ARGUMENT ||
          hhsm_object_open(env.session,attrs.object_id,&opened)==HHSM_ERR_NOT_FOUND);
    if(opened!=NULL) (void)hhsm_object_close(opened);
    return true;
}

static bool test_digest_mac_random(RealEnv &env)
{
    g_stage="digest";
    if(!has_mechanism(env.provider,HHSM_MECH_SHA256))
    {
        printf("  skip digest SHA256: module does not declare it\r\n");
    }
    else
    {
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_SHA256;
        params.kind=HHSM_OPERATION_KIND_DIGEST;
        const uint8_t message[]={'a','b','c'};
        static const uint8_t expected_sha256[32]={
            0xBA,0x78,0x16,0xBF,0x8F,0x01,0xCF,0xEA,
            0x41,0x41,0x40,0xDE,0x5D,0xAE,0x22,0x23,
            0xB0,0x03,0x61,0xA3,0x96,0x17,0x7A,0x9C,
            0xB4,0x10,0xFF,0x61,0xF2,0x00,0x15,0xAD
        };
        uint8_t digest[64];
        size_t digest_len=0U;
        hhsm_mechanism_operation_t *op=NULL;
        CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_update(op,message,1U,NULL,0U,NULL)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_update(op,message+1U,2U,NULL,0U,NULL)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_final(op,digest,sizeof(digest),&digest_len)==HHSM_OK);
        CHECK(digest_len==sizeof(expected_sha256));
        CHECK(memcmp(digest,expected_sha256,sizeof(expected_sha256))==0);
        CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    }

    g_stage="hmac";
    if(!has_mechanism(env.provider,HHSM_MECH_HMAC_SHA256))
    {
        printf("  skip HMAC-SHA256: module does not declare it\r\n");
    }
    else
    {
        const hhsm_mechanism_t hmac_allowed[1]={HHSM_MECH_HMAC_SHA256};
        uint8_t key_material[131];
        memset(key_material,0xAA,sizeof(key_material));
        hhsm_object_t *hmac_key=NULL;
        CHECK(import_secret(env.session,HHSM_MECH_HMAC_SHA256,
                HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_VERIFY,
                hmac_allowed,1U,"RealHmacSha256",key_material,sizeof(key_material),0U,&hmac_key)==HHSM_OK);
        static const uint8_t message[]="Test Using Larger Than Block-Size Key - Hash Key First";
        static const uint8_t expected_hmac[32]={
            0x60,0xE4,0x31,0x59,0x1E,0xE0,0xB6,0x7F,
            0x0D,0x8A,0x26,0xAA,0xCB,0xF5,0xB7,0x7F,
            0x8E,0x0B,0xC6,0x21,0x37,0x28,0xC5,0x14,
            0x05,0x46,0x04,0x0F,0x0E,0xE3,0x7F,0x54
        };
        uint8_t mac[64];
        size_t mac_len=0U;
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_HMAC_SHA256;
        params.kind=HHSM_OPERATION_KIND_SIGN;
        CHECK(use_simple(hmac_key,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_HMAC_SHA256,&params,
                message,sizeof(message)-1U,mac,sizeof(mac),&mac_len)==HHSM_OK);
        CHECK(mac_len==sizeof(expected_hmac));
        CHECK(memcmp(mac,expected_hmac,sizeof(expected_hmac))==0);
        hhsm_mechanism_params_t verify_params;
        hhsm_mechanism_params_init(&verify_params);
        verify_params.mechanism=HHSM_MECH_HMAC_SHA256;
        verify_params.kind=HHSM_OPERATION_KIND_VERIFY;
        verify_params.tag=mac;
        verify_params.tag_length=mac_len;
        size_t verify_len=0U;
        CHECK(use_simple(hmac_key,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_HMAC_SHA256,&verify_params,
                message,sizeof(message)-1U,NULL,0U,&verify_len)==HHSM_OK);
        uint8_t bad_mac[32];
        memcpy(bad_mac,mac,sizeof(bad_mac));
        bad_mac[0]^=0x01U;
        verify_params.tag=bad_mac;
        CHECK(use_simple(hmac_key,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_HMAC_SHA256,&verify_params,
                message,sizeof(message)-1U,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);
        CHECK(destroy_object(&hmac_key));
    }

    g_stage="random";
    {
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_RANDOM;
        params.kind=HHSM_OPERATION_KIND_RANDOM;
        params.output_length=32U;
        uint8_t random_a[32];
        uint8_t random_b[32];
        size_t random_len=0U;
        memset(random_a,0,sizeof(random_a));
        memset(random_b,0,sizeof(random_b));
        hhsm_mechanism_operation_t *op=NULL;
        CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_final(op,random_a,sizeof(random_a),&random_len)==HHSM_OK);
        CHECK(random_len==sizeof(random_a));
        CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_final(op,random_b,sizeof(random_b),&random_len)==HHSM_OK);
        CHECK(random_len==sizeof(random_b));
        CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
        bool nonzero=false;
        for(size_t i=0U;i<sizeof(random_a);i++) if(random_a[i]!=0U) nonzero=true;
        CHECK(nonzero);
        CHECK(memcmp(random_a,random_b,sizeof(random_a))!=0);
    }
    return true;
}

static bool test_symmetric(RealEnv &env)
{
    g_stage="aes-gcm";
    if(!has_mechanism(env.provider,HHSM_MECH_AES_GCM))
    {
        printf("  skip AES-GCM: module does not declare it\r\n");
    }
    else
    {
        const hhsm_mechanism_t gcm_allowed[1]={HHSM_MECH_AES_GCM};
        const uint8_t zero_key[16]={0};
        const uint8_t gcm_nonce[12]={0};
        const uint8_t gcm_plain[16]={0};
        static const uint8_t expected_cipher[16]={
            0x03,0x88,0xDA,0xCE,0x60,0xB6,0xA3,0x92,
            0xF3,0x28,0xC2,0xB9,0x71,0xB2,0xFE,0x78
        };
        static const uint8_t expected_tag[16]={
            0xAB,0x6E,0x47,0xD4,0x2C,0xEC,0x13,0xBD,
            0xF5,0x3A,0x67,0xB2,0x12,0x57,0xBD,0xDF
        };
        hhsm_object_t *gcm_key=NULL;
        CHECK(import_secret(env.session,HHSM_MECH_AES_GCM,
                HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
                gcm_allowed,1U,"RealAesGcm",zero_key,sizeof(zero_key),0U,&gcm_key)==HHSM_OK);
        hhsm_object_attributes_t attrs;
        CHECK(hhsm_object_get_attributes(gcm_key,&attrs)==HHSM_OK);
        CHECK((attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
        CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
        uint8_t not_exported[32];
        size_t not_exported_len=0U;
        CHECK(hhsm_object_export(gcm_key,not_exported,sizeof(not_exported),&not_exported_len)==HHSM_ERR_POLICY);
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_AES_GCM;
        params.kind=HHSM_OPERATION_KIND_ENCRYPT;
        params.nonce=gcm_nonce;
        params.nonce_length=sizeof(gcm_nonce);
        uint8_t ciphertext[32];
        uint8_t tag[16];
        size_t cipher_len=0U;
        size_t tag_len=0U;
        params.tag_out=tag;
        params.tag_out_capacity=sizeof(tag);
        params.tag_out_length=&tag_len;
        CHECK(use_simple(gcm_key,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_GCM,&params,
                gcm_plain,sizeof(gcm_plain),ciphertext,sizeof(ciphertext),&cipher_len)==HHSM_OK);
        CHECK(cipher_len==sizeof(gcm_plain));
        CHECK(tag_len==sizeof(expected_tag));
        CHECK(memcmp(ciphertext,expected_cipher,sizeof(expected_cipher))==0);
        CHECK(memcmp(tag,expected_tag,sizeof(expected_tag))==0);

        const uint8_t aad[]="additional-data";
        const uint8_t plain[]="pkcs11 real aes gcm message";
        size_t plain_len=sizeof(plain)-1U;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_AES_GCM;
        params.kind=HHSM_OPERATION_KIND_ENCRYPT;
        params.nonce=gcm_nonce;
        params.nonce_length=sizeof(gcm_nonce);
        params.aad=aad;
        params.aad_length=sizeof(aad)-1U;
        params.tag_out=tag;
        params.tag_out_capacity=sizeof(tag);
        params.tag_out_length=&tag_len;
        CHECK(use_simple(gcm_key,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_GCM,&params,
                plain,plain_len,ciphertext,sizeof(ciphertext),&cipher_len)==HHSM_OK);
        CHECK(cipher_len==plain_len);
        CHECK(tag_len==sizeof(tag));
        uint8_t decrypted[64];
        size_t decrypted_len=0U;
        hhsm_mechanism_params_t dec_params;
        hhsm_mechanism_params_init(&dec_params);
        dec_params.mechanism=HHSM_MECH_AES_GCM;
        dec_params.kind=HHSM_OPERATION_KIND_DECRYPT;
        dec_params.nonce=gcm_nonce;
        dec_params.nonce_length=sizeof(gcm_nonce);
        dec_params.aad=aad;
        dec_params.aad_length=sizeof(aad)-1U;
        dec_params.tag=tag;
        dec_params.tag_length=tag_len;
        CHECK(use_simple(gcm_key,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_GCM,&dec_params,
                ciphertext,cipher_len,decrypted,sizeof(decrypted),&decrypted_len)==HHSM_OK);
        CHECK(decrypted_len==plain_len && memcmp(decrypted,plain,plain_len)==0);
        uint8_t bad_tag[16];
        memcpy(bad_tag,tag,sizeof(bad_tag));
        bad_tag[0]^=0x01U;
        dec_params.tag=bad_tag;
        memset(decrypted,0xAA,sizeof(decrypted));
        CHECK(use_simple(gcm_key,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_GCM,&dec_params,
                ciphertext,cipher_len,decrypted,sizeof(decrypted),&decrypted_len)==HHSM_ERR_AUTHENTICATION);
        CHECK(decrypted_len==0U);
        for(size_t i=0U;i<sizeof(decrypted);i++) CHECK(decrypted[i]==0U);

        /* 分段GCM经适配层缓冲后一次性调用模块。 */
        uint8_t stream_tag[16];
        size_t stream_tag_len=0U;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_AES_GCM;
        params.kind=HHSM_OPERATION_KIND_ENCRYPT;
        params.nonce=gcm_nonce;
        params.nonce_length=sizeof(gcm_nonce);
        params.aad=aad;
        params.aad_length=sizeof(aad)-1U;
        params.tag_out=stream_tag;
        params.tag_out_capacity=sizeof(stream_tag);
        params.tag_out_length=&stream_tag_len;
        hhsm_mechanism_operation_t *op=NULL;
        CHECK(hhsm_mechanism_operation_open(env.session,gcm_key,&params,&op)==HHSM_OK);
        size_t part1=0U,part2=0U,split=plain_len/2U;
        CHECK(hhsm_mechanism_operation_update(op,plain,split,NULL,0U,&part1)==HHSM_OK);
        CHECK(part1==0U);
        CHECK(hhsm_mechanism_operation_update(op,plain+split,plain_len-split,NULL,0U,&part2)==HHSM_OK);
        CHECK(part2==0U);
        CHECK(hhsm_mechanism_operation_final(op,ciphertext,sizeof(ciphertext),&cipher_len)==HHSM_OK);
        CHECK(cipher_len==plain_len);
        CHECK(stream_tag_len==sizeof(stream_tag));
        hhsm_mechanism_params_init(&dec_params);
        dec_params.mechanism=HHSM_MECH_AES_GCM;
        dec_params.kind=HHSM_OPERATION_KIND_DECRYPT;
        dec_params.nonce=gcm_nonce;
        dec_params.nonce_length=sizeof(gcm_nonce);
        dec_params.aad=aad;
        dec_params.aad_length=sizeof(aad)-1U;
        dec_params.tag=stream_tag;
        dec_params.tag_length=stream_tag_len;
        CHECK(hhsm_mechanism_operation_open(env.session,gcm_key,&dec_params,&op)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_update(op,ciphertext,split,NULL,0U,NULL)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_update(op,ciphertext+split,cipher_len-split,NULL,0U,NULL)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_final(op,decrypted,sizeof(decrypted),&decrypted_len)==HHSM_OK);
        CHECK(decrypted_len==plain_len && memcmp(decrypted,plain,plain_len)==0);
        CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
        CHECK(destroy_object(&gcm_key));
    }

    g_stage="aes-cbc";
    if(!has_mechanism(env.provider,HHSM_MECH_AES_CBC))
    {
        printf("  skip AES-CBC: module does not declare it\r\n");
    }
    else
    {
        const hhsm_mechanism_t cbc_allowed[1]={HHSM_MECH_AES_CBC};
        const uint8_t key_material[32]={
            0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,
            0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x1A,0x1B,0x1C,0x1D,0x1E,0x1F
        };
        const uint8_t iv[16]={0};
        uint8_t plain[32];
        memset(plain,0x5A,sizeof(plain));
        hhsm_object_t *cbc_key=NULL;
        CHECK(import_secret(env.session,HHSM_MECH_AES_CBC,
                HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
                cbc_allowed,1U,"RealAesCbc",key_material,sizeof(key_material),0U,&cbc_key)==HHSM_OK);
        uint8_t cipher[48];
        uint8_t decrypted[48];
        size_t cipher_len=0U,decrypted_len=0U;
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_AES_CBC;
        params.kind=HHSM_OPERATION_KIND_ENCRYPT;
        params.iv=iv;
        params.iv_length=sizeof(iv);
        hhsm_mechanism_operation_t *op=NULL;
        CHECK(hhsm_mechanism_operation_open(env.session,cbc_key,&params,&op)==HHSM_OK);
        size_t out1=0U,out2=0U,final_len=0U;
        CHECK(hhsm_mechanism_operation_update(op,plain,16U,cipher,16U,&out1)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_update(op,plain+16U,16U,cipher+out1,sizeof(cipher)-out1,&out2)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_final(op,cipher+out1+out2,sizeof(cipher)-out1-out2,&final_len)==HHSM_OK);
        cipher_len=out1+out2+final_len;
        CHECK(cipher_len==sizeof(plain));
        CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_AES_CBC;
        params.kind=HHSM_OPERATION_KIND_DECRYPT;
        params.iv=iv;
        params.iv_length=sizeof(iv);
        CHECK(use_simple(cbc_key,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_CBC,&params,
                cipher,cipher_len,decrypted,sizeof(decrypted),&decrypted_len)==HHSM_OK);
        CHECK(decrypted_len==sizeof(plain) && memcmp(decrypted,plain,sizeof(plain))==0);
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_AES_CBC;
        params.kind=HHSM_OPERATION_KIND_ENCRYPT;
        params.iv=iv;
        params.iv_length=sizeof(iv);
        CHECK(hhsm_mechanism_operation_open(env.session,cbc_key,&params,&op)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_update(op,plain,15U,cipher,16U,&out1)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_final(op,cipher+out1,16U-out1,&final_len)==HHSM_ERR_INVALID_ARGUMENT);
        CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
        CHECK(destroy_object(&cbc_key));
    }

    g_stage="aes-ctr";
    if(!has_mechanism(env.provider,HHSM_MECH_AES_CTR))
    {
        printf("  skip AES-CTR: module does not declare it\r\n");
    }
    else
    {
        const hhsm_mechanism_t ctr_allowed[1]={HHSM_MECH_AES_CTR};
        const uint8_t key_material[16]={
            0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x1A,0x1B,0x1C,0x1D,0x1E,0x1F
        };
        const uint8_t iv[16]={0};
        const uint8_t plain[]="AES CTR stream bytes";
        size_t plain_len=sizeof(plain)-1U;
        hhsm_object_t *ctr_key=NULL;
        CHECK(import_secret(env.session,HHSM_MECH_AES_CTR,
                HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
                ctr_allowed,1U,"RealAesCtr",key_material,sizeof(key_material),0U,&ctr_key)==HHSM_OK);
        uint8_t cipher[64];
        uint8_t decrypted[64];
        size_t cipher_len=0U,decrypted_len=0U;
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_AES_CTR;
        params.kind=HHSM_OPERATION_KIND_ENCRYPT;
        params.iv=iv;
        params.iv_length=sizeof(iv);
        CHECK(use_simple(ctr_key,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_CTR,&params,
                plain,plain_len,cipher,sizeof(cipher),&cipher_len)==HHSM_OK);
        CHECK(cipher_len==plain_len);
        params.kind=HHSM_OPERATION_KIND_DECRYPT;
        CHECK(use_simple(ctr_key,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_CTR,&params,
                cipher,cipher_len,decrypted,sizeof(decrypted),&decrypted_len)==HHSM_OK);
        CHECK(decrypted_len==plain_len && memcmp(decrypted,plain,plain_len)==0);
        CHECK(destroy_object(&ctr_key));
    }

    g_stage="aes-ccm";
    if(!has_mechanism(env.provider,HHSM_MECH_AES_CCM))
    {
        printf("  skip AES-CCM: module does not declare it\r\n");
    }
    else
    {
        const hhsm_mechanism_t ccm_allowed[1]={HHSM_MECH_AES_CCM};
        const uint8_t key_material[16]={
            0x20,0x21,0x22,0x23,0x24,0x25,0x26,0x27,0x28,0x29,0x2A,0x2B,0x2C,0x2D,0x2E,0x2F
        };
        const uint8_t nonce[12]={1,2,3,4,5,6,7,8,9,10,11,12};
        const uint8_t aad[]="ccm-aad";
        const uint8_t plain[]="AES CCM message";
        size_t plain_len=sizeof(plain)-1U;
        hhsm_object_t *ccm_key=NULL;
        CHECK(import_secret(env.session,HHSM_MECH_AES_CCM,
                HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
                ccm_allowed,1U,"RealAesCcm",key_material,sizeof(key_material),0U,&ccm_key)==HHSM_OK);
        uint8_t cipher[64];
        uint8_t decrypted[64];
        uint8_t tag[16];
        size_t cipher_len=0U,decrypted_len=0U,tag_len=0U;
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_AES_CCM;
        params.kind=HHSM_OPERATION_KIND_ENCRYPT;
        params.nonce=nonce;
        params.nonce_length=sizeof(nonce);
        params.aad=aad;
        params.aad_length=sizeof(aad)-1U;
        params.tag_out=tag;
        params.tag_out_capacity=sizeof(tag);
        params.tag_out_length=&tag_len;
        CHECK(use_simple(ccm_key,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_CCM,&params,
                plain,plain_len,cipher,sizeof(cipher),&cipher_len)==HHSM_OK);
        CHECK(cipher_len==plain_len);
        CHECK(tag_len==sizeof(tag));
        hhsm_mechanism_params_t dec_params;
        hhsm_mechanism_params_init(&dec_params);
        dec_params.mechanism=HHSM_MECH_AES_CCM;
        dec_params.kind=HHSM_OPERATION_KIND_DECRYPT;
        dec_params.nonce=nonce;
        dec_params.nonce_length=sizeof(nonce);
        dec_params.aad=aad;
        dec_params.aad_length=sizeof(aad)-1U;
        dec_params.tag=tag;
        dec_params.tag_length=tag_len;
        CHECK(use_simple(ccm_key,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_CCM,&dec_params,
                cipher,cipher_len,decrypted,sizeof(decrypted),&decrypted_len)==HHSM_OK);
        CHECK(decrypted_len==plain_len && memcmp(decrypted,plain,plain_len)==0);
        CHECK(destroy_object(&ccm_key));
    }

    g_stage="aes-key-wrap";
    if(!has_mechanism(env.provider,HHSM_MECH_AES_KEY_WRAP))
    {
        printf("  skip AES key wrap: module does not declare it\r\n");
    }
    else
    {
        const hhsm_mechanism_t wrap_allowed[1]={HHSM_MECH_AES_KEY_WRAP};
        const hhsm_mechanism_t data_allowed[1]={HHSM_MECH_AES_GCM};
        const uint8_t kek_material[32]={
            0x30,0x31,0x32,0x33,0x34,0x35,0x36,0x37,0x38,0x39,0x3A,0x3B,0x3C,0x3D,0x3E,0x3F,
            0x40,0x41,0x42,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4A,0x4B,0x4C,0x4D,0x4E,0x4F
        };
        const uint8_t target_material[16]={
            0x50,0x51,0x52,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5A,0x5B,0x5C,0x5D,0x5E,0x5F
        };
        hhsm_object_t *kek=NULL;
        hhsm_object_t *target=NULL;
        CHECK(import_secret(env.session,HHSM_MECH_AES_KEY_WRAP,HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP,
                wrap_allowed,1U,"RealKek",kek_material,sizeof(kek_material),0U,&kek)==HHSM_OK);
        CHECK(import_secret(env.session,HHSM_MECH_AES_GCM,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,
                data_allowed,1U,"RealWrappedKey",target_material,sizeof(target_material),
                HHSM_OBJECT_FLAG_EXTRACTABLE,&target)==HHSM_OK);
        uint8_t wrapped[128];
        size_t wrapped_len=0U;
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_AES_KEY_WRAP;
        CHECK(hhsm_object_wrap_key_ex(kek,target,&params,wrapped,sizeof(wrapped),&wrapped_len)==HHSM_OK);
        CHECK(wrapped_len>24U);
        hhsm_object_template_t unwrap_tmpl;
        hhsm_object_template_init(&unwrap_tmpl);
        unwrap_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
        unwrap_tmpl.flags=HHSM_OBJECT_FLAG_EXTRACTABLE;
        unwrap_tmpl.algorithm=HHSM_MECH_AES_GCM;
        unwrap_tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
        unwrap_tmpl.allowed_mechanism_count=1U;
        unwrap_tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_GCM;
        unwrap_tmpl.material_length=sizeof(target_material);
        snprintf(unwrap_tmpl.label,sizeof(unwrap_tmpl.label),"RealWrappedKey");
        hhsm_object_t *unwrapped=NULL;
        CHECK(hhsm_object_unwrap_key_ex(kek,&params,&unwrap_tmpl,wrapped,wrapped_len,&unwrapped)==HHSM_OK);
        const uint8_t nonce[12]={0};
        const uint8_t plain[]="wrapped key check";
        size_t plain_len=sizeof(plain)-1U;
        uint8_t cipher[64];
        uint8_t decrypted[64];
        uint8_t tag[16];
        size_t cipher_len=0U,decrypted_len=0U,tag_len=0U;
        hhsm_mechanism_params_t enc;
        hhsm_mechanism_params_init(&enc);
        enc.mechanism=HHSM_MECH_AES_GCM;
        enc.kind=HHSM_OPERATION_KIND_ENCRYPT;
        enc.nonce=nonce;
        enc.nonce_length=sizeof(nonce);
        enc.tag_out=tag;
        enc.tag_out_capacity=sizeof(tag);
        enc.tag_out_length=&tag_len;
        CHECK(use_simple(target,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_GCM,&enc,
                plain,plain_len,cipher,sizeof(cipher),&cipher_len)==HHSM_OK);
        hhsm_mechanism_params_t dec;
        hhsm_mechanism_params_init(&dec);
        dec.mechanism=HHSM_MECH_AES_GCM;
        dec.kind=HHSM_OPERATION_KIND_DECRYPT;
        dec.nonce=nonce;
        dec.nonce_length=sizeof(nonce);
        dec.tag=tag;
        dec.tag_length=tag_len;
        CHECK(use_simple(unwrapped,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_GCM,&dec,
                cipher,cipher_len,decrypted,sizeof(decrypted),&decrypted_len)==HHSM_OK);
        CHECK(decrypted_len==plain_len && memcmp(decrypted,plain,plain_len)==0);
        unsigned char bad[128];
        memset(bad,0,sizeof(bad));
        memcpy(bad,wrapped,wrapped_len);
        bad[wrapped_len-1U]^=0x01U;
        hhsm_object_t *bad_unwrapped=NULL;
        CHECK(hhsm_object_unwrap_key_ex(kek,&params,&unwrap_tmpl,bad,wrapped_len,&bad_unwrapped)==HHSM_ERR_AUTHENTICATION);
        CHECK(bad_unwrapped==NULL);
        CHECK(destroy_object(&unwrapped));
        CHECK(destroy_object(&target));
        CHECK(destroy_object(&kek));
    }
    return true;
}

static bool test_rsa(RealEnv &env,const char *suffix)
{
    g_stage="rsa";
    if(!has_mechanism(env.provider,HHSM_MECH_RSA_PKCS1_V15) ||
            !has_mechanism(env.provider,HHSM_MECH_RSA_PSS) ||
            !has_mechanism(env.provider,HHSM_MECH_RSA_OAEP))
    {
        printf("  skip RSA: module does not declare required mechanisms\r\n");
        return true;
    }
    const hhsm_mechanism_t rsa_allowed[4]={
        HHSM_MECH_RSA_PKCS1_V15,HHSM_MECH_RSA_PSS,HHSM_MECH_RSA_OAEP,HHSM_MECH_RSA_RSASVE
    };
    hhsm_mechanism_params_t gen_params;
    hhsm_mechanism_params_init(&gen_params);
    gen_params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    gen_params.key_bits=2048U;
    gen_params.public_exponent=65537U;
    char priv_label[64];
    char pub_label[64];
    make_label(priv_label,sizeof(priv_label),"RealRsaPriv_",suffix);
    make_label(pub_label,sizeof(pub_label),"RealRsaPub_",suffix);
    hhsm_object_t *rsa_priv=NULL;
    g_stage="rsa-generate";
    hhsm_error_t gen_err=generate_object(env.session,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_RSA_PKCS1_V15,
            HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT,rsa_allowed,4U,priv_label,
            &gen_params,0U,&rsa_priv);
    if(gen_err==HHSM_ERR_NOT_SUPPORTED)
    {
        printf("  skip RSA keypair generation: module does not support it\r\n");
        return true;
    }
    CHECK(gen_err==HHSM_OK);
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(rsa_priv,&attrs)==HHSM_OK);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);

    g_stage="rsa-export-public";
    uint8_t public_blob[4096];
    size_t public_blob_len=sizeof(public_blob);
    CHECK(hhsm_object_export_public_key(rsa_priv,public_blob,sizeof(public_blob),&public_blob_len)==HHSM_OK);
    CHECK(public_blob_len>0U && memcmp(public_blob,"HHSK",4U)==0);
    hhsm_object_template_t pub_tmpl;
    hhsm_object_template_init(&pub_tmpl);
    pub_tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    pub_tmpl.algorithm=HHSM_MECH_RSA_PKCS1_V15;
    pub_tmpl.usage=HHSM_OBJECT_USAGE_VERIFY|HHSM_OBJECT_USAGE_ENCRYPT;
    pub_tmpl.allowed_mechanism_count=4U;
    for(size_t i=0U;i<4U;i++) pub_tmpl.allowed_mechanisms[i]=rsa_allowed[i];
    snprintf(pub_tmpl.label,sizeof(pub_tmpl.label),"%s",pub_label);
    pub_tmpl.material=public_blob;
    pub_tmpl.material_length=public_blob_len;
    hhsm_object_t *rsa_pub=NULL;
    CHECK(hhsm_object_import(env.session,&pub_tmpl,&rsa_pub)==HHSM_OK);

    g_stage="rsa-pkcs1-sign";
    const uint8_t message[]="RSA real module message";
    size_t message_len=sizeof(message)-1U;
    uint8_t signature[512];
    size_t signature_len=0U;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    params.hash=HHSM_HASH_SHA256;
    CHECK(use_simple(rsa_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_RSA_PKCS1_V15,&params,
            message,message_len,signature,sizeof(signature),&signature_len)==HHSM_OK);
    CHECK(signature_len==256U);
    hhsm_mechanism_params_t verify_params;
    hhsm_mechanism_params_init(&verify_params);
    verify_params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    verify_params.kind=HHSM_OPERATION_KIND_VERIFY;
    verify_params.hash=HHSM_HASH_SHA256;
    verify_params.tag=signature;
    verify_params.tag_length=signature_len;
    size_t verify_len=0U;
    CHECK(use_simple(rsa_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_RSA_PKCS1_V15,&verify_params,
            message,message_len,NULL,0U,&verify_len)==HHSM_OK);
    uint8_t tampered_sig[512];
    memcpy(tampered_sig,signature,signature_len);
    tampered_sig[signature_len/2U]^=0x01U;
    verify_params.tag=tampered_sig;
    CHECK(use_simple(rsa_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_RSA_PKCS1_V15,&verify_params,
            message,message_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);

    g_stage="rsa-pss-sign";
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_PSS;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    params.hash=HHSM_HASH_SHA256;
    params.mgf_hash=HHSM_HASH_SHA256;
    params.flags=HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT;
    params.pss_salt_length=16U;
    CHECK(use_simple(rsa_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_RSA_PSS,&params,
            message,message_len,signature,sizeof(signature),&signature_len)==HHSM_OK);
    hhsm_mechanism_params_init(&verify_params);
    verify_params.mechanism=HHSM_MECH_RSA_PSS;
    verify_params.kind=HHSM_OPERATION_KIND_VERIFY;
    verify_params.hash=HHSM_HASH_SHA256;
    verify_params.mgf_hash=HHSM_HASH_SHA256;
    verify_params.flags=HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT;
    verify_params.pss_salt_length=16U;
    verify_params.tag=signature;
    verify_params.tag_length=signature_len;
    CHECK(use_simple(rsa_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_RSA_PSS,&verify_params,
            message,message_len,NULL,0U,&verify_len)==HHSM_OK);
    verify_params.pss_salt_length=8U;
    CHECK(use_simple(rsa_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_RSA_PSS,&verify_params,
            message,message_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);

    g_stage="rsa-oaep";
    const uint8_t secret[]="rsa real secret";
    size_t secret_len=sizeof(secret)-1U;
    uint8_t ciphertext[512];
    uint8_t plaintext[512];
    size_t ciphertext_len=0U,plaintext_len=0U;
    const uint8_t label[]="oaep-label";
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_OAEP;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.hash=HHSM_HASH_SHA256;
    params.label=label;
    params.label_length=sizeof(label)-1U;
    hhsm_error_t oaep_err=use_simple(rsa_pub,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_RSA_OAEP,&params,
            secret,secret_len,ciphertext,sizeof(ciphertext),&ciphertext_len);
    if(oaep_err!=HHSM_OK)
    {
        if(oaep_err==HHSM_ERR_INVALID_ARGUMENT || oaep_err==HHSM_ERR_NOT_SUPPORTED ||
                oaep_err==HHSM_ERR_POLICY)
        {
            printf("  skip OAEP SHA256/label: module rejected parameters (err=%d)\r\n",(int)oaep_err);
        }
        else
        {
            CHECK(oaep_err==HHSM_OK);
        }
    }
    else
    {
        CHECK(ciphertext_len==256U);
        hhsm_mechanism_params_t dec_params;
        hhsm_mechanism_params_init(&dec_params);
        dec_params.mechanism=HHSM_MECH_RSA_OAEP;
        dec_params.kind=HHSM_OPERATION_KIND_DECRYPT;
        dec_params.hash=HHSM_HASH_SHA256;
        dec_params.label=label;
        dec_params.label_length=sizeof(label)-1U;
        CHECK(use_simple(rsa_priv,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_RSA_OAEP,&dec_params,
                ciphertext,ciphertext_len,plaintext,sizeof(plaintext),&plaintext_len)==HHSM_OK);
        CHECK(plaintext_len==secret_len && memcmp(plaintext,secret,secret_len)==0);
        dec_params.label=(const uint8_t *)"bad-label";
        dec_params.label_length=9U;
        CHECK(use_simple(rsa_priv,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_RSA_OAEP,&dec_params,
                ciphertext,ciphertext_len,plaintext,sizeof(plaintext),&plaintext_len)==HHSM_ERR_AUTHENTICATION);
        CHECK(plaintext_len==0U);
    }
    hhsm_mechanism_params_t dec_params;

    g_stage="rsa-pkcs1-encrypt";
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    CHECK(use_simple(rsa_pub,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_RSA_PKCS1_V15,&params,
            secret,secret_len,ciphertext,sizeof(ciphertext),&ciphertext_len)==HHSM_OK);
    hhsm_mechanism_params_init(&dec_params);
    dec_params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    dec_params.kind=HHSM_OPERATION_KIND_DECRYPT;
    CHECK(use_simple(rsa_priv,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_RSA_PKCS1_V15,&dec_params,
            ciphertext,ciphertext_len,plaintext,sizeof(plaintext),&plaintext_len)==HHSM_OK);
    CHECK(plaintext_len==secret_len && memcmp(plaintext,secret,secret_len)==0);

    CHECK(destroy_object(&rsa_pub));
    CHECK(destroy_object(&rsa_priv));
    return true;
}

static bool test_ec(RealEnv &env,const char *suffix)
{
    g_stage="ecdsa";
    if(!has_mechanism(env.provider,HHSM_MECH_ECDSA))
    {
        printf("  skip ECDSA: module does not declare it\r\n");
    }
    else
    {
        const hhsm_mechanism_t ecdsa_allowed[1]={HHSM_MECH_ECDSA};
        hhsm_mechanism_params_t gen_params;
        hhsm_mechanism_params_init(&gen_params);
        gen_params.mechanism=HHSM_MECH_ECDSA;
        gen_params.curve=HHSM_CURVE_P256;
        char priv_label[64];
        char pub_label[64];
        make_label(priv_label,sizeof(priv_label),"RealEcPriv_",suffix);
        make_label(pub_label,sizeof(pub_label),"RealEcPub_",suffix);
        hhsm_object_t *ec_priv=NULL;
        hhsm_error_t gen_err=generate_object(env.session,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ECDSA,
                HHSM_OBJECT_USAGE_SIGN,ecdsa_allowed,1U,priv_label,&gen_params,0U,&ec_priv);
        if(gen_err==HHSM_ERR_NOT_SUPPORTED)
        {
            printf("  skip ECDSA keypair generation: module does not support it\r\n");
        }
        else
        {
            CHECK(gen_err==HHSM_OK);
            uint8_t public_blob[512];
            size_t public_blob_len=sizeof(public_blob);
            CHECK(hhsm_object_export_public_key(ec_priv,public_blob,sizeof(public_blob),&public_blob_len)==HHSM_OK);
            CHECK(public_blob_len>0U && memcmp(public_blob,"HHSK",4U)==0);
            hhsm_object_template_t pub_tmpl;
            hhsm_object_template_init(&pub_tmpl);
            pub_tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
            pub_tmpl.algorithm=HHSM_MECH_ECDSA;
            pub_tmpl.usage=HHSM_OBJECT_USAGE_VERIFY;
            pub_tmpl.allowed_mechanism_count=1U;
            pub_tmpl.allowed_mechanisms[0]=HHSM_MECH_ECDSA;
            snprintf(pub_tmpl.label,sizeof(pub_tmpl.label),"%s",pub_label);
            pub_tmpl.material=public_blob;
            pub_tmpl.material_length=public_blob_len;
            hhsm_object_t *ec_pub=NULL;
            CHECK(hhsm_object_import(env.session,&pub_tmpl,&ec_pub)==HHSM_OK);
            const uint8_t message[]="ECDSA real module message";
            size_t message_len=sizeof(message)-1U;
            uint8_t signature[256];
            size_t signature_len=0U;
            hhsm_mechanism_params_t params;
            hhsm_mechanism_params_init(&params);
            params.mechanism=HHSM_MECH_ECDSA;
            params.kind=HHSM_OPERATION_KIND_SIGN;
            params.hash=HHSM_HASH_SHA256;
            params.curve=HHSM_CURVE_P256;
            CHECK(use_simple(ec_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_ECDSA,&params,
                    message,message_len,signature,sizeof(signature),&signature_len)==HHSM_OK);
            CHECK(signature_len>0U && signature[0]==0x30U);
            hhsm_mechanism_params_t verify_params;
            hhsm_mechanism_params_init(&verify_params);
            verify_params.mechanism=HHSM_MECH_ECDSA;
            verify_params.kind=HHSM_OPERATION_KIND_VERIFY;
            verify_params.hash=HHSM_HASH_SHA256;
            verify_params.curve=HHSM_CURVE_P256;
            verify_params.tag=signature;
            verify_params.tag_length=signature_len;
            size_t verify_len=0U;
            CHECK(use_simple(ec_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_ECDSA,&verify_params,
                    message,message_len,NULL,0U,&verify_len)==HHSM_OK);
            uint8_t tampered[256];
            memcpy(tampered,signature,signature_len);
            tampered[signature_len-1U]^=0x01U;
            verify_params.tag=tampered;
            CHECK(use_simple(ec_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_ECDSA,&verify_params,
                    message,message_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);

            hhsm_mechanism_params_init(&params);
            params.mechanism=HHSM_MECH_ECDSA;
            params.kind=HHSM_OPERATION_KIND_SIGN;
            params.hash=HHSM_HASH_SHA256;
            params.curve=HHSM_CURVE_P256;
            params.flags=HHSM_PARAM_FLAG_RAW_SIGNATURE;
            CHECK(use_simple(ec_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_ECDSA,&params,
                    message,message_len,signature,sizeof(signature),&signature_len)==HHSM_OK);
            CHECK(signature_len==64U);
            hhsm_mechanism_params_init(&verify_params);
            verify_params.mechanism=HHSM_MECH_ECDSA;
            verify_params.kind=HHSM_OPERATION_KIND_VERIFY;
            verify_params.hash=HHSM_HASH_SHA256;
            verify_params.curve=HHSM_CURVE_P256;
            verify_params.flags=HHSM_PARAM_FLAG_RAW_SIGNATURE;
            verify_params.tag=signature;
            verify_params.tag_length=signature_len;
            CHECK(use_simple(ec_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_ECDSA,&verify_params,
                    message,message_len,NULL,0U,&verify_len)==HHSM_OK);
            CHECK(destroy_object(&ec_pub));
            CHECK(destroy_object(&ec_priv));
        }

        g_stage="ecdsa-import";
        {
            const uint8_t raw_private[32]={
                0x10,0x21,0x32,0x43,0x54,0x65,0x76,0x87,0x98,0xA9,0xBA,0xCB,0xDC,0xED,0xFE,0x0F,
                0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xAA,0xBB,0xCC,0xDD,0xEE,0xFF,0x01
            };
            hhsm_object_template_t priv_tmpl;
            hhsm_object_template_init(&priv_tmpl);
            priv_tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
            priv_tmpl.algorithm=HHSM_MECH_ECDSA;
            priv_tmpl.usage=HHSM_OBJECT_USAGE_SIGN;
            priv_tmpl.allowed_mechanism_count=1U;
            priv_tmpl.allowed_mechanisms[0]=HHSM_MECH_ECDSA;
            snprintf(priv_tmpl.label,sizeof(priv_tmpl.label),"RealEcImportPriv");
            priv_tmpl.material=raw_private;
            priv_tmpl.material_length=sizeof(raw_private);
            priv_tmpl.parameters=&gen_params;
            hhsm_object_t *imported_priv=NULL;
            CHECK(hhsm_object_import(env.session,&priv_tmpl,&imported_priv)==HHSM_OK);
            uint8_t imported_pub_blob[512];
            size_t imported_pub_len=sizeof(imported_pub_blob);
            CHECK(hhsm_object_export_public_key(imported_priv,imported_pub_blob,sizeof(imported_pub_blob),
                    &imported_pub_len)==HHSM_OK);
            hhsm_object_template_t imported_pub_tmpl;
            hhsm_object_template_init(&imported_pub_tmpl);
            imported_pub_tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
            imported_pub_tmpl.algorithm=HHSM_MECH_ECDSA;
            imported_pub_tmpl.usage=HHSM_OBJECT_USAGE_VERIFY;
            imported_pub_tmpl.allowed_mechanism_count=1U;
            imported_pub_tmpl.allowed_mechanisms[0]=HHSM_MECH_ECDSA;
            snprintf(imported_pub_tmpl.label,sizeof(imported_pub_tmpl.label),"RealEcImportPub");
            imported_pub_tmpl.material=imported_pub_blob;
            imported_pub_tmpl.material_length=imported_pub_len;
            hhsm_object_t *imported_pub=NULL;
            CHECK(hhsm_object_import(env.session,&imported_pub_tmpl,&imported_pub)==HHSM_OK);
            const uint8_t message[]="ECDSA imported key message";
            size_t message_len=sizeof(message)-1U;
            uint8_t signature[256];
            size_t signature_len=0U;
            hhsm_mechanism_params_t params;
            hhsm_mechanism_params_init(&params);
            params.mechanism=HHSM_MECH_ECDSA;
            params.kind=HHSM_OPERATION_KIND_SIGN;
            params.hash=HHSM_HASH_SHA256;
            params.curve=HHSM_CURVE_P256;
            CHECK(use_simple(imported_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_ECDSA,&params,
                    message,message_len,signature,sizeof(signature),&signature_len)==HHSM_OK);
            hhsm_mechanism_params_t verify_params;
            hhsm_mechanism_params_init(&verify_params);
            verify_params.mechanism=HHSM_MECH_ECDSA;
            verify_params.kind=HHSM_OPERATION_KIND_VERIFY;
            verify_params.hash=HHSM_HASH_SHA256;
            verify_params.curve=HHSM_CURVE_P256;
            verify_params.tag=signature;
            verify_params.tag_length=signature_len;
            size_t verify_len=0U;
            CHECK(use_simple(imported_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_ECDSA,&verify_params,
                    message,message_len,NULL,0U,&verify_len)==HHSM_OK);
            CHECK(destroy_object(&imported_pub));
            CHECK(destroy_object(&imported_priv));
        }
    }

    g_stage="ecdh";
    if(!has_mechanism(env.provider,HHSM_MECH_ECDH))
    {
        printf("  skip ECDH: module does not declare it\r\n");
    }
    else
    {
        const hhsm_mechanism_t ecdh_allowed[1]={HHSM_MECH_ECDH};
        hhsm_mechanism_params_t gen_params;
        hhsm_mechanism_params_init(&gen_params);
        gen_params.mechanism=HHSM_MECH_ECDH;
        gen_params.curve=HHSM_CURVE_P256;
        char label_a[64];
        char label_b[64];
        make_label(label_a,sizeof(label_a),"RealEcdhA_",suffix);
        make_label(label_b,sizeof(label_b),"RealEcdhB_",suffix);
        hhsm_object_t *key_a=NULL;
        hhsm_object_t *key_b=NULL;
        hhsm_error_t gen_a=generate_object(env.session,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ECDH,
                HHSM_OBJECT_USAGE_DERIVE,ecdh_allowed,1U,label_a,&gen_params,0U,&key_a);
        if(gen_a==HHSM_ERR_NOT_SUPPORTED)
        {
            printf("  skip ECDH keypair generation: module does not support it\r\n");
        }
        else
        {
            CHECK(gen_a==HHSM_OK);
            CHECK(generate_object(env.session,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ECDH,
                    HHSM_OBJECT_USAGE_DERIVE,ecdh_allowed,1U,label_b,&gen_params,0U,&key_b)==HHSM_OK);
            uint8_t pub_a[512];
            uint8_t pub_b[512];
            size_t pub_a_len=sizeof(pub_a);
            size_t pub_b_len=sizeof(pub_b);
            CHECK(hhsm_object_export_public_key(key_a,pub_a,sizeof(pub_a),&pub_a_len)==HHSM_OK);
            CHECK(hhsm_object_export_public_key(key_b,pub_b,sizeof(pub_b),&pub_b_len)==HHSM_OK);
            const hhsm_mechanism_t derived_allowed[1]={HHSM_MECH_AES_GCM};
            hhsm_object_template_t derived_tmpl;
            hhsm_object_template_init(&derived_tmpl);
            derived_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
            derived_tmpl.algorithm=HHSM_MECH_AES_GCM;
            derived_tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
            derived_tmpl.allowed_mechanism_count=1U;
            derived_tmpl.allowed_mechanisms[0]=derived_allowed[0];
            make_label(derived_tmpl.label,sizeof(derived_tmpl.label),"RealEcdhShared_",suffix);
            hhsm_mechanism_params_t derive_params;
            hhsm_mechanism_params_init(&derive_params);
            derive_params.mechanism=HHSM_MECH_ECDH;
            derive_params.kind=HHSM_OPERATION_KIND_DERIVE;
            derive_params.curve=HHSM_CURVE_P256;
            hhsm_object_operation_request_t req;
            hhsm_object_operation_request_init(&req);
            req.kind=HHSM_OPERATION_KIND_DERIVE;
            req.mechanism=HHSM_MECH_ECDH;
            req.parameters=&derive_params;
            req.input=pub_b;
            req.input_length=pub_b_len;
            hhsm_object_t *shared_a=NULL;
            CHECK(hhsm_object_derive_key(key_a,&req,&derived_tmpl,&shared_a)==HHSM_OK);
            req.input=pub_a;
            req.input_length=pub_a_len;
            hhsm_object_t *shared_b=NULL;
            CHECK(hhsm_object_derive_key(key_b,&req,&derived_tmpl,&shared_b)==HHSM_OK);
            hhsm_object_attributes_t attrs;
            CHECK(hhsm_object_get_attributes(shared_a,&attrs)==HHSM_OK);
            CHECK(attrs.material_length==32U);
            CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);

            const uint8_t nonce[12]={0};
            const uint8_t plain[]="ecdh derived key check";
            size_t plain_len=sizeof(plain)-1U;
            uint8_t cipher[64];
            uint8_t decrypted[64];
            uint8_t tag[16];
            size_t cipher_len=0U,decrypted_len=0U,tag_len=0U;
            hhsm_mechanism_params_t enc;
            hhsm_mechanism_params_init(&enc);
            enc.mechanism=HHSM_MECH_AES_GCM;
            enc.kind=HHSM_OPERATION_KIND_ENCRYPT;
            enc.nonce=nonce;
            enc.nonce_length=sizeof(nonce);
            enc.tag_out=tag;
            enc.tag_out_capacity=sizeof(tag);
            enc.tag_out_length=&tag_len;
            CHECK(use_simple(shared_a,HHSM_OPERATION_KIND_ENCRYPT,HHSM_MECH_AES_GCM,&enc,
                    plain,plain_len,cipher,sizeof(cipher),&cipher_len)==HHSM_OK);
            hhsm_mechanism_params_t dec;
            hhsm_mechanism_params_init(&dec);
            dec.mechanism=HHSM_MECH_AES_GCM;
            dec.kind=HHSM_OPERATION_KIND_DECRYPT;
            dec.nonce=nonce;
            dec.nonce_length=sizeof(nonce);
            dec.tag=tag;
            dec.tag_length=tag_len;
            CHECK(use_simple(shared_b,HHSM_OPERATION_KIND_DECRYPT,HHSM_MECH_AES_GCM,&dec,
                    cipher,cipher_len,decrypted,sizeof(decrypted),&decrypted_len)==HHSM_OK);
            CHECK(decrypted_len==plain_len && memcmp(decrypted,plain,plain_len)==0);
            CHECK(destroy_object(&shared_a));
            CHECK(destroy_object(&shared_b));
            CHECK(destroy_object(&key_a));
            CHECK(destroy_object(&key_b));
        }
    }
    return true;
}

static bool test_eddsa(RealEnv &env,const char *suffix)
{
    g_stage="eddsa";
    if(!has_mechanism(env.provider,HHSM_MECH_EDDSA))
    {
        printf("  skip EdDSA: module does not declare it\r\n");
        return true;
    }
    const hhsm_mechanism_t ed_allowed[1]={HHSM_MECH_EDDSA};
    hhsm_mechanism_params_t gen_params;
    hhsm_mechanism_params_init(&gen_params);
    gen_params.mechanism=HHSM_MECH_EDDSA;
    gen_params.algorithm=HHSM_EDDSA_ED25519;
    char priv_label[64];
    char pub_label[64];
    make_label(priv_label,sizeof(priv_label),"RealEdPriv_",suffix);
    make_label(pub_label,sizeof(pub_label),"RealEdPub_",suffix);
    hhsm_object_t *ed_priv=NULL;
    hhsm_error_t gen_err=generate_object(env.session,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_EDDSA,
            HHSM_OBJECT_USAGE_SIGN,ed_allowed,1U,priv_label,&gen_params,0U,&ed_priv);
    if(gen_err==HHSM_ERR_NOT_SUPPORTED)
    {
        printf("  skip EdDSA keypair generation: module does not support it\r\n");
        return true;
    }
    CHECK(gen_err==HHSM_OK);
    uint8_t public_blob[128];
    size_t public_blob_len=sizeof(public_blob);
    CHECK(hhsm_object_export_public_key(ed_priv,public_blob,sizeof(public_blob),&public_blob_len)==HHSM_OK);
    CHECK(public_blob_len==32U);
    hhsm_object_template_t pub_tmpl;
    hhsm_object_template_init(&pub_tmpl);
    pub_tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    pub_tmpl.algorithm=HHSM_MECH_EDDSA;
    pub_tmpl.usage=HHSM_OBJECT_USAGE_VERIFY;
    pub_tmpl.allowed_mechanism_count=1U;
    pub_tmpl.allowed_mechanisms[0]=HHSM_MECH_EDDSA;
    snprintf(pub_tmpl.label,sizeof(pub_tmpl.label),"%s",pub_label);
    pub_tmpl.material=public_blob;
    pub_tmpl.material_length=public_blob_len;
    hhsm_object_t *ed_pub=NULL;
    CHECK(hhsm_object_import(env.session,&pub_tmpl,&ed_pub)==HHSM_OK);
    const uint8_t message[]="EdDSA real module message";
    size_t message_len=sizeof(message)-1U;
    uint8_t signature[128];
    size_t signature_len=0U;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_EDDSA;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    params.algorithm=HHSM_EDDSA_ED25519;
    CHECK(use_simple(ed_priv,HHSM_OPERATION_KIND_SIGN,HHSM_MECH_EDDSA,&params,
            message,message_len,signature,sizeof(signature),&signature_len)==HHSM_OK);
    CHECK(signature_len==64U);
    hhsm_mechanism_params_t verify_params;
    hhsm_mechanism_params_init(&verify_params);
    verify_params.mechanism=HHSM_MECH_EDDSA;
    verify_params.kind=HHSM_OPERATION_KIND_VERIFY;
    verify_params.algorithm=HHSM_EDDSA_ED25519;
    verify_params.tag=signature;
    verify_params.tag_length=signature_len;
    size_t verify_len=0U;
    CHECK(use_simple(ed_pub,HHSM_OPERATION_KIND_VERIFY,HHSM_MECH_EDDSA,&verify_params,
            message,message_len,NULL,0U,&verify_len)==HHSM_OK);
    CHECK(destroy_object(&ed_pub));
    CHECK(destroy_object(&ed_priv));
    return true;
}

static bool test_persistence_reload(RealEnv &env,const char *module_path,const char *suffix,
        const char *user_pin,hhsm_slot_id_t slot_id)
{
    g_stage="persist-save";
    char label[64];
    make_label(label,sizeof(label),"RealPersist_",suffix);
    const uint8_t material[]="persist across module reload";
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.id[0]=0x71U;
    tmpl.id_length=1U;
    tmpl.material=material;
    tmpl.material_length=sizeof(material);
    hhsm_object_t *object=NULL;
    CHECK(hhsm_object_create(env.session,&tmpl,&object)==HHSM_OK);
    CHECK(hhsm_object_close(object)==HHSM_OK);
    env.close_session();
    env.destroy();

    g_stage="persist-reload";
    CHECK(env.create_provider(module_path));
    hhsm_provider_info_t info;
    CHECK(hhsm_provider_get_info(env.provider,&info)==HHSM_OK);
    size_t slot_count=0U;
    CHECK(hhsm_provider_get_slot_list(env.provider,NULL,&slot_count)==HHSM_OK);
    CHECK(slot_count>0U);
    std::vector<hhsm_slot_id_t> slots(slot_count);
    CHECK(hhsm_provider_get_slot_list(env.provider,&slots[0],&slot_count)==HHSM_OK);
    hhsm_slot_id_t chosen=0U;
    bool found_token=false;
    for(size_t i=0U;i<slot_count;i++)
    {
        hhsm_token_info_t token_info;
        if(hhsm_token_get_info(env.provider,slots[i],&token_info)==HHSM_OK &&
                (token_info.flags&HHSM_TOKEN_FLAG_INITIALIZED)!=0U)
        {
            chosen=slots[i];
            found_token=true;
            break;
        }
    }
    CHECK(found_token);
    (void)slot_id;
    CHECK(open_session_slot(env.provider,chosen,true,&env.session));
    CHECK(login_user(env.session,user_pin));
    hhsm_object_find_params_t filter;
    hhsm_object_find_params_init(&filter);
    filter.match_flags=HHSM_OBJECT_FIND_MATCH_CLASS|HHSM_OBJECT_FIND_MATCH_LABEL;
    filter.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(filter.label,sizeof(filter.label),"%s",label);
    hhsm_object_id_t ids[4]={0};
    size_t count=4U;
    CHECK(hhsm_object_find(env.session,&filter,ids,&count)==HHSM_OK);
    CHECK(count==1U);
    hhsm_object_t *reloaded=NULL;
    CHECK(hhsm_object_open(env.session,ids[0],&reloaded)==HHSM_OK);
    uint8_t exported[64];
    size_t exported_len=0U;
    CHECK(hhsm_object_export(reloaded,exported,sizeof(exported),&exported_len)==HHSM_OK);
    CHECK(exported_len==sizeof(material));
    CHECK(memcmp(exported,material,sizeof(material))==0);
    CHECK(destroy_object(&reloaded));
    env.close_session();
    env.destroy();
    return true;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    const char *module_path=select_module_path();
    if(module_path==NULL)
    {
        printf("hhsm_pkcs11_real_test: SKIP reason=no PKCS#11 module configured or found\r\n");
        return 77;
    }
    printf("hhsm_pkcs11_real_test: module=%s\r\n",module_path);
    RealEnv env;
    g_stage="provider-create";
    if(!env.create_provider(module_path))
    {
        printf("hhsm_pkcs11_real_test: SKIP reason=provider create/initialize failed for module %s\r\n",
                module_path);
        return 77;
    }
    g_stage="provider-info";
    hhsm_provider_info_t provider_info;
    if(hhsm_provider_get_info(env.provider,&provider_info)!=HHSM_OK)
    {
        fprintf(stderr,"hhsm_pkcs11_real_test: FAIL provider_get_info\r\n");
        return 1;
    }
    printf("  provider name=%s manufacturer=%s version=%s cryptoki-slots=%u caps=0x%08X\r\n",
            provider_info.name,provider_info.manufacturer,provider_info.version,
            (unsigned)provider_info.slot_count,(unsigned)provider_info.capabilities);
    size_t slot_count=0U;
    if(hhsm_provider_get_slot_list(env.provider,NULL,&slot_count)!=HHSM_OK || slot_count==0U)
    {
        printf("hhsm_pkcs11_real_test: SKIP reason=no slots available\r\n");
        return 77;
    }
    std::vector<hhsm_slot_id_t> slots(slot_count);
    if(hhsm_provider_get_slot_list(env.provider,&slots[0],&slot_count)!=HHSM_OK)
    {
        fprintf(stderr,"hhsm_pkcs11_real_test: FAIL get_slot_list\r\n");
        return 1;
    }
    bool module_is_softhsm=contains_case_insensitive(provider_info.name,"softhsm") ||
                          contains_case_insensitive(provider_info.manufacturer,"softhsm") ||
                          contains_case_insensitive(module_path,"softhsm");
    hhsm_slot_id_t chosen_slot=0U;
    bool has_initialized_token=false;
    for(size_t i=0U;i<slot_count;i++)
    {
        hhsm_slot_info_t slot_info;
        memset(&slot_info,0,sizeof(slot_info));
        if(hhsm_slot_get_info(env.provider,slots[i],&slot_info)==HHSM_OK)
        {
            printf("  slot %zu id=%llu present=%d desc=%s\r\n",i,(unsigned long long)slots[i],
                    (slot_info.flags&HHSM_SLOT_FLAG_TOKEN_PRESENT)!=0U,slot_info.description);
        }
        hhsm_token_info_t token_info;
        memset(&token_info,0,sizeof(token_info));
        hhsm_error_t token_err=hhsm_token_get_info(env.provider,slots[i],&token_info);
        if(token_err==HHSM_OK)
        {
            printf("  token slot=%llu label=%s model=%s initialized=%d user-pin=%d\r\n",
                    (unsigned long long)slots[i],token_info.label,token_info.model,
                    (token_info.flags&HHSM_TOKEN_FLAG_INITIALIZED)!=0U,
                    (token_info.flags&HHSM_TOKEN_FLAG_USER_PIN_INITIALIZED)!=0U);
            if((token_info.flags&HHSM_TOKEN_FLAG_INITIALIZED)!=0U && !has_initialized_token)
            {
                chosen_slot=slots[i];
                has_initialized_token=true;
            }
        }
        else
        {
            printf("  token slot=%llu unavailable (err=%d)\r\n",(unsigned long long)slots[i],(int)token_err);
        }
    }
    bool allow_init=env_flag("HHSM_PKCS11_REAL_ALLOW_INIT");
    if(!allow_init && module_is_softhsm && env_or_null("SOFTHSM2_CONF")!=NULL) allow_init=true;
    bool fresh_token=false;
    if(!has_initialized_token)
    {
        if(!allow_init)
        {
            printf("hhsm_pkcs11_real_test: SKIP reason=no initialized token and token initialization not allowed\r\n");
            return 77;
        }
        if((provider_info.capabilities&HHSM_CAP_TOKEN_INIT)==0U)
        {
            printf("hhsm_pkcs11_real_test: SKIP reason=module/provider lacks token initialization capability\r\n");
            return 77;
        }
        const char *so_pin=env_or_default("HHSM_PKCS11_REAL_SO_PIN","12345678");
        hhsm_error_t last_err=HHSM_ERR_NOT_SUPPORTED;
        for(size_t i=0U;i<slot_count && !has_initialized_token;i++)
        {
            hhsm_token_info_t token_info;
            memset(&token_info,0,sizeof(token_info));
            if(hhsm_token_get_info(env.provider,slots[i],&token_info)==HHSM_OK &&
                    (token_info.flags&HHSM_TOKEN_FLAG_INITIALIZED)!=0U)
            {
                continue;
            }
            printf("  initializing token on slot %llu label=HHSMRealTest\r\n",(unsigned long long)slots[i]);
            last_err=hhsm_token_init(env.provider,slots[i],(const uint8_t *)so_pin,strlen(so_pin),"HHSMRealTest");
            printf("  token_init result=%d\r\n",(int)last_err);
            if(last_err==HHSM_OK)
            {
                chosen_slot=slots[i];
                has_initialized_token=true;
                fresh_token=true;
            }
        }
        if(!has_initialized_token)
        {
            printf("hhsm_pkcs11_real_test: SKIP reason=token initialization not permitted (last_err=%d)\r\n",
                    (int)last_err);
            return 77;
        }
    }
    static char user_pin[128];
    static char so_pin[128];
    bool have_so_pin=false;
    const char *user_pin_env=env_or_null("HHSM_PKCS11_REAL_USER_PIN");
    const char *so_pin_env=env_or_null("HHSM_PKCS11_REAL_SO_PIN");
    memset(user_pin,0,sizeof(user_pin));
    memset(so_pin,0,sizeof(so_pin));
    if(fresh_token)
    {
        snprintf(user_pin,sizeof(user_pin),"%s",(user_pin_env!=NULL)?user_pin_env:"1234");
        snprintf(so_pin,sizeof(so_pin),"%s",(so_pin_env!=NULL)?so_pin_env:"12345678");
        have_so_pin=true;
    }
    else
    {
        if(user_pin_env==NULL)
        {
            printf("hhsm_pkcs11_real_test: SKIP reason=initialized token requires HHSM_PKCS11_REAL_USER_PIN\r\n");
            return 77;
        }
        snprintf(user_pin,sizeof(user_pin),"%s",user_pin_env);
        if(so_pin_env!=NULL)
        {
            snprintf(so_pin,sizeof(so_pin),"%s",so_pin_env);
            have_so_pin=true;
        }
    }

    g_stage="session-open";
    if(!open_session_slot(env.provider,chosen_slot,true,&env.session))
    {
        printf("hhsm_pkcs11_real_test: SKIP reason=unable to open RW session on slot %llu\r\n",
                (unsigned long long)chosen_slot);
        return 77;
    }
    hhsm_session_info_t session_info;
    CHECK_MAIN(hhsm_session_get_info(env.session,&session_info)==HHSM_OK);
    CHECK_MAIN(session_info.state==HHSM_SESSION_STATE_OPEN);
    CHECK_MAIN(session_info.role==HHSM_ROLE_PUBLIC);

    g_stage="permission-unauthenticated";
    {
        const uint8_t data[]="unauth";
        hhsm_object_template_t tmpl;
        hhsm_object_template_init(&tmpl);
        tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
        snprintf(tmpl.label,sizeof(tmpl.label),"UnauthData");
        tmpl.material=data;
        tmpl.material_length=sizeof(data);
        hhsm_object_t *object=NULL;
        CHECK_MAIN(hhsm_object_create(env.session,&tmpl,&object)==HHSM_ERR_ACCESS_DENIED);
        CHECK_MAIN(object==NULL);
    }

    if(fresh_token)
    {
        g_stage="so-login";
        CHECK_MAIN(login_so(env.session,so_pin));
        CHECK_MAIN(hhsm_session_get_info(env.session,&session_info)==HHSM_OK);
        CHECK_MAIN(session_info.state==HHSM_SESSION_STATE_LOGGED_IN);
        CHECK_MAIN(session_info.role==HHSM_ROLE_SO);
        CHECK_MAIN(hhsm_token_uninit(env.session)==HHSM_ERR_NOT_SUPPORTED);
        CHECK_MAIN(hhsm_token_factory_reset(env.session)==HHSM_ERR_NOT_SUPPORTED);
        CHECK_MAIN(hhsm_user_pin_unblock(env.session)==HHSM_ERR_NOT_SUPPORTED);

        g_stage="user-pin-set";
        CHECK_MAIN(hhsm_user_pin_set(env.session,(const uint8_t *)user_pin,strlen(user_pin))==HHSM_OK);
        CHECK_MAIN(hhsm_session_logout(env.session)==HHSM_OK);

        g_stage="so-pin-change";
        char new_so_pin[32];
        snprintf(new_so_pin,sizeof(new_so_pin),"%s","13572468");
        if(strcmp(so_pin,new_so_pin)==0) snprintf(new_so_pin,sizeof(new_so_pin),"%s","97531864");
        CHECK_MAIN(login_so(env.session,so_pin));
        CHECK_MAIN(hhsm_so_pin_change(env.session,(const uint8_t *)so_pin,strlen(so_pin),
                (const uint8_t *)new_so_pin,strlen(new_so_pin))==HHSM_OK);
        CHECK_MAIN(hhsm_session_logout(env.session)==HHSM_OK);
        CHECK_MAIN(login_so(env.session,new_so_pin));
        snprintf(so_pin,sizeof(so_pin),"%s",new_so_pin);
        CHECK_MAIN(hhsm_session_logout(env.session)==HHSM_OK);

        g_stage="wrong-user-pin";
        const char *bad_pin=(strcmp(user_pin,"0000")==0)?"1111":"0000";
        CHECK_MAIN(hhsm_session_login(env.session,HHSM_ROLE_USER,(const uint8_t *)bad_pin,strlen(bad_pin))==
              HHSM_ERR_PIN_INCORRECT);
        g_stage="user-login";
        CHECK_MAIN(login_user(env.session,user_pin));

        g_stage="user-pin-change";
        char new_user_pin[32];
        snprintf(new_user_pin,sizeof(new_user_pin),"%s","86421357");
        if(strcmp(user_pin,new_user_pin)==0) snprintf(new_user_pin,sizeof(new_user_pin),"%s","75318642");
        CHECK_MAIN(hhsm_user_pin_change(env.session,(const uint8_t *)user_pin,strlen(user_pin),
                (const uint8_t *)new_user_pin,strlen(new_user_pin))==HHSM_OK);
        CHECK_MAIN(hhsm_session_logout(env.session)==HHSM_OK);
        CHECK_MAIN(login_user(env.session,new_user_pin));
        snprintf(user_pin,sizeof(user_pin),"%s",new_user_pin);

        g_stage="token-info";
        hhsm_token_info_t token_info;
        CHECK_MAIN(hhsm_token_get_info(env.provider,chosen_slot,&token_info)==HHSM_OK);
        CHECK_MAIN((token_info.flags&HHSM_TOKEN_FLAG_INITIALIZED)!=0U);
        CHECK_MAIN((token_info.flags&HHSM_TOKEN_FLAG_USER_PIN_INITIALIZED)!=0U);
        CHECK_MAIN(strcmp(token_info.label,"HHSMRealTest")==0);
    }
    else
    {
        if(env_flag("HHSM_PKCS11_REAL_ALLOW_PIN_FAILURE"))
        {
            g_stage="wrong-user-pin";
            const char *bad_pin=(strcmp(user_pin,"0000")==0)?"1111":"0000";
            CHECK_MAIN(hhsm_session_login(env.session,HHSM_ROLE_USER,(const uint8_t *)bad_pin,strlen(bad_pin))==
                  HHSM_ERR_PIN_INCORRECT);
        }
        if(have_so_pin)
        {
            g_stage="so-login";
            CHECK_MAIN(login_so(env.session,so_pin));
            CHECK_MAIN(hhsm_session_get_info(env.session,&session_info)==HHSM_OK);
            CHECK_MAIN(session_info.role==HHSM_ROLE_SO);
            CHECK_MAIN(hhsm_token_uninit(env.session)==HHSM_ERR_NOT_SUPPORTED);
            CHECK_MAIN(hhsm_session_logout(env.session)==HHSM_OK);
        }
        g_stage="user-login";
        CHECK_MAIN(login_user(env.session,user_pin));
    }

    g_stage="session-info";
    CHECK_MAIN(hhsm_session_get_info(env.session,&session_info)==HHSM_OK);
    CHECK_MAIN(session_info.state==HHSM_SESSION_STATE_LOGGED_IN);
    CHECK_MAIN(session_info.role==HHSM_ROLE_USER);
    CHECK_MAIN(hhsm_session_check_permission(env.session,HHSM_PERM_CRYPTO_USE)==HHSM_OK);

    g_stage="permission-user";
    CHECK_MAIN(hhsm_user_pin_set(env.session,(const uint8_t *)user_pin,strlen(user_pin))==HHSM_ERR_ACCESS_DENIED);
    CHECK_MAIN(hhsm_token_uninit(env.session)==HHSM_ERR_ACCESS_DENIED);

    g_stage="mechanism-probe";
    report_mechanism(env.provider,HHSM_MECH_SHA256,"SHA256");
    report_mechanism(env.provider,HHSM_MECH_HMAC_SHA256,"HMAC-SHA256");
    report_mechanism(env.provider,HHSM_MECH_AES_CBC,"AES-CBC");
    report_mechanism(env.provider,HHSM_MECH_AES_CTR,"AES-CTR");
    report_mechanism(env.provider,HHSM_MECH_AES_GCM,"AES-GCM");
    report_mechanism(env.provider,HHSM_MECH_AES_CCM,"AES-CCM");
    report_mechanism(env.provider,HHSM_MECH_AES_KEY_WRAP,"AES-KEY-WRAP");
    report_mechanism(env.provider,HHSM_MECH_RSA_PKCS1_V15,"RSA-PKCS1-V15");
    report_mechanism(env.provider,HHSM_MECH_RSA_PSS,"RSA-PSS");
    report_mechanism(env.provider,HHSM_MECH_RSA_OAEP,"RSA-OAEP");
    report_mechanism(env.provider,HHSM_MECH_ECDSA,"ECDSA");
    report_mechanism(env.provider,HHSM_MECH_ECDH,"ECDH");
    report_mechanism(env.provider,HHSM_MECH_EDDSA,"EdDSA");
    report_mechanism(env.provider,HHSM_MECH_X25519,"X25519");
    report_mechanism(env.provider,HHSM_MECH_HKDF,"HKDF");
    report_mechanism(env.provider,HHSM_MECH_RANDOM,"RANDOM");
    {
        bool supported=false;
        CHECK_MAIN(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_FRODO_KEM,&supported)==HHSM_OK);
        CHECK_MAIN(!supported);
        hhsm_mechanism_info_t mech_info;
        CHECK_MAIN(hhsm_provider_get_mechanism_info(env.provider,HHSM_MECH_FRODO_KEM,&mech_info)==HHSM_ERR_NOT_SUPPORTED);
    }

    g_stage="readonly-session";
    {
        hhsm_session_t *ro_session=NULL;
        CHECK_MAIN(open_session_slot(env.provider,chosen_slot,false,&ro_session));
        hhsm_session_info_t ro_info;
        CHECK_MAIN(hhsm_session_get_info(ro_session,&ro_info)==HHSM_OK);
        const uint8_t data[]="ro";
        hhsm_object_template_t tmpl;
        hhsm_object_template_init(&tmpl);
        tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
        snprintf(tmpl.label,sizeof(tmpl.label),"ReadOnlyData");
        tmpl.material=data;
        tmpl.material_length=sizeof(data);
        hhsm_object_t *object=NULL;
        CHECK_MAIN(hhsm_object_create(ro_session,&tmpl,&object)==HHSM_ERR_READ_ONLY);
        CHECK_MAIN(object==NULL);
        CHECK_MAIN(hhsm_session_close(ro_session)==HHSM_OK);
        CHECK_MAIN(hhsm_session_get_info(env.session,&session_info)==HHSM_OK);
        if(session_info.state!=HHSM_SESSION_STATE_LOGGED_IN)
        {
            CHECK_MAIN(login_user(env.session,user_pin));
        }
    }

    char suffix[24];
    snprintf(suffix,sizeof(suffix),"%lu",real_test_pid());
    if(!test_objects(env,suffix)) return 1;
    if(!test_digest_mac_random(env)) return 1;
    if(!test_symmetric(env)) return 1;
    if(!test_rsa(env,suffix)) return 1;
    if(!test_ec(env,suffix)) return 1;
    if(!test_eddsa(env,suffix)) return 1;
    if(!test_persistence_reload(env,module_path,suffix,user_pin,chosen_slot)) return 1;
    env.destroy();
    printf("hhsm_pkcs11_real_test: PASS module=%s\r\n",module_path);
    return 0;
}

#endif
