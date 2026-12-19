/*
 * hbox 单元测试
 * LMS/HSS(RFC 8554)已知答案与自洽测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"
#include "hcrypto/hsecurezero.h"
#include "hlms_test_vectors.h"

#define HLMS_TEST_CHECK(condition) \
    do \
    { \
        if(!(condition)) \
        { \
            printf("FAIL %s:%d: %s\n",__FILE__,__LINE__,#condition); \
            return false; \
        } \
    }while(0)

typedef struct
{
    uint8_t *data;
    size_t length;
} hlms_test_buffer_t;

static uint32_t hlms_test_load_u32(const uint8_t *input)
{
    return ((uint32_t)input[0]<<24)|((uint32_t)input[1]<<16)|((uint32_t)input[2]<<8)|((uint32_t)input[3]);
}

static void hlms_test_store_u32(uint8_t *output,uint32_t value)
{
    output[0]=(uint8_t)(value>>24);
    output[1]=(uint8_t)(value>>16);
    output[2]=(uint8_t)(value>>8);
    output[3]=(uint8_t)value;
}

static bool hlms_test_buffer_decode(hlms_test_buffer_t *buffer,const char *hex)
{
    buffer->length=strlen(hex)/2;
    buffer->data=(uint8_t *)hmalloc(buffer->length==0?1:buffer->length);
    if(buffer->data==NULL)
    {
        return false;
    }
    if(buffer->length==0)
    {
        return true;
    }
    return hbase16_decode(buffer->data,buffer->length,hex,strlen(hex))==buffer->length;
}

static void hlms_test_buffer_free(hlms_test_buffer_t *buffer)
{
    if(buffer->data!=NULL)
    {
        hsecure_zero(buffer->data,buffer->length);
        hfree(buffer->data);
        buffer->data=NULL;
        buffer->length=0;
    }
}

static bool hlms_test_verify_vector(const hlms_verify_vector_t *vector)
{
    hlms_test_buffer_t public_key={NULL,0};
    hlms_test_buffer_t message={NULL,0};
    hlms_test_buffer_t signature={NULL,0};
    uint8_t *hss_public_key=NULL;
    uint8_t *hss_signature=NULL;
    uint8_t *tampered=NULL;
    size_t hss_public_key_length=0;
    size_t hss_signature_length=0;
    bool result=false;

    HLMS_TEST_CHECK(hlms_test_buffer_decode(&public_key,vector->public_key));
    HLMS_TEST_CHECK(hlms_test_buffer_decode(&message,vector->message));
    HLMS_TEST_CHECK(hlms_test_buffer_decode(&signature,vector->signature));
    HLMS_TEST_CHECK(hlms_verify(signature.data,signature.length,message.data,message.length,public_key.data,public_key.length));

    hss_public_key_length=4+public_key.length;
    hss_signature_length=4+signature.length;
    hss_public_key=(uint8_t *)hmalloc(hss_public_key_length);
    hss_signature=(uint8_t *)hmalloc(hss_signature_length);
    tampered=(uint8_t *)hmalloc(signature.length);
    HLMS_TEST_CHECK(hss_public_key!=NULL);
    HLMS_TEST_CHECK(hss_signature!=NULL);
    HLMS_TEST_CHECK(tampered!=NULL);

    hlms_test_store_u32(hss_public_key,1);
    memcpy(hss_public_key+4,public_key.data,public_key.length);
    hlms_test_store_u32(hss_signature,0);
    memcpy(hss_signature+4,signature.data,signature.length);
    HLMS_TEST_CHECK(hhss_verify(hss_signature,hss_signature_length,message.data,message.length,hss_public_key,hss_public_key_length));

    memcpy(tampered,signature.data,signature.length);
    tampered[12]^=0x01;
    HLMS_TEST_CHECK(!hlms_verify(tampered,signature.length,message.data,message.length,public_key.data,public_key.length));

    memcpy(tampered,message.data,message.length);
    tampered[0]^=0x01;
    HLMS_TEST_CHECK(!hlms_verify(signature.data,signature.length,tampered,message.length,public_key.data,public_key.length));

    memcpy(tampered,public_key.data,public_key.length);
    tampered[public_key.length-1]^=0x01;
    HLMS_TEST_CHECK(!hlms_verify(signature.data,signature.length,message.data,message.length,tampered,public_key.length));

    HLMS_TEST_CHECK(!hlms_verify(signature.data,signature.length-1,message.data,message.length,public_key.data,public_key.length));
    HLMS_TEST_CHECK(!hlms_verify(signature.data,signature.length,message.data,message.length,public_key.data,public_key.length-1));

    memcpy(tampered,signature.data,signature.length);
    tampered[0]^=0x01;
    HLMS_TEST_CHECK(!hlms_verify(tampered,signature.length,message.data,message.length,public_key.data,public_key.length));

    result=true;

    if(hss_public_key!=NULL)
    {
        hfree(hss_public_key);
    }
    if(hss_signature!=NULL)
    {
        hfree(hss_signature);
    }
    if(tampered!=NULL)
    {
        hfree(tampered);
    }
    hlms_test_buffer_free(&public_key);
    hlms_test_buffer_free(&message);
    hlms_test_buffer_free(&signature);
    return result;
}

static bool hlms_test_keygen_vector(const hlms_keygen_vector_t *vector)
{
    hlms_params_t params;
    hlms_test_buffer_t public_key={NULL,0};
    hlms_test_buffer_t private_key={NULL,0};
    hlms_test_buffer_t message={NULL,0};
    hlms_test_buffer_t signature={NULL,0};
    uint8_t *public_key_output=NULL;
    uint8_t *private_key_output=NULL;
    uint8_t *signature_output=NULL;
    size_t hash_length=0;
    size_t public_key_length=0;
    size_t private_key_length=0;
    size_t signature_length=0;
    uint32_t leaf=0;
    bool result=false;

    HLMS_TEST_CHECK(hlms_test_buffer_decode(&public_key,vector->public_key));
    HLMS_TEST_CHECK(hlms_test_buffer_decode(&private_key,vector->private_key));
    HLMS_TEST_CHECK(hlms_test_buffer_decode(&message,vector->message));
    HLMS_TEST_CHECK(hlms_test_buffer_decode(&signature,vector->signature));
    HLMS_TEST_CHECK(public_key.length>=8);
    HLMS_TEST_CHECK(private_key.length>16);
    hash_length=private_key.length-16;
    HLMS_TEST_CHECK(hlms_params_init(&params,hlms_test_load_u32(public_key.data),hlms_test_load_u32(public_key.data+4)));
    public_key_length=hlms_public_key_size(&params);
    private_key_length=hlms_private_key_size(&params);
    signature_length=hlms_signature_size(&params);
    HLMS_TEST_CHECK(public_key_length==public_key.length);
    HLMS_TEST_CHECK(signature_length==signature.length);
    public_key_output=(uint8_t *)hmalloc(public_key_length);
    private_key_output=(uint8_t *)hmalloc(private_key_length);
    signature_output=(uint8_t *)hmalloc(signature_length);
    HLMS_TEST_CHECK(public_key_output!=NULL);
    HLMS_TEST_CHECK(private_key_output!=NULL);
    HLMS_TEST_CHECK(signature_output!=NULL);

    HLMS_TEST_CHECK(hlms_keypair_derand(&params,public_key_output,public_key_length,private_key_output,private_key_length,private_key.data,private_key.data+hash_length));
    HLMS_TEST_CHECK(memcmp(public_key_output,public_key.data,public_key_length)==0);
    HLMS_TEST_CHECK(memcmp(private_key_output,private_key.data,hash_length+16)==0);
    HLMS_TEST_CHECK(hlms_test_load_u32(private_key_output+hash_length+16)==0);

    leaf=hlms_test_load_u32(signature.data);
    hlms_test_store_u32(private_key_output+hash_length+16,leaf);
    HLMS_TEST_CHECK(hlms_sign_derand(&params,signature_output,signature_length,message.data,message.length,private_key_output,private_key_length,signature.data+8));
    HLMS_TEST_CHECK(memcmp(signature_output,signature.data,signature_length)==0);

    result=true;

    if(public_key_output!=NULL)
    {
        hfree(public_key_output);
    }
    if(private_key_output!=NULL)
    {
        hsecure_zero(private_key_output,private_key_length);
        hfree(private_key_output);
    }
    if(signature_output!=NULL)
    {
        hfree(signature_output);
    }
    hlms_test_buffer_free(&public_key);
    hlms_test_buffer_free(&private_key);
    hlms_test_buffer_free(&message);
    hlms_test_buffer_free(&signature);
    return result;
}

static bool hlms_test_self(const hlms_params_t *params)
{
    size_t public_key_length=hlms_public_key_size(params);
    size_t private_key_length=hlms_private_key_size(params);
    size_t signature_length=hlms_signature_size(params);
    uint8_t *public_key=(uint8_t *)hmalloc(public_key_length);
    uint8_t *private_key=(uint8_t *)hmalloc(private_key_length);
    uint8_t *private_key_copy=(uint8_t *)hmalloc(private_key_length);
    uint8_t *signature=(uint8_t *)hmalloc(signature_length);
    uint8_t *signature_copy=(uint8_t *)hmalloc(signature_length);
    uint8_t randomizer[HLMS_MAX_HASH_BYTES];
    const uint8_t message[]="LMS/HSS stateful signature test message";
    const uint8_t other_message[]="LMS/HSS different message";
    bool result=false;

    HLMS_TEST_CHECK(public_key!=NULL);
    HLMS_TEST_CHECK(private_key!=NULL);
    HLMS_TEST_CHECK(private_key_copy!=NULL);
    HLMS_TEST_CHECK(signature!=NULL);
    HLMS_TEST_CHECK(signature_copy!=NULL);
    memset(randomizer,0x5A,sizeof(randomizer));

    HLMS_TEST_CHECK(hlms_keypair(params,public_key,public_key_length,private_key,private_key_length));
    HLMS_TEST_CHECK(hlms_private_key_size(params)==private_key_length);
    HLMS_TEST_CHECK(hlms_sign_derand(params,signature,signature_length,message,sizeof(message)-1,private_key,private_key_length,randomizer));
    HLMS_TEST_CHECK(hlms_verify(signature,signature_length,message,sizeof(message)-1,public_key,public_key_length));
    HLMS_TEST_CHECK(!hlms_verify(signature,signature_length,other_message,sizeof(other_message)-1,public_key,public_key_length));

    memcpy(private_key_copy,private_key,private_key_length);
    hlms_test_store_u32(private_key_copy+private_key_length-4,0);
    HLMS_TEST_CHECK(hlms_sign_derand(params,signature_copy,signature_length,message,sizeof(message)-1,private_key_copy,private_key_length,randomizer));
    HLMS_TEST_CHECK(memcmp(signature,signature_copy,signature_length)==0);

    result=true;

    if(public_key!=NULL)
    {
        hfree(public_key);
    }
    if(private_key!=NULL)
    {
        hsecure_zero(private_key,private_key_length);
        hfree(private_key);
    }
    if(private_key_copy!=NULL)
    {
        hsecure_zero(private_key_copy,private_key_length);
        hfree(private_key_copy);
    }
    if(signature!=NULL)
    {
        hfree(signature);
    }
    if(signature_copy!=NULL)
    {
        hfree(signature_copy);
    }
    return result;
}

static bool hlms_test_exhaustion(void)
{
    hlms_params_t params;
    size_t public_key_length=0;
    size_t private_key_length=0;
    size_t signature_length=0;
    uint8_t *public_key=NULL;
    uint8_t *private_key=NULL;
    uint8_t *signature=NULL;
    const uint8_t message[]="exhaustion";
    bool result=false;

    HLMS_TEST_CHECK(hlms_params_init(&params,HLMS_LMS_TYPE_SHA256_M32_H5,HLMS_LMOTS_TYPE_SHA256_N32_W8));
    public_key_length=hlms_public_key_size(&params);
    private_key_length=hlms_private_key_size(&params);
    signature_length=hlms_signature_size(&params);
    public_key=(uint8_t *)hmalloc(public_key_length);
    private_key=(uint8_t *)hmalloc(private_key_length);
    signature=(uint8_t *)hmalloc(signature_length);
    HLMS_TEST_CHECK(public_key!=NULL);
    HLMS_TEST_CHECK(private_key!=NULL);
    HLMS_TEST_CHECK(signature!=NULL);
    HLMS_TEST_CHECK(hlms_keypair(&params,public_key,public_key_length,private_key,private_key_length));
    hlms_test_store_u32(private_key+private_key_length-4,(1u<<5)-1u);
    HLMS_TEST_CHECK(hlms_sign(&params,signature,signature_length,message,sizeof(message)-1,private_key,private_key_length));
    HLMS_TEST_CHECK(hlms_test_load_u32(private_key+private_key_length-4)==(1u<<5));
    HLMS_TEST_CHECK(hlms_verify(signature,signature_length,message,sizeof(message)-1,public_key,public_key_length));
    HLMS_TEST_CHECK(!hlms_sign(&params,signature,signature_length,message,sizeof(message)-1,private_key,private_key_length));
    result=true;

    if(public_key!=NULL)
    {
        hfree(public_key);
    }
    if(private_key!=NULL)
    {
        hsecure_zero(private_key,private_key_length);
        hfree(private_key);
    }
    if(signature!=NULL)
    {
        hfree(signature);
    }
    return result;
}

static bool hlms_test_hss_levels(void)
{
    hlms_params_t level_params[3];
    hhss_params_t params;
    size_t public_key_length=0;
    size_t private_key_length=0;
    size_t signature_length=0;
    uint8_t *public_key=NULL;
    uint8_t *private_key=NULL;
    uint8_t *signature=NULL;
    uint8_t *signature_copy=NULL;
    const uint8_t message[]="HSS multi-level signature";
    const uint8_t other_message[]="HSS tampered message";
    bool result=false;

    HLMS_TEST_CHECK(hlms_params_init(&level_params[0],HLMS_LMS_TYPE_SHA256_M32_H5,HLMS_LMOTS_TYPE_SHA256_N32_W8));
    HLMS_TEST_CHECK(hlms_params_init(&level_params[1],HLMS_LMS_TYPE_SHAKE_M32_H5,HLMS_LMOTS_TYPE_SHAKE_N32_W8));
    HLMS_TEST_CHECK(hlms_params_init(&level_params[2],HLMS_LMS_TYPE_SHA256_M24_H5,HLMS_LMOTS_TYPE_SHA256_N24_W8));
    HLMS_TEST_CHECK(hhss_params_init(&params,3,level_params));
    public_key_length=hhss_public_key_size(&params);
    private_key_length=hhss_private_key_size(&params);
    signature_length=hhss_signature_size(&params);
    public_key=(uint8_t *)hmalloc(public_key_length);
    private_key=(uint8_t *)hmalloc(private_key_length);
    signature=(uint8_t *)hmalloc(signature_length);
    signature_copy=(uint8_t *)hmalloc(signature_length);
    HLMS_TEST_CHECK(public_key!=NULL);
    HLMS_TEST_CHECK(private_key!=NULL);
    HLMS_TEST_CHECK(signature!=NULL);
    HLMS_TEST_CHECK(signature_copy!=NULL);

    HLMS_TEST_CHECK(hhss_keypair(&params,public_key,public_key_length,private_key,private_key_length));
    HLMS_TEST_CHECK(hhss_sign(signature,signature_length,message,sizeof(message)-1,private_key,private_key_length));
    HLMS_TEST_CHECK(hhss_verify(signature,signature_length,message,sizeof(message)-1,public_key,public_key_length));
    HLMS_TEST_CHECK(!hhss_verify(signature,signature_length,other_message,sizeof(other_message)-1,public_key,public_key_length));

    memcpy(signature_copy,signature,signature_length);
    signature_copy[signature_length/2]^=0x01;
    HLMS_TEST_CHECK(!hhss_verify(signature_copy,signature_length,message,sizeof(message)-1,public_key,public_key_length));

    memcpy(signature_copy,signature,signature_length);
    signature_copy[4]^=0x01;
    HLMS_TEST_CHECK(!hhss_verify(signature_copy,signature_length,message,sizeof(message)-1,public_key,public_key_length));

    HLMS_TEST_CHECK(!hhss_verify(signature,signature_length-1,message,sizeof(message)-1,public_key,public_key_length));
    HLMS_TEST_CHECK(!hhss_verify(signature,signature_length,message,sizeof(message)-1,public_key,public_key_length-1));

    result=true;

    if(public_key!=NULL)
    {
        hfree(public_key);
    }
    if(private_key!=NULL)
    {
        hsecure_zero(private_key,private_key_length);
        hfree(private_key);
    }
    if(signature!=NULL)
    {
        hfree(signature);
    }
    if(signature_copy!=NULL)
    {
        hfree(signature_copy);
    }
    return result;
}

static bool hlms_test_hss_two_levels(void)
{
    hlms_params_t level_params[2];
    hhss_params_t params;
    size_t public_key_length=0;
    size_t private_key_length=0;
    size_t signature_length=0;
    size_t first_signature_length=0;
    size_t second_public_key_length=0;
    uint8_t *public_key=NULL;
    uint8_t *private_key=NULL;
    uint8_t *signature=NULL;
    uint8_t *signature_copy=NULL;
    const uint8_t message1[]="HSS two-level first message";
    const uint8_t message2[]="HSS two-level second message";
    bool result=false;

    HLMS_TEST_CHECK(hlms_params_init(&level_params[0],HLMS_LMS_TYPE_SHA256_M32_H5,HLMS_LMOTS_TYPE_SHA256_N32_W8));
    HLMS_TEST_CHECK(hlms_params_init(&level_params[1],HLMS_LMS_TYPE_SHAKE_M32_H5,HLMS_LMOTS_TYPE_SHAKE_N32_W8));
    HLMS_TEST_CHECK(hhss_params_init(&params,2,level_params));
    public_key_length=hhss_public_key_size(&params);
    private_key_length=hhss_private_key_size(&params);
    signature_length=hhss_signature_size(&params);
    first_signature_length=hlms_signature_size(&level_params[0]);
    second_public_key_length=hlms_public_key_size(&level_params[1]);
    public_key=(uint8_t *)hmalloc(public_key_length);
    private_key=(uint8_t *)hmalloc(private_key_length);
    signature=(uint8_t *)hmalloc(signature_length);
    signature_copy=(uint8_t *)hmalloc(signature_length);
    HLMS_TEST_CHECK(public_key!=NULL);
    HLMS_TEST_CHECK(private_key!=NULL);
    HLMS_TEST_CHECK(signature!=NULL);
    HLMS_TEST_CHECK(signature_copy!=NULL);

    HLMS_TEST_CHECK(hhss_keypair(&params,public_key,public_key_length,private_key,private_key_length));
    HLMS_TEST_CHECK(hhss_sign(signature,signature_length,message1,sizeof(message1)-1,private_key,private_key_length));
    HLMS_TEST_CHECK(hhss_verify(signature,signature_length,message1,sizeof(message1)-1,public_key,public_key_length));
    HLMS_TEST_CHECK(hhss_sign(signature,signature_length,message2,sizeof(message2)-1,private_key,private_key_length));
    HLMS_TEST_CHECK(hhss_verify(signature,signature_length,message2,sizeof(message2)-1,public_key,public_key_length));
    HLMS_TEST_CHECK(!hhss_verify(signature,signature_length,message1,sizeof(message1)-1,public_key,public_key_length));

    memcpy(signature_copy,signature,signature_length);
    signature_copy[4+first_signature_length+second_public_key_length-1]^=0x01;
    HLMS_TEST_CHECK(!hhss_verify(signature_copy,signature_length,message2,sizeof(message2)-1,public_key,public_key_length));

    memcpy(signature_copy,signature,signature_length);
    signature_copy[4+1]^=0x01;
    HLMS_TEST_CHECK(!hhss_verify(signature_copy,signature_length,message2,sizeof(message2)-1,public_key,public_key_length));

    result=true;

    if(public_key!=NULL)
    {
        hfree(public_key);
    }
    if(private_key!=NULL)
    {
        hsecure_zero(private_key,private_key_length);
        hfree(private_key);
    }
    if(signature!=NULL)
    {
        hfree(signature);
    }
    if(signature_copy!=NULL)
    {
        hfree(signature_copy);
    }
    return result;
}

static bool hlms_test_arguments(void)
{
    hlms_params_t params;
    hhss_params_t hss_params;
    hlms_params_t levels[2];
    uint8_t public_key[64]={0};
    uint8_t private_key[64]={0};
    uint8_t signature[2048]={0};

    HLMS_TEST_CHECK(!hlms_params_init(NULL,HLMS_LMS_TYPE_SHA256_M32_H5,HLMS_LMOTS_TYPE_SHA256_N32_W8));
    HLMS_TEST_CHECK(!hlms_params_init(&params,0,HLMS_LMOTS_TYPE_SHA256_N32_W8));
    HLMS_TEST_CHECK(!hlms_params_init(&params,HLMS_LMS_TYPE_SHA256_M32_H5,0));
    HLMS_TEST_CHECK(!hlms_params_init(&params,HLMS_LMS_TYPE_SHA256_M32_H5,HLMS_LMOTS_TYPE_SHAKE_N32_W8));
    HLMS_TEST_CHECK(!hlms_params_init(&params,HLMS_LMS_TYPE_SHA256_M32_H5,HLMS_LMOTS_TYPE_SHA256_N24_W8));
    HLMS_TEST_CHECK(hlms_params_init(&params,HLMS_LMS_TYPE_SHA256_M32_H5,HLMS_LMOTS_TYPE_SHA256_N32_W8));
    HLMS_TEST_CHECK(hlms_public_key_size(NULL)==0);
    HLMS_TEST_CHECK(hlms_private_key_size(NULL)==0);
    HLMS_TEST_CHECK(hlms_signature_size(NULL)==0);
    HLMS_TEST_CHECK(!hlms_keypair(&params,NULL,hlms_public_key_size(&params),private_key,hlms_private_key_size(&params)));
    HLMS_TEST_CHECK(!hlms_keypair(&params,public_key,hlms_public_key_size(&params)-1,private_key,hlms_private_key_size(&params)));
    HLMS_TEST_CHECK(!hlms_sign(&params,signature,hlms_signature_size(&params),NULL,1,private_key,hlms_private_key_size(&params)));
    HLMS_TEST_CHECK(!hlms_sign(&params,signature,hlms_signature_size(&params)-1,NULL,0,private_key,hlms_private_key_size(&params)));
    HLMS_TEST_CHECK(!hlms_verify(NULL,0,NULL,0,public_key,sizeof(public_key)));
    HLMS_TEST_CHECK(!hlms_verify(signature,sizeof(signature),NULL,0,public_key,0));

    HLMS_TEST_CHECK(!hhss_params_init(NULL,1,levels));
    HLMS_TEST_CHECK(!hhss_params_init(&hss_params,0,levels));
    HLMS_TEST_CHECK(!hhss_params_init(&hss_params,HLMS_MAX_LEVELS+1,levels));
    levels[0].lms_type=HLMS_LMS_TYPE_SHA256_M32_H5;
    levels[0].ots_type=HLMS_LMOTS_TYPE_SHA256_N32_W8;
    levels[1].lms_type=0;
    levels[1].ots_type=0;
    HLMS_TEST_CHECK(!hhss_params_init(&hss_params,2,levels));
    HLMS_TEST_CHECK(hhss_public_key_size(NULL)==0);
    HLMS_TEST_CHECK(hhss_private_key_size(NULL)==0);
    HLMS_TEST_CHECK(hhss_signature_size(NULL)==0);
    HLMS_TEST_CHECK(!hhss_keypair(NULL,public_key,sizeof(public_key),private_key,sizeof(private_key)));
    HLMS_TEST_CHECK(!hhss_sign(NULL,0,NULL,0,private_key,sizeof(private_key)));
    HLMS_TEST_CHECK(!hhss_verify(NULL,0,NULL,0,public_key,sizeof(public_key)));
    return true;
}

static bool hlms_test_self_parameters(void)
{
    const uint32_t lms_types[]=
    {
        HLMS_LMS_TYPE_SHA256_M32_H5,
        HLMS_LMS_TYPE_SHA256_M24_H5,
        HLMS_LMS_TYPE_SHAKE_M32_H5,
        HLMS_LMS_TYPE_SHAKE_M24_H5
    };
    const uint32_t ots_types[]=
    {
        HLMS_LMOTS_TYPE_SHA256_N32_W1,
        HLMS_LMOTS_TYPE_SHA256_N32_W2,
        HLMS_LMOTS_TYPE_SHA256_N32_W4,
        HLMS_LMOTS_TYPE_SHA256_N32_W8
    };
    const uint32_t shake_ots_types[]=
    {
        HLMS_LMOTS_TYPE_SHAKE_N32_W1,
        HLMS_LMOTS_TYPE_SHAKE_N32_W2,
        HLMS_LMOTS_TYPE_SHAKE_N32_W4,
        HLMS_LMOTS_TYPE_SHAKE_N32_W8
    };

    for(size_t i=0;i<4;i++)
    {
        hlms_params_t params;
        HLMS_TEST_CHECK(hlms_params_init(&params,lms_types[0],ots_types[i]));
        HLMS_TEST_CHECK(hlms_test_self(&params));
    }
    for(size_t i=0;i<4;i++)
    {
        hlms_params_t params;
        HLMS_TEST_CHECK(hlms_params_init(&params,lms_types[2],shake_ots_types[i]));
        HLMS_TEST_CHECK(hlms_test_self(&params));
    }
    for(size_t i=1;i<4;i+=2)
    {
        hlms_params_t params;
        HLMS_TEST_CHECK(hlms_params_init(&params,lms_types[i],i==1?HLMS_LMOTS_TYPE_SHA256_N24_W8:HLMS_LMOTS_TYPE_SHAKE_N24_W8));
        HLMS_TEST_CHECK(hlms_test_self(&params));
    }
    return true;
}

int main(int argc,const char *argv[])
{
    bool result=true;
    (void)argc;
    (void)argv;

    for(size_t i=0;i<(sizeof(hlms_verify_vectors)/sizeof(hlms_verify_vectors[0]));i++)
    {
        printf("verify %s\n",hlms_verify_vectors[i].name);
        result=hlms_test_verify_vector(&hlms_verify_vectors[i]) && result;
    }
    for(size_t i=0;i<(sizeof(hlms_keygen_vectors)/sizeof(hlms_keygen_vectors[0]));i++)
    {
        printf("keygen/sign %s\n",hlms_keygen_vectors[i].name);
        result=hlms_test_keygen_vector(&hlms_keygen_vectors[i]) && result;
    }
    printf("self parameters\n");
    result=hlms_test_self_parameters() && result;
    printf("exhaustion\n");
    result=hlms_test_exhaustion() && result;
    printf("hss levels\n");
    result=hlms_test_hss_levels() && result;
    printf("hss two levels\n");
    result=hlms_test_hss_two_levels() && result;
    printf("arguments\n");
    result=hlms_test_arguments() && result;
    return result?0:1;
}
