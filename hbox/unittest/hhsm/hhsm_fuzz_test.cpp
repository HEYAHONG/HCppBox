/*
 * hbox 单元测试
 * HSM有界确定性模糊/负样本：持久化/备份/密钥blob序列化、对象属性策略、机制参数、
 * hx509证书/CSR/PKCS#12/PEM导入、原子状态与防回滚、异常尺寸/指针组合。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>

#include <string>
#include <vector>

#include "hbox.h"

/* 持久化序列化内部原语声明（仅测试使用，格式版本与布局常量与实现同步）。 */
extern "C"
{
typedef struct fuzz_persist_header
{
    uint32_t version;
    uint32_t flags;
    uint64_t slot_id;
    uint64_t token_id;
    uint64_t store_generation;
    uint64_t token_generation;
    uint32_t kdf_iterations;
    uint32_t salt_length;
    uint32_t nonce_length;
    uint32_t plaintext_length;
} hhsm_persist_header_t;
hhsm_error_t hhsm_persist_derive_key(const uint8_t *passphrase,size_t passphrase_length,
                                     const uint8_t *salt,size_t salt_length,uint32_t iterations,
                                     uint8_t key[32]);
hhsm_error_t hhsm_persist_seal(const uint8_t magic[8],uint32_t flags,uint64_t slot_id,uint64_t token_id,
                               uint64_t store_generation,uint64_t token_generation,
                               uint32_t kdf_iterations,const uint8_t salt[HHSM_SOFT_PERSIST_SALT_LENGTH],
                               const uint8_t key[32],const uint8_t *plaintext,size_t plaintext_length,
                               uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_persist_parse(const uint8_t magic[8],uint32_t expected_version,
                                const uint8_t *input,size_t input_length,
                                hhsm_persist_header_t *header,
                                const uint8_t **salt,const uint8_t **nonce,
                                const uint8_t **ciphertext,const uint8_t **tag);
hhsm_error_t hhsm_persist_open(const uint8_t *input,size_t input_length,
                               const hhsm_persist_header_t *header,const uint8_t *salt,
                               const uint8_t *nonce,const uint8_t *ciphertext,const uint8_t *tag,
                               const uint8_t key[32],uint8_t *plaintext,size_t plaintext_capacity);
}

#define FUZZ_PERSIST_FORMAT_VERSION (1U)
#define FUZZ_PERSIST_HEADER_SIZE (64U)
#define FUZZ_PERSIST_BLOB_OVERHEAD (FUZZ_PERSIST_HEADER_SIZE + HHSM_SOFT_PERSIST_SALT_LENGTH + \
                                    HHSM_SOFT_PERSIST_NONCE_LENGTH + HHSM_SOFT_PERSIST_TAG_LENGTH)

#define CHECK(cond) \
    do \
    { \
        if(!(cond)) \
        { \
            fprintf(stderr,"hhsm_fuzz_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
            return false; \
        } \
    } while(0)

struct Rng
{
    uint64_t state;
    explicit Rng(uint64_t seed):state(seed) {}
    uint64_t next()
    {
        state+=UINT64_C(0x9E3779B97F4A7C15);
        uint64_t z=state;
        z=(z^(z>>30U))*UINT64_C(0xBF58476D1CE4E5B9);
        z=(z^(z>>27U))*UINT64_C(0x94D049BB133111EB);
        return z^(z>>31U);
    }
    uint32_t u32()
    {
        return (uint32_t)next();
    }
    size_t range(size_t limit)
    {
        if(limit==0U)
        {
            return 0U;
        }
        return (size_t)(next()%limit);
    }
    void fill(uint8_t *buffer,size_t length)
    {
        for(size_t i=0U;i<length;i++)
        {
            buffer[i]=(uint8_t)next();
        }
    }
};

static bool is_all_zero(const uint8_t *data,size_t length)
{
    for(size_t i=0U;i<length;i++)
    {
        if(data[i]!=0U)
        {
            return false;
        }
    }
    return true;
}

static bool hex_to_bytes(const char *hex,std::vector<uint8_t> &out)
{
    if(hex==NULL)
    {
        return false;
    }
    size_t length=strlen(hex);
    if((length%2U)!=0U)
    {
        return false;
    }
    out.assign(length/2U,0U);
    for(size_t i=0U;i<out.size();i++)
    {
        auto nibble=[](char c)->int
        {
            if(c>='0'&&c<='9') return c-'0';
            if(c>='a'&&c<='f') return c-'a'+10;
            if(c>='A'&&c<='F') return c-'A'+10;
            return -1;
        };
        int hi=nibble(hex[i*2U]);
        int lo=nibble(hex[i*2U+1U]);
        if((hi<0)||(lo<0))
        {
            return false;
        }
        out[i]=(uint8_t)((hi<<4)|lo);
    }
    return true;
}

static bool base64_decode(const uint8_t *input,size_t length,std::vector<uint8_t> &out)
{
    static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    out.clear();
    uint32_t value=0U;
    unsigned int bits=0U;
    size_t padding=0U;
    for(size_t i=0U;i<length;i++)
    {
        uint8_t c=input[i];
        if((c=='\r')||(c=='\n')||(c==' ')||(c=='\t'))
        {
            continue;
        }
        if(c=='=')
        {
            padding++;
            continue;
        }
        const char *position=strchr(alphabet,(int)c);
        if((position==NULL)||(padding>0U))
        {
            return false;
        }
        value=(value<<6U)|(uint32_t)(position-alphabet);
        bits+=6U;
        if(bits>=8U)
        {
            bits-=8U;
            out.push_back((uint8_t)((value>>bits)&0xFFU));
        }
    }
    if((bits>=6U)||(padding>2U))
    {
        return false;
    }
    return true;
}

static bool pem_to_der(const char *pem,std::vector<uint8_t> &der)
{
    if(pem==NULL)
    {
        return false;
    }
    const char *begin=strstr(pem,"-----BEGIN ");
    const char *body=strchr(begin==NULL?pem:begin,'\n');
    const char *end=strstr(pem,"-----END ");
    if((begin==NULL)||(body==NULL)||(end==NULL)||(end<=body))
    {
        return false;
    }
    body++;
    return base64_decode((const uint8_t *)body,(size_t)(end-body),der);
}

struct Env
{
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    hhsm_session_t *session;
};

static bool env_init(Env *env,bool mock)
{
    memset(env,0,sizeof(*env));
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    if(hhsm_context_create(&runtime,&env->context)!=HHSM_OK)
    {
        return false;
    }
    if(mock)
    {
        hhsm_mock_config_t cfg;
        hhsm_mock_config_init(&cfg);
        if(hhsm_mock_provider_create(env->context,&cfg,&env->provider)!=HHSM_OK)
        {
            hhsm_context_destroy(env->context);
            env->context=NULL;
            return false;
        }
        hhsm_session_open_params_t op;
        hhsm_session_open_params_init(&op);
        op.slot_id=0U;
        op.flags=HHSM_SESSION_FLAG_READ_WRITE;
        if(hhsm_session_open(env->provider,&op,&env->session)!=HHSM_OK)
        {
            return false;
        }
        const uint8_t pin[]={'1','2','3','4'};
        return hhsm_session_login(env->session,HHSM_ROLE_USER,pin,sizeof(pin))==HHSM_OK;
    }
    hhsm_soft_config_t cfg;
    hhsm_soft_config_init(&cfg);
    cfg.pin_hash_iterations=100U;
    if(hhsm_soft_provider_create(env->context,&cfg,&env->provider)!=HHSM_OK)
    {
        hhsm_context_destroy(env->context);
        env->context=NULL;
        return false;
    }
    const uint8_t so_pin[]={'S','O','P','I','N','1'};
    const uint8_t user_pin[]={'U','S','E','R','1'};
    if(hhsm_token_init(env->provider,0U,so_pin,sizeof(so_pin),"FuzzTok")!=HHSM_OK)
    {
        return false;
    }
    hhsm_session_open_params_t op;
    hhsm_session_open_params_init(&op);
    op.slot_id=0U;
    op.flags=HHSM_SESSION_FLAG_READ_WRITE;
    hhsm_session_t *so_session=NULL;
    if(hhsm_session_open(env->provider,&op,&so_session)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_user_pin_set(so_session,user_pin,sizeof(user_pin))!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_logout(so_session)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_close(so_session)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_open(env->provider,&op,&env->session)!=HHSM_OK)
    {
        return false;
    }
    return hhsm_session_login(env->session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK;
}

static bool env_destroy(Env *env)
{
    bool ok=true;
    if(env->session!=NULL)
    {
        ok=ok&&(hhsm_session_close(env->session)==HHSM_OK);
    }
    if((env->provider!=NULL)&&(env->context!=NULL))
    {
        ok=ok&&(hhsm_context_unregister_provider(env->context,env->provider)==HHSM_OK);
    }
    if(env->context!=NULL)
    {
        hhsm_context_destroy(env->context);
    }
    memset(env,0,sizeof(*env));
    return ok;
}

static bool destroy_and_close(hhsm_object_t *object)
{
    if(object==NULL)
    {
        return true;
    }
    hhsm_error_t err=hhsm_object_destroy(object);
    if((err!=HHSM_OK)&&(err!=HHSM_ERR_INVALID_HANDLE))
    {
        return false;
    }
    return hhsm_object_close(object)==HHSM_OK;
}

static bool close_object(hhsm_object_t *object)
{
    if(object==NULL)
    {
        return true;
    }
    return hhsm_object_close(object)==HHSM_OK;
}

static bool import_secret(Env *env,hhsm_mechanism_t algorithm,uint32_t usage,
        const hhsm_mechanism_t *allowed,uint32_t allowed_count,const char *label,
        const uint8_t *material,size_t material_length,hhsm_object_t **out)
{
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    for(uint32_t i=0U;i<allowed_count&&i<HHSM_OBJECT_MAX_MECHANISMS;i++)
    {
        tmpl.allowed_mechanisms[i]=allowed[i];
    }
    tmpl.allowed_mechanism_count=allowed_count;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.material=material;
    tmpl.material_length=material_length;
    return hhsm_object_import(env->session,&tmpl,out)==HHSM_OK;
}

static bool generate_private(Env *env,hhsm_mechanism_t algorithm,uint32_t usage,
        const hhsm_mechanism_t *allowed,uint32_t allowed_count,const char *label,
        const hhsm_mechanism_params_t *params,hhsm_object_t **out)
{
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    for(uint32_t i=0U;i<allowed_count&&i<HHSM_OBJECT_MAX_MECHANISMS;i++)
    {
        tmpl.allowed_mechanisms[i]=allowed[i];
    }
    tmpl.allowed_mechanism_count=allowed_count;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.parameters=params;
    return hhsm_object_generate(env->session,&tmpl,out)==HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* 对象属性/策略模糊与失败原子性                                               */
/* ------------------------------------------------------------------------- */

static bool attributes_equal(const hhsm_object_attributes_t &a,const hhsm_object_attributes_t &b)
{
    return (a.object_id==b.object_id)&&(a.object_class==b.object_class)&&
           (a.flags==b.flags)&&(a.usage==b.usage)&&(a.algorithm==b.algorithm)&&
           (a.generation==b.generation)&&(a.allowed_mechanism_count==b.allowed_mechanism_count)&&
           (a.id_length==b.id_length)&&(a.material_length==b.material_length)&&
           (memcmp(a.allowed_mechanisms,b.allowed_mechanisms,sizeof(a.allowed_mechanisms))==0)&&
           (memcmp(a.id,b.id,sizeof(a.id))==0)&&
           (strncmp(a.label,b.label,sizeof(a.label))==0);
}

static bool test_object_fuzz(bool mock)
{
    Env env;
    CHECK(env_init(&env,mock));
    Rng rng(mock?UINT64_C(0x0B1EC7F022000002):UINT64_C(0x0B1EC7F022000001));

    const uint8_t data_material[]={'o','b','j','-','f','u','z','z','-','d','a','t','a'};
    hhsm_object_template_t data_tmpl;
    hhsm_object_template_init(&data_tmpl);
    data_tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(data_tmpl.label,sizeof(data_tmpl.label),"FuzzObjectBase");
    data_tmpl.id[0]=0x11U;
    data_tmpl.id[1]=0x22U;
    data_tmpl.id_length=2U;
    data_tmpl.material=data_material;
    data_tmpl.material_length=sizeof(data_material);
    hhsm_object_t *data_object=NULL;
    CHECK(hhsm_object_import(env.session,&data_tmpl,&data_object)==HHSM_OK);

    /* 组合更新字段失败时必须保持原对象完全不变。 */
    hhsm_object_attributes_t before;
    CHECK(hhsm_object_get_attributes(data_object,&before)==HHSM_OK);
    {
        hhsm_object_update_params_t update;
        hhsm_object_update_params_init(&update);
        update.update_mask=HHSM_OBJECT_UPDATE_LABEL|HHSM_OBJECT_UPDATE_ID;
        snprintf(update.label,sizeof(update.label),"ShouldNotApply");
        update.id_length=HHSM_OBJECT_ID_MAX+1U;
        hhsm_object_attributes_t attrs;
        memset(&attrs,0xA5,sizeof(attrs));
        CHECK(hhsm_object_update_attributes(data_object,&update,&attrs)!=HHSM_OK);
        hhsm_object_attributes_t after;
        CHECK(hhsm_object_get_attributes(data_object,&after)==HHSM_OK);
        CHECK(attributes_equal(before,after));
    }
    {
        hhsm_object_update_params_t update;
        hhsm_object_update_params_init(&update);
        update.update_mask=HHSM_OBJECT_UPDATE_LABEL|HHSM_OBJECT_UPDATE_MECHANISMS;
        snprintf(update.label,sizeof(update.label),"ShouldNotApply2");
        update.allowed_mechanism_count=1U;
        update.allowed_mechanisms[0]=(hhsm_mechanism_t)(uint32_t)0x7FFFFFFFU;
        hhsm_object_attributes_t attrs;
        CHECK(hhsm_object_update_attributes(data_object,&update,&attrs)!=HHSM_OK);
        hhsm_object_attributes_t after;
        CHECK(hhsm_object_get_attributes(data_object,&after)==HHSM_OK);
        CHECK(attributes_equal(before,after));
    }
    {
        hhsm_object_update_params_t update;
        hhsm_object_update_params_init(&update);
        update.update_mask=HHSM_OBJECT_UPDATE_LABEL|HHSM_OBJECT_UPDATE_USAGE;
        snprintf(update.label,sizeof(update.label),"ShouldNotApply3");
        update.usage=0x80000000U;
        hhsm_object_attributes_t attrs;
        CHECK(hhsm_object_update_attributes(data_object,&update,&attrs)!=HHSM_OK);
        hhsm_object_attributes_t after;
        CHECK(hhsm_object_get_attributes(data_object,&after)==HHSM_OK);
        CHECK(attributes_equal(before,after));
    }
    {
        hhsm_object_update_params_t update;
        hhsm_object_update_params_init(&update);
        update.update_mask=HHSM_OBJECT_UPDATE_LABEL|HHSM_OBJECT_UPDATE_FLAGS;
        snprintf(update.label,sizeof(update.label),"ShouldNotApply4");
        update.flags=0x80000000U;
        hhsm_object_attributes_t attrs;
        CHECK(hhsm_object_update_attributes(data_object,&update,&attrs)!=HHSM_OK);
        hhsm_object_attributes_t after;
        CHECK(hhsm_object_get_attributes(data_object,&after)==HHSM_OK);
        CHECK(attributes_equal(before,after));
    }

    /* 随机对象模板/属性/更新/复制/查找负样本，失败关闭且不破坏状态。 */
    std::vector<uint8_t> material(HHSM_SOFT_MAX_OBJECT_BYTES+1U,0U);
    rng.fill(material.data(),material.size());
    const uint32_t classes[]={HHSM_OBJECT_CLASS_NONE,HHSM_OBJECT_CLASS_DATA,
        HHSM_OBJECT_CLASS_CERTIFICATE,HHSM_OBJECT_CLASS_PUBLIC_KEY,
        HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_OBJECT_CLASS_SECRET_KEY,
        HHSM_OBJECT_CLASS_DOMAIN_PARAMETERS,99U};
    const uint32_t algorithms[]={HHSM_MECH_NONE,HHSM_MECH_AES_GCM,
        HHSM_MECH_SHA256,HHSM_MECH_ECDSA,HHSM_MECH_ML_DSA,HHSM_MECH_HKDF,
        0x7FFFFFFFU};
    const size_t template_sizes[]={0U,1U,4U,offsetof(hhsm_object_template_t,parameters),
        sizeof(hhsm_object_template_t)-1U,sizeof(hhsm_object_template_t),sizeof(hhsm_object_template_t)+8U};
    for(size_t i=0U;i<220U;i++)
    {
        hhsm_object_template_t tmpl;
        hhsm_object_template_init(&tmpl);
        tmpl.struct_size=(uint32_t)template_sizes[rng.range(sizeof(template_sizes)/sizeof(template_sizes[0]))];
        tmpl.object_class=(hhsm_object_class_t)classes[rng.range(sizeof(classes)/sizeof(classes[0]))];
        tmpl.flags=rng.u32();
        tmpl.usage=rng.u32();
        tmpl.algorithm=(hhsm_mechanism_t)algorithms[rng.range(sizeof(algorithms)/sizeof(algorithms[0]))];
        tmpl.allowed_mechanism_count=(uint32_t)(rng.range((size_t)HHSM_OBJECT_MAX_MECHANISMS+3U));
        for(size_t j=0U;j<HHSM_OBJECT_MAX_MECHANISMS;j++)
        {
            tmpl.allowed_mechanisms[j]=(hhsm_mechanism_t)(rng.u32()%1024U);
        }
        tmpl.id_length=(uint32_t)(rng.range((size_t)HHSM_OBJECT_ID_MAX+4U));
        for(size_t j=0U;j<HHSM_OBJECT_ID_MAX;j++)
        {
            tmpl.id[j]=(uint8_t)rng.u32();
        }
        const uint8_t nonzero_bytes[]={0x41,0x42,0x43,0x44,0x45,0x46,0x47,0x48};
        std::vector<uint8_t> label_bytes(sizeof(tmpl.label));
        if((i%3U)==0U)
        {
            rng.fill(label_bytes.data(),label_bytes.size());
            for(size_t j=0U;j<label_bytes.size();j++)
            {
                label_bytes[j]=(uint8_t)(0x41U+(label_bytes[j]%26U));
            }
        }
        else
        {
            for(size_t j=0U;j<label_bytes.size();j++)
            {
                label_bytes[j]=nonzero_bytes[j%sizeof(nonzero_bytes)];
            }
            label_bytes[rng.range(label_bytes.size())]='\0';
        }
        memcpy(tmpl.label,label_bytes.data(),sizeof(tmpl.label));
        const size_t material_choices[]={0U,1U,16U,32U,33U,HHSM_SOFT_MAX_OBJECT_BYTES,HHSM_SOFT_MAX_OBJECT_BYTES+1U};
        size_t material_length=material_choices[rng.range(sizeof(material_choices)/sizeof(material_choices[0]))];
        bool null_material=(rng.range(5U)==0U);
        tmpl.material=null_material?NULL:material.data();
        tmpl.material_length=material_length;
        tmpl.create_flags=rng.u32();
        if((rng.range(2U)==0U)&&((tmpl.create_flags&HHSM_OBJECT_CREATE_FLAG_GENERATE)!=0U))
        {
            tmpl.create_flags&=(uint32_t)~HHSM_OBJECT_CREATE_FLAG_GENERATE;
        }
        hhsm_object_t *created=NULL;
        hhsm_error_t err=(rng.range(4U)==0U)?
                         hhsm_object_create(env.session,&tmpl,&created):
                         hhsm_object_import(env.session,&tmpl,&created);
        if(err==HHSM_OK)
        {
            CHECK(created!=NULL);
            CHECK(destroy_and_close(created));
        }
        else
        {
            CHECK(created==NULL);
        }
    }

    uint32_t update_rounds=180U;
    for(uint32_t i=0U;i<update_rounds;i++)
    {
        CHECK(hhsm_object_get_attributes(data_object,&before)==HHSM_OK);
        hhsm_object_update_params_t update;
        hhsm_object_update_params_init(&update);
        const size_t sizes[]={0U,1U,sizeof(hhsm_object_update_params_t)-1U,
            sizeof(hhsm_object_update_params_t),sizeof(hhsm_object_update_params_t)+8U};
        update.struct_size=(uint32_t)sizes[rng.range(sizeof(sizes)/sizeof(sizes[0]))];
        update.update_mask=rng.u32();
        if((rng.range(2U)==0U)&&((update.update_mask&~HHSM_OBJECT_UPDATE_MASK)==0U))
        {
            update.update_mask&=HHSM_OBJECT_UPDATE_MASK;
        }
        update.flags=rng.u32();
        update.usage=rng.u32();
        update.allowed_mechanism_count=(uint32_t)(rng.range((size_t)HHSM_OBJECT_MAX_MECHANISMS+2U));
        for(size_t j=0U;j<HHSM_OBJECT_MAX_MECHANISMS;j++)
        {
            update.allowed_mechanisms[j]=(hhsm_mechanism_t)(rng.u32()%1024U);
        }
        update.id_length=(uint32_t)(rng.range((size_t)HHSM_OBJECT_ID_MAX+3U));
        for(size_t j=0U;j<HHSM_OBJECT_ID_MAX;j++)
        {
            update.id[j]=(uint8_t)rng.u32();
        }
        rng.fill((uint8_t *)update.label,sizeof(update.label));
        if((i%4U)!=0U)
        {
            update.label[sizeof(update.label)-1U]='\0';
        }
        hhsm_object_attributes_t attrs;
        hhsm_error_t err=hhsm_object_update_attributes(data_object,&update,&attrs);
        hhsm_object_attributes_t after;
        CHECK(hhsm_object_get_attributes(data_object,&after)==HHSM_OK);
        if(err!=HHSM_OK)
        {
            CHECK(attributes_equal(before,after));
        }
        else
        {
            CHECK(after.generation==before.generation+1U);
        }
    }

    /* 复制/旋转/查找参数模糊。 */
    const uint8_t key_material[16]={0x10,0x21,0x32,0x43,0x54,0x65,0x76,0x87,
                                    0x98,0xA9,0xBA,0xCB,0xDC,0xED,0xFE,0x0F};
    const hhsm_mechanism_t gcm_allowed[1]={HHSM_MECH_AES_GCM};
    hhsm_object_t *key_object=NULL;
    CHECK(import_secret(&env,HHSM_MECH_AES_GCM,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,gcm_allowed,1U,"FuzzAesKey",
            key_material,sizeof(key_material),&key_object));
    hhsm_object_attributes_t key_before;
    CHECK(hhsm_object_get_attributes(key_object,&key_before)==HHSM_OK);
    for(uint32_t i=0U;i<100U;i++)
    {
        hhsm_object_copy_params_t copy;
        hhsm_object_copy_params_init(&copy);
        const size_t sizes[]={0U,1U,sizeof(copy)-1U,sizeof(copy),sizeof(copy)+16U};
        copy.struct_size=(uint32_t)sizes[rng.range(sizeof(sizes)/sizeof(sizes[0]))];
        copy.flags=rng.u32();
        rng.fill((uint8_t *)copy.label,sizeof(copy.label));
        copy.label[sizeof(copy.label)-1U]='\0';
        copy.id_length=(uint32_t)(rng.range((size_t)HHSM_OBJECT_ID_MAX+3U));
        for(size_t j=0U;j<HHSM_OBJECT_ID_MAX;j++) copy.id[j]=(uint8_t)rng.u32();
        hhsm_object_t *copied=NULL;
        hhsm_error_t err=hhsm_object_copy(key_object,&copy,&copied);
        if(err==HHSM_OK)
        {
            CHECK(copied!=NULL);
            CHECK(destroy_and_close(copied));
        }
        else
        {
            CHECK(copied==NULL);
        }
        hhsm_object_attributes_t key_after_copy;
        CHECK(hhsm_object_get_attributes(key_object,&key_after_copy)==HHSM_OK);
        CHECK(attributes_equal(key_before,key_after_copy));

        hhsm_object_rotate_params_t rotate;
        hhsm_object_rotate_params_init(&rotate);
        rotate.struct_size=(uint32_t)sizes[rng.range(sizeof(sizes)/sizeof(sizes[0]))];
        rotate.flags=rng.u32();
        const uint64_t generations[]={0U,key_before.generation,key_before.generation+1U,UINT64_MAX};
        rotate.expected_generation=generations[rng.range(sizeof(generations)/sizeof(generations[0]))];
        const size_t rotate_lengths[]={0U,1U,16U,HHSM_SOFT_MAX_OBJECT_BYTES+1U};
        rotate.new_material_length=rotate_lengths[rng.range(sizeof(rotate_lengths)/sizeof(rotate_lengths[0]))];
        rotate.new_material=(rng.range(5U)==0U)?NULL:material.data();
        hhsm_object_attributes_t rotated;
        err=hhsm_object_rotate(key_object,&rotate,&rotated);
        hhsm_object_attributes_t key_after_rotate;
        CHECK(hhsm_object_get_attributes(key_object,&key_after_rotate)==HHSM_OK);
        if(err==HHSM_OK)
        {
            CHECK(key_after_rotate.generation==key_before.generation+1U);
            key_before=key_after_rotate;
        }
        else
        {
            CHECK(attributes_equal(key_before,key_after_rotate));
        }

        hhsm_object_find_params_t filter;
        hhsm_object_find_params_init(&filter);
        filter.match_flags=rng.u32();
        filter.object_class=(hhsm_object_class_t)classes[rng.range(sizeof(classes)/sizeof(classes[0]))];
        filter.id_length=(uint32_t)(rng.range((size_t)HHSM_OBJECT_ID_MAX+3U));
        rng.fill(filter.id,sizeof(filter.id));
        rng.fill((uint8_t *)filter.label,sizeof(filter.label));
        filter.label[sizeof(filter.label)-1U]='\0';
        hhsm_object_id_t ids[4]={0U,0U,0U,0U};
        size_t count=(rng.range(3U)==0U)?0U:rng.range(5U);
        hhsm_error_t find_err=hhsm_object_find(env.session,&filter,ids,&count);
        CHECK((find_err==HHSM_OK)||(find_err==HHSM_ERR_INVALID_ARGUMENT)||
              (find_err==HHSM_ERR_BUFFER_TOO_SMALL));
    }

    /* 原子状态/防回滚数据接口的异常长度与指针组合。 */
    hhsm_atomic_state_t *state=NULL;
    CHECK(hhsm_atomic_state_open(data_object,&state)==HHSM_OK);
    const uint8_t state_data[]={'s','t','a','t','e','-','d','a','t','a'};
    uint64_t generation=0U;
    CHECK(hhsm_atomic_state_compare_and_swap(state,0U,state_data,sizeof(state_data),&generation)==HHSM_OK);
    CHECK(generation==1U);
    uint8_t state_out[64];
    for(uint32_t i=0U;i<120U;i++)
    {
        const size_t bad_lengths[]={0U,1U,16U,HHSM_SOFT_MAX_STATE_BYTES,
            HHSM_SOFT_MAX_STATE_BYTES+1U,SIZE_MAX};
        size_t length=bad_lengths[rng.range(sizeof(bad_lengths)/sizeof(bad_lengths[0]))];
        bool null_data=(rng.range(3U)==0U);
        const uint8_t *data=null_data?NULL:material.data();
        if((length>material.size())&&(!null_data))
        {
            length=material.size();
        }
        const uint64_t expected_choices[]={0U,1U,2U,UINT64_MAX};
        uint64_t expected=expected_choices[rng.range(sizeof(expected_choices)/sizeof(expected_choices[0]))];
        uint64_t new_gen=0xAAAAAAAAAAAAAAAAULL;
        hhsm_error_t err=hhsm_atomic_state_compare_and_swap(state,expected,data,length,&new_gen);
        if((expected!=1U)||(data==NULL&&length>0U)||(length>HHSM_SOFT_MAX_STATE_BYTES))
        {
            CHECK(err!=HHSM_OK);
        }
        else if((expected==1U)&&((data!=NULL)||(length==0U))&&(length<=HHSM_SOFT_MAX_STATE_BYTES))
        {
            CHECK((err==HHSM_OK)||(err==HHSM_ERR_CONFLICT));
            if(err==HHSM_OK)
            {
                CHECK(new_gen>=2U);
                /* 回退到generation 1必须失败关闭。 */
                CHECK(hhsm_atomic_state_compare_and_swap(state,1U,state_data,sizeof(state_data),&new_gen)!=HHSM_OK);
                break;
            }
        }
        size_t read_length=rng.range(sizeof(state_out)+1U);
        uint64_t read_gen=0U;
        if(rng.range(3U)==0U)
        {
            CHECK(hhsm_atomic_state_read(state,NULL,&read_length,&read_gen)!=HHSM_OK ||
                  read_length==sizeof(state_data));
        }
        else
        {
            memset(state_out,0x5A,sizeof(state_out));
            hhsm_error_t read_err=hhsm_atomic_state_read(state,state_out,&read_length,&read_gen);
            if(read_err==HHSM_OK)
            {
                CHECK(read_length==sizeof(state_data));
                CHECK(memcmp(state_out,state_data,sizeof(state_data))==0);
            }
            else
            {
                CHECK(read_err==HHSM_ERR_BUFFER_TOO_SMALL);
            }
        }
    }
    CHECK(hhsm_atomic_state_close(state)==HHSM_OK);

    CHECK(close_object(key_object));
    CHECK(destroy_and_close(data_object));
    CHECK(env_destroy(&env));
    return true;
}

/* ------------------------------------------------------------------------- */
/* 机制参数/请求模糊                                                           */
/* ------------------------------------------------------------------------- */

struct ParamBuffers
{
    std::vector<uint8_t> storage;
    Rng *rng;
    explicit ParamBuffers(size_t size,Rng *random):storage(size,0),rng(random)
    {
        rng->fill(storage.data(),storage.size());
    }
    void set_pointer(const uint8_t *&pointer,size_t &length,size_t max_length)
    {
        uint32_t mode=rng->u32()%8U;
        if(mode==0U)
        {
            pointer=NULL;
            length=0U;
        }
        else if(mode==1U)
        {
            pointer=NULL;
            length=rng->range(65U)+1U;
        }
        else if(mode==2U)
        {
            pointer=storage.data();
            length=max_length+1U;
        }
        else if(mode==3U)
        {
            pointer=NULL;
            length=max_length+1U;
        }
        else
        {
            pointer=storage.data()+rng->range(16U);
            length=rng->range(256U+1U);
        }
    }
};

static bool test_mechanism_param_fuzz(void)
{
    Env env;
    CHECK(env_init(&env,false));
    Rng rng(UINT64_C(0x0B1EC7F033000001));

    const uint8_t aes_material[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    const hhsm_mechanism_t aes_allowed[2]={HHSM_MECH_AES_GCM,HHSM_MECH_AES_CBC};
    hhsm_object_t *aes_key=NULL;
    CHECK(import_secret(&env,HHSM_MECH_AES_GCM,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,aes_allowed,2U,
            "FuzzMechAes",aes_material,sizeof(aes_material),&aes_key));

    hhsm_mechanism_params_t ec_gen;
    hhsm_mechanism_params_init(&ec_gen);
    ec_gen.mechanism=HHSM_MECH_ECDSA;
    ec_gen.curve=HHSM_CURVE_P256;
    const hhsm_mechanism_t ec_allowed[2]={HHSM_MECH_ECDSA,HHSM_MECH_ECDH};
    hhsm_object_t *ec_key=NULL;
    CHECK(generate_private(&env,HHSM_MECH_ECDSA,HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DERIVE,
            ec_allowed,2U,"FuzzMechEc",&ec_gen,&ec_key));

    const hhsm_mechanism_t hkdf_allowed[1]={HHSM_MECH_HKDF};
    hhsm_object_t *hkdf_key=NULL;
    CHECK(import_secret(&env,HHSM_MECH_HKDF,HHSM_OBJECT_USAGE_DERIVE,hkdf_allowed,1U,
            "FuzzMechHkdf",aes_material,sizeof(aes_material),&hkdf_key));

    const uint32_t mechanisms[]={HHSM_MECH_NONE,HHSM_MECH_AES_GCM,
        HHSM_MECH_AES_CBC,HHSM_MECH_SHA256,HHSM_MECH_HMAC_SHA256,HHSM_MECH_HKDF,
        HHSM_MECH_PBKDF2,HHSM_MECH_ECDSA,HHSM_MECH_ECDH,HHSM_MECH_RANDOM,
        HHSM_MECH_RSA_PSS};
    const uint32_t kinds[]={HHSM_OPERATION_KIND_NONE,
        HHSM_OPERATION_KIND_SIGN,HHSM_OPERATION_KIND_VERIFY,HHSM_OPERATION_KIND_ENCRYPT,
        HHSM_OPERATION_KIND_DECRYPT,HHSM_OPERATION_KIND_DIGEST,HHSM_OPERATION_KIND_DERIVE,
        HHSM_OPERATION_KIND_WRAP,HHSM_OPERATION_KIND_UNWRAP,HHSM_OPERATION_KIND_RANDOM,
        HHSM_OPERATION_KIND_CUSTOM};
    const size_t max_input=HHSM_MECHANISM_MAX_INPUT_LENGTH;

    for(uint32_t i=0U;i<260U;i++)
    {
        ParamBuffers buffers(4096U,&rng);
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        const size_t sizes[]={0U,1U,4U,sizeof(params)-1U,sizeof(params),sizeof(params)+16U};
        params.struct_size=(uint32_t)sizes[rng.range(sizeof(sizes)/sizeof(sizes[0]))];
        params.flags=rng.u32();
        if((rng.range(2U)==0U)&&((params.flags&~HHSM_PARAM_FLAG_MASK)==0U))
        {
            params.flags&=HHSM_PARAM_FLAG_MASK;
        }
        params.mechanism=(hhsm_mechanism_t)mechanisms[rng.range(sizeof(mechanisms)/sizeof(mechanisms[0]))];
        params.kind=(hhsm_operation_kind_t)kinds[rng.range(sizeof(kinds)/sizeof(kinds[0]))];
        const uint32_t hashes[]={HHSM_HASH_NONE,HHSM_HASH_SHA256,
            HHSM_HASH_SHA384,HHSM_HASH_SHA1,HHSM_HASH_MD5,999U};
        params.hash=(hhsm_hash_algorithm_t)hashes[rng.range(sizeof(hashes)/sizeof(hashes[0]))];
        params.mgf_hash=(hhsm_hash_algorithm_t)hashes[rng.range(sizeof(hashes)/sizeof(hashes[0]))];
        params.prf_hash=(hhsm_hash_algorithm_t)hashes[rng.range(sizeof(hashes)/sizeof(hashes[0]))];
        const uint32_t curves[]={HHSM_CURVE_NONE,HHSM_CURVE_P256,
            HHSM_CURVE_SECP384R1,HHSM_CURVE_X25519,HHSM_CURVE_SECT163R1,
            0x7FFFFFFFU};
        params.curve=(hhsm_curve_t)curves[rng.range(sizeof(curves)/sizeof(curves[0]))];
        params.variant=rng.u32();
        params.algorithm=rng.u32();
        params.domain=rng.u32();
        params.public_exponent=rng.u32();
        params.iterations=rng.u32()%9U;
        params.memory_cost=rng.u32()%65U;
        params.parallelism=1U+rng.u32()%4U;
        params.r=rng.u32()%4U;
        params.p=1U+rng.u32()%4U;
        params.effective_bits=rng.u32();
        params.label_value=rng.u32();
        params.kdr=rng.u32();
        params.mode=rng.u32()%16U;
        params.include_length=rng.u32();
        params.raw_value=rng.u32();
        params.counter=rng.u32();
        params.n=rng.u32()%17U;
        params.key_bits=(size_t)(rng.u32()%2049U);
        params.q_bits=(size_t)(rng.u32()%513U);
        const size_t output_lengths[]={0U,1U,16U,32U,64U,512U,
            HHSM_MECHANISM_MAX_OUTPUT_LENGTH,HHSM_MECHANISM_MAX_OUTPUT_LENGTH+1U,SIZE_MAX};
        params.output_length=output_lengths[rng.range(sizeof(output_lengths)/sizeof(output_lengths[0]))];
        const size_t tag_sizes[]={0U,1U,8U,12U,16U,32U};
        params.tag_size=tag_sizes[rng.range(sizeof(tag_sizes)/sizeof(tag_sizes[0]))];
        params.pss_salt_length=rng.range(256U);
        buffers.set_pointer(params.nonce,params.nonce_length,max_input);
        buffers.set_pointer(params.iv,params.iv_length,max_input);
        buffers.set_pointer(params.aad,params.aad_length,HHSM_MECHANISM_MAX_AAD_LENGTH);
        /* tag为输入/验证标签，避免非空但长度0的指针导致意外成功写入 */
        const uint8_t *tag_in=NULL;
        size_t tag_in_len=0U;
        buffers.set_pointer(tag_in,tag_in_len,max_input);
        params.tag=tag_in;
        params.tag_length=tag_in_len;
        buffers.set_pointer(params.salt,params.salt_length,max_input);
        buffers.set_pointer(params.info,params.info_length,max_input);
        buffers.set_pointer(params.label,params.label_length,max_input);
        buffers.set_pointer(params.context,params.context_length,max_input);
        buffers.set_pointer(params.id,params.id_length,max_input);
        buffers.set_pointer(params.custom,params.custom_length,max_input);
        buffers.set_pointer(params.secret,params.secret_length,max_input);
        buffers.set_pointer(params.ad,params.ad_length,max_input);
        buffers.set_pointer(params.nonce2,params.nonce2_length,max_input);
        buffers.set_pointer(params.info2,params.info2_length,max_input);
        buffers.set_pointer(params.info3,params.info3_length,max_input);
        buffers.set_pointer(params.spii,params.spii_length,max_input);
        buffers.set_pointer(params.spir,params.spir_length,max_input);
        buffers.set_pointer(params.dh_p,params.dh_p_length,HHSM_MAX_DH_PARAM_BYTES);
        buffers.set_pointer(params.dh_g,params.dh_g_length,HHSM_MAX_DH_PARAM_BYTES);
        buffers.set_pointer(params.dh_q,params.dh_q_length,HHSM_MAX_DH_PARAM_BYTES);
        buffers.set_pointer(params.ukm,params.ukm_length,HGOST_CURVE_BYTES_MAX);
        buffers.set_pointer(params.seed,params.seed_length,max_input);
        buffers.set_pointer(params.randomizer,params.randomizer_length,max_input);
        buffers.set_pointer(params.mu,params.mu_length,max_input);
        /* 未在set_pointer中处理的可选输出指针保持空，避免随机指针被写入。 */
        params.pss_salt=NULL;
        params.tag_out=NULL;
        params.tag_out_capacity=0U;
        params.tag_out_length=NULL;
        params.shared_secret=NULL;
        params.shared_secret_capacity=0U;
        params.shared_secret_length=NULL;
        params.hpke_mode=rng.u32()%8U;

        hhsm_object_t *target=((i%3U)==0U)?aes_key:(((i%3U)==1U)?ec_key:hkdf_key);
        hhsm_object_operation_request_t request;
        hhsm_object_operation_request_init(&request);
        const size_t request_sizes[]={0U,1U,4U,
            offsetof(hhsm_object_operation_request_t,parameters),
            offsetof(hhsm_object_operation_request_t,parameters)+sizeof(void *),
            sizeof(request)-1U,sizeof(request)};
        request.struct_size=(uint32_t)request_sizes[rng.range(sizeof(request_sizes)/sizeof(request_sizes[0]))];
        request.kind=params.kind;
        request.mechanism=params.mechanism;
        request.parameters=(rng.range(4U)==0U)?NULL:&params;
        const uint8_t input_small[64]={'f','u','z','z'};
        size_t input_length_choices[]={0U,1U,4U,64U,max_input+1U,SIZE_MAX};
        size_t input_length=input_length_choices[rng.range(sizeof(input_length_choices)/sizeof(input_length_choices[0]))];
        request.input=(input_length<=sizeof(input_small))?input_small:NULL;
        request.input_length=input_length;
        uint8_t output[512];
        memset(output,0xA5,sizeof(output));
        size_t output_length=0U;
        request.output=output;
        request.output_capacity=sizeof(output);
        request.output_length=&output_length;
        hhsm_error_t err=hhsm_object_use(target,&request);
        if((err!=HHSM_OK)&&(err!=HHSM_ERR_BUFFER_TOO_SMALL))
        {
            CHECK(output_length==0U);
            CHECK(is_all_zero(output,sizeof(output)));
        }
        else if(err==HHSM_ERR_BUFFER_TOO_SMALL)
        {
            CHECK(output_length==0U);
            CHECK(is_all_zero(output,sizeof(output)));
        }

        /* 多段打开/更新/终止/中止随机参数与失败清理。 */
        hhsm_mechanism_operation_t *operation=NULL;
        hhsm_object_t *op_key=((i%5U)==0U)?aes_key:NULL;
        err=hhsm_mechanism_operation_open(env.session,op_key,&params,&operation);
        if(err==HHSM_OK)
        {
            CHECK(operation!=NULL);
            uint8_t stage[128];
            memset(stage,0x5A,sizeof(stage));
            size_t stage_len=0U;
            uint8_t input_bytes[32];
            rng.fill(input_bytes,sizeof(input_bytes));
            hhsm_error_t up_err=hhsm_mechanism_operation_update(operation,input_bytes,
                    rng.range(sizeof(input_bytes)+1U),stage,sizeof(stage),&stage_len);
            if(up_err!=HHSM_OK)
            {
                CHECK(stage_len==0U && is_all_zero(stage,sizeof(stage)));
            }
            memset(stage,0x5A,sizeof(stage));
            stage_len=0U;
            hhsm_error_t fin_err=hhsm_mechanism_operation_final(operation,stage,sizeof(stage),&stage_len);
            if(fin_err!=HHSM_OK)
            {
                CHECK(stage_len==0U && is_all_zero(stage,sizeof(stage)));
            }
            hhsm_error_t abort_err=hhsm_mechanism_operation_abort(operation);
            CHECK((abort_err==HHSM_OK)||(abort_err==HHSM_ERR_INVALID_HANDLE));
        }
        else
        {
            CHECK(operation==NULL);
        }
    }

    /* 异常枚举原始值（通过字节写入避免在C++侧加载非法枚举值）。 */
    {
        const uint32_t bad_mechanism=0x7FFFFFFFU;
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.kind=HHSM_OPERATION_KIND_ENCRYPT;
        memcpy(&params.mechanism,&bad_mechanism,sizeof(bad_mechanism));
        hhsm_object_operation_request_t request;
        hhsm_object_operation_request_init(&request);
        request.kind=HHSM_OPERATION_KIND_ENCRYPT;
        request.mechanism=HHSM_MECH_AES_GCM;
        request.parameters=&params;
        const uint8_t plain[1]={0U};
        uint8_t out[32];
        size_t out_len=0U;
        request.input=plain;
        request.input_length=1U;
        request.output=out;
        request.output_capacity=sizeof(out);
        request.output_length=&out_len;
        hhsm_error_t bad_err=hhsm_object_use(aes_key,&request);
        CHECK(bad_err!=HHSM_OK);
        CHECK(out_len==0U && is_all_zero(out,sizeof(out)));
        hhsm_mechanism_operation_t *bad_op=NULL;
        CHECK(hhsm_mechanism_operation_open(env.session,aes_key,&params,&bad_op)!=HHSM_OK);
        CHECK(bad_op==NULL);
    }
    /* 显式边界：超大长度必须在拷贝/分配前拒绝。 */
    {
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_SHA256;
        params.kind=HHSM_OPERATION_KIND_DIGEST;
        params.output_length=HHSM_MECHANISM_MAX_OUTPUT_LENGTH+1U;
        hhsm_mechanism_operation_t *operation=NULL;
        CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&operation)==HHSM_ERR_INVALID_ARGUMENT);
        CHECK(operation==NULL);
        uint8_t buffer[16];
        size_t length=0U;
        CHECK(hhsm_mechanism_operation_update(NULL,buffer,sizeof(buffer),buffer,sizeof(buffer),&length)==HHSM_ERR_INVALID_HANDLE);
        CHECK(hhsm_mechanism_operation_final(NULL,buffer,sizeof(buffer),&length)==HHSM_ERR_INVALID_HANDLE);
        CHECK(hhsm_mechanism_operation_abort(NULL)==HHSM_ERR_INVALID_HANDLE);
    }

    CHECK(close_object(hkdf_key));
    CHECK(close_object(ec_key));
    CHECK(close_object(aes_key));
    CHECK(env_destroy(&env));
    return true;
}

/* ------------------------------------------------------------------------- */
/* 持久化/备份/密钥blob序列化模糊                                              */
/* ------------------------------------------------------------------------- */

struct PersistStore
{
    hhsm_memory_store_config_t config;
    hhsm_store_ops_t ops;
    void *usr;
};

static bool persist_store_init(PersistStore *store)
{
    memset(store,0,sizeof(*store));
    hhsm_memory_store_config_init(&store->config);
    store->config.max_entries=8U;
    store->config.max_value_bytes=HHSM_MEMORY_STORE_MAX_VALUE_BYTES;
    return hhsm_memory_store_create(&store->config,&store->ops,&store->usr)==HHSM_OK;
}

static void persist_store_destroy(PersistStore *store)
{
    if(store->usr!=NULL)
    {
        hhsm_memory_store_destroy(store->usr);
        store->usr=NULL;
    }
}

static void fill_soft_persist_config(hhsm_soft_config_t *cfg,PersistStore *store)
{
    hhsm_soft_config_init(cfg);
    cfg->slot_count=2U;
    cfg->pin_hash_iterations=100U;
    const char pass[]="fuzz-persist-pass";
    memcpy(cfg->persistence_passphrase,pass,sizeof(pass)-1U);
    cfg->persistence_passphrase_length=(uint32_t)(sizeof(pass)-1U);
    cfg->persistence_kdf_iterations=100U;
    cfg->store_ops=store->ops;
    cfg->store_usr=store->usr;
    snprintf(cfg->persistence_key,sizeof(cfg->persistence_key),"fuzz-key");
}

static bool create_persist_provider(hhsm_context_t **context_out,hhsm_provider_t **provider_out,
        hhsm_soft_config_t *cfg,hhsm_error_t *err_out)
{
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    hhsm_context_t *context=NULL;
    hhsm_error_t err=hhsm_context_create(&runtime,&context);
    if(err!=HHSM_OK)
    {
        *err_out=err;
        return false;
    }
    hhsm_provider_t *provider=NULL;
    err=hhsm_soft_provider_create(context,cfg,&provider);
    *err_out=err;
    if(err!=HHSM_OK)
    {
        hhsm_context_destroy(context);
        *context_out=NULL;
        *provider_out=NULL;
        return false;
    }
    *context_out=context;
    *provider_out=provider;
    return true;
}

static bool init_persist_token(hhsm_provider_t *provider,hhsm_session_t **out_session)
{
    const uint8_t so_pin[]={'S','O','P','I','N','1'};
    const uint8_t user_pin[]={'U','S','E','R','1'};
    if(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"FuzzPersistTok")!=HHSM_OK)
    {
        return false;
    }
    hhsm_session_open_params_t op;
    hhsm_session_open_params_init(&op);
    op.slot_id=0U;
    op.flags=HHSM_SESSION_FLAG_READ_WRITE;
    hhsm_session_t *session=NULL;
    if(hhsm_session_open(provider,&op,&session)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_user_pin_set(session,user_pin,sizeof(user_pin))!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_logout(session)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_close(session)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_open(provider,&op,out_session)!=HHSM_OK)
    {
        return false;
    }
    return hhsm_session_login(*out_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK;
}

struct BackupFixture
{
    std::vector<uint8_t> blob;
    hhsm_persist_header_t header;
    uint8_t salt[HHSM_SOFT_PERSIST_SALT_LENGTH];
    uint8_t key[32];
    std::vector<uint8_t> plaintext;
};

static bool backup_fixture_init(BackupFixture *fixture,hhsm_session_t *session,
        const uint8_t *pass,size_t pass_length)
{
    fixture->blob.clear();
    memset(&fixture->header,0,sizeof(fixture->header));
    memset(fixture->salt,0,sizeof(fixture->salt));
    memset(fixture->key,0,sizeof(fixture->key));
    fixture->plaintext.clear();
    hhsm_backup_params_t params;
    hhsm_backup_params_init(&params);
    params.passphrase=pass;
    params.passphrase_length=pass_length;
    params.kdf_iterations=100U;
    size_t required=0U;
    if(hhsm_session_backup_export(session,0U,&params,NULL,0U,&required)!=HHSM_ERR_BUFFER_TOO_SMALL)
    {
        return false;
    }
    fixture->blob.assign(required,0U);
    size_t length=required;
    if(hhsm_session_backup_export(session,0U,&params,fixture->blob.data(),fixture->blob.size(),&length)!=HHSM_OK)
    {
        return false;
    }
    fixture->blob.resize(length);
    static const uint8_t magic[8]={'H','H','S','M','B','K','0','1'};
    const uint8_t *salt=NULL,*nonce=NULL,*ciphertext=NULL,*tag=NULL;
    if(hhsm_persist_parse(magic,FUZZ_PERSIST_FORMAT_VERSION,fixture->blob.data(),fixture->blob.size(),
            &fixture->header,&salt,&nonce,&ciphertext,&tag)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_persist_derive_key(pass,pass_length,salt,fixture->header.salt_length,
            fixture->header.kdf_iterations,fixture->key)!=HHSM_OK)
    {
        return false;
    }
    memcpy(fixture->salt,salt,HHSM_SOFT_PERSIST_SALT_LENGTH);
    fixture->plaintext.assign(fixture->header.plaintext_length,0U);
    if(hhsm_persist_open(fixture->blob.data(),fixture->blob.size(),&fixture->header,
            salt,nonce,ciphertext,tag,fixture->key,fixture->plaintext.data(),
            fixture->plaintext.size())!=HHSM_OK)
    {
        return false;
    }
    return true;
}

static bool backup_fixture_rebuild(const BackupFixture *fixture,const std::vector<uint8_t> &plaintext,
        std::vector<uint8_t> *out_blob)
{
    static const uint8_t magic[8]={'H','H','S','M','B','K','0','1'};
    if(plaintext.size()>(SIZE_MAX-FUZZ_PERSIST_BLOB_OVERHEAD))
    {
        return false;
    }
    size_t total=FUZZ_PERSIST_BLOB_OVERHEAD+plaintext.size();
    out_blob->assign(total,0U);
    size_t written=0U;
    const uint8_t empty_plaintext=0U;
    const uint8_t *plaintext_ptr=plaintext.empty()?&empty_plaintext:plaintext.data();
    if(hhsm_persist_seal(magic,fixture->header.flags,fixture->header.slot_id,
            fixture->header.token_id,0U,fixture->header.token_generation,
            fixture->header.kdf_iterations,fixture->salt,fixture->key,
            plaintext_ptr,plaintext.size(),out_blob->data(),out_blob->size(),
            &written)!=HHSM_OK)
    {
        return false;
    }
    out_blob->resize(written);
    return true;
}

struct SnapshotOffsets
{
    size_t object_count=0U;
    struct Object
    {
        size_t object_id=0U;
        size_t object_class=0U;
        size_t flags=0U;
        size_t usage=0U;
        size_t algorithm=0U;
        size_t mechanism_count=0U;
        size_t id_length=0U;
        size_t material_length=0U;
    };
    std::vector<Object> objects;
    size_t state_count=0U;
    struct State
    {
        size_t object_id=0U;
        size_t generation=0U;
        size_t data_length=0U;
    };
    std::vector<State> states;
};

struct SnapshotReader
{
    const uint8_t *data;
    size_t length;
    size_t offset;
    bool ok;
    SnapshotReader(const std::vector<uint8_t> &buffer):data(buffer.data()),length(buffer.size()),offset(0U),ok(true) {}
    bool bytes(uint8_t *out,size_t count)
    {
        if((!ok)||(count>(length-offset)))
        {
            ok=false;
            return false;
        }
        if((out!=NULL)&&(count>0U))
        {
            memcpy(out,data+offset,count);
        }
        offset+=count;
        return true;
    }
    bool u8(uint8_t *out)
    {
        if((!ok)||(offset>=length))
        {
            ok=false;
            return false;
        }
        *out=data[offset++];
        return true;
    }
    bool u32(uint32_t *out)
    {
        if((!ok)||(offset+4U>length))
        {
            ok=false;
            return false;
        }
        uint32_t value=0U;
        for(size_t i=0U;i<4U;i++) value|=(uint32_t)data[offset+i]<<(8U*i);
        *out=value;
        offset+=4U;
        return true;
    }
    bool u64(uint64_t *out)
    {
        if((!ok)||(offset+8U>length))
        {
            ok=false;
            return false;
        }
        uint64_t value=0U;
        for(size_t i=0U;i<8U;i++) value|=(uint64_t)data[offset+i]<<(8U*i);
        *out=value;
        offset+=8U;
        return true;
    }
};

static bool parse_snapshot_offsets(const std::vector<uint8_t> &plaintext,SnapshotOffsets *offsets)
{
    SnapshotReader reader(plaintext);
    uint8_t magic[8];
    uint32_t version=0U;
    uint8_t initialized=0U;
    uint64_t token_id=0U,next_object_id=0U;
    uint8_t token_label[HHSM_LABEL_MAX];
    if(!reader.bytes(magic,sizeof(magic))||
            !reader.u32(&version)||
            !reader.u8(&initialized)||
            !reader.u64(&token_id)||
            !reader.bytes(token_label,sizeof(token_label))||
            !reader.u64(&next_object_id))
    {
        return false;
    }
    (void)version; (void)initialized; (void)token_id; (void)next_object_id; (void)token_label;
    for(int pin=0;pin<2;pin++)
    {
        uint8_t pin_init=0U;
        uint32_t failures=0U,iterations=0U;
        uint64_t timestamp=0U;
        uint8_t pin_tail[HHSM_SOFT_PIN_SALT_LENGTH+HHSM_SOFT_PIN_HASH_LENGTH];
        if(!reader.u8(&pin_init)||!reader.u32(&failures)||
                !reader.u64(&timestamp)||!reader.u64(&timestamp)||
                !reader.u32(&iterations)||
                !reader.bytes(pin_tail,sizeof(pin_tail)))
        {
            return false;
        }
        (void)pin_init; (void)failures; (void)iterations; (void)timestamp; (void)pin_tail;
    }
    offsets->object_count=reader.offset;
    uint32_t object_count=0U;
    if(!reader.u32(&object_count))
    {
        return false;
    }
    offsets->objects.clear();
    for(uint32_t i=0U;i<object_count;i++)
    {
        SnapshotOffsets::Object object;
        uint64_t object_id=0U;
        uint32_t value=0U,mechanism_count=0U,id_length=0U,material_length=0U;
        object.object_id=reader.offset;
        if(!reader.u64(&object_id)) return false;
        object.object_class=reader.offset;
        if(!reader.u32(&value)) return false;
        object.flags=reader.offset;
        if(!reader.u32(&value)) return false;
        object.usage=reader.offset;
        if(!reader.u32(&value)) return false;
        object.algorithm=reader.offset;
        if(!reader.u32(&value)) return false;
        object.mechanism_count=reader.offset;
        if(!reader.u32(&mechanism_count)) return false;
        uint8_t scratch[256];
        if((size_t)mechanism_count*4U>sizeof(scratch)||!reader.bytes(scratch,(size_t)mechanism_count*4U))
        {
            return false;
        }
        object.id_length=reader.offset;
        if(!reader.u32(&id_length)||(id_length>sizeof(scratch))) return false;
        if(!reader.bytes(scratch,id_length)) return false;
        if(!reader.bytes(scratch,HHSM_OBJECT_LABEL_MAX)) return false;
        uint32_t generation=0U;
        if(!reader.u32(&generation)) return false;
        uint64_t timestamp=0U;
        if(!reader.u64(&timestamp)||!reader.u64(&timestamp)) return false;
        object.material_length=reader.offset;
        if(!reader.u32(&material_length)||(material_length>1024U*1024U)) return false;
        std::vector<uint8_t> material_skip(material_length);
        if(!reader.bytes(material_skip.data(),material_length)) return false;
        if(version>=2U)
        {
            uint8_t stateful_failed=0U;
            if(!reader.u8(&stateful_failed)||(stateful_failed>1U)) return false;
        }
        (void)object_id; (void)value; (void)generation; (void)timestamp;
        offsets->objects.push_back(object);
    }
    offsets->state_count=reader.offset;
    uint32_t state_count=0U;
    if(!reader.u32(&state_count)) return false;
    offsets->states.clear();
    for(uint32_t i=0U;i<state_count;i++)
    {
        SnapshotOffsets::State state;
        uint64_t object_id=0U,generation=0U;
        uint32_t data_length=0U;
        state.object_id=reader.offset;
        if(!reader.u64(&object_id)) return false;
        state.generation=reader.offset;
        if(!reader.u64(&generation)) return false;
        state.data_length=reader.offset;
        if(!reader.u32(&data_length)||(data_length>HHSM_SOFT_MAX_STATE_BYTES)) return false;
        std::vector<uint8_t> state_skip(data_length);
        if(!reader.bytes(state_skip.data(),data_length)) return false;
        (void)object_id; (void)generation;
        offsets->states.push_back(state);
    }
    if(!reader.ok) return false;
    return (reader.offset==plaintext.size());
}

static void put_u32_le(std::vector<uint8_t> &buffer,size_t offset,uint32_t value)
{
    for(size_t i=0U;i<4U;i++) buffer[offset+i]=(uint8_t)((value>>(8U*i))&0xFFU);
}

static void put_u64_le(std::vector<uint8_t> &buffer,size_t offset,uint64_t value)
{
    for(size_t i=0U;i<8U;i++) buffer[offset+i]=(uint8_t)((value>>(8U*i))&0xFFU);
}

static bool test_persistence_fuzz(void)
{
    Rng rng(UINT64_C(0x0B1EC7F044000001));
    PersistStore store;
    CHECK(persist_store_init(&store));
    hhsm_soft_config_t cfg;
    fill_soft_persist_config(&cfg,&store);
    hhsm_context_t *context=NULL;
    hhsm_provider_t *provider=NULL;
    hhsm_error_t err=HHSM_OK;
    CHECK(create_persist_provider(&context,&provider,&cfg,&err));
    hhsm_session_t *session=NULL;
    CHECK(init_persist_token(provider,&session));

    const uint8_t data_material[]={'f','u','z','z','-','s','n','a','p','s','h','o','t'};
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(tmpl.label,sizeof(tmpl.label),"FuzzSnapOne");
    tmpl.id[0]=0xA1U; tmpl.id[1]=0xB2U; tmpl.id_length=2U;
    tmpl.material=data_material;
    tmpl.material_length=sizeof(data_material);
    hhsm_object_t *object1=NULL;
    CHECK(hhsm_object_import(session,&tmpl,&object1)==HHSM_OK);
    hhsm_object_attributes_t attrs1;
    CHECK(hhsm_object_get_attributes(object1,&attrs1)==HHSM_OK);
    CHECK(attrs1.object_id!=0U);
    const uint8_t data_material2[]={'f','u','z','z','-','s','n','a','p','s','h','o','t','2'};
    snprintf(tmpl.label,sizeof(tmpl.label),"FuzzSnapTwo");
    tmpl.material=data_material2;
    tmpl.material_length=sizeof(data_material2);
    hhsm_object_t *object2=NULL;
    CHECK(hhsm_object_import(session,&tmpl,&object2)==HHSM_OK);
    hhsm_object_attributes_t attrs2;
    CHECK(hhsm_object_get_attributes(object2,&attrs2)==HHSM_OK);
    CHECK(attrs2.object_id!=attrs1.object_id);
    for(int idx=0;idx<2;idx++)
    {
        hhsm_object_t *target=(idx==0)?object1:object2;
        hhsm_atomic_state_t *state=NULL;
        CHECK(hhsm_atomic_state_open(target,&state)==HHSM_OK);
        const uint8_t state_payload[]={ 's','t','a','t','e',(uint8_t)('0'+idx) };
        uint64_t generation=0U;
        CHECK(hhsm_atomic_state_compare_and_swap(state,0U,state_payload,sizeof(state_payload),&generation)==HHSM_OK);
        CHECK(generation==1U);
        CHECK(hhsm_atomic_state_close(state)==HHSM_OK);
    }

    /* 持久化记录blob序列化模糊：读取有效slot blob并构造单字节变异/截断。 */
    char key_name[HHSM_STORAGE_KEY_MAX+24U];
    snprintf(key_name,sizeof(key_name),"fuzz-key.slot0");
    size_t blob_length=0U;
    uint64_t blob_generation=0U;
    CHECK(store.ops.load(store.usr,key_name,NULL,&blob_length,&blob_generation)==HHSM_OK);
    std::vector<uint8_t> good_blob(blob_length,0U);
    size_t loaded=blob_length;
    uint64_t loaded_generation=0U;
    CHECK(store.ops.load(store.usr,key_name,good_blob.data(),&loaded,&loaded_generation)==HHSM_OK);
    CHECK((loaded==blob_length)&&(loaded_generation==blob_generation));
    hhsm_object_close(object1);
    hhsm_object_close(object2);
    hhsm_session_close(session);
    hhsm_context_unregister_provider(context,provider);
    hhsm_context_destroy(context);
    context=NULL;
    provider=NULL;
    persist_store_destroy(&store);

    std::vector<std::vector<uint8_t> > persist_variants;
    const size_t prefix_points[]={0U,7U,8U,15U,24U,32U,FUZZ_PERSIST_HEADER_SIZE-1U,
        FUZZ_PERSIST_HEADER_SIZE,FUZZ_PERSIST_BLOB_OVERHEAD-1U,FUZZ_PERSIST_BLOB_OVERHEAD};
    for(size_t i=0U;i<sizeof(prefix_points)/sizeof(prefix_points[0]);i++)
    {
        size_t length=prefix_points[i];
        if(length<good_blob.size())
        {
            persist_variants.push_back(std::vector<uint8_t>(good_blob.begin(),good_blob.begin()+(long)length));
        }
    }
    {
        std::vector<uint8_t> truncated=good_blob;
        truncated.resize(truncated.size()-1U);
        persist_variants.push_back(truncated);
        truncated=good_blob;
        truncated.resize(truncated.size()-17U);
        persist_variants.push_back(truncated);
        std::vector<uint8_t> extended=good_blob;
        extended.push_back(0x5AU);
        persist_variants.push_back(extended);
    }
    const size_t header_mutations[]={0U,7U,8U,11U,12U,15U,16U,23U,24U,31U,32U,39U,
        40U,47U,52U,55U,56U,59U,60U,63U};
    std::vector<size_t> mutation_offsets(header_mutations,header_mutations+sizeof(header_mutations)/sizeof(header_mutations[0]));
    if(good_blob.size()>FUZZ_PERSIST_HEADER_SIZE)
    {
        mutation_offsets.push_back(FUZZ_PERSIST_HEADER_SIZE);
        mutation_offsets.push_back(good_blob.size()/2U);
        mutation_offsets.push_back(good_blob.size()-1U);
    }
    for(size_t i=0U;i<mutation_offsets.size();i++)
    {
        size_t offset=mutation_offsets[i];
        if((offset>=48U)&&(offset<52U)) continue; /* kdf迭代次数单独定向测试 */
        if(offset>=good_blob.size()) continue;
        for(int bit=0;bit<2;bit++)
        {
            std::vector<uint8_t> mutated=good_blob;
            mutated[offset]^=(bit==0)?0x01U:0x80U;
            persist_variants.push_back(mutated);
        }
    }
    {
        std::vector<uint8_t> bad_kdf=good_blob;
        put_u32_le(bad_kdf,48U,0U);
        persist_variants.push_back(bad_kdf);
        bad_kdf=good_blob;
        put_u32_le(bad_kdf,48U,HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX+1U);
        persist_variants.push_back(bad_kdf);
        bad_kdf=good_blob;
        put_u32_le(bad_kdf,48U,1U);
        persist_variants.push_back(bad_kdf);
        bad_kdf=good_blob;
        put_u32_le(bad_kdf,52U,HHSM_SOFT_PERSIST_SALT_LENGTH+1U);
        persist_variants.push_back(bad_kdf);
        bad_kdf=good_blob;
        put_u32_le(bad_kdf,60U,HHSM_PERSIST_MAX_PLAINTEXT_BYTES+1U);
        persist_variants.push_back(bad_kdf);
    }
    for(size_t i=0U;i<persist_variants.size();i++)
    {
        PersistStore bad_store;
        CHECK(persist_store_init(&bad_store));
        const std::vector<uint8_t> &blob=persist_variants[i];
        uint64_t gen=blob_generation;
        if(blob.empty())
        {
            /* 存储层不接受空值，种子空对象应返回NOT_FOUND，provider创建空令牌成功。 */
            hhsm_soft_config_t bad_cfg;
            fill_soft_persist_config(&bad_cfg,&bad_store);
            hhsm_context_t *bad_context=NULL;
            hhsm_provider_t *bad_provider=NULL;
            hhsm_error_t create_err=HHSM_OK;
            CHECK(create_persist_provider(&bad_context,&bad_provider,&bad_cfg,&create_err));
            hhsm_context_unregister_provider(bad_context,bad_provider);
            hhsm_context_destroy(bad_context);
            persist_store_destroy(&bad_store);
            continue;
        }
        hhsm_error_t store_err=bad_store.ops.store(bad_store.usr,key_name,blob.data(),blob.size(),0U,gen);
        if(store_err!=HHSM_OK)
        {
            persist_store_destroy(&bad_store);
            continue;
        }
        hhsm_soft_config_t bad_cfg;
        fill_soft_persist_config(&bad_cfg,&bad_store);
        hhsm_context_t *bad_context=NULL;
        hhsm_provider_t *bad_provider=NULL;
        hhsm_error_t create_err=HHSM_OK;
        bool ok=create_persist_provider(&bad_context,&bad_provider,&bad_cfg,&create_err);
        CHECK(!ok);
        CHECK((create_err!=HHSM_OK)&&(bad_context==NULL)&&(bad_provider==NULL));
        persist_store_destroy(&bad_store);
    }
    {
        /* store generation与header不一致、外部CAS推进冲突。 */
        PersistStore bad_store;
        CHECK(persist_store_init(&bad_store));
        CHECK(bad_store.ops.store(bad_store.usr,key_name,good_blob.data(),good_blob.size(),
                0U,blob_generation+5U)==HHSM_OK);
        hhsm_soft_config_t bad_cfg;
        fill_soft_persist_config(&bad_cfg,&bad_store);
        hhsm_context_t *bad_context=NULL;
        hhsm_provider_t *bad_provider=NULL;
        hhsm_error_t create_err=HHSM_OK;
        CHECK(!create_persist_provider(&bad_context,&bad_provider,&bad_cfg,&create_err));
        CHECK(create_err==HHSM_ERR_INTEGRITY);
        persist_store_destroy(&bad_store);
    }

    /* 无密钥blob随机字节序列化模糊。 */
    for(uint32_t i=0U;i<80U;i++)
    {
        static const char *magics[]={"HHSPR001","HHSMBK01","HHSMSNP1","HHSMKW01","HHSPR002","XXXXXXXX"};
        size_t length=8U+rng.range(200U);
        std::vector<uint8_t> random_blob(length,0U);
        rng.fill(random_blob.data(),random_blob.size());
        memcpy(random_blob.data(),magics[rng.range(sizeof(magics)/sizeof(magics[0]))],8U);
        if(rng.range(2U)==0U)
        {
            put_u32_le(random_blob,8U,FUZZ_PERSIST_FORMAT_VERSION);
        }
        if(rng.range(3U)==0U)
        {
            /* 构造声明长度自洽但内容随机的头部，驱动认证失败路径。 */
            size_t plaintext_length=random_blob.size()>FUZZ_PERSIST_BLOB_OVERHEAD?
                    random_blob.size()-FUZZ_PERSIST_BLOB_OVERHEAD:0U;
            if(random_blob.size()>=FUZZ_PERSIST_BLOB_OVERHEAD)
            {
                put_u32_le(random_blob,48U,1U);
                put_u32_le(random_blob,52U,HHSM_SOFT_PERSIST_SALT_LENGTH);
                put_u32_le(random_blob,56U,HHSM_SOFT_PERSIST_NONCE_LENGTH);
                put_u32_le(random_blob,60U,(uint32_t)plaintext_length);
            }
        }
        static const uint8_t magic[8]={'H','H','S','M','B','K','0','1'};
        hhsm_persist_header_t header;
        const uint8_t *salt=NULL,*nonce=NULL,*ciphertext=NULL,*tag=NULL;
        hhsm_error_t parse_err=hhsm_persist_parse(magic,FUZZ_PERSIST_FORMAT_VERSION,
                random_blob.data(),random_blob.size(),&header,&salt,&nonce,&ciphertext,&tag);
        CHECK(parse_err!=HHSM_OK || header.plaintext_length<=random_blob.size());
        CHECK(hhsm_persist_parse(NULL,FUZZ_PERSIST_FORMAT_VERSION,random_blob.data(),random_blob.size(),
                &header,&salt,&nonce,&ciphertext,&tag)==HHSM_ERR_INVALID_ARGUMENT);
        CHECK(hhsm_persist_parse(magic,FUZZ_PERSIST_FORMAT_VERSION,NULL,random_blob.size(),
                &header,&salt,&nonce,&ciphertext,&tag)==HHSM_ERR_INVALID_ARGUMENT);
    }

    /* 重新建立 provider，导出备份并执行备份还原模糊及认证快照变异。 */
    PersistStore store2;
    CHECK(persist_store_init(&store2));
    hhsm_soft_config_t cfg2;
    fill_soft_persist_config(&cfg2,&store2);
    CHECK(create_persist_provider(&context,&provider,&cfg2,&err));
    CHECK(init_persist_token(provider,&session));
    const uint8_t so_pin[]={'S','O','P','I','N','1'};
    hhsm_session_t *so_session=NULL;
    {
        hhsm_session_open_params_t so_open;
        hhsm_session_open_params_init(&so_open);
        so_open.slot_id=0U;
        so_open.flags=HHSM_SESSION_FLAG_READ_WRITE;
        CHECK(hhsm_session_open(provider,&so_open,&so_session)==HHSM_OK);
        CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    }
    const uint8_t obj_material[]={'b','a','c','k','u','p','-','f','u','z','z'};
    hhsm_object_template_t btmpl;
    hhsm_object_template_init(&btmpl);
    btmpl.object_class=HHSM_OBJECT_CLASS_DATA;
    snprintf(btmpl.label,sizeof(btmpl.label),"FuzzBackupOne");
    btmpl.id[0]=0x33U; btmpl.id_length=1U;
    btmpl.material=obj_material;
    btmpl.material_length=sizeof(obj_material);
    hhsm_object_t *bobj1=NULL;
    CHECK(hhsm_object_import(session,&btmpl,&bobj1)==HHSM_OK);
    hhsm_object_attributes_t battrs1;
    CHECK(hhsm_object_get_attributes(bobj1,&battrs1)==HHSM_OK);
    CHECK(battrs1.object_id!=0U);
    snprintf(btmpl.label,sizeof(btmpl.label),"FuzzBackupTwo");
    btmpl.id[0]=0x44U;
    hhsm_object_t *bobj2=NULL;
    CHECK(hhsm_object_import(session,&btmpl,&bobj2)==HHSM_OK);
    hhsm_object_attributes_t battrs2;
    CHECK(hhsm_object_get_attributes(bobj2,&battrs2)==HHSM_OK);
    CHECK(battrs2.object_id!=battrs1.object_id);
    for(int idx=0;idx<2;idx++)
    {
        hhsm_atomic_state_t *state=NULL;
        CHECK(hhsm_atomic_state_open(idx==0?bobj1:bobj2,&state)==HHSM_OK);
        const uint8_t payload[]={'b','k','s','t','a','t','e',(uint8_t)idx};
        uint64_t gen=0U;
        CHECK(hhsm_atomic_state_compare_and_swap(state,0U,payload,sizeof(payload),&gen)==HHSM_OK);
        CHECK(hhsm_atomic_state_close(state)==HHSM_OK);
    }
    const uint8_t backup_pass[]={'f','u','z','z','-','b','a','c','k','u','p'};
    BackupFixture fixture;
    CHECK(backup_fixture_init(&fixture,so_session,backup_pass,sizeof(backup_pass)));
    CHECK((fixture.blob.size()>FUZZ_PERSIST_BLOB_OVERHEAD)&&(fixture.plaintext.size()>256U));

    hhsm_backup_params_t restore_params;
    hhsm_backup_params_init(&restore_params);
    restore_params.flags=HHSM_BACKUP_FLAG_ALLOW_MIGRATION;
    restore_params.passphrase=backup_pass;
    restore_params.passphrase_length=sizeof(backup_pass);
    restore_params.kdf_iterations=100U;

    /* 公开备份blob：截断/追加/头部与密文单字节变异均须认证失败且槽位未初始化。 */
    std::vector<std::vector<uint8_t> > backup_variants;
    for(size_t length=0U;length<fixture.blob.size();length++)
    {
        if((length<FUZZ_PERSIST_HEADER_SIZE)||((length%41U)==0U)||
                (length+1U==fixture.blob.size())||(length+16U>fixture.blob.size()))
        {
            backup_variants.push_back(std::vector<uint8_t>(fixture.blob.begin(),
                    fixture.blob.begin()+(long)length));
        }
    }
    {
        std::vector<uint8_t> extended=fixture.blob;
        extended.push_back(0U);
        backup_variants.push_back(extended);
    }
    for(size_t offset=0U;offset<fixture.blob.size();offset++)
    {
        if((offset>=48U)&&(offset<52U))
        {
            continue;
        }
        if((offset>=FUZZ_PERSIST_HEADER_SIZE)&&((offset%53U)!=0U)&&
                (offset<fixture.blob.size()-24U)&&(offset>=64U))
        {
            continue;
        }
        std::vector<uint8_t> mutated=fixture.blob;
        mutated[offset]^=0x01U;
        backup_variants.push_back(mutated);
        mutated=fixture.blob;
        mutated[offset]^=0x80U;
        backup_variants.push_back(mutated);
    }
    {
        std::vector<uint8_t> bad_kdf=fixture.blob;
        put_u32_le(bad_kdf,48U,0U);
        backup_variants.push_back(bad_kdf);
        bad_kdf=fixture.blob;
        put_u32_le(bad_kdf,48U,HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX+1U);
        backup_variants.push_back(bad_kdf);
        bad_kdf=fixture.blob;
        put_u32_le(bad_kdf,48U,1U);
        backup_variants.push_back(bad_kdf);
        bad_kdf=fixture.blob;
        put_u32_le(bad_kdf,8U,FUZZ_PERSIST_FORMAT_VERSION+1U);
        backup_variants.push_back(bad_kdf);
        bad_kdf=fixture.blob;
        put_u32_le(bad_kdf,12U,0x80000000U);
        backup_variants.push_back(bad_kdf);
        bad_kdf=fixture.blob;
        put_u32_le(bad_kdf,60U,HHSM_PERSIST_MAX_PLAINTEXT_BYTES+1U);
        backup_variants.push_back(bad_kdf);
    }
    for(size_t i=0U;i<backup_variants.size();i++)
    {
        const std::vector<uint8_t> &variant=backup_variants[i];
        if(variant.empty())
        {
            CHECK(hhsm_session_backup_restore(so_session,1U,&restore_params,variant.data(),0U)==HHSM_ERR_INVALID_ARGUMENT);
        }
        else
        {
            hhsm_error_t restore_err=hhsm_session_backup_restore(so_session,1U,&restore_params,
                    variant.data(),variant.size());
            CHECK(restore_err!=HHSM_OK);
            hhsm_token_info_t info;
            CHECK(hhsm_token_get_info(provider,1U,&info)==HHSM_ERR_TOKEN_NOT_INITIALIZED);
        }
    }

    /* 认证有效但快照内容畸形的备份：直接覆盖快照解析所有结构与边界检查。 */
    SnapshotOffsets offsets;
    CHECK(parse_snapshot_offsets(fixture.plaintext,&offsets));
    CHECK(offsets.objects.size()==2U);
    CHECK(offsets.states.size()==2U);
    std::vector<std::vector<uint8_t> > snapshot_mutations;
    for(size_t length=0U;length<fixture.plaintext.size();length++)
    {
        if((length<16U)||(length+1U==fixture.plaintext.size())||((length%23U)==0U))
        {
            snapshot_mutations.push_back(std::vector<uint8_t>(fixture.plaintext.begin(),
                    fixture.plaintext.begin()+(long)length));
        }
    }
    {
        std::vector<uint8_t> mutated=fixture.plaintext;
        mutated.push_back(0x00U);
        snapshot_mutations.push_back(mutated);
    }
    {
        std::vector<uint8_t> mutated=fixture.plaintext;
        mutated[0]^=0x01U;
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u32_le(mutated,8U,3U);
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        size_t initialized_offset=12U;
        mutated[initialized_offset]=2U;
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u64_le(mutated,13U,0U);
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        const size_t so_pin_offset=13U+8U+HHSM_LABEL_MAX+8U;
        mutated[so_pin_offset]=2U;
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        mutated[so_pin_offset]=0U;
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u32_le(mutated,so_pin_offset+21U,0U);
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u32_le(mutated,so_pin_offset+21U,HHSM_SOFT_PIN_HASH_ITERATIONS_MAX+1U);
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u32_le(mutated,offsets.object_count,HHSM_SOFT_MAX_OBJECTS+1U);
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u32_le(mutated,offsets.state_count,HHSM_SOFT_MAX_STATES+1U);
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u64_le(mutated,offsets.objects[0].object_id,0U);
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        /* 复制第一个对象ID到第二个对象，触发重复ID拒绝。 */
        for(size_t k=0U;k<8U;k++)
        {
            mutated[offsets.objects[1].object_id+k]=fixture.plaintext[offsets.objects[0].object_id+k];
        }
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u32_le(mutated,offsets.objects[0].object_class,0U);
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u32_le(mutated,offsets.objects[0].flags,0x80000000U);
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u32_le(mutated,offsets.objects[0].usage,0x80000000U);
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u32_le(mutated,offsets.objects[0].algorithm,0x7FFFFFFFU);
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u32_le(mutated,offsets.objects[0].mechanism_count,HHSM_OBJECT_MAX_MECHANISMS+1U);
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u32_le(mutated,offsets.objects[0].id_length,HHSM_OBJECT_ID_MAX+1U);
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u32_le(mutated,offsets.objects[0].material_length,HHSM_SOFT_MAX_OBJECT_BYTES+1U);
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u64_le(mutated,offsets.states[0].object_id,0U);
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        for(size_t k=0U;k<8U;k++)
        {
            mutated[offsets.states[1].object_id+k]=fixture.plaintext[offsets.states[0].object_id+k];
        }
        snapshot_mutations.push_back(mutated);
        mutated=fixture.plaintext;
        put_u32_le(mutated,offsets.states[0].data_length,HHSM_SOFT_MAX_STATE_BYTES+1U);
        snapshot_mutations.push_back(mutated);
    }
    for(size_t i=0U;i<snapshot_mutations.size();i++)
    {
        std::vector<uint8_t> rebuilt;
        if(rebuilt.empty())
        {
            CHECK(backup_fixture_rebuild(&fixture,snapshot_mutations[i],&rebuilt));
        }
        hhsm_error_t restore_err=hhsm_session_backup_restore(so_session,1U,&restore_params,
                rebuilt.data(),rebuilt.size());
        CHECK(restore_err!=HHSM_OK);
        hhsm_token_info_t info;
        CHECK(hhsm_token_get_info(provider,1U,&info)==HHSM_ERR_TOKEN_NOT_INITIALIZED);
    }
    /* 防回滚：先恢复高token_generation备份，再尝试旧备份必须拒绝。 */
    {
        hhsm_token_info_t info;
        CHECK(hhsm_token_get_info(provider,1U,&info)==HHSM_ERR_TOKEN_NOT_INITIALIZED);
        hhsm_backup_params_t overwrite=restore_params;
        overwrite.flags=HHSM_BACKUP_FLAG_ALLOW_MIGRATION|HHSM_BACKUP_FLAG_OVERWRITE;
        CHECK(hhsm_session_backup_restore(so_session,1U,&overwrite,fixture.blob.data(),fixture.blob.size())==HHSM_OK);
        CHECK(hhsm_token_get_info(provider,1U,&info)==HHSM_OK);
        hhsm_session_t *slot1_so=NULL;
        {
            hhsm_session_open_params_t so_open;
            hhsm_session_open_params_init(&so_open);
            so_open.slot_id=1U;
            so_open.flags=HHSM_SESSION_FLAG_READ_WRITE;
            CHECK(hhsm_session_open(provider,&so_open,&slot1_so)==HHSM_OK);
            CHECK(hhsm_session_login(slot1_so,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
        }
        BackupFixture newer=fixture;
        newer.header.token_generation=fixture.header.token_generation+1U;
        std::vector<uint8_t> newer_blob;
        CHECK(backup_fixture_rebuild(&newer,newer.plaintext,&newer_blob));
        CHECK(hhsm_session_backup_restore(slot1_so,1U,&overwrite,newer_blob.data(),newer_blob.size())==HHSM_OK);
        CHECK(hhsm_session_close(slot1_so)==HHSM_OK);
        slot1_so=NULL;
        {
            hhsm_session_open_params_t so_open;
            hhsm_session_open_params_init(&so_open);
            so_open.slot_id=1U;
            so_open.flags=HHSM_SESSION_FLAG_READ_WRITE;
            CHECK(hhsm_session_open(provider,&so_open,&slot1_so)==HHSM_OK);
            CHECK(hhsm_session_login(slot1_so,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
        }
        CHECK(hhsm_session_backup_restore(slot1_so,1U,&overwrite,fixture.blob.data(),fixture.blob.size())==HHSM_ERR_ROLLBACK);
        CHECK(hhsm_token_get_info(provider,1U,&info)==HHSM_OK);
        CHECK(hhsm_session_close(slot1_so)==HHSM_OK);
    }

    /* 密钥blob（legacy/ex包装）变异、截断与随机字节必须失败关闭。 */
    {
        Env key_env;
        CHECK(env_init(&key_env,false));
        const hhsm_mechanism_t wrap_allowed[1]={HHSM_MECH_AES_KEY_WRAP};
        const uint8_t wrap_material[32]={0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,
            0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x21,0x22,0x23,0x24,0x25,0x26,0x27,0x28,
            0x31,0x32,0x33,0x34,0x35,0x36,0x37,0x38};
        hhsm_object_t *wrap_key=NULL;
        {
            hhsm_object_template_t tmpl;
            hhsm_object_template_init(&tmpl);
            tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
            tmpl.algorithm=HHSM_MECH_AES_GCM;
            tmpl.usage=HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP;
            tmpl.allowed_mechanisms[0]=wrap_allowed[0];
            tmpl.allowed_mechanism_count=1U;
            snprintf(tmpl.label,sizeof(tmpl.label),"FuzzWrapKey");
            tmpl.material=wrap_material;
            tmpl.material_length=sizeof(wrap_material);
            CHECK(hhsm_object_import(key_env.session,&tmpl,&wrap_key)==HHSM_OK);
        }
        const uint8_t target_material[16]={0x90,0x91,0x92,0x93,0x94,0x95,0x96,0x97,
            0x98,0x99,0x9A,0x9B,0x9C,0x9D,0x9E,0x9F};
        hhsm_object_t *target=NULL;
        {
            const hhsm_mechanism_t gcm_allowed[1]={HHSM_MECH_AES_GCM};
            hhsm_object_template_t tmpl;
            hhsm_object_template_init(&tmpl);
            tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
            tmpl.algorithm=HHSM_MECH_AES_GCM;
            tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
            tmpl.flags=HHSM_OBJECT_FLAG_EXTRACTABLE;
            tmpl.allowed_mechanisms[0]=gcm_allowed[0];
            tmpl.allowed_mechanism_count=1U;
            snprintf(tmpl.label,sizeof(tmpl.label),"FuzzWrapTarget");
            tmpl.material=target_material;
            tmpl.material_length=sizeof(target_material);
            CHECK(hhsm_object_import(key_env.session,&tmpl,&target)==HHSM_OK);
        }
        hhsm_object_template_t unwrap_tmpl;
        hhsm_object_template_init(&unwrap_tmpl);
        unwrap_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
        snprintf(unwrap_tmpl.label,sizeof(unwrap_tmpl.label),"FuzzUnwrapped");
        hhsm_mechanism_params_t ex_params;
        hhsm_mechanism_params_init(&ex_params);
        ex_params.mechanism=HHSM_MECH_AES_KEY_WRAP;

        std::vector<uint8_t> legacy_blob;
        {
            uint8_t buffer[4096];
            size_t length=0U;
            CHECK(hhsm_object_wrap_key(wrap_key,target,buffer,sizeof(buffer),&length)==HHSM_OK);
            legacy_blob.assign(buffer,buffer+length);
        }
        std::vector<uint8_t> ex_blob;
        {
            std::vector<uint8_t> buffer(4096,0U);
            size_t length=0U;
            CHECK(hhsm_object_wrap_key_ex(wrap_key,target,&ex_params,
                    buffer.data(),buffer.size(),&length)==HHSM_OK);
            ex_blob.assign(buffer.begin(),buffer.begin()+(long)length);
        }
        CHECK((!legacy_blob.empty())&&(!ex_blob.empty()));
        for(size_t i=0U;i<legacy_blob.size();i++)
        {
            std::vector<uint8_t> truncated(legacy_blob.begin(),legacy_blob.begin()+(long)i);
            hhsm_object_t *unwrapped=NULL;
            if(!truncated.empty())
            {
                CHECK(hhsm_object_unwrap_key(wrap_key,&unwrap_tmpl,truncated.data(),truncated.size(),
                        &unwrapped)!=HHSM_OK);
            }
            CHECK(unwrapped==NULL);
            if((i<64U)||((i%5U)==0U))
            {
                for(int bit=0;bit<2;bit++)
                {
                    std::vector<uint8_t> mutated=legacy_blob;
                    mutated[i]^=(bit==0)?0x01U:0x80U;
                    hhsm_object_t *bad=NULL;
                    CHECK(hhsm_object_unwrap_key(wrap_key,&unwrap_tmpl,mutated.data(),mutated.size(),
                            &bad)!=HHSM_OK);
                    CHECK(bad==NULL);
                }
            }
        }
        for(size_t i=0U;i<ex_blob.size();i++)
        {
            std::vector<uint8_t> truncated(ex_blob.begin(),ex_blob.begin()+(long)i);
            hhsm_object_t *unwrapped=NULL;
            if(!truncated.empty())
            {
                CHECK(hhsm_object_unwrap_key_ex(wrap_key,&ex_params,&unwrap_tmpl,
                        truncated.data(),truncated.size(),&unwrapped)!=HHSM_OK);
            }
            CHECK(unwrapped==NULL);
            if((i<40U)||((i%7U)==0U))
            {
                for(int bit=0;bit<2;bit++)
                {
                    std::vector<uint8_t> mutated=ex_blob;
                    mutated[i]^=(bit==0)?0x01U:0x80U;
                    hhsm_object_t *bad=NULL;
                    CHECK(hhsm_object_unwrap_key_ex(wrap_key,&ex_params,&unwrap_tmpl,
                            mutated.data(),mutated.size(),&bad)!=HHSM_OK);
                    CHECK(bad==NULL);
                }
            }
        }
        for(uint32_t i=0U;i<80U;i++)
        {
            size_t length=1U+rng.range(320U);
            std::vector<uint8_t> random_blob(length,0U);
            rng.fill(random_blob.data(),random_blob.size());
            static const uint8_t legacy_magic[8]={'H','H','S','M','K','W','0','1'};
            static const uint8_t ex_magic[8]={'H','H','S','M','K','W','0','2'};
            const uint8_t *magic=((i%2U)==0U)?legacy_magic:ex_magic;
            if(length>=8U)
            {
                memcpy(random_blob.data(),magic,8U);
            }
            hhsm_object_t *bad=NULL;
            if((i%2U)==0U)
            {
                CHECK(hhsm_object_unwrap_key(wrap_key,&unwrap_tmpl,random_blob.data(),random_blob.size(),
                        &bad)!=HHSM_OK);
            }
            else
            {
                CHECK(hhsm_object_unwrap_key_ex(wrap_key,&ex_params,&unwrap_tmpl,
                        random_blob.data(),random_blob.size(),&bad)!=HHSM_OK);
            }
            CHECK(bad==NULL);
        }
        /* 随机/截断的异常模板参数也不得产生对象。 */
        for(uint32_t i=0U;i<60U;i++)
        {
            hhsm_object_template_t bad_tmpl;
            hhsm_object_template_init(&bad_tmpl);
            bad_tmpl.struct_size=(rng.range(2U)==0U)?4U:(uint32_t)sizeof(bad_tmpl);
            bad_tmpl.object_class=(hhsm_object_class_t)(i%9U);
            bad_tmpl.id_length=(uint32_t)(rng.range((size_t)HHSM_OBJECT_ID_MAX+4U));
            rng.fill(reinterpret_cast<uint8_t *>(bad_tmpl.label),sizeof(bad_tmpl.label));
            bad_tmpl.label[sizeof(bad_tmpl.label)-1U]='\0';
            hhsm_object_t *object=NULL;
            hhsm_error_t err_unwrap=hhsm_object_unwrap_key_ex(wrap_key,&ex_params,&bad_tmpl,
                    ex_blob.data(),ex_blob.size(),&object);
            if(err_unwrap==HHSM_OK)
            {
                CHECK(object!=NULL);
                CHECK(destroy_and_close(object));
            }
            else
            {
                CHECK(object==NULL);
            }
        }
        /* 正常解包仍可用，防止模糊只走失败分支。 */
        hhsm_object_t *normal_unwrapped=NULL;
        CHECK(hhsm_object_unwrap_key_ex(wrap_key,&ex_params,&unwrap_tmpl,
                ex_blob.data(),ex_blob.size(),&normal_unwrapped)==HHSM_OK);
        CHECK(normal_unwrapped!=NULL);
        CHECK(destroy_and_close(normal_unwrapped));
        CHECK(close_object(target));
        CHECK(close_object(wrap_key));
        CHECK(env_destroy(&key_env));
    }

    CHECK(close_object(bobj1));
    CHECK(close_object(bobj2));
    CHECK(hhsm_session_close(so_session)==HHSM_OK);
    CHECK(hhsm_session_close(session)==HHSM_OK);
    CHECK(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    hhsm_context_destroy(context);
    persist_store_destroy(&store2);
    hhsm_secure_zero(fixture.key,sizeof(fixture.key));
    hhsm_secure_zero(fixture.salt,sizeof(fixture.salt));
    if(!fixture.plaintext.empty())
    {
        hhsm_secure_zero(fixture.plaintext.data(),fixture.plaintext.size());
    }
    if(!fixture.blob.empty())
    {
        hhsm_secure_zero(fixture.blob.data(),fixture.blob.size());
    }
    return true;
}


/* ------------------------------------------------------------------------- */
/* hx509证书/CSR/PKCS#12/PEM导入模糊                                           */
/* ------------------------------------------------------------------------- */

static std::vector<uint8_t> der_tlv(uint8_t tag,const std::vector<uint8_t> &content)
{
    std::vector<uint8_t> out;
    out.push_back(tag);
    size_t length=content.size();
    if(length<128U)
    {
        out.push_back((uint8_t)length);
    }
    else
    {
        uint8_t bytes[sizeof(size_t)];
        size_t count=0U;
        size_t value=length;
        while(value>0U)
        {
            bytes[sizeof(bytes)-1U-count]=(uint8_t)(value&0xFFU);
            count++;
            value>>=8U;
        }
        out.push_back((uint8_t)(0x80U|count));
        out.insert(out.end(),bytes+sizeof(bytes)-count,bytes+sizeof(bytes));
    }
    out.insert(out.end(),content.begin(),content.end());
    return out;
}

static const char fuzz_pem_ec[]=
"-----BEGIN EC PRIVATE KEY-----\n"
"MHcCAQEEIDYEX2yQlhJXDIwBEwcfyAn2eICEKJxqsAPGChey1a2toAoGCCqGSM49\n"
"AwEHoUQDQgAEJXwAdITiPFcSUsaRI2nlzTNRn++q6F38XrH8m8sf28DQ+2Oob5SU\n"
"zvgjVS0e70pIqH6bSXDgPc8mKtSs9Zi26Q==\n"
"-----END EC PRIVATE KEY-----\n";

static const char fuzz_encrypted_pkcs8_ed25519_hex[]=
"3081a3305f06092a864886f70d01050d3052303106092a864886f70d01050c302404103811cea6ec4cbde6e9606bcd94622d2002020800300c06082a864886f70d020b0500301d060960864801650304012a0410f0cecfeccfc70d792c75d57fb9eb9e8b044071e122272e002ff3d2974e69e8f03c9f4bff8781b375c41876c978d5cb162bdc31514856f42565e848efef295b173cb218a0e5632405031f864e70c022c3f9ef";

static const char fuzz_pem_pkcs12_hex[]=
    "308204850201033082042b06092a864886f70d010701a082041c04820418308204143082029a06092a864886f70d010706a082028b3082"
    "02870201003082028006092a864886f70d010701305f06092a864886f70d01050d3052303106092a864886f70d01050c302404108eedb9"
    "558bd564ee8ce862749e1d338c02020800300c06082a864886f70d02090500301d060960864801650304012a041060f419b0a5fcb2a3e0"
    "9673572c47ba5f808202102910002d5527456552696f34c0582c4fd9cd113939294ad634c1da89ace3c17e8b0be5064472dd4a4fb00442"
    "4c40f9106bc04d00fd4d5949b92e001b3779b6c7ce521be53ad6597ac69093dd0c451a81890a58f41773afdc64d5ffaed9724e3811ab47"
    "58e68d5f20cb5ee912eb1f4c4066f084a564ae675e829731db5f90d465fd2840404f8091f64d7e27d2111d5453a6e765f2ccccdc10a383"
    "d8ef631daea1d646290d460beb2b4bf393b38e5f7df723134fbaa2c2a3eb984482c1f8ff5835c4ca80cc95713b6e8ab3846491abb7f13a"
    "50cef9daa67318ae97ba1475fdba1cd120ce4d360cb92278f3e76075ef5d5cd2cb43165cbfe21f10cbed8c48b3e217a637bb373b5fb8b3"
    "24392e8b0079d153f93558b357e86d432c48853adee161eb0031233634d2373ecdd77bd4a587378c9cb7687c6d6b239958590f07a95081"
    "c0604c8a83f4ea23c53c3b4f59c7aa9e7a4d921e734fc681d1b077230e45bbde73d07a68530a59ff8bcb110ed39ed9a4d9106de2bf9fc3"
    "81df42a8345620c90f1beda3cd89f2b36f4f060f08ec13064f3c0dbf1cce1cf41f67bb5cb872857ca055058a0169affc983bb51ef30132"
    "bbc677991560843553dd553626f5be3bd524d5b2f2265cee90258449cb0f7adfe64a3724bbbc21cb8d18cf6ff5afc1b39db28f3e82c98f"
    "e62f1686b92f71af4ceae80aad0e1ddcda3f6e88650b525ee1cf92b7e79bd146114fa765a822928df0b912e63082017206092a864886f7"
    "0d010701a08201630482015f3082015b30820157060b2a864886f70d010c0a0102a081f73081f4305f06092a864886f70d01050d305230"
    "3106092a864886f70d01050c30240410c684ea7d8e896ab2fcfcb538c3dd3bbf02020800300c06082a864886f70d02090500301d060960"
    "864801650304012a0410241698e629ea0c39c7d617777984d3c7048190cb708039d5ceca597f933ac8cd42029f9a39c8ea716a2f442484"
    "920a5880e068158fcfaa04e40991fbdc2c662db80ce72605bce1143d55567f6e497d1f16f9b6dfb39fec14eaf0d66e8517ecdc5148c08e"
    "63756ad2d9001ca5a226b789cd4a12d2bedd335a9a7e2998c93ddb645c1f85d3a088e33a64fec689371d484487abd16402461f527e66e2"
    "a82c2a2fd885de6b314e302306092a864886f70d010915311604146c39e77980d1be3c8ac4f66652610f9912342430302706092a864886"
    "f70d010914311a1e180070003100320020006d006100630020007400650073007430513041300d0609608648016503040202050004302d"
    "7ada921ede41c179810ab3649dbcaabfbd9294af2c345dc06375f8fa815bf98b76bda46f82aa06a62f83a9bbbc95ee04088252cf3c2e89"
    "5f3d02020800";

static const char fuzz_cert_hex[]=
"3082017b30820121a00302010202140cd29e7cbc7eaa4b8a32b608685aea919da7ef53300a06082a8648ce3d04030230133111300f06035504030c084843657274204543301e170d3236313230333133323832395a170d3236313230343133323832395a30133111300f06035504030c0848436572742045433059301306072a8648ce3d020106082a8648ce3d03010703420004c76b593fd8bd4fbd2c549e5d396e3dfafc80b10c54af86790ca3edf4c811af01a246bb263f6280c89573b68ad66aa63ba5ed03389d1b7273b4ed2f3287b9269ca3533051301d0603551d0e0416041447202d8a1063361df19b21fc8c603e5a96a0c0da301f0603551d2304183016801447202d8a1063361df19b21fc8c603e5a96a0c0da300f0603551d130101ff040530030101ff300a06082a8648ce3d0403020348003045022100b6b34b2e9da36d3592970fdc447fd5c05f67f5fe5d95b16937ea6b6872a8447a02200d0bb7b4eadb1ca863e6437f816646f1a0b0f677ba5853b894c06e9768aeb60d";

static bool import_der_fails(hhsm_session_t *session,const uint8_t *der,size_t length,
        const uint8_t *password,size_t password_length)
{
    hhsm_object_t *object=NULL;
    hhsm_error_t err=hx509_hsm_import_private_key_der(session,der,length,password,password_length,
            NULL,&object);
    if(err==HHSM_OK)
    {
        (void)destroy_and_close(object);
        return false;
    }
    return object==NULL;
}

static bool import_pem_fails(hhsm_session_t *session,const uint8_t *pem,size_t length,
        const uint8_t *password,size_t password_length)
{
    hhsm_object_t *object=NULL;
    hhsm_error_t err=hx509_hsm_import_private_key_pem(session,pem,length,password,password_length,
            NULL,&object);
    if(err==HHSM_OK)
    {
        (void)destroy_and_close(object);
        return false;
    }
    return object==NULL;
}

static bool import_pkcs12_fails(hhsm_session_t *session,const uint8_t *pfx,size_t length,
        const uint8_t *password,size_t password_length)
{
    hhsm_object_t *object=NULL;
    hhsm_error_t err=hx509_hsm_import_private_key_pkcs12(session,pfx,length,password,password_length,
            NULL,&object);
    if(err==HHSM_OK)
    {
        (void)destroy_and_close(object);
        return false;
    }
    return object==NULL;
}

static bool import_spki_fails(hhsm_session_t *session,const uint8_t *spki,size_t length)
{
    hhsm_object_t *object=NULL;
    hhsm_error_t err=hx509_hsm_import_public_key_spki(session,spki,length,NULL,&object);
    if(err==HHSM_OK)
    {
        (void)destroy_and_close(object);
        return false;
    }
    return object==NULL;
}

static bool import_cert_fails(hhsm_session_t *session,const uint8_t *cert,size_t length)
{
    hhsm_object_t *object=NULL;
    hhsm_error_t err=hx509_hsm_import_certificate(session,cert,length,"FuzzCert",&object);
    if(err==HHSM_OK)
    {
        (void)destroy_and_close(object);
        return false;
    }
    return object==NULL;
}

static bool test_x509_import_fuzz(void)
{
    Env env;
    CHECK(env_init(&env,false));
    Rng rng(UINT64_C(0x0B1EC7F055000001));
    const uint8_t password[]={'t','e','s','t','p','a','s','s'};
    const uint8_t wrong_password[]={'w','r','o','n','g','p','a','s','s'};
    const uint8_t empty_password[]={0U};

    std::vector<uint8_t> ec_der;
    CHECK(pem_to_der(fuzz_pem_ec,ec_der));
    CHECK((ec_der.size()>32U)&&(ec_der[0]==0x30U));
    std::vector<uint8_t> enc_der;
    CHECK(hex_to_bytes(fuzz_encrypted_pkcs8_ed25519_hex,enc_der));
    std::vector<uint8_t> pfx;
    CHECK(hex_to_bytes(fuzz_pem_pkcs12_hex,pfx));
    std::vector<uint8_t> cert_der;
    CHECK(hex_to_bytes(fuzz_cert_hex,cert_der));

    /* 有效导入路径。 */
    hhsm_object_t *ec_object=NULL;
    CHECK(hx509_hsm_import_private_key_der(env.session,ec_der.data(),ec_der.size(),
            NULL,0U,NULL,&ec_object)==HHSM_OK);
    CHECK(ec_object!=NULL);
    std::vector<uint8_t> spki(HHSM_SOFT_MAX_OBJECT_BYTES,0U);
    size_t spki_length=spki.size();
    CHECK(hx509_hsm_export_public_key_spki(ec_object,spki.data(),spki.size(),&spki_length)==HHSM_OK);
    spki.resize(spki_length);
    CHECK(spki_length>32U);
    {
        hhsm_object_t *enc_object=NULL;
        CHECK(hx509_hsm_import_private_key_der(env.session,enc_der.data(),enc_der.size(),
                password,sizeof(password),NULL,&enc_object)==HHSM_OK);
        CHECK(enc_object!=NULL);
        CHECK(destroy_and_close(enc_object));
        hhsm_object_t *pfx_object=NULL;
        CHECK(hx509_hsm_import_private_key_pkcs12(env.session,pfx.data(),pfx.size(),
                password,sizeof(password),NULL,&pfx_object)==HHSM_OK);
        CHECK(pfx_object!=NULL);
        CHECK(destroy_and_close(pfx_object));
        hhsm_object_t *cert_object=NULL;
        CHECK(hx509_hsm_import_certificate(env.session,cert_der.data(),cert_der.size(),
                "FuzzCert",&cert_object)==HHSM_OK);
        CHECK(cert_object!=NULL);
        CHECK(destroy_and_close(cert_object));
    }

    /* 构造有效CSR用于负样本变异。 */
    static const uint8_t ecdsa_sha256_alg[]={0x30,0x0A,0x06,0x08,0x2A,0x86,0x48,0xCE,0x3D,0x04,0x03,0x02};
    std::vector<uint8_t> csr;
    {
        std::vector<uint8_t> version={0x02,0x01,0x00};
        std::vector<uint8_t> subject=der_tlv(0x30,std::vector<uint8_t>());
        std::vector<uint8_t> attributes=der_tlv(0xA0,std::vector<uint8_t>());
        std::vector<uint8_t> info_content=version;
        info_content.insert(info_content.end(),subject.begin(),subject.end());
        info_content.insert(info_content.end(),spki.begin(),spki.end());
        info_content.insert(info_content.end(),attributes.begin(),attributes.end());
        std::vector<uint8_t> info=der_tlv(0x30,info_content);
        hx509_hsm_key_binding_t binding;
        hx509_hsm_key_binding_init(&binding,env.session,ec_object);
        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        hx509_private_key_bind_hsm(&key,&binding);
        std::vector<uint8_t> signature(1024U,0U);
        size_t signature_length=signature.size();
        CHECK(hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256,info.data(),info.size(),
                &key,signature.data(),&signature_length));
        signature.resize(signature_length);
        std::vector<uint8_t> bit_content(1U,0U);
        bit_content.insert(bit_content.end(),signature.begin(),signature.end());
        std::vector<uint8_t> bit_string=der_tlv(0x03,bit_content);
        std::vector<uint8_t> csr_content=info;
        csr_content.insert(csr_content.end(),ecdsa_sha256_alg,ecdsa_sha256_alg+sizeof(ecdsa_sha256_alg));
        csr_content.insert(csr_content.end(),bit_string.begin(),bit_string.end());
        csr=der_tlv(0x30,csr_content);
        CHECK(hx509_certificate_request_verify(csr.data(),csr.size(),spki.data(),spki.size()));
    }

    /* 异常参数/空指针组合。 */
    hhsm_object_t *bad_object=NULL;
    CHECK(hx509_hsm_import_private_key_der(env.session,NULL,16U,NULL,0U,NULL,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(bad_object==NULL);
    CHECK(hx509_hsm_import_private_key_der(NULL,ec_der.data(),ec_der.size(),NULL,0U,NULL,&bad_object)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hx509_hsm_import_private_key_pem(env.session,(const uint8_t *)fuzz_pem_ec,strlen(fuzz_pem_ec),NULL,0U,NULL,NULL)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hx509_hsm_import_private_key_pkcs12(env.session,pfx.data(),pfx.size(),NULL,0U,NULL,NULL)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hx509_hsm_import_public_key_spki(env.session,spki.data(),spki.size(),NULL,NULL)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hx509_hsm_import_certificate(env.session,cert_der.data(),cert_der.size(),"x",NULL)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(hx509_hsm_import_private_key_pem(env.session,pfx.data(),pfx.size(),NULL,0U,NULL,&bad_object)==HHSM_ERR_INVALID_ARGUMENT || bad_object==NULL);

    /* EC DER：所有截断与结构变异必须失败。 */
    for(size_t length=0U;length<ec_der.size();length++)
    {
        CHECK(import_der_fails(env.session,ec_der.data(),length,NULL,0U));
    }
    {
        std::vector<uint8_t> mutated=ec_der;
        mutated[0]=0x31U;
        CHECK(import_der_fails(env.session,mutated.data(),mutated.size(),NULL,0U));
        mutated=ec_der;
        mutated[1]=0x80U;
        CHECK(import_der_fails(env.session,mutated.data(),mutated.size(),NULL,0U));
        mutated=ec_der;
        mutated.push_back(0x00U);
        CHECK(import_der_fails(env.session,mutated.data(),mutated.size(),NULL,0U));
        mutated=ec_der;
        mutated.insert(mutated.begin()+12U,0xFFU);
        CHECK(import_der_fails(env.session,mutated.data(),mutated.size(),NULL,0U));
        mutated=ec_der;
        mutated.erase(mutated.begin()+3U);
        CHECK(import_der_fails(env.session,mutated.data(),mutated.size(),NULL,0U));
    }
    /* 加密PKCS8：截断/头部结构变异/错误口令。 */
    for(size_t length=0U;length<enc_der.size();length++)
    {
        CHECK(import_der_fails(env.session,enc_der.data(),length,password,sizeof(password)));
    }
    CHECK(import_der_fails(env.session,enc_der.data(),enc_der.size(),wrong_password,sizeof(wrong_password)));
    {
        std::vector<uint8_t> mutated=enc_der;
        mutated[0]=0x31U;
        CHECK(import_der_fails(env.session,mutated.data(),mutated.size(),password,sizeof(password)));
        mutated=enc_der;
        mutated[1]=0x82U;
        CHECK(import_der_fails(env.session,mutated.data(),mutated.size(),password,sizeof(password)));
        mutated=enc_der;
        mutated.insert(mutated.begin()+8U,0x55U);
        CHECK(import_der_fails(env.session,mutated.data(),mutated.size(),password,sizeof(password)));
    }
    /* EC PEM：截断/畸形PEM/错误base64。 */
    const size_t pem_length=strlen(fuzz_pem_ec);
    for(size_t length=0U;length<pem_length;length++)
    {
        if((length<32U)||((length%17U)==0U))
        {
            CHECK(import_pem_fails(env.session,(const uint8_t *)fuzz_pem_ec,length,NULL,0U));
        }
    }
    {
        const char *bad_pems[]={
            "",
            "not a key",
            "-----BEGIN EC PRIVATE KEY-----\n!!!!\n-----END EC PRIVATE KEY-----\n",
            "-----BEGIN EC PRIVATE KEY-----\nMHcCAQEE\n-----END EC PRIVATE KEY-----\n",
            "-----BEGIN PRIVATE KEY-----\nMHcCAQEEIDYEX2yQlhJXDIwBEwcfyAn2eICEKJxqsAPGChey1a2toAoGCCqGSM49\n-----END PRIVATE KEY-----\n",
            "-----BEGIN PRIVATE KEY-----\n-----END PRIVATE KEY-----\n"
        };
        for(size_t i=0U;i<sizeof(bad_pems)/sizeof(bad_pems[0]);i++)
        {
            CHECK(import_pem_fails(env.session,(const uint8_t *)bad_pems[i],strlen(bad_pems[i]),NULL,0U));
            if(i==0U)
            {
                CHECK(import_pem_fails(env.session,(const uint8_t *)bad_pems[i],0U,NULL,0U));
            }
            else
            {
                CHECK(import_pem_fails(env.session,(const uint8_t *)bad_pems[i],strlen(bad_pems[i])-1U,NULL,0U));
            }
        }
    }
    /* PKCS#12：截断/头部/尾部/错误口令，避免随机命中KDF迭代字段。 */
    CHECK(import_pkcs12_fails(env.session,pfx.data(),pfx.size(),wrong_password,sizeof(wrong_password)));
    CHECK(import_pkcs12_fails(env.session,pfx.data(),pfx.size(),empty_password,sizeof(empty_password)));
    for(size_t length=0U;length<pfx.size();length++)
    {
        if((length<32U)||(length+1U==pfx.size())||((length%29U)==0U))
        {
            CHECK(import_pkcs12_fails(env.session,pfx.data(),length,password,sizeof(password)));
        }
    }
    {
        std::vector<uint8_t> mutated=pfx;
        mutated.push_back(0x00U);
        CHECK(import_pkcs12_fails(env.session,mutated.data(),mutated.size(),password,sizeof(password)));
        for(size_t offset=0U;offset<24U;offset++)
        {
            mutated=pfx;
            mutated[offset]^=0x01U;
            CHECK(import_pkcs12_fails(env.session,mutated.data(),mutated.size(),password,sizeof(password)));
        }
        for(size_t offset=pfx.size()>32U?pfx.size()-32U:0U;offset<pfx.size();offset++)
        {
            mutated=pfx;
            mutated[offset]^=0x80U;
            CHECK(import_pkcs12_fails(env.session,mutated.data(),mutated.size(),password,sizeof(password)));
        }
    }
    /* SPKI：截断/长度/尾随/点扰动。 */
    for(size_t length=0U;length<spki.size();length++)
    {
        if((length<32U)||(length+1U==spki.size())||((length%19U)==0U))
        {
            CHECK(import_spki_fails(env.session,spki.data(),length));
        }
    }
    {
        std::vector<uint8_t> mutated=spki;
        mutated[0]=0x31U;
        CHECK(import_spki_fails(env.session,mutated.data(),mutated.size()));
        mutated=spki;
        mutated[1]=0x80U;
        CHECK(import_spki_fails(env.session,mutated.data(),mutated.size()));
        mutated=spki;
        mutated.push_back(0x00U);
        CHECK(import_spki_fails(env.session,mutated.data(),mutated.size()));
    }
    /* 证书DER：截断/标签/长度/尾随/PEM畸形。 */
    for(size_t length=0U;length<cert_der.size();length++)
    {
        if((length<32U)||(length+1U==cert_der.size())||((length%31U)==0U))
        {
            CHECK(import_cert_fails(env.session,cert_der.data(),length));
        }
    }
    {
        std::vector<uint8_t> mutated=cert_der;
        mutated[0]=0x31U;
        CHECK(import_cert_fails(env.session,mutated.data(),mutated.size()));
        mutated=cert_der;
        mutated[1]=0x85U;
        CHECK(import_cert_fails(env.session,mutated.data(),mutated.size()));
        mutated=cert_der;
        mutated.push_back(0x00U);
        CHECK(import_cert_fails(env.session,mutated.data(),mutated.size()));
    }
    {
        const char *bad_cert_pem="-----BEGIN CERTIFICATE-----\nMIIBXDCCAQKgAwIBAgIUQ2VydGlmaWNhdGVTYW1wbGUwCgYIKoZIzj0EAwIw\n-----END CERTIFICATE-----\n";
        CHECK(import_cert_fails(env.session,(const uint8_t *)bad_cert_pem,strlen(bad_cert_pem)));
        std::vector<uint8_t> cert_pem_out(4096U,0U);
        size_t cert_pem_length=0U;
        CHECK(hx509_hsm_export_certificate_pem(cert_der.data(),cert_der.size(),
                (char *)cert_pem_out.data(),cert_pem_out.size(),&cert_pem_length)==HHSM_OK);
        CHECK(strstr((const char *)cert_pem_out.data(),"-----BEGIN CERTIFICATE-----")!=NULL);
        CHECK(hx509_hsm_export_certificate_pem(cert_der.data(),cert_der.size(),
                (char *)cert_pem_out.data(),16U,&cert_pem_length)!=HHSM_OK);
        CHECK(hx509_hsm_export_certificate_pem(cert_der.data(),cert_der.size(),
                NULL,0U,&cert_pem_length)!=HHSM_OK);
        CHECK(hx509_hsm_export_certificate_pem(NULL,0U,(char *)cert_pem_out.data(),cert_pem_out.size(),&cert_pem_length)==HHSM_ERR_INVALID_ARGUMENT);
    }
    /* CSR：截断/签名与TBS变异/尾随。 */
    for(size_t length=0U;length<csr.size();length++)
    {
        if((length<32U)||(length+1U==csr.size())||((length%37U)==0U))
        {
            CHECK(!hx509_certificate_request_verify(csr.data(),length,spki.data(),spki.size()));
        }
    }
    {
        std::vector<uint8_t> mutated=csr;
        mutated[0]=0x31U;
        CHECK(!hx509_certificate_request_verify(mutated.data(),mutated.size(),spki.data(),spki.size()));
        mutated=csr;
        mutated[mutated.size()-1U]^=0x01U;
        CHECK(!hx509_certificate_request_verify(mutated.data(),mutated.size(),spki.data(),spki.size()));
        mutated=csr;
        mutated[csr.size()/2U]^=0x01U;
        CHECK(!hx509_certificate_request_verify(mutated.data(),mutated.size(),spki.data(),spki.size()));
        mutated=csr;
        mutated.push_back(0x00U);
        CHECK(!hx509_certificate_request_verify(mutated.data(),mutated.size(),spki.data(),spki.size()));
        CHECK(hx509_certificate_request_verify(csr.data(),csr.size(),NULL,0U)==false);
        CHECK(hx509_certificate_request_verify(NULL,0U,spki.data(),spki.size())==false);
    }
    /* 公共SPKI/PEM导出异常容量。 */
    {
        char pem_out[1024];
        size_t pem_len=0U;
        CHECK(hx509_hsm_export_public_key_pem(ec_object,NULL,0U,&pem_len)!=HHSM_OK);
        CHECK(hx509_hsm_export_public_key_pem(ec_object,pem_out,sizeof(pem_out),&pem_len)==HHSM_OK);
        CHECK(strstr(pem_out,"-----BEGIN PUBLIC KEY-----")!=NULL);
        memset(pem_out,0x5A,sizeof(pem_out));
        size_t small_len=0U;
        CHECK(hx509_hsm_export_public_key_pem(ec_object,pem_out,8U,&small_len)!=HHSM_OK);
        uint8_t spki_small[4];
        size_t spki_small_len=0U;
        CHECK(hx509_hsm_export_public_key_spki(ec_object,spki_small,sizeof(spki_small),&spki_small_len)!=HHSM_OK);
    }
    /* 随机字节/PEM/DER负样本。 */
    for(uint32_t i=0U;i<100U;i++)
    {
        size_t length=1U+rng.range(256U);
        std::vector<uint8_t> bytes(length,0U);
        rng.fill(bytes.data(),bytes.size());
        if((i%4U)==1U)
        {
            bytes[0]=0x30U;
        }
        else if((i%4U)==2U)
        {
            const char *prefix="-----BEGIN EC PRIVATE KEY-----\n";
            size_t prefix_len=strlen(prefix);
            if(length>prefix_len)
            {
                memcpy(bytes.data(),prefix,prefix_len);
            }
        }
        hhsm_object_t *object=NULL;
        hhsm_error_t err;
        switch(i%5U)
        {
        case 0U:
            err=hx509_hsm_import_private_key_der(env.session,bytes.data(),bytes.size(),password,sizeof(password),NULL,&object);
            break;
        case 1U:
            err=hx509_hsm_import_private_key_pem(env.session,bytes.data(),bytes.size(),password,sizeof(password),NULL,&object);
            break;
        case 2U:
            err=hx509_hsm_import_private_key_pkcs12(env.session,bytes.data(),bytes.size(),password,sizeof(password),NULL,&object);
            break;
        case 3U:
            err=hx509_hsm_import_public_key_spki(env.session,bytes.data(),bytes.size(),NULL,&object);
            break;
        default:
            err=hx509_hsm_import_certificate(env.session,bytes.data(),bytes.size(),"Fuzz",&object);
            break;
        }
        if(err==HHSM_OK)
        {
            CHECK(object!=NULL);
            CHECK(destroy_and_close(object));
        }
        else
        {
            CHECK(object==NULL);
        }
        CHECK(!hx509_certificate_request_verify(bytes.data(),bytes.size(),spki.data(),spki.size()));
    }

    CHECK(destroy_and_close(ec_object));
    CHECK(env_destroy(&env));
    return true;
}

int main(void)
{
    bool ok=true;
    ok=(test_object_fuzz(false)&&ok);
    ok=(test_object_fuzz(true)&&ok);
    ok=(test_mechanism_param_fuzz()&&ok);
    ok=(test_persistence_fuzz()&&ok);
    ok=(test_x509_import_fuzz()&&ok);
    printf("hhsm_fuzz_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
