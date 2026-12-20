/*
 * hbox 单元测试
 * HSM可选PKCS#11适配层模糊/负样本：错误码映射、畸形模块返回值与异常长度数据。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <vector>

#include "hbox.h"

#define CHECK(cond) \
    do \
    { \
        if(!(cond)) \
        { \
            fprintf(stderr,"hhsm_pkcs11_fuzz_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
            return false; \
        } \
    } while(0)

#if !HHSM_PKCS11_ENABLE

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=(HHSM_PKCS11_ENABLE==0);
    printf("hhsm_pkcs11_fuzz_test (disabled build): %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

#else

#include "hhsm_pkcs11_mock.h"

enum FakeMode
{
    FAKE_MODE_NORMAL=0,
    FAKE_MODE_GETINFO_BAD_VERSION,
    FAKE_MODE_GETINFO_WEIRD_STRINGS,
    FAKE_MODE_SLOTLIST_COUNT_OVERFLOW,
    FAKE_MODE_SLOTLIST_ACTUAL_OVERFLOW,
    FAKE_MODE_ATTR_LENGTH_OVERFLOW,
    FAKE_MODE_SIGN_LENGTH_OVERFLOW,
    FAKE_MODE_ENCRYPT_LENGTH_OVERFLOW,
    FAKE_MODE_DIGEST_FINAL_OVERFLOW
};

static CK_FUNCTION_LIST g_real;
static CK_FUNCTION_LIST g_fake;
static std::atomic<int> g_mode(FAKE_MODE_NORMAL);

static CK_RV fake_C_GetInfo(CK_INFO_PTR pInfo)
{
    int mode=g_mode.load(std::memory_order_relaxed);
    if(mode==FAKE_MODE_GETINFO_BAD_VERSION)
    {
        if(pInfo==NULL) return CKR_ARGUMENTS_BAD;
        memset(pInfo,0,sizeof(*pInfo));
        pInfo->cryptokiVersion.major=9U;
        pInfo->cryptokiVersion.minor=9U;
        return CKR_OK;
    }
    CK_RV rv=g_real.C_GetInfo(pInfo);
    if((rv==CKR_OK)&&(mode==FAKE_MODE_GETINFO_WEIRD_STRINGS)&&(pInfo!=NULL))
    {
        memset(pInfo->libraryDescription,0x41,sizeof(pInfo->libraryDescription));
        memset(pInfo->manufacturerID,0x7F,sizeof(pInfo->manufacturerID));
        pInfo->cryptokiVersion.major=3U;
        pInfo->cryptokiVersion.minor=0U;
    }
    return rv;
}

static CK_RV fake_C_GetSlotList(CK_BBOOL tokenPresent,CK_SLOT_ID_PTR pSlotList,CK_ULONG_PTR pulCount)
{
    int mode=g_mode.load(std::memory_order_relaxed);
    if((mode==FAKE_MODE_SLOTLIST_COUNT_OVERFLOW)&&(pSlotList==NULL))
    {
        if(pulCount==NULL) return CKR_ARGUMENTS_BAD;
        *pulCount=(CK_ULONG)HHSM_PKCS11_MAX_SLOTS+1U;
        return CKR_OK;
    }
    CK_RV rv=g_real.C_GetSlotList(tokenPresent,pSlotList,pulCount);
    if((rv==CKR_OK)&&(mode==FAKE_MODE_SLOTLIST_ACTUAL_OVERFLOW)&&(pSlotList!=NULL)&&(pulCount!=NULL))
    {
        *pulCount=(CK_ULONG)HHSM_PKCS11_MAX_SLOTS+5U;
    }
    return rv;
}

static CK_RV fake_C_GetAttributeValue(CK_SESSION_HANDLE hSession,CK_OBJECT_HANDLE hObject,
        CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulCount)
{
    int mode=g_mode.load(std::memory_order_relaxed);
    if(mode!=FAKE_MODE_ATTR_LENGTH_OVERFLOW)
    {
        return g_real.C_GetAttributeValue(hSession,hObject,pTemplate,ulCount);
    }
    CK_ULONG requested[8]={0};
    CK_ULONG count=ulCount<8U?ulCount:8U;
    for(CK_ULONG i=0U;i<count;i++)
    {
        requested[i]=pTemplate[i].ulValueLen;
    }
    CK_RV rv=g_real.C_GetAttributeValue(hSession,hObject,pTemplate,ulCount);
    if(rv==CKR_OK)
    {
        for(CK_ULONG i=0U;i<count;i++)
        {
            if(pTemplate[i].pValue==NULL)
            {
                pTemplate[i].ulValueLen=(CK_ULONG)HHSM_MECHANISM_MAX_OUTPUT_LENGTH*8U;
            }
            else
            {
                pTemplate[i].ulValueLen=requested[i]+0x100U;
            }
        }
    }
    return rv;
}

static CK_RV fake_C_Sign(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pData,CK_ULONG ulDataLen,
        CK_BYTE_PTR pSignature,CK_ULONG_PTR pulSignatureLen)
{
    if(g_mode.load(std::memory_order_relaxed)!=FAKE_MODE_SIGN_LENGTH_OVERFLOW)
    {
        return g_real.C_Sign(hSession,pData,ulDataLen,pSignature,pulSignatureLen);
    }
    if(pulSignatureLen==NULL) return CKR_ARGUMENTS_BAD;
    CK_ULONG capacity=*pulSignatureLen;
    CK_RV rv=g_real.C_Sign(hSession,pData,ulDataLen,pSignature,pulSignatureLen);
    if(rv==CKR_OK)
    {
        *pulSignatureLen=capacity+100U;
    }
    return rv;
}

static CK_RV fake_C_Encrypt(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pData,CK_ULONG ulDataLen,
        CK_BYTE_PTR pEncryptedData,CK_ULONG_PTR pulEncryptedDataLen)
{
    if(g_mode.load(std::memory_order_relaxed)!=FAKE_MODE_ENCRYPT_LENGTH_OVERFLOW)
    {
        return g_real.C_Encrypt(hSession,pData,ulDataLen,pEncryptedData,pulEncryptedDataLen);
    }
    if(pulEncryptedDataLen==NULL) return CKR_ARGUMENTS_BAD;
    CK_ULONG capacity=*pulEncryptedDataLen;
    CK_RV rv=g_real.C_Encrypt(hSession,pData,ulDataLen,pEncryptedData,pulEncryptedDataLen);
    if(rv==CKR_OK)
    {
        *pulEncryptedDataLen=capacity+100U;
    }
    return rv;
}

static CK_RV fake_C_DigestFinal(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pDigest,CK_ULONG_PTR pulDigestLen)
{
    if(g_mode.load(std::memory_order_relaxed)!=FAKE_MODE_DIGEST_FINAL_OVERFLOW)
    {
        return g_real.C_DigestFinal(hSession,pDigest,pulDigestLen);
    }
    if(pulDigestLen==NULL) return CKR_ARGUMENTS_BAD;
    CK_ULONG capacity=*pulDigestLen;
    CK_RV rv=g_real.C_DigestFinal(hSession,pDigest,pulDigestLen);
    if(rv==CKR_OK)
    {
        *pulDigestLen=capacity+100U;
    }
    return rv;
}

static void fake_install(void)
{
    g_real=*hhsm_pkcs11_mock_function_list();
    g_fake=g_real;
    g_fake.C_GetInfo=fake_C_GetInfo;
    g_fake.C_GetSlotList=fake_C_GetSlotList;
    g_fake.C_GetAttributeValue=fake_C_GetAttributeValue;
    g_fake.C_Sign=fake_C_Sign;
    g_fake.C_Encrypt=fake_C_Encrypt;
    g_fake.C_DigestFinal=fake_C_DigestFinal;
    g_mode.store(FAKE_MODE_NORMAL,std::memory_order_relaxed);
}

static bool test_error_mapping_fuzz(void)
{
    struct Known
    {
        CK_RV rv;
        hhsm_error_t expected;
    };
    const Known known[]={
        {CKR_OK,HHSM_OK},
        {CKR_HOST_MEMORY,HHSM_ERR_NO_MEMORY},
        {CKR_DEVICE_MEMORY,HHSM_ERR_NO_MEMORY},
        {CKR_SLOT_ID_INVALID,HHSM_ERR_SLOT_NOT_FOUND},
        {CKR_TOKEN_NOT_PRESENT,HHSM_ERR_TOKEN_NOT_PRESENT},
        {CKR_DEVICE_REMOVED,HHSM_ERR_TOKEN_REMOVED},
        {CKR_TOKEN_NOT_RECOGNIZED,HHSM_ERR_TOKEN_NOT_INITIALIZED},
        {CKR_TOKEN_WRITE_PROTECTED,HHSM_ERR_READ_ONLY},
        {CKR_SESSION_CLOSED,HHSM_ERR_SESSION_CLOSED},
        {CKR_SESSION_HANDLE_INVALID,HHSM_ERR_SESSION_CLOSED},
        {CKR_SESSION_COUNT,HHSM_ERR_SESSION_LIMIT},
        {CKR_SESSION_READ_ONLY,HHSM_ERR_READ_ONLY},
        {CKR_SESSION_EXISTS,HHSM_ERR_ALREADY_EXISTS},
        {CKR_PIN_INCORRECT,HHSM_ERR_PIN_INCORRECT},
        {CKR_PIN_LOCKED,HHSM_ERR_PIN_LOCKED},
        {CKR_USER_NOT_LOGGED_IN,HHSM_ERR_NOT_LOGGED_IN},
        {CKR_USER_ALREADY_LOGGED_IN,HHSM_ERR_ALREADY_LOGGED_IN},
        {CKR_USER_TYPE_INVALID,HHSM_ERR_ROLE_INVALID},
        {CKR_OBJECT_HANDLE_INVALID,HHSM_ERR_INVALID_HANDLE},
        {CKR_KEY_HANDLE_INVALID,HHSM_ERR_INVALID_HANDLE},
        {CKR_KEY_UNEXTRACTABLE,HHSM_ERR_POLICY},
        {CKR_ACTION_PROHIBITED,HHSM_ERR_POLICY},
        {CKR_ATTRIBUTE_READ_ONLY,HHSM_ERR_POLICY},
        {CKR_ATTRIBUTE_TYPE_INVALID,HHSM_ERR_INVALID_ARGUMENT},
        {CKR_ATTRIBUTE_VALUE_INVALID,HHSM_ERR_INVALID_ARGUMENT},
        {CKR_ARGUMENTS_BAD,HHSM_ERR_INVALID_ARGUMENT},
        {CKR_DATA_LEN_RANGE,HHSM_ERR_INVALID_ARGUMENT},
        {CKR_MECHANISM_PARAM_INVALID,HHSM_ERR_INVALID_ARGUMENT},
        {CKR_TEMPLATE_INCOMPLETE,HHSM_ERR_INVALID_ARGUMENT},
        {CKR_ENCRYPTED_DATA_INVALID,HHSM_ERR_AUTHENTICATION},
        {CKR_SIGNATURE_INVALID,HHSM_ERR_AUTHENTICATION},
        {CKR_WRAPPED_KEY_INVALID,HHSM_ERR_AUTHENTICATION},
        {CKR_BUFFER_TOO_SMALL,HHSM_ERR_BUFFER_TOO_SMALL},
        {CKR_MECHANISM_INVALID,HHSM_ERR_NOT_SUPPORTED},
        {CKR_FUNCTION_NOT_SUPPORTED,HHSM_ERR_NOT_SUPPORTED},
        {CKR_OPERATION_ACTIVE,HHSM_ERR_INVALID_STATE},
        {CKR_CRYPTOKI_NOT_INITIALIZED,HHSM_ERR_NOT_INITIALIZED},
        {CKR_GENERAL_ERROR,HHSM_ERR_PROVIDER_FAILURE},
        {CKR_DEVICE_ERROR,HHSM_ERR_PROVIDER_FAILURE},
        {CKR_VENDOR_DEFINED|0x1234U,HHSM_ERR_PROVIDER_FAILURE}
    };
    for(size_t i=0U;i<sizeof(known)/sizeof(known[0]);i++)
    {
        CHECK(hhsm_pkcs11_error_from_ckr(known[i].rv)==known[i].expected);
    }
    uint32_t state=0x12345678U;
    for(uint32_t i=0U;i<1024U;i++)
    {
        state=state*1664525U+1013904223U;
        CK_RV rv=(CK_RV)state;
        if((i%7U)==0U)
        {
            rv=CKR_VENDOR_DEFINED|(state&0xFFFFU);
            CHECK(hhsm_pkcs11_error_from_ckr(rv)==HHSM_ERR_PROVIDER_FAILURE);
        }
        if((i%11U)==0U)
        {
            rv=(CK_RV)i;
        }
        hhsm_error_t mapped=hhsm_pkcs11_error_from_ckr(rv);
        CHECK(mapped==hhsm_pkcs11_error_from_ckr(rv));
        CHECK((mapped==HHSM_OK)==(rv==CKR_OK));
        if((rv&CKR_VENDOR_DEFINED)!=0U)
        {
            CHECK(mapped==HHSM_ERR_PROVIDER_FAILURE);
        }
        CHECK((int)mapped>=0 && (int)mapped<=43);
    }
    return true;
}

static bool fake_provider_create_failure_checks(void)
{
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    hhsm_context_t *context=NULL;
    CHECK(hhsm_context_create(&runtime,&context)==HHSM_OK);
    hhsm_pkcs11_config_t config;
    hhsm_pkcs11_config_init(&config);
    config.functions=&g_fake;
    hhsm_provider_t *provider=NULL;

    fake_install();
    g_mode.store(FAKE_MODE_GETINFO_BAD_VERSION,std::memory_order_relaxed);
    CHECK(hhsm_pkcs11_provider_create(context,&config,&provider)==HHSM_ERR_VERSION);
    CHECK(provider==NULL);

    fake_install();
    g_mode.store(FAKE_MODE_SLOTLIST_COUNT_OVERFLOW,std::memory_order_relaxed);
    CHECK(hhsm_pkcs11_provider_create(context,&config,&provider)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(provider==NULL);

    fake_install();
    g_mode.store(FAKE_MODE_SLOTLIST_ACTUAL_OVERFLOW,std::memory_order_relaxed);
    CHECK(hhsm_pkcs11_provider_create(context,&config,&provider)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(provider==NULL);

    fake_install();
    g_mode.store(FAKE_MODE_GETINFO_WEIRD_STRINGS,std::memory_order_relaxed);
    CHECK(hhsm_pkcs11_provider_create(context,&config,&provider)==HHSM_OK);
    CHECK(provider!=NULL);
    hhsm_provider_info_t info;
    CHECK(hhsm_provider_get_info(provider,&info)==HHSM_OK);
    CHECK(strlen(info.name)>0U && strlen(info.name)<sizeof(info.name));
    CHECK(strcmp(info.version,"3.0")==0);
    CHECK(strlen(info.manufacturer)<sizeof(info.manufacturer));
    CHECK(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    hhsm_context_destroy(context);
    return true;
}

static hhsm_error_t fake_env_init(hhsm_context_t **out_context,hhsm_provider_t **out_provider,
        hhsm_session_t **out_session)
{
    *out_context=NULL;
    *out_provider=NULL;
    *out_session=NULL;
    fake_install();
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    hhsm_error_t err=hhsm_context_create(&runtime,out_context);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_config_t config;
    hhsm_pkcs11_config_init(&config);
    config.functions=&g_fake;
    err=hhsm_pkcs11_provider_create(*out_context,&config,out_provider);
    if(err!=HHSM_OK)
    {
        hhsm_context_destroy(*out_context);
        *out_context=NULL;
        return err;
    }
    hhsm_session_open_params_t op;
    hhsm_session_open_params_init(&op);
    op.slot_id=0U;
    op.flags=HHSM_SESSION_FLAG_READ_WRITE;
    err=hhsm_session_open(*out_provider,&op,out_session);
    if(err!=HHSM_OK)
    {
        hhsm_context_unregister_provider(*out_context,*out_provider);
        hhsm_context_destroy(*out_context);
        *out_context=NULL;
        *out_provider=NULL;
        return err;
    }
    const uint8_t pin[]={'1','2','3','4'};
    err=hhsm_session_login(*out_session,HHSM_ROLE_USER,pin,sizeof(pin));
    if(err!=HHSM_OK)
    {
        hhsm_session_close(*out_session);
        hhsm_context_unregister_provider(*out_context,*out_provider);
        hhsm_context_destroy(*out_context);
        *out_context=NULL;
        *out_provider=NULL;
        *out_session=NULL;
        return err;
    }
    return HHSM_OK;
}

static bool fake_env_destroy(hhsm_context_t *context,hhsm_provider_t *provider,hhsm_session_t *session)
{
    bool ok=true;
    if(session!=NULL) ok=ok&&(hhsm_session_close(session)==HHSM_OK);
    if((provider!=NULL)&&(context!=NULL)) ok=ok&&(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    if(context!=NULL) hhsm_context_destroy(context);
    return ok;
}

static bool import_aes_gcm_key(hhsm_session_t *session,hhsm_object_t **out)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_AES_GCM};
    const uint8_t material[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    tmpl.algorithm=HHSM_MECH_AES_GCM;
    tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
    tmpl.allowed_mechanisms[0]=allowed[0];
    tmpl.allowed_mechanism_count=1U;
    snprintf(tmpl.label,sizeof(tmpl.label),"FakeAes");
    tmpl.material=material;
    tmpl.material_length=sizeof(material);
    return hhsm_object_import(session,&tmpl,out)==HHSM_OK;
}

static bool import_ecdsa_key(hhsm_session_t *session,hhsm_object_t **out)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_ECDSA};
    const uint8_t material[32]={
        0x10,0x21,0x32,0x43,0x54,0x65,0x76,0x87,0x98,0xA9,0xBA,0xCB,0xDC,0xED,0xFE,0x0F,
        0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xAA,0xBB,0xCC,0xDD,0xEE,0xFF,0x01
    };
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    tmpl.algorithm=HHSM_MECH_ECDSA;
    tmpl.usage=HHSM_OBJECT_USAGE_SIGN;
    tmpl.allowed_mechanisms[0]=allowed[0];
    tmpl.allowed_mechanism_count=1U;
    snprintf(tmpl.label,sizeof(tmpl.label),"FakeEc");
    tmpl.material=material;
    tmpl.material_length=sizeof(material);
    return hhsm_object_import(session,&tmpl,out)==HHSM_OK;
}

static bool test_malformed_provider_data(void)
{
    hhsm_context_t *context=NULL;
    hhsm_provider_t *provider=NULL;
    hhsm_session_t *session=NULL;
    CHECK(fake_env_init(&context,&provider,&session)==HHSM_OK);
    hhsm_object_t *aes_key=NULL;
    hhsm_object_t *ec_key=NULL;
    CHECK(import_aes_gcm_key(session,&aes_key));
    CHECK(import_ecdsa_key(session,&ec_key));

    /* C_GetAttributeValue返回超出容量的长度：枚举/查找不得越界且失败关闭。 */
    g_mode.store(FAKE_MODE_ATTR_LENGTH_OVERFLOW,std::memory_order_relaxed);
    hhsm_object_id_t ids[8];
    size_t count=8U;
    hhsm_error_t err=hhsm_object_enumerate(session,HHSM_OBJECT_CLASS_SECRET_KEY,ids,&count);
    CHECK(err==HHSM_OK || err==HHSM_ERR_PROVIDER_FAILURE || err==HHSM_ERR_BUFFER_TOO_SMALL || err==HHSM_ERR_INTEGRITY);
    CHECK(count<=8U);
    count=0U;
    err=hhsm_object_enumerate(session,HHSM_OBJECT_CLASS_SECRET_KEY,NULL,&count);
    CHECK(err==HHSM_OK || err==HHSM_ERR_PROVIDER_FAILURE);
    g_mode.store(FAKE_MODE_NORMAL,std::memory_order_relaxed);

    /* C_Sign返回超出内部原始签名的长度：拒绝且输出清零。 */
    {
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_ECDSA;
        params.kind=HHSM_OPERATION_KIND_SIGN;
        params.hash=HHSM_HASH_SHA256;
        hhsm_object_operation_request_t request;
        hhsm_object_operation_request_init(&request);
        request.kind=HHSM_OPERATION_KIND_SIGN;
        request.mechanism=HHSM_MECH_ECDSA;
        request.parameters=&params;
        const uint8_t message[]="pkcs11 ecdsa fuzz";
        request.input=message;
        request.input_length=sizeof(message)-1U;
        uint8_t signature[512];
        memset(signature,0xAA,sizeof(signature));
        size_t signature_len=0U;
        request.output=signature;
        request.output_capacity=sizeof(signature);
        request.output_length=&signature_len;
        g_mode.store(FAKE_MODE_SIGN_LENGTH_OVERFLOW,std::memory_order_relaxed);
        err=hhsm_object_use(ec_key,&request);
        g_mode.store(FAKE_MODE_NORMAL,std::memory_order_relaxed);
        CHECK(err!=HHSM_OK);
        CHECK(signature_len==0U);
        bool zero=true;
        for(size_t i=0U;i<sizeof(signature);i++)
        {
            if(signature[i]!=0U) zero=false;
        }
        CHECK(zero);
        /* 恢复正常模块后同一密钥仍可签名（无状态污染）。 */
        memset(signature,0xAA,sizeof(signature));
        signature_len=0U;
        CHECK(hhsm_object_use(ec_key,&request)==HHSM_OK);
        CHECK(signature_len>0U && signature_len<=sizeof(signature));
    }

    /* C_Encrypt返回超出临时缓冲的输出长度：AEAD路径拒绝且输出/tag清零。 */
    {
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_AES_GCM;
        params.kind=HHSM_OPERATION_KIND_ENCRYPT;
        const uint8_t nonce[12]={1,2,3,4,5,6,7,8,9,10,11,12};
        params.nonce=nonce;
        params.nonce_length=sizeof(nonce);
        uint8_t tag[16];
        size_t tag_len=0U;
        memset(tag,0x55,sizeof(tag));
        params.tag_out=tag;
        params.tag_out_capacity=sizeof(tag);
        params.tag_out_length=&tag_len;
        hhsm_object_operation_request_t request;
        hhsm_object_operation_request_init(&request);
        request.kind=HHSM_OPERATION_KIND_ENCRYPT;
        request.mechanism=HHSM_MECH_AES_GCM;
        request.parameters=&params;
        const uint8_t plaintext[]={'x'};
        request.input=plaintext;
        request.input_length=sizeof(plaintext);
        uint8_t output[512];
        memset(output,0xAA,sizeof(output));
        size_t output_len=0U;
        request.output=output;
        request.output_capacity=sizeof(output);
        request.output_length=&output_len;
        g_mode.store(FAKE_MODE_ENCRYPT_LENGTH_OVERFLOW,std::memory_order_relaxed);
        err=hhsm_object_use(aes_key,&request);
        g_mode.store(FAKE_MODE_NORMAL,std::memory_order_relaxed);
        CHECK(err!=HHSM_OK);
        CHECK(output_len==0U);
        bool zero=true;
        for(size_t i=0U;i<sizeof(output);i++)
        {
            if(output[i]!=0U) zero=false;
        }
        CHECK(zero);
        /* 正常模块仍可加密。 */
        memset(output,0xAA,sizeof(output));
        output_len=0U;
        tag_len=0U;
        CHECK(hhsm_object_use(aes_key,&request)==HHSM_OK);
        CHECK(output_len==1U && tag_len==16U);
    }

    /* C_DigestFinal返回超出缓冲的长度：多段机制终止拒绝并清零输出。 */
    {
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_SHA256;
        params.kind=HHSM_OPERATION_KIND_DIGEST;
        hhsm_mechanism_operation_t *operation=NULL;
        CHECK(hhsm_mechanism_operation_open(session,NULL,&params,&operation)==HHSM_OK);
        const uint8_t message[]="abc";
        CHECK(hhsm_mechanism_operation_update(operation,message,3U,NULL,0U,NULL)==HHSM_OK);
        uint8_t digest[64];
        memset(digest,0xCC,sizeof(digest));
        size_t digest_len=0U;
        g_mode.store(FAKE_MODE_DIGEST_FINAL_OVERFLOW,std::memory_order_relaxed);
        err=hhsm_mechanism_operation_final(operation,digest,sizeof(digest),&digest_len);
        g_mode.store(FAKE_MODE_NORMAL,std::memory_order_relaxed);
        CHECK(err!=HHSM_OK);
        CHECK(digest_len==0U);
        bool zero=true;
        for(size_t i=0U;i<sizeof(digest);i++)
        {
            if(digest[i]!=0U) zero=false;
        }
        CHECK(zero);
        (void)hhsm_mechanism_operation_abort(operation);
    }

    CHECK(hhsm_object_close(aes_key)==HHSM_OK);
    CHECK(hhsm_object_close(ec_key)==HHSM_OK);
    CHECK(fake_env_destroy(context,provider,session));
    return true;
}

int main(void)
{
    bool ok=true;
    ok=test_error_mapping_fuzz()&&ok;
    ok=fake_provider_create_failure_checks()&&ok;
    ok=test_malformed_provider_data()&&ok;
    printf("hhsm_pkcs11_fuzz_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

#endif
