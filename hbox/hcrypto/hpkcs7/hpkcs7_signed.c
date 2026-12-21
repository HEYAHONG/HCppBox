/***************************************************************
 * Name:      hpkcs7_signed.c
 * Purpose:   实现hpkcs7 SignedData结构与严格编解码
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hpkcs7_internal.h"
#include "../hsha.h"
#include "../hmd5.h"
#include "../hsm3.h"
#include "../hgost.h"
#include "../hconstanttime.h"
#include "../hx509/hx509.h"
#include "../hx509/hx509_time.h"

static const uint8_t hpkcs7_oid_rsa_encryption[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x01};
static const uint8_t hpkcs7_oid_rsa_md5[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x04};
static const uint8_t hpkcs7_oid_rsa_sha1[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x05};
static const uint8_t hpkcs7_oid_rsa_sha224[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0E};
static const uint8_t hpkcs7_oid_rsa_sha256[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0B};
static const uint8_t hpkcs7_oid_rsa_sha384[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0C};
static const uint8_t hpkcs7_oid_rsa_sha512[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0D};
static const uint8_t hpkcs7_oid_rsa_sha512_224[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0F};
static const uint8_t hpkcs7_oid_rsa_sha512_256[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x10};
static const uint8_t hpkcs7_oid_rsa_sha3_224[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0D};
static const uint8_t hpkcs7_oid_rsa_sha3_256[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0E};
static const uint8_t hpkcs7_oid_rsa_sha3_384[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0F};
static const uint8_t hpkcs7_oid_rsa_sha3_512[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x10};
static const uint8_t hpkcs7_oid_rsa_sm3[] = {0x2A,0x81,0x1C,0xCF,0x55,0x01,0x83,0x78};
static const uint8_t hpkcs7_oid_ecdsa_sha1[] = {0x2A,0x86,0x48,0xCE,0x3D,0x04,0x01};
static const uint8_t hpkcs7_oid_ecdsa_sha224[] = {0x2A,0x86,0x48,0xCE,0x3D,0x04,0x03,0x01};
static const uint8_t hpkcs7_oid_ecdsa_sha256[] = {0x2A,0x86,0x48,0xCE,0x3D,0x04,0x03,0x02};
static const uint8_t hpkcs7_oid_ecdsa_sha384[] = {0x2A,0x86,0x48,0xCE,0x3D,0x04,0x03,0x03};
static const uint8_t hpkcs7_oid_ecdsa_sha512[] = {0x2A,0x86,0x48,0xCE,0x3D,0x04,0x03,0x04};
static const uint8_t hpkcs7_oid_ecdsa_sha3_224[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x09};
static const uint8_t hpkcs7_oid_ecdsa_sha3_256[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0A};
static const uint8_t hpkcs7_oid_ecdsa_sha3_384[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0B};
static const uint8_t hpkcs7_oid_ecdsa_sha3_512[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0C};
static const uint8_t hpkcs7_oid_dsa_sha1[] = {0x2A,0x86,0x48,0xCE,0x38,0x04,0x03};
static const uint8_t hpkcs7_oid_dsa_sha224[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x01};
static const uint8_t hpkcs7_oid_dsa_sha256[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x02};
static const uint8_t hpkcs7_oid_dsa_sha384[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x03};
static const uint8_t hpkcs7_oid_dsa_sha512[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x04};
static const uint8_t hpkcs7_oid_rsa_pss[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0A};
static const uint8_t hpkcs7_oid_mgf1[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x08};
static const uint8_t hpkcs7_oid_ed25519[] = {0x2B,0x65,0x70};
static const uint8_t hpkcs7_oid_ed448[] = {0x2B,0x65,0x71};
static const uint8_t hpkcs7_oid_sm2_sm3[] = {0x2A,0x81,0x1C,0xCF,0x55,0x01,0x83,0x75};
static const uint8_t hpkcs7_oid_ml_dsa_44[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x11};
static const uint8_t hpkcs7_oid_ml_dsa_65[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x12};
static const uint8_t hpkcs7_oid_ml_dsa_87[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x13};
static const uint8_t hpkcs7_oid_slh_dsa_sha2_128s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x14};
static const uint8_t hpkcs7_oid_slh_dsa_sha2_128f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x15};
static const uint8_t hpkcs7_oid_slh_dsa_sha2_192s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x16};
static const uint8_t hpkcs7_oid_slh_dsa_sha2_192f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x17};
static const uint8_t hpkcs7_oid_slh_dsa_sha2_256s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x18};
static const uint8_t hpkcs7_oid_slh_dsa_sha2_256f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x19};
static const uint8_t hpkcs7_oid_slh_dsa_shake_128s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1A};
static const uint8_t hpkcs7_oid_slh_dsa_shake_128f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1B};
static const uint8_t hpkcs7_oid_slh_dsa_shake_192s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1C};
static const uint8_t hpkcs7_oid_slh_dsa_shake_192f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1D};
static const uint8_t hpkcs7_oid_slh_dsa_shake_256s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1E};
static const uint8_t hpkcs7_oid_slh_dsa_shake_256f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1F};
static const uint8_t hpkcs7_oid_hss_lms[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x03,0x11};
static const uint8_t hpkcs7_oid_gost2012_256[] = {0x2A,0x85,0x03,0x07,0x01,0x01,0x03,0x02};
static const uint8_t hpkcs7_oid_gost2012_512[] = {0x2A,0x85,0x03,0x07,0x01,0x01,0x03,0x03};

static const uint8_t hpkcs7_oid_md5[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x05};
static const uint8_t hpkcs7_oid_sha1[] = {0x2B,0x0E,0x03,0x02,0x1A};
static const uint8_t hpkcs7_oid_sha224[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x04};
static const uint8_t hpkcs7_oid_sha256[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x01};
static const uint8_t hpkcs7_oid_sha384[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x02};
static const uint8_t hpkcs7_oid_sha512[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x03};
static const uint8_t hpkcs7_oid_sha512_224[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x05};
static const uint8_t hpkcs7_oid_sha512_256[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x06};
static const uint8_t hpkcs7_oid_sha3_224[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x07};
static const uint8_t hpkcs7_oid_sha3_256[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x08};
static const uint8_t hpkcs7_oid_sha3_384[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x09};
static const uint8_t hpkcs7_oid_sha3_512[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x0A};
static const uint8_t hpkcs7_oid_sm3[] = {0x2A,0x81,0x1C,0xCF,0x55,0x01,0x83,0x11};
static const uint8_t hpkcs7_oid_streebog256[] = {0x2A,0x85,0x03,0x07,0x01,0x01,0x02,0x02};
static const uint8_t hpkcs7_oid_streebog512[] = {0x2A,0x85,0x03,0x07,0x01,0x01,0x02,0x03};

static const uint8_t hpkcs7_oid_attr_content_type[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x03};
static const uint8_t hpkcs7_oid_attr_message_digest[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x04};
static const uint8_t hpkcs7_oid_attr_signing_time[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x05};
static const uint8_t hpkcs7_oid_attr_subject_key_identifier[] = {0x55,0x1D,0x0E};
static const uint8_t hpkcs7_der_null[] = {0x05,0x00};

/* 通用缓冲编码 */

static void hpkcs7_buffer_init(hpkcs7_buffer_t *buffer)
{
    if(buffer==NULL)
    {
        return;
    }
    memset(buffer,0,sizeof(*buffer));
}

static void hpkcs7_buffer_free(hpkcs7_buffer_t *buffer)
{
    if(buffer==NULL)
    {
        return;
    }
    if(buffer->data!=NULL)
    {
        if(buffer->capacity>0)
        {
            hsecure_zero(buffer->data,buffer->capacity);
        }
        hfree(buffer->data);
    }
    memset(buffer,0,sizeof(*buffer));
}

static hpkcs7_status_t hpkcs7_buffer_reserve(hpkcs7_buffer_t *buffer,size_t additional)
{
    if(buffer==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    size_t required=0;
    if(!hpkcs7_size_add(buffer->length,additional,&required))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    if(required<=buffer->capacity)
    {
        return HPKCS7_OK;
    }
    size_t capacity=buffer->capacity;
    if(capacity<64)
    {
        capacity=64;
    }
    while(capacity<required)
    {
        size_t next=0;
        if(!hpkcs7_size_mul(capacity,2,&next))
        {
            capacity=required;
            break;
        }
        capacity=next;
    }
    uint8_t *data=(uint8_t *)hmalloc(capacity);
    if(data==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    if(buffer->length>0)
    {
        memcpy(data,buffer->data,buffer->length);
    }
    if(buffer->data!=NULL)
    {
        if(buffer->capacity>0)
        {
            hsecure_zero(buffer->data,buffer->capacity);
        }
        hfree(buffer->data);
    }
    buffer->data=data;
    buffer->capacity=capacity;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_buffer_append(hpkcs7_buffer_t *buffer,const uint8_t *data,size_t length)
{
    if(buffer==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((data==NULL) && (length!=0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_status_t status=hpkcs7_buffer_reserve(buffer,length);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(length>0)
    {
        memcpy(buffer->data+buffer->length,data,length);
        buffer->length+=length;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_buffer_append_tlv(hpkcs7_buffer_t *buffer,uint8_t tag,const uint8_t *content,size_t content_length)
{
    if(buffer==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((content==NULL) && (content_length!=0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    size_t header_length=hpkcs7_der_header_size(content_length);
    size_t total=0;
    if(!hpkcs7_size_add(header_length,content_length,&total))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_status_t status=hpkcs7_buffer_reserve(buffer,total);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    uint8_t *destination=buffer->data+buffer->length;
    size_t written=hpkcs7_der_write_header(tag,content_length,destination);
    if(written!=header_length)
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    if(content_length>0)
    {
        memcpy(destination+written,content,content_length);
    }
    buffer->length+=total;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_buffer_append_integer(hpkcs7_buffer_t *buffer,uint32_t value)
{
    if(buffer==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    uint8_t encoded[8];
    size_t encoded_length=0;
    hpkcs7_status_t status=hpkcs7_version_encode(value,encoded,sizeof(encoded),&encoded_length);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    return hpkcs7_buffer_append(buffer,encoded,encoded_length);
}

static hpkcs7_status_t hpkcs7_buffer_append_oid(hpkcs7_buffer_t *buffer,const uint8_t *oid,size_t oid_length)
{
    if(buffer==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    return hpkcs7_buffer_append_tlv(buffer,(uint8_t)(HASN1_BER_TYPE_CLASS_UNIVERSAL|HASN1_BER_TYPE_TAG_IDENTIFIER),oid,oid_length);
}

/* OID辅助 */

static const uint8_t *hpkcs7_internal_oid_content_type_attribute(size_t *length)
{
    if(length!=NULL)
    {
        *length=sizeof(hpkcs7_oid_attr_content_type);
    }
    return hpkcs7_oid_attr_content_type;
}

static const uint8_t *hpkcs7_internal_oid_message_digest_attribute(size_t *length)
{
    if(length!=NULL)
    {
        *length=sizeof(hpkcs7_oid_attr_message_digest);
    }
    return hpkcs7_oid_attr_message_digest;
}

static const uint8_t *hpkcs7_internal_oid_signing_time_attribute(size_t *length)
{
    if(length!=NULL)
    {
        *length=sizeof(hpkcs7_oid_attr_signing_time);
    }
    return hpkcs7_oid_attr_signing_time;
}

static const uint8_t *hpkcs7_internal_oid_signed_data(size_t *length)
{
    size_t oid_length=0;
    const uint8_t *oid=hpkcs7_content_type_oid(HPKCS7_CONTENT_TYPE_SIGNED_DATA,&oid_length);
    if(length!=NULL)
    {
        *length=oid_length;
    }
    return oid;
}

static bool hpkcs7_oid_equals(const uint8_t *value,size_t value_length,const uint8_t *oid,size_t oid_length)
{
    return (value!=NULL) && (oid!=NULL) && (value_length==oid_length)
           && (memcmp(value,oid,oid_length)==0);
}

/* 摘要算法 */

static const uint8_t *hpkcs7_internal_digest_oid(hx509_digest_algorithm_t digest,size_t *length)
{
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    switch(digest)
    {
    case HX509_DIGEST_ALGORITHM_MD5:
        oid=hpkcs7_oid_md5; oid_length=sizeof(hpkcs7_oid_md5); break;
    case HX509_DIGEST_ALGORITHM_SHA1:
        oid=hpkcs7_oid_sha1; oid_length=sizeof(hpkcs7_oid_sha1); break;
    case HX509_DIGEST_ALGORITHM_SHA224:
        oid=hpkcs7_oid_sha224; oid_length=sizeof(hpkcs7_oid_sha224); break;
    case HX509_DIGEST_ALGORITHM_SHA256:
        oid=hpkcs7_oid_sha256; oid_length=sizeof(hpkcs7_oid_sha256); break;
    case HX509_DIGEST_ALGORITHM_SHA384:
        oid=hpkcs7_oid_sha384; oid_length=sizeof(hpkcs7_oid_sha384); break;
    case HX509_DIGEST_ALGORITHM_SHA512:
        oid=hpkcs7_oid_sha512; oid_length=sizeof(hpkcs7_oid_sha512); break;
    case HX509_DIGEST_ALGORITHM_SHA512_224:
        oid=hpkcs7_oid_sha512_224; oid_length=sizeof(hpkcs7_oid_sha512_224); break;
    case HX509_DIGEST_ALGORITHM_SHA512_256:
        oid=hpkcs7_oid_sha512_256; oid_length=sizeof(hpkcs7_oid_sha512_256); break;
    case HX509_DIGEST_ALGORITHM_SHA3_224:
        oid=hpkcs7_oid_sha3_224; oid_length=sizeof(hpkcs7_oid_sha3_224); break;
    case HX509_DIGEST_ALGORITHM_SHA3_256:
        oid=hpkcs7_oid_sha3_256; oid_length=sizeof(hpkcs7_oid_sha3_256); break;
    case HX509_DIGEST_ALGORITHM_SHA3_384:
        oid=hpkcs7_oid_sha3_384; oid_length=sizeof(hpkcs7_oid_sha3_384); break;
    case HX509_DIGEST_ALGORITHM_SHA3_512:
        oid=hpkcs7_oid_sha3_512; oid_length=sizeof(hpkcs7_oid_sha3_512); break;
    case HX509_DIGEST_ALGORITHM_SM3:
        oid=hpkcs7_oid_sm3; oid_length=sizeof(hpkcs7_oid_sm3); break;
    case HX509_DIGEST_ALGORITHM_STREEBOG_256:
        oid=hpkcs7_oid_streebog256; oid_length=sizeof(hpkcs7_oid_streebog256); break;
    case HX509_DIGEST_ALGORITHM_STREEBOG_512:
        oid=hpkcs7_oid_streebog512; oid_length=sizeof(hpkcs7_oid_streebog512); break;
    default:
        break;
    }
    if(length!=NULL)
    {
        *length=oid_length;
    }
    return oid;
}

static bool hpkcs7_internal_digest_from_oid(const uint8_t *oid,size_t length,hx509_digest_algorithm_t *digest)
{
    if((oid==NULL) || (digest==NULL))
    {
        return false;
    }
    for(int current=HX509_DIGEST_ALGORITHM_MD5; current<=HX509_DIGEST_ALGORITHM_STREEBOG_512; current++)
    {
        size_t current_length=0;
        const uint8_t *current_oid=hpkcs7_internal_digest_oid((hx509_digest_algorithm_t)current,&current_length);
        if(hpkcs7_oid_equals(oid,length,current_oid,current_length))
        {
            *digest=(hx509_digest_algorithm_t)current;
            return true;
        }
    }
    return false;
}

static size_t hpkcs7_internal_digest_length(hx509_digest_algorithm_t digest)
{
    switch(digest)
    {
    case HX509_DIGEST_ALGORITHM_MD5:
        return 16;
    case HX509_DIGEST_ALGORITHM_SHA1:
        return 20;
    case HX509_DIGEST_ALGORITHM_SHA224:
    case HX509_DIGEST_ALGORITHM_SHA512_224:
    case HX509_DIGEST_ALGORITHM_SHA3_224:
        return 28;
    case HX509_DIGEST_ALGORITHM_SHA256:
    case HX509_DIGEST_ALGORITHM_SHA512_256:
    case HX509_DIGEST_ALGORITHM_SHA3_256:
    case HX509_DIGEST_ALGORITHM_SM3:
    case HX509_DIGEST_ALGORITHM_STREEBOG_256:
        return 32;
    case HX509_DIGEST_ALGORITHM_SHA384:
    case HX509_DIGEST_ALGORITHM_SHA3_384:
        return 48;
    case HX509_DIGEST_ALGORITHM_SHA512:
    case HX509_DIGEST_ALGORITHM_SHA3_512:
    case HX509_DIGEST_ALGORITHM_STREEBOG_512:
        return 64;
    default:
        return 0;
    }
}

static bool hpkcs7_internal_digest_is_weak(hx509_digest_algorithm_t digest)
{
    return (digest==HX509_DIGEST_ALGORITHM_MD5) || (digest==HX509_DIGEST_ALGORITHM_SHA1);
}

static hpkcs7_status_t hpkcs7_internal_digest_compute(hx509_digest_algorithm_t digest,const uint8_t *data,size_t length,uint8_t *output,size_t *output_length)
{
    if((output==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((data==NULL) && (length!=0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((data==NULL) && (length==0))
    {
        data=(const uint8_t *)"";
    }
    uint8_t buffer[64];
    memset(buffer,0,sizeof(buffer));
    size_t result_length=0;
    switch(digest)
    {
    case HX509_DIGEST_ALGORITHM_MD5:
    {
        hmd5_md5_t value;
        if(hmd5_md5(data,length,value)!=0) return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        memcpy(buffer,value,sizeof(value));
        result_length=sizeof(value);
    }
    break;
    case HX509_DIGEST_ALGORITHM_SHA1:
    {
        hsha1_sha_t value;
        if(hsha1_sha(data,length,value)!=0) return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        memcpy(buffer,value,sizeof(value));
        result_length=sizeof(value);
    }
    break;
    case HX509_DIGEST_ALGORITHM_SHA224:
    {
        hsha2_sha224_t value;
        if(hsha2_sha224(data,length,value)!=0) return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        memcpy(buffer,value,sizeof(value));
        result_length=sizeof(value);
    }
    break;
    case HX509_DIGEST_ALGORITHM_SHA256:
    {
        hsha2_sha256_t value;
        if(hsha2_sha256(data,length,value)!=0) return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        memcpy(buffer,value,sizeof(value));
        result_length=sizeof(value);
    }
    break;
    case HX509_DIGEST_ALGORITHM_SHA384:
    {
        hsha2_sha384_t value;
        if(hsha2_sha384(data,length,value)!=0) return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        memcpy(buffer,value,sizeof(value));
        result_length=sizeof(value);
    }
    break;
    case HX509_DIGEST_ALGORITHM_SHA512:
    {
        hsha2_sha512_t value;
        if(hsha2_sha512(data,length,value)!=0) return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        memcpy(buffer,value,sizeof(value));
        result_length=sizeof(value);
    }
    break;
    case HX509_DIGEST_ALGORITHM_SHA512_224:
    {
        hsha2_sha512_224_t value;
        if(hsha2_sha512_224(data,length,value)!=0) return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        memcpy(buffer,value,sizeof(value));
        result_length=sizeof(value);
    }
    break;
    case HX509_DIGEST_ALGORITHM_SHA512_256:
    {
        hsha2_sha512_256_t value;
        if(hsha2_sha512_256(data,length,value)!=0) return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        memcpy(buffer,value,sizeof(value));
        result_length=sizeof(value);
    }
    break;
    case HX509_DIGEST_ALGORITHM_SHA3_224:
    {
        hsha3_sha224_t value;
        if(hsha3_sha224(data,length,value)!=0) return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        memcpy(buffer,value,sizeof(value));
        result_length=sizeof(value);
    }
    break;
    case HX509_DIGEST_ALGORITHM_SHA3_256:
    {
        hsha3_sha256_t value;
        if(hsha3_sha256(data,length,value)!=0) return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        memcpy(buffer,value,sizeof(value));
        result_length=sizeof(value);
    }
    break;
    case HX509_DIGEST_ALGORITHM_SHA3_384:
    {
        hsha3_sha384_t value;
        if(hsha3_sha384(data,length,value)!=0) return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        memcpy(buffer,value,sizeof(value));
        result_length=sizeof(value);
    }
    break;
    case HX509_DIGEST_ALGORITHM_SHA3_512:
    {
        hsha3_sha512_t value;
        if(hsha3_sha512(data,length,value)!=0) return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        memcpy(buffer,value,sizeof(value));
        result_length=sizeof(value);
    }
    break;
    case HX509_DIGEST_ALGORITHM_SM3:
    {
        hsm3_sm3_t value;
        if(hsm3_sm3(data,length,value)!=0) return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        memcpy(buffer,value,sizeof(value));
        result_length=sizeof(value);
    }
    break;
    case HX509_DIGEST_ALGORITHM_STREEBOG_256:
    {
        hstreebog256_hash_t value;
        if(hstreebog256(data,length,value)!=0) return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        memcpy(buffer,value,sizeof(value));
        result_length=sizeof(value);
    }
    break;
    case HX509_DIGEST_ALGORITHM_STREEBOG_512:
    {
        hstreebog512_hash_t value;
        if(hstreebog512(data,length,value)!=0) return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        memcpy(buffer,value,sizeof(value));
        result_length=sizeof(value);
    }
    break;
    default:
        hsecure_zero(buffer,sizeof(buffer));
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    memcpy(output,buffer,result_length);
    *output_length=result_length;
    hsecure_zero(buffer,sizeof(buffer));
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_internal_validate_digest_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hx509_digest_algorithm_t *digest)
{
    if((algorithm==NULL) || (digest==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_status_t status=hpkcs7_oid_validate_content(algorithm->algorithm.data,algorithm->algorithm.length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hx509_digest_algorithm_t parsed=HX509_DIGEST_ALGORITHM_NONE;
    if(!hpkcs7_internal_digest_from_oid(algorithm->algorithm.data,algorithm->algorithm.length,&parsed))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(algorithm->has_parameters)
    {
        if((algorithm->parameters==NULL) || (algorithm->parameters_length==0))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        hpkcs7_limits_t effective;
        if(limits!=NULL)
        {
            effective=*limits;
        }
        else
        {
            hpkcs7_limits_init(&effective);
        }
        status=hpkcs7_validate_der_blob(algorithm->parameters,algorithm->parameters_length,&effective);
        if(status!=HPKCS7_OK)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if((algorithm->parameters_length!=sizeof(hpkcs7_der_null))
                || (memcmp(algorithm->parameters,hpkcs7_der_null,sizeof(hpkcs7_der_null))!=0))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    else if((algorithm->parameters!=NULL) || (algorithm->parameters_length!=0))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    *digest=parsed;
    return HPKCS7_OK;
}

/* 签名算法 */

static const uint8_t *hpkcs7_internal_signature_oid(hx509_signature_algorithm_t algorithm,size_t *length)
{
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    switch(algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_RSA_MD5:
        oid=hpkcs7_oid_rsa_md5; oid_length=sizeof(hpkcs7_oid_rsa_md5); break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA1:
        oid=hpkcs7_oid_rsa_sha1; oid_length=sizeof(hpkcs7_oid_rsa_sha1); break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA224:
        oid=hpkcs7_oid_rsa_sha224; oid_length=sizeof(hpkcs7_oid_rsa_sha224); break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA256:
        oid=hpkcs7_oid_rsa_sha256; oid_length=sizeof(hpkcs7_oid_rsa_sha256); break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA384:
        oid=hpkcs7_oid_rsa_sha384; oid_length=sizeof(hpkcs7_oid_rsa_sha384); break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512:
        oid=hpkcs7_oid_rsa_sha512; oid_length=sizeof(hpkcs7_oid_rsa_sha512); break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_224:
        oid=hpkcs7_oid_rsa_sha512_224; oid_length=sizeof(hpkcs7_oid_rsa_sha512_224); break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_256:
        oid=hpkcs7_oid_rsa_sha512_256; oid_length=sizeof(hpkcs7_oid_rsa_sha512_256); break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_224:
        oid=hpkcs7_oid_rsa_sha3_224; oid_length=sizeof(hpkcs7_oid_rsa_sha3_224); break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_256:
        oid=hpkcs7_oid_rsa_sha3_256; oid_length=sizeof(hpkcs7_oid_rsa_sha3_256); break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_384:
        oid=hpkcs7_oid_rsa_sha3_384; oid_length=sizeof(hpkcs7_oid_rsa_sha3_384); break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_512:
        oid=hpkcs7_oid_rsa_sha3_512; oid_length=sizeof(hpkcs7_oid_rsa_sha3_512); break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SM3:
        oid=hpkcs7_oid_rsa_sm3; oid_length=sizeof(hpkcs7_oid_rsa_sm3); break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1:
        oid=hpkcs7_oid_ecdsa_sha1; oid_length=sizeof(hpkcs7_oid_ecdsa_sha1); break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA224:
        oid=hpkcs7_oid_ecdsa_sha224; oid_length=sizeof(hpkcs7_oid_ecdsa_sha224); break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256:
        oid=hpkcs7_oid_ecdsa_sha256; oid_length=sizeof(hpkcs7_oid_ecdsa_sha256); break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384:
        oid=hpkcs7_oid_ecdsa_sha384; oid_length=sizeof(hpkcs7_oid_ecdsa_sha384); break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512:
        oid=hpkcs7_oid_ecdsa_sha512; oid_length=sizeof(hpkcs7_oid_ecdsa_sha512); break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_224:
        oid=hpkcs7_oid_ecdsa_sha3_224; oid_length=sizeof(hpkcs7_oid_ecdsa_sha3_224); break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_256:
        oid=hpkcs7_oid_ecdsa_sha3_256; oid_length=sizeof(hpkcs7_oid_ecdsa_sha3_256); break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_384:
        oid=hpkcs7_oid_ecdsa_sha3_384; oid_length=sizeof(hpkcs7_oid_ecdsa_sha3_384); break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_512:
        oid=hpkcs7_oid_ecdsa_sha3_512; oid_length=sizeof(hpkcs7_oid_ecdsa_sha3_512); break;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA1:
        oid=hpkcs7_oid_dsa_sha1; oid_length=sizeof(hpkcs7_oid_dsa_sha1); break;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA224:
        oid=hpkcs7_oid_dsa_sha224; oid_length=sizeof(hpkcs7_oid_dsa_sha224); break;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA256:
        oid=hpkcs7_oid_dsa_sha256; oid_length=sizeof(hpkcs7_oid_dsa_sha256); break;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA384:
        oid=hpkcs7_oid_dsa_sha384; oid_length=sizeof(hpkcs7_oid_dsa_sha384); break;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA512:
        oid=hpkcs7_oid_dsa_sha512; oid_length=sizeof(hpkcs7_oid_dsa_sha512); break;
    case HX509_SIGNATURE_ALGORITHM_RSA_PSS:
        oid=hpkcs7_oid_rsa_pss; oid_length=sizeof(hpkcs7_oid_rsa_pss); break;
    case HX509_SIGNATURE_ALGORITHM_ED25519:
        oid=hpkcs7_oid_ed25519; oid_length=sizeof(hpkcs7_oid_ed25519); break;
    case HX509_SIGNATURE_ALGORITHM_ED448:
        oid=hpkcs7_oid_ed448; oid_length=sizeof(hpkcs7_oid_ed448); break;
    case HX509_SIGNATURE_ALGORITHM_SM2_SM3:
        oid=hpkcs7_oid_sm2_sm3; oid_length=sizeof(hpkcs7_oid_sm2_sm3); break;
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_44:
        oid=hpkcs7_oid_ml_dsa_44; oid_length=sizeof(hpkcs7_oid_ml_dsa_44); break;
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_65:
        oid=hpkcs7_oid_ml_dsa_65; oid_length=sizeof(hpkcs7_oid_ml_dsa_65); break;
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_87:
        oid=hpkcs7_oid_ml_dsa_87; oid_length=sizeof(hpkcs7_oid_ml_dsa_87); break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S:
        oid=hpkcs7_oid_slh_dsa_sha2_128s; oid_length=sizeof(hpkcs7_oid_slh_dsa_sha2_128s); break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F:
        oid=hpkcs7_oid_slh_dsa_sha2_128f; oid_length=sizeof(hpkcs7_oid_slh_dsa_sha2_128f); break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S:
        oid=hpkcs7_oid_slh_dsa_sha2_192s; oid_length=sizeof(hpkcs7_oid_slh_dsa_sha2_192s); break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F:
        oid=hpkcs7_oid_slh_dsa_sha2_192f; oid_length=sizeof(hpkcs7_oid_slh_dsa_sha2_192f); break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S:
        oid=hpkcs7_oid_slh_dsa_sha2_256s; oid_length=sizeof(hpkcs7_oid_slh_dsa_sha2_256s); break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F:
        oid=hpkcs7_oid_slh_dsa_sha2_256f; oid_length=sizeof(hpkcs7_oid_slh_dsa_sha2_256f); break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S:
        oid=hpkcs7_oid_slh_dsa_shake_128s; oid_length=sizeof(hpkcs7_oid_slh_dsa_shake_128s); break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F:
        oid=hpkcs7_oid_slh_dsa_shake_128f; oid_length=sizeof(hpkcs7_oid_slh_dsa_shake_128f); break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S:
        oid=hpkcs7_oid_slh_dsa_shake_192s; oid_length=sizeof(hpkcs7_oid_slh_dsa_shake_192s); break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F:
        oid=hpkcs7_oid_slh_dsa_shake_192f; oid_length=sizeof(hpkcs7_oid_slh_dsa_shake_192f); break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S:
        oid=hpkcs7_oid_slh_dsa_shake_256s; oid_length=sizeof(hpkcs7_oid_slh_dsa_shake_256s); break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F:
        oid=hpkcs7_oid_slh_dsa_shake_256f; oid_length=sizeof(hpkcs7_oid_slh_dsa_shake_256f); break;
    case HX509_SIGNATURE_ALGORITHM_HSS_LMS:
        oid=hpkcs7_oid_hss_lms; oid_length=sizeof(hpkcs7_oid_hss_lms); break;
    case HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256:
        oid=hpkcs7_oid_gost2012_256; oid_length=sizeof(hpkcs7_oid_gost2012_256); break;
    case HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512:
        oid=hpkcs7_oid_gost2012_512; oid_length=sizeof(hpkcs7_oid_gost2012_512); break;
    default:
        break;
    }
    if(length!=NULL)
    {
        *length=oid_length;
    }
    return oid;
}

static bool hpkcs7_internal_signature_required_digest(hx509_signature_algorithm_t algorithm,hx509_digest_algorithm_t *digest)
{
    if(digest==NULL)
    {
        return false;
    }
    hx509_digest_algorithm_t result=HX509_DIGEST_ALGORITHM_NONE;
    switch(algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_RSA_MD5:
        result=HX509_DIGEST_ALGORITHM_MD5;
        break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA1:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA1:
        result=HX509_DIGEST_ALGORITHM_SHA1;
        break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA224:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA224:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA224:
        result=HX509_DIGEST_ALGORITHM_SHA224;
        break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA256:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA256:
        result=HX509_DIGEST_ALGORITHM_SHA256;
        break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA384:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA384:
        result=HX509_DIGEST_ALGORITHM_SHA384;
        break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA512:
        result=HX509_DIGEST_ALGORITHM_SHA512;
        break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_224:
        result=HX509_DIGEST_ALGORITHM_SHA512_224;
        break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_256:
        result=HX509_DIGEST_ALGORITHM_SHA512_256;
        break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_224:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_224:
        result=HX509_DIGEST_ALGORITHM_SHA3_224;
        break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_256:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_256:
        result=HX509_DIGEST_ALGORITHM_SHA3_256;
        break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_384:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_384:
        result=HX509_DIGEST_ALGORITHM_SHA3_384;
        break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_512:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_512:
        result=HX509_DIGEST_ALGORITHM_SHA3_512;
        break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SM3:
    case HX509_SIGNATURE_ALGORITHM_SM2_SM3:
        result=HX509_DIGEST_ALGORITHM_SM3;
        break;
    case HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256:
        result=HX509_DIGEST_ALGORITHM_STREEBOG_256;
        break;
    case HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512:
        result=HX509_DIGEST_ALGORITHM_STREEBOG_512;
        break;
    default:
        return false;
    }
    *digest=result;
    return true;
}

static bool hpkcs7_internal_rsa_combined_algorithm(hx509_digest_algorithm_t digest,hx509_signature_algorithm_t *algorithm)
{
    if(algorithm==NULL)
    {
        return false;
    }
    switch(digest)
    {
    case HX509_DIGEST_ALGORITHM_MD5:
        *algorithm=HX509_SIGNATURE_ALGORITHM_RSA_MD5; return true;
    case HX509_DIGEST_ALGORITHM_SHA1:
        *algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA1; return true;
    case HX509_DIGEST_ALGORITHM_SHA224:
        *algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA224; return true;
    case HX509_DIGEST_ALGORITHM_SHA256:
        *algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256; return true;
    case HX509_DIGEST_ALGORITHM_SHA384:
        *algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA384; return true;
    case HX509_DIGEST_ALGORITHM_SHA512:
        *algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA512; return true;
    case HX509_DIGEST_ALGORITHM_SHA512_224:
        *algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA512_224; return true;
    case HX509_DIGEST_ALGORITHM_SHA512_256:
        *algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA512_256; return true;
    case HX509_DIGEST_ALGORITHM_SHA3_224:
        *algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA3_224; return true;
    case HX509_DIGEST_ALGORITHM_SHA3_256:
        *algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA3_256; return true;
    case HX509_DIGEST_ALGORITHM_SHA3_384:
        *algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA3_384; return true;
    case HX509_DIGEST_ALGORITHM_SHA3_512:
        *algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA3_512; return true;
    case HX509_DIGEST_ALGORITHM_SM3:
        *algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SM3; return true;
    default:
        return false;
    }
}

static bool hpkcs7_signature_from_oid(const uint8_t *oid,size_t oid_length,hx509_signature_algorithm_t *algorithm)
{
    if((oid==NULL) || (algorithm==NULL))
    {
        return false;
    }
    for(int current=HX509_SIGNATURE_ALGORITHM_RSA_MD5; current<=HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512; current++)
    {
        if((hx509_signature_algorithm_t)current==HX509_SIGNATURE_ALGORITHM_UNKNOWN)
        {
            continue;
        }
        size_t current_length=0;
        const uint8_t *current_oid=hpkcs7_internal_signature_oid((hx509_signature_algorithm_t)current,&current_length);
        if(hpkcs7_oid_equals(oid,oid_length,current_oid,current_length))
        {
            *algorithm=(hx509_signature_algorithm_t)current;
            return true;
        }
    }
    return false;
}

static bool hpkcs7_parameters_absent_or_null(const hpkcs7_algorithm_identifier_t *algorithm)
{
    if(!algorithm->has_parameters)
    {
        return (algorithm->parameters==NULL) && (algorithm->parameters_length==0);
    }
    return (algorithm->parameters!=NULL) && (algorithm->parameters_length==sizeof(hpkcs7_der_null))
           && (memcmp(algorithm->parameters,hpkcs7_der_null,sizeof(hpkcs7_der_null))==0);
}

static bool hpkcs7_parameters_absent(const hpkcs7_algorithm_identifier_t *algorithm)
{
    return (!algorithm->has_parameters) && (algorithm->parameters==NULL) && (algorithm->parameters_length==0);
}

static hpkcs7_status_t hpkcs7_internal_validate_signature_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hx509_signature_algorithm_t *signature_algorithm,hx509_pss_parameters_t *pss,bool *is_pss,bool *is_generic_rsa)
{
    if((algorithm==NULL) || (signature_algorithm==NULL) || (pss==NULL) || (is_pss==NULL) || (is_generic_rsa==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *signature_algorithm=HX509_SIGNATURE_ALGORITHM_UNKNOWN;
    memset(pss,0,sizeof(*pss));
    *is_pss=false;
    *is_generic_rsa=false;
    hpkcs7_status_t status=hpkcs7_oid_validate_content(algorithm->algorithm.data,algorithm->algorithm.length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(algorithm->has_parameters)
    {
        if((algorithm->parameters==NULL) || (algorithm->parameters_length==0))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        hpkcs7_limits_t effective;
        if(limits!=NULL)
        {
            effective=*limits;
        }
        else
        {
            hpkcs7_limits_init(&effective);
        }
        status=hpkcs7_validate_der_blob(algorithm->parameters,algorithm->parameters_length,&effective);
        if(status!=HPKCS7_OK)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    else if((algorithm->parameters!=NULL) || (algorithm->parameters_length!=0))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(hpkcs7_oid_equals(algorithm->algorithm.data,algorithm->algorithm.length,hpkcs7_oid_rsa_encryption,sizeof(hpkcs7_oid_rsa_encryption)))
    {
        if(!hpkcs7_parameters_absent_or_null(algorithm))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        *is_generic_rsa=true;
        return HPKCS7_OK;
    }
    hx509_signature_algorithm_t parsed=HX509_SIGNATURE_ALGORITHM_UNKNOWN;
    if(!hpkcs7_signature_from_oid(algorithm->algorithm.data,algorithm->algorithm.length,&parsed))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(parsed==HX509_SIGNATURE_ALGORITHM_RSA_PSS)
    {
        if(!algorithm->has_parameters || (algorithm->parameters==NULL) || (algorithm->parameters_length==0))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        hpkcs7_limits_t effective;
        if(limits!=NULL)
        {
            effective=*limits;
        }
        else
        {
            hpkcs7_limits_init(&effective);
        }
        size_t encoded_length=0;
        uint8_t temporary[16];
        size_t required=0;
        status=hpkcs7_algorithm_identifier_encode(algorithm,NULL,0,&required,&effective);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        if(required<=sizeof(temporary))
        {
            status=hpkcs7_algorithm_identifier_encode(algorithm,temporary,sizeof(temporary),&encoded_length,&effective);
            if(status!=HPKCS7_OK)
            {
                return status;
            }
            if(!hx509_pss_parameters_parse(temporary,encoded_length,pss))
            {
                return HPKCS7_ERROR_INVALID_PARAMETERS;
            }
        }
        else
        {
            uint8_t *encoded=(uint8_t *)hmalloc(required);
            if(encoded==NULL)
            {
                return HPKCS7_ERROR_ALLOCATION;
            }
            status=hpkcs7_algorithm_identifier_encode(algorithm,encoded,required,&encoded_length,&effective);
            if(status==HPKCS7_OK)
            {
                if(!hx509_pss_parameters_parse(encoded,encoded_length,pss))
                {
                    status=HPKCS7_ERROR_INVALID_PARAMETERS;
                }
            }
            hsecure_zero(encoded,required);
            hfree(encoded);
            if(status!=HPKCS7_OK)
            {
                return status;
            }
        }
        if((pss->hash==HX509_DIGEST_ALGORITHM_NONE) || (hpkcs7_internal_digest_length(pss->hash)==0)
                || (pss->mgf_hash==HX509_DIGEST_ALGORITHM_NONE) || (hpkcs7_internal_digest_length(pss->mgf_hash)==0))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        *is_pss=true;
        *signature_algorithm=parsed;
        return HPKCS7_OK;
    }
    switch(parsed)
    {
    case HX509_SIGNATURE_ALGORITHM_RSA_MD5:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA1:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA224:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA256:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA384:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_224:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_256:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_224:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_256:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_384:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_512:
    case HX509_SIGNATURE_ALGORITHM_RSA_SM3:
        if(!hpkcs7_parameters_absent_or_null(algorithm))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        break;
    default:
        if(!hpkcs7_parameters_absent(algorithm))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        break;
    }
    *signature_algorithm=parsed;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_internal_build_signature_algorithm(hx509_signature_algorithm_t algorithm,const hx509_pss_parameters_t *pss,hpkcs7_algorithm_identifier_t *algorithm_identifier,const hpkcs7_limits_t *limits)
{
    if((algorithm_identifier==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=*limits;
    size_t oid_length=0;
    const uint8_t *oid=hpkcs7_internal_signature_oid(algorithm,&oid_length);
    if((oid==NULL) || (oid_length==0))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(algorithm==HX509_SIGNATURE_ALGORITHM_RSA_PSS)
    {
        if(pss==NULL)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        size_t hash_oid_length=0;
        const uint8_t *hash_oid=hpkcs7_internal_digest_oid(pss->hash,&hash_oid_length);
        size_t mgf_oid_length=0;
        const uint8_t *mgf_oid=hpkcs7_internal_digest_oid(pss->mgf_hash,&mgf_oid_length);
        if((hash_oid==NULL) || (mgf_oid==NULL))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        hpkcs7_buffer_t parameters;
        hpkcs7_buffer_init(&parameters);
        hpkcs7_status_t status=HPKCS7_OK;
        if(pss->hash!=HX509_DIGEST_ALGORITHM_SHA1)
        {
            hpkcs7_buffer_t hash_algorithm_content;
            hpkcs7_buffer_init(&hash_algorithm_content);
            status=hpkcs7_buffer_append_oid(&hash_algorithm_content,hash_oid,hash_oid_length);
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append(&hash_algorithm_content,hpkcs7_der_null,sizeof(hpkcs7_der_null));
            }
            hpkcs7_buffer_t hash_algorithm;
            hpkcs7_buffer_init(&hash_algorithm);
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append_tlv(&hash_algorithm,0x30,hash_algorithm_content.data,hash_algorithm_content.length);
            }
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append_tlv(&parameters,0xA0,hash_algorithm.data,hash_algorithm.length);
            }
            hpkcs7_buffer_free(&hash_algorithm);
            hpkcs7_buffer_free(&hash_algorithm_content);
        }
        if((status==HPKCS7_OK) && (pss->mgf_hash!=HX509_DIGEST_ALGORITHM_SHA1))
        {
            hpkcs7_buffer_t mgf_hash_content;
            hpkcs7_buffer_init(&mgf_hash_content);
            status=hpkcs7_buffer_append_oid(&mgf_hash_content,mgf_oid,mgf_oid_length);
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append(&mgf_hash_content,hpkcs7_der_null,sizeof(hpkcs7_der_null));
            }
            hpkcs7_buffer_t mgf_hash_algorithm;
            hpkcs7_buffer_init(&mgf_hash_algorithm);
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append_tlv(&mgf_hash_algorithm,0x30,mgf_hash_content.data,mgf_hash_content.length);
            }
            hpkcs7_buffer_free(&mgf_hash_content);
            hpkcs7_buffer_t mgf_algorithm;
            hpkcs7_buffer_init(&mgf_algorithm);
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append_oid(&mgf_algorithm,hpkcs7_oid_mgf1,sizeof(hpkcs7_oid_mgf1));
            }
            if((status==HPKCS7_OK) && (mgf_hash_algorithm.length>0))
            {
                status=hpkcs7_buffer_append(&mgf_algorithm,mgf_hash_algorithm.data,mgf_hash_algorithm.length);
            }
            hpkcs7_buffer_t mgf_sequence;
            hpkcs7_buffer_init(&mgf_sequence);
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append_tlv(&mgf_sequence,0x30,mgf_algorithm.data,mgf_algorithm.length);
            }
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append_tlv(&parameters,0xA1,mgf_sequence.data,mgf_sequence.length);
            }
            hpkcs7_buffer_free(&mgf_sequence);
            hpkcs7_buffer_free(&mgf_hash_algorithm);
            hpkcs7_buffer_free(&mgf_algorithm);
        }
        if((status==HPKCS7_OK) && (pss->salt_length!=20))
        {
            if(pss->salt_length>UINT32_MAX)
            {
                status=HPKCS7_ERROR_TOO_LARGE;
            }
            hpkcs7_buffer_t salt;
            hpkcs7_buffer_init(&salt);
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append_integer(&salt,(uint32_t)pss->salt_length);
            }
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append_tlv(&parameters,0xA2,salt.data,salt.length);
            }
            hpkcs7_buffer_free(&salt);
        }
        if(status==HPKCS7_OK)
        {
            hpkcs7_buffer_t sequence;
            hpkcs7_buffer_init(&sequence);
            status=hpkcs7_buffer_append_tlv(&sequence,0x30,parameters.data,parameters.length);
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_algorithm_identifier_set(algorithm_identifier,oid,oid_length,sequence.data,sequence.length,&effective);
            }
            hpkcs7_buffer_free(&sequence);
        }
        hpkcs7_buffer_free(&parameters);
        return status;
    }
    const uint8_t *parameters=NULL;
    size_t parameters_length=0;
    switch(algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_RSA_MD5:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA1:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA224:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA256:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA384:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_224:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_256:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_224:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_256:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_384:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_512:
    case HX509_SIGNATURE_ALGORITHM_RSA_SM3:
        parameters=hpkcs7_der_null;
        parameters_length=sizeof(hpkcs7_der_null);
        break;
    default:
        break;
    }
    return hpkcs7_algorithm_identifier_set(algorithm_identifier,oid,oid_length,parameters,parameters_length,&effective);
}

/* 时间编码与校验 */

static bool hpkcs7_is_leap_year(int64_t year)
{
    return ((year%4)==0) && (((year%100)!=0) || ((year%400)==0));
}

static void hpkcs7_civil_from_days(int64_t days,int *year,unsigned int *month,unsigned int *day)
{
    int64_t z=days+719468;
    int64_t era=(z>=0)?(z/146097):((z-146096)/146097);
    unsigned int doe=(unsigned int)(z-(era*146097));
    unsigned int yoe=(doe-doe/1460+doe/36524-doe/146096)/365;
    int64_t y=(int64_t)yoe+era*400;
    unsigned int doy=doe-(365*yoe+yoe/4-yoe/100);
    unsigned int mp=(5*doy+2)/153;
    unsigned int d=doy-(153*mp+2)/5+1;
    unsigned int m=(mp<10)?(mp+3):(mp-9);
    y+=(m<=2)?1:0;
    *year=(int)y;
    *month=m;
    *day=d;
}

static bool hpkcs7_time_from_unix(int64_t unix_time,int *year,unsigned int *month,unsigned int *day,unsigned int *hour,unsigned int *minute,unsigned int *second)
{
    if((unix_time<0) || (unix_time>(int64_t)253402300799LL))
    {
        return false;
    }
    int64_t days=unix_time/86400;
    int64_t remainder=unix_time%86400;
    hpkcs7_civil_from_days(days,year,month,day);
    *hour=(unsigned int)(remainder/3600);
    remainder%=3600;
    *minute=(unsigned int)(remainder/60);
    *second=(unsigned int)(remainder%60);
    return true;
}

static hpkcs7_status_t hpkcs7_internal_encode_time(int64_t unix_time,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    int year=0;
    unsigned int month=0,day=0,hour=0,minute=0,second=0;
    if(!hpkcs7_time_from_unix(unix_time,&year,&month,&day,&hour,&minute,&second))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    uint8_t content[16];
    size_t content_length=0;
    uint8_t tag=0x17;
    if((year>=1950) && (year<2050))
    {
        int yy=year%100;
        content[0]=(uint8_t)('0'+yy/10);
        content[1]=(uint8_t)('0'+yy%10);
        content_length=2;
    }
    else if((year>=0) && (year<=9999))
    {
        tag=0x18;
        content[0]=(uint8_t)('0'+(year/1000)%10);
        content[1]=(uint8_t)('0'+(year/100)%10);
        content[2]=(uint8_t)('0'+(year/10)%10);
        content[3]=(uint8_t)('0'+year%10);
        content_length=4;
    }
    else
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    unsigned int fields[5]={month,day,hour,minute,second};
    for(size_t i=0; i<5; i++)
    {
        content[content_length++]=(uint8_t)('0'+(fields[i]/10)%10);
        content[content_length++]=(uint8_t)('0'+fields[i]%10);
    }
    content[content_length++]=(uint8_t)'Z';
    return hpkcs7_der_encode_wrap(tag,content,content_length,output,output_capacity,output_length);
}

static bool hpkcs7_internal_time_tlv_valid(const hpkcs7_tlv_t *tlv)
{
    if((tlv==NULL) || tlv->constructed)
    {
        return false;
    }
    bool utc=hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_UTC,false);
    bool generalized=hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_GENERALIZEDTIME,false);
    if(!utc && !generalized)
    {
        return false;
    }
    size_t expected=utc?13:15;
    if(tlv->value_length!=expected)
    {
        return false;
    }
    for(size_t i=0; i<expected-1; i++)
    {
        if((tlv->value[i]<'0') || (tlv->value[i]>'9'))
        {
            return false;
        }
    }
    if(tlv->value[expected-1]!='Z')
    {
        return false;
    }
    size_t offset=utc?2:4;
    unsigned int month=(unsigned int)((tlv->value[offset]-'0')*10+(tlv->value[offset+1]-'0'));
    unsigned int day=(unsigned int)((tlv->value[offset+2]-'0')*10+(tlv->value[offset+3]-'0'));
    unsigned int hour=(unsigned int)((tlv->value[offset+4]-'0')*10+(tlv->value[offset+5]-'0'));
    unsigned int minute=(unsigned int)((tlv->value[offset+6]-'0')*10+(tlv->value[offset+7]-'0'));
    unsigned int second=(unsigned int)((tlv->value[offset+8]-'0')*10+(tlv->value[offset+9]-'0'));
    if((month<1) || (month>12) || (day<1) || (day>31) || (hour>23) || (minute>59) || (second>60))
    {
        return false;
    }
    static const unsigned int days_in_month[]={31,29,31,30,31,30,31,31,30,31,30,31};
    unsigned int max_day=days_in_month[month-1];
    if((month==2) && utc)
    {
        int yy=(tlv->value[0]-'0')*10+(tlv->value[1]-'0');
        int year=(yy<50)?(2000+yy):(1900+yy);
        if(!hpkcs7_is_leap_year(year))
        {
            max_day=28;
        }
    }
    else if((month==2) && generalized)
    {
        int year=(tlv->value[0]-'0')*1000+(tlv->value[1]-'0')*100+(tlv->value[2]-'0')*10+(tlv->value[3]-'0');
        if(!hpkcs7_is_leap_year(year))
        {
            max_day=28;
        }
    }
    return day<=max_day;
}

static bool hpkcs7_time_tlv_valid(const hpkcs7_tlv_t *tlv)
{
    return hpkcs7_internal_time_tlv_valid(tlv);
}

/* 属性校验与编码 */

static hpkcs7_status_t hpkcs7_validate_attribute_shape(const hpkcs7_attribute_t *attribute,const hpkcs7_limits_t *limits)
{
    if((attribute==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_status_t status=hpkcs7_oid_validate_content(attribute->type.data,attribute->type.length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if((attribute->value_count==0) || (attribute->values==NULL) || (attribute->value_lengths==NULL))
    {
        return HPKCS7_ERROR_INVALID_ATTRIBUTE;
    }
    if(attribute->value_count>limits->max_attribute_values)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    for(size_t i=0; i<attribute->value_count; i++)
    {
        if((attribute->values[i]==NULL) || (attribute->value_lengths[i]==0))
        {
            return HPKCS7_ERROR_INVALID_ATTRIBUTE;
        }
        if(attribute->value_lengths[i]>limits->max_content_length)
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        status=hpkcs7_validate_der_blob(attribute->values[i],attribute->value_lengths[i],limits);
        if(status!=HPKCS7_OK)
        {
            return HPKCS7_ERROR_INVALID_ATTRIBUTE;
        }
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,limits);
    if(hpkcs7_oid_equals(attribute->type.data,attribute->type.length,hpkcs7_oid_attr_content_type,sizeof(hpkcs7_oid_attr_content_type)))
    {
        if(attribute->value_count!=1)
        {
            return HPKCS7_ERROR_INVALID_ATTRIBUTE;
        }
        hpkcs7_tlv_t value;
        size_t consumed=0;
        status=hpkcs7_read_der_shallow(&state,attribute->values[0],attribute->value_lengths[0],0,&value,&consumed);
        if((status!=HPKCS7_OK) || (consumed!=attribute->value_lengths[0])
                || !hpkcs7_tlv_is_universal(&value,HASN1_BER_TYPE_TAG_IDENTIFIER,false))
        {
            return HPKCS7_ERROR_INVALID_ATTRIBUTE;
        }
        status=hpkcs7_oid_validate_content(value.value,value.value_length,limits);
        if(status!=HPKCS7_OK)
        {
            return HPKCS7_ERROR_INVALID_ATTRIBUTE;
        }
    }
    else if(hpkcs7_oid_equals(attribute->type.data,attribute->type.length,hpkcs7_oid_attr_message_digest,sizeof(hpkcs7_oid_attr_message_digest)))
    {
        if(attribute->value_count!=1)
        {
            return HPKCS7_ERROR_INVALID_ATTRIBUTE;
        }
        hpkcs7_tlv_t value;
        size_t consumed=0;
        status=hpkcs7_read_der_shallow(&state,attribute->values[0],attribute->value_lengths[0],0,&value,&consumed);
        if((status!=HPKCS7_OK) || (consumed!=attribute->value_lengths[0])
                || !hpkcs7_tlv_is_universal(&value,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
        {
            return HPKCS7_ERROR_INVALID_ATTRIBUTE;
        }
    }
    else if(hpkcs7_oid_equals(attribute->type.data,attribute->type.length,hpkcs7_oid_attr_signing_time,sizeof(hpkcs7_oid_attr_signing_time)))
    {
        if(attribute->value_count!=1)
        {
            return HPKCS7_ERROR_INVALID_ATTRIBUTE;
        }
        hpkcs7_tlv_t value;
        size_t consumed=0;
        status=hpkcs7_read_der_shallow(&state,attribute->values[0],attribute->value_lengths[0],0,&value,&consumed);
        if((status!=HPKCS7_OK) || (consumed!=attribute->value_lengths[0]) || !hpkcs7_time_tlv_valid(&value))
        {
            return HPKCS7_ERROR_INVALID_ATTRIBUTE;
        }
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_internal_validate_signed_attributes(const hpkcs7_attributes_t *attributes,const hpkcs7_oid_t *content_type,hx509_digest_algorithm_t digest,const hpkcs7_limits_t *limits)
{
    if((attributes==NULL) || (content_type==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(attributes->count==0)
    {
        return HPKCS7_ERROR_INVALID_ATTRIBUTE;
    }
    if(attributes->count>limits->max_attributes)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    if((attributes->items==NULL) || (attributes->items[0].type.data==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    bool has_content_type=false;
    bool has_message_digest=false;
    size_t digest_length=hpkcs7_internal_digest_length(digest);
    if(digest_length==0)
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    for(size_t i=0; i<attributes->count; i++)
    {
        const hpkcs7_attribute_t *attribute=&attributes->items[i];
        hpkcs7_status_t status=hpkcs7_validate_attribute_shape(attribute,limits);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        for(size_t j=0; j<i; j++)
        {
            if(hpkcs7_oid_equals(attributes->items[j].type.data,attributes->items[j].type.length,attribute->type.data,attribute->type.length))
            {
                return HPKCS7_ERROR_DUPLICATE;
            }
        }
        if(hpkcs7_oid_equals(attribute->type.data,attribute->type.length,hpkcs7_oid_attr_content_type,sizeof(hpkcs7_oid_attr_content_type)))
        {
            has_content_type=true;
            hpkcs7_parse_state_t state;
            hpkcs7_state_init(&state,limits);
            hpkcs7_tlv_t value;
            size_t consumed=0;
            hpkcs7_status_t status_value=hpkcs7_read_der_shallow(&state,attribute->values[0],attribute->value_lengths[0],0,&value,&consumed);
            if((status_value!=HPKCS7_OK) || (consumed!=attribute->value_lengths[0])
                    || !hpkcs7_tlv_is_universal(&value,HASN1_BER_TYPE_TAG_IDENTIFIER,false)
                    || !hpkcs7_oid_equals(value.value,value.value_length,content_type->data,content_type->length))
            {
                return HPKCS7_ERROR_INVALID_ATTRIBUTE;
            }
        }
        else if(hpkcs7_oid_equals(attribute->type.data,attribute->type.length,hpkcs7_oid_attr_message_digest,sizeof(hpkcs7_oid_attr_message_digest)))
        {
            has_message_digest=true;
            hpkcs7_parse_state_t state;
            hpkcs7_state_init(&state,limits);
            hpkcs7_tlv_t value;
            size_t consumed=0;
            hpkcs7_status_t status_value=hpkcs7_read_der_shallow(&state,attribute->values[0],attribute->value_lengths[0],0,&value,&consumed);
            if((status_value!=HPKCS7_OK) || (consumed!=attribute->value_lengths[0])
                    || !hpkcs7_tlv_is_universal(&value,HASN1_BER_TYPE_TAG_OCTETSTRING,false)
                    || (value.value_length!=digest_length))
            {
                return HPKCS7_ERROR_INVALID_ATTRIBUTE;
            }
        }
    }
    if(!has_content_type || !has_message_digest)
    {
        return HPKCS7_ERROR_MISSING;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_internal_validate_unsigned_attributes(const hpkcs7_attributes_t *attributes,const hpkcs7_limits_t *limits)
{
    if((attributes==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(attributes->count>limits->max_attributes)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    if((attributes->count>0) && (attributes->items==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    for(size_t i=0; i<attributes->count; i++)
    {
        hpkcs7_status_t status=hpkcs7_validate_attribute_shape(&attributes->items[i],limits);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        for(size_t j=0; j<i; j++)
        {
            if(hpkcs7_oid_equals(attributes->items[j].type.data,attributes->items[j].type.length,attributes->items[i].type.data,attributes->items[i].type.length))
            {
                return HPKCS7_ERROR_DUPLICATE;
            }
        }
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_internal_encode_attributes_der(const hpkcs7_attributes_t *attributes,uint8_t tag,hpkcs7_buffer_t *output,const hpkcs7_limits_t *limits)
{
    if((attributes==NULL) || (output==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((tag!=0xA0) && (tag!=0xA1) && (tag!=0xA2))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    size_t encoded_length=0;
    hpkcs7_status_t status=hpkcs7_attributes_encode(attributes,NULL,0,&encoded_length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hpkcs7_limits_t effective;
    if(limits!=NULL)
    {
        effective=*limits;
    }
    else
    {
        hpkcs7_limits_init(&effective);
    }
    if((encoded_length<2) || (encoded_length>effective.max_content_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *encoded=(uint8_t *)hmalloc(encoded_length);
    if(encoded==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    status=hpkcs7_attributes_encode(attributes,encoded,encoded_length,&encoded_length,limits);
    if(status==HPKCS7_OK)
    {
        if(encoded[0]!=0x31)
        {
            status=HPKCS7_ERROR_MALFORMED;
        }
        else
        {
            encoded[0]=tag;
            status=hpkcs7_buffer_append(output,encoded,encoded_length);
        }
    }
    hsecure_zero(encoded,encoded_length);
    hfree(encoded);
    return status;
}

/* 证书信息提取 */

static bool hpkcs7_certificate_ski_from_extensions(const uint8_t *extensions,size_t extensions_length,const hpkcs7_limits_t *limits,const uint8_t **ski,size_t *ski_length,bool *found)
{
    if((ski==NULL) || (ski_length==NULL) || (found==NULL))
    {
        return false;
    }
    *ski=NULL;
    *ski_length=0;
    *found=false;
    if((extensions==NULL) || (extensions_length==0))
    {
        return true;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,limits);
    hpkcs7_tlv_t wrapper;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_read_der_shallow(&state,extensions,extensions_length,0,&wrapper,&consumed);
    if((status!=HPKCS7_OK) || (consumed!=extensions_length) || !hpkcs7_tlv_is_context(&wrapper,3,true))
    {
        return false;
    }
    hpkcs7_cursor_t wrapper_cursor;
    hpkcs7_cursor_init(&wrapper_cursor,&state,wrapper.value,wrapper.value_length,1);
    hpkcs7_tlv_t sequence;
    status=hpkcs7_cursor_next(&wrapper_cursor,&sequence);
    if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&sequence,HASN1_BER_TYPE_TAG_SEQUENCE,true) || hpkcs7_cursor_has_more(&wrapper_cursor))
    {
        return false;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,sequence.value,sequence.value_length,2);
    while(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t extension;
        status=hpkcs7_cursor_next(&cursor,&extension);
        if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&extension,HASN1_BER_TYPE_TAG_SEQUENCE,true))
        {
            return false;
        }
        hpkcs7_cursor_t extension_cursor;
        hpkcs7_cursor_init(&extension_cursor,&state,extension.value,extension.value_length,3);
        hpkcs7_tlv_t oid_tlv;
        status=hpkcs7_read_oid(&extension_cursor,&state,&oid_tlv);
        if(status!=HPKCS7_OK)
        {
            return false;
        }
        if(!hpkcs7_cursor_has_more(&extension_cursor))
        {
            return false;
        }
        hpkcs7_tlv_t field_tlv;
        status=hpkcs7_cursor_next(&extension_cursor,&field_tlv);
        if(status!=HPKCS7_OK)
        {
            return false;
        }
        if(hpkcs7_tlv_is_universal(&field_tlv,HASN1_BER_TYPE_TAG_BOOLEAN,false))
        {
            if((field_tlv.value_length!=1) || (field_tlv.value[0]!=0xFF))
            {
                return false;
            }
            if(!hpkcs7_cursor_has_more(&extension_cursor))
            {
                return false;
            }
            status=hpkcs7_cursor_next(&extension_cursor,&field_tlv);
            if(status!=HPKCS7_OK)
            {
                return false;
            }
        }
        if(!hpkcs7_tlv_is_universal(&field_tlv,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
        {
            return false;
        }
        if(hpkcs7_cursor_has_more(&extension_cursor))
        {
            return false;
        }
        if(hpkcs7_oid_equals(oid_tlv.value,oid_tlv.value_length,hpkcs7_oid_attr_subject_key_identifier,sizeof(hpkcs7_oid_attr_subject_key_identifier)))
        {
            if(*found)
            {
                return false;
            }
            const uint8_t *identifier=NULL;
            size_t identifier_length=0;
            if(!hasn1_x509_subject_key_identifier_parse(field_tlv.value,field_tlv.value_length,&identifier,&identifier_length)
                    || (identifier==NULL) || (identifier_length==0)
                    || (identifier_length>limits->max_content_length))
            {
                return false;
            }
            *ski=identifier;
            *ski_length=identifier_length;
            *found=true;
        }
    }
    return true;
}

static hpkcs7_status_t hpkcs7_internal_parse_certificate(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_certificate_info_t *info)
{
    if((der==NULL) || (der_length==0) || (info==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(info,0,sizeof(*info));
    hpkcs7_limits_t effective;
    if(limits!=NULL)
    {
        effective=*limits;
    }
    else
    {
        hpkcs7_limits_init(&effective);
    }
    if(der_length>effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_status_t status=hpkcs7_der_validate(der,der_length,&effective);
    if(status!=HPKCS7_OK)
    {
        return HPKCS7_ERROR_INVALID_CERTIFICATE;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(der,der_length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return HPKCS7_ERROR_INVALID_CERTIFICATE;
    }
    const hasn1_file_pem_slice_t *issuer=&object.data.certificate.issuer;
    const hasn1_file_pem_slice_t *serial=&object.data.certificate.serial_number;
    const hasn1_file_pem_slice_t *spki=&object.data.certificate.subject_public_key_info;
    if((issuer->data==NULL) || (issuer->length==0) || (serial->data==NULL) || (serial->length==0)
            || (spki->data==NULL) || (spki->length==0))
    {
        return HPKCS7_ERROR_INVALID_CERTIFICATE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t issuer_tlv;
    size_t consumed=0;
    status=hpkcs7_read_der_shallow(&state,issuer->data,issuer->length,0,&issuer_tlv,&consumed);
    if((status!=HPKCS7_OK) || (consumed!=issuer->length) || !hpkcs7_tlv_is_universal(&issuer_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_INVALID_CERTIFICATE;
    }
    hpkcs7_tlv_t serial_tlv;
    status=hpkcs7_read_der_shallow(&state,serial->data,serial->length,0,&serial_tlv,&consumed);
    if((status!=HPKCS7_OK) || (consumed!=serial->length) || !hpkcs7_tlv_is_universal(&serial_tlv,HASN1_BER_TYPE_TAG_INTEGER,false)
            || (serial_tlv.value_length==0) || ((serial_tlv.value[0]&0x80u)!=0))
    {
        return HPKCS7_ERROR_INVALID_CERTIFICATE;
    }
    hpkcs7_tlv_t spki_tlv;
    status=hpkcs7_read_der_shallow(&state,spki->data,spki->length,0,&spki_tlv,&consumed);
    if((status!=HPKCS7_OK) || (consumed!=spki->length) || !hpkcs7_tlv_is_universal(&spki_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_INVALID_CERTIFICATE;
    }
    const uint8_t *ski=NULL;
    size_t ski_length=0;
    bool has_ski=false;
    if(!hpkcs7_certificate_ski_from_extensions(object.data.certificate.extensions.data,object.data.certificate.extensions.length,&effective,&ski,&ski_length,&has_ski))
    {
        return HPKCS7_ERROR_INVALID_CERTIFICATE;
    }
    info->issuer=issuer->data;
    info->issuer_length=issuer->length;
    info->serial_number=serial->data;
    info->serial_number_length=serial->length;
    info->subject_public_key_info=spki->data;
    info->subject_public_key_info_length=spki->length;
    info->subject_key_identifier=ski;
    info->subject_key_identifier_length=ski_length;
    info->has_subject_key_identifier=has_ski;
    return HPKCS7_OK;
}

/* 初始化与释放 */

void hpkcs7_signer_identifier_init(hpkcs7_signer_identifier_t *identifier)
{
    if(identifier==NULL)
    {
        return;
    }
    memset(identifier,0,sizeof(*identifier));
}

void hpkcs7_signer_identifier_free(hpkcs7_signer_identifier_t *identifier)
{
    if(identifier==NULL)
    {
        return;
    }
    hpkcs7_free_buffer(&identifier->issuer,&identifier->issuer_length);
    hpkcs7_free_buffer(&identifier->serial_number,&identifier->serial_number_length);
    hpkcs7_free_buffer(&identifier->subject_key_identifier,&identifier->subject_key_identifier_length);
    memset(identifier,0,sizeof(*identifier));
}

void hpkcs7_algorithm_identifier_set_init(hpkcs7_algorithm_identifier_set_t *set)
{
    if(set==NULL)
    {
        return;
    }
    memset(set,0,sizeof(*set));
}

void hpkcs7_algorithm_identifier_set_free(hpkcs7_algorithm_identifier_set_t *set)
{
    if(set==NULL)
    {
        return;
    }
    if(set->items!=NULL)
    {
        for(size_t i=0; i<set->count; i++)
        {
            hpkcs7_algorithm_identifier_free(&set->items[i]);
        }
        hfree(set->items);
    }
    memset(set,0,sizeof(*set));
}

void hpkcs7_encapsulated_content_info_init(hpkcs7_encapsulated_content_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    memset(info,0,sizeof(*info));
}

void hpkcs7_encapsulated_content_info_free(hpkcs7_encapsulated_content_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    hpkcs7_oid_free(&info->content_type);
    hpkcs7_free_buffer(&info->content,&info->content_length);
    memset(info,0,sizeof(*info));
}

void hpkcs7_signer_info_init(hpkcs7_signer_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    memset(info,0,sizeof(*info));
}

void hpkcs7_signer_info_free(hpkcs7_signer_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    hpkcs7_signer_identifier_free(&info->sid);
    hpkcs7_algorithm_identifier_free(&info->digest_algorithm);
    hpkcs7_attributes_free(&info->signed_attributes);
    hpkcs7_algorithm_identifier_free(&info->signature_algorithm);
    hpkcs7_free_buffer(&info->signature,&info->signature_length);
    hpkcs7_attributes_free(&info->unsigned_attributes);
    memset(info,0,sizeof(*info));
}

void hpkcs7_signed_data_init(hpkcs7_signed_data_t *signed_data)
{
    if(signed_data==NULL)
    {
        return;
    }
    memset(signed_data,0,sizeof(*signed_data));
}

void hpkcs7_signed_data_free(hpkcs7_signed_data_t *signed_data)
{
    if(signed_data==NULL)
    {
        return;
    }
    hpkcs7_algorithm_identifier_set_free(&signed_data->digest_algorithms);
    hpkcs7_encapsulated_content_info_free(&signed_data->encapsulated_content_info);
    hpkcs7_certificate_set_free(&signed_data->certificates);
    hpkcs7_revocation_set_free(&signed_data->crls);
    if(signed_data->signer_infos!=NULL)
    {
        for(size_t i=0; i<signed_data->signer_info_count; i++)
        {
            hpkcs7_signer_info_free(&signed_data->signer_infos[i]);
        }
        hfree(signed_data->signer_infos);
    }
    memset(signed_data,0,sizeof(*signed_data));
}

/* SignerIdentifier解析与编码 */

static bool hpkcs7_integer_nonnegative(const hpkcs7_tlv_t *tlv)
{
    return (tlv!=NULL) && (tlv->value_length>0) && ((tlv->value[0]&0x80u)==0);
}

hpkcs7_status_t hpkcs7_signer_identifier_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_signer_identifier_t *identifier)
{
    if(identifier==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(identifier,0,sizeof(*identifier));
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective;
    if(limits!=NULL)
    {
        effective=*limits;
    }
    else
    {
        hpkcs7_limits_init(&effective);
    }
    if(der_length>effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t root;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,der,der_length,0,&root,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    if(hpkcs7_tlv_is_universal(&root,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        hpkcs7_cursor_t cursor;
        hpkcs7_cursor_init(&cursor,&state,root.value,root.value_length,1);
        if(!hpkcs7_cursor_has_more(&cursor))
        {
            return HPKCS7_ERROR_MISSING;
        }
        hpkcs7_tlv_t issuer;
        status=hpkcs7_read_sequence(&cursor,&issuer);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        hpkcs7_tlv_t serial;
        status=hpkcs7_read_integer_tlv(&cursor,&serial);
        if(status!=HPKCS7_OK)
        {
            return HPKCS7_ERROR_UNEXPECTED_TAG;
        }
        if(hpkcs7_cursor_has_more(&cursor))
        {
            return HPKCS7_ERROR_TRAILING_DATA;
        }
        if(!hpkcs7_integer_nonnegative(&serial))
        {
            return HPKCS7_ERROR_INVALID_INTEGER;
        }
        status=hpkcs7_alloc_copy(issuer.raw,issuer.length,&identifier->issuer);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signer_identifier_free(identifier);
            return status;
        }
        identifier->issuer_length=issuer.length;
        status=hpkcs7_alloc_copy(serial.raw,serial.length,&identifier->serial_number);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signer_identifier_free(identifier);
            return status;
        }
        identifier->serial_number_length=serial.length;
        identifier->type=HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL;
        return HPKCS7_OK;
    }
    if(hpkcs7_tlv_is_context(&root,0,false))
    {
        if((root.value_length==0) || (root.value_length>effective.max_content_length))
        {
            return (root.value_length==0)?HPKCS7_ERROR_MISSING:HPKCS7_ERROR_TOO_LARGE;
        }
        status=hpkcs7_alloc_copy(root.value,root.value_length,&identifier->subject_key_identifier);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        identifier->subject_key_identifier_length=root.value_length;
        identifier->type=HPKCS7_SIGNER_IDENTIFIER_SUBJECT_KEY_IDENTIFIER;
        return HPKCS7_OK;
    }
    return HPKCS7_ERROR_UNEXPECTED_TAG;
}

static hpkcs7_status_t hpkcs7_encode_signer_identifier_buffer(const hpkcs7_signer_identifier_t *identifier,const hpkcs7_limits_t *limits,hpkcs7_buffer_t *output)
{
    if((identifier==NULL) || (output==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_buffer_t content;
    hpkcs7_buffer_init(&content);
    hpkcs7_status_t status=HPKCS7_OK;
    switch(identifier->type)
    {
    case HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL:
    {
        if((identifier->issuer==NULL) || (identifier->issuer_length==0)
                || (identifier->serial_number==NULL) || (identifier->serial_number_length==0))
        {
            status=HPKCS7_ERROR_MISSING;
            break;
        }
        if(identifier->issuer_length>limits->max_input_length
                || identifier->serial_number_length>limits->max_input_length)
        {
            status=HPKCS7_ERROR_TOO_LARGE;
            break;
        }
        hpkcs7_parse_state_t state;
        hpkcs7_state_init(&state,limits);
        hpkcs7_tlv_t issuer_tlv;
        size_t consumed=0;
        status=hpkcs7_read_der_shallow(&state,identifier->issuer,identifier->issuer_length,0,&issuer_tlv,&consumed);
        if((status==HPKCS7_OK) && (consumed==identifier->issuer_length)
                && hpkcs7_tlv_is_universal(&issuer_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
        {
            status=hpkcs7_validate_der_children(&state,&issuer_tlv,0);
        }
        if((status!=HPKCS7_OK) || (consumed!=identifier->issuer_length)
                || !hpkcs7_tlv_is_universal(&issuer_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
        {
            status=HPKCS7_ERROR_UNEXPECTED_TAG;
            break;
        }
        hpkcs7_tlv_t serial_tlv;
        status=hpkcs7_validate_der_prefix(&state,identifier->serial_number,identifier->serial_number_length,0,&serial_tlv,&consumed);
        if((status!=HPKCS7_OK) || (consumed!=identifier->serial_number_length)
                || !hpkcs7_tlv_is_universal(&serial_tlv,HASN1_BER_TYPE_TAG_INTEGER,false))
        {
            status=HPKCS7_ERROR_UNEXPECTED_TAG;
            break;
        }
        if(!hpkcs7_integer_nonnegative(&serial_tlv))
        {
            status=HPKCS7_ERROR_INVALID_INTEGER;
            break;
        }
        status=hpkcs7_buffer_append(&content,identifier->issuer,identifier->issuer_length);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append(&content,identifier->serial_number,identifier->serial_number_length);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_tlv(output,0x30,content.data,content.length);
        }
    }
    break;
    case HPKCS7_SIGNER_IDENTIFIER_SUBJECT_KEY_IDENTIFIER:
    {
        if((identifier->subject_key_identifier==NULL) || (identifier->subject_key_identifier_length==0))
        {
            status=HPKCS7_ERROR_MISSING;
            break;
        }
        if(identifier->subject_key_identifier_length>limits->max_content_length)
        {
            status=HPKCS7_ERROR_TOO_LARGE;
            break;
        }
        status=hpkcs7_buffer_append_tlv(output,0x80,identifier->subject_key_identifier,identifier->subject_key_identifier_length);
    }
    break;
    default:
        status=HPKCS7_ERROR_UNSUPPORTED;
        break;
    }
    hpkcs7_buffer_free(&content);
    return status;
}

hpkcs7_status_t hpkcs7_signer_identifier_encode(const hpkcs7_signer_identifier_t *identifier,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((identifier==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective;
    if(limits!=NULL)
    {
        effective=*limits;
    }
    else
    {
        hpkcs7_limits_init(&effective);
    }
    hpkcs7_buffer_t encoded;
    hpkcs7_buffer_init(&encoded);
    hpkcs7_status_t status=hpkcs7_encode_signer_identifier_buffer(identifier,&effective,&encoded);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_buffer_free(&encoded);
        return status;
    }
    if(encoded.length>effective.max_input_length)
    {
        hpkcs7_buffer_free(&encoded);
        return HPKCS7_ERROR_TOO_LARGE;
    }
    *output_length=encoded.length;
    if(output==NULL)
    {
        hpkcs7_buffer_free(&encoded);
        return HPKCS7_OK;
    }
    if(output_capacity<encoded.length)
    {
        hpkcs7_buffer_free(&encoded);
        return HPKCS7_ERROR_BUFFER_TOO_SMALL;
    }
    memcpy(output,encoded.data,encoded.length);
    hpkcs7_buffer_free(&encoded);
    return HPKCS7_OK;
}

/* SignedData解析 */

static hpkcs7_status_t hpkcs7_algorithm_set_grow(hpkcs7_algorithm_identifier_set_t *set,size_t *capacity,size_t limit)
{
    if(*capacity>=limit)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    size_t new_capacity=(*capacity==0)?4:(*capacity*2);
    if(new_capacity>limit)
    {
        new_capacity=limit;
    }
    size_t bytes=0;
    if(!hpkcs7_size_mul(new_capacity,sizeof(hpkcs7_algorithm_identifier_t),&bytes))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_algorithm_identifier_t *items=(hpkcs7_algorithm_identifier_t *)hmalloc(bytes);
    if(items==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    if(set->count>0)
    {
        memcpy(items,set->items,set->count*sizeof(hpkcs7_algorithm_identifier_t));
    }
    if(set->items!=NULL)
    {
        hfree(set->items);
    }
    set->items=items;
    *capacity=new_capacity;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_signer_info_array_grow(hpkcs7_signed_data_t *signed_data,size_t *capacity,size_t limit)
{
    if(*capacity>=limit)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    size_t new_capacity=(*capacity==0)?4:(*capacity*2);
    if(new_capacity>limit)
    {
        new_capacity=limit;
    }
    size_t bytes=0;
    if(!hpkcs7_size_mul(new_capacity,sizeof(hpkcs7_signer_info_t),&bytes))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_signer_info_t *infos=(hpkcs7_signer_info_t *)hmalloc(bytes);
    if(infos==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    if(signed_data->signer_info_count>0)
    {
        memcpy(infos,signed_data->signer_infos,signed_data->signer_info_count*sizeof(hpkcs7_signer_info_t));
    }
    if(signed_data->signer_infos!=NULL)
    {
        hfree(signed_data->signer_infos);
    }
    signed_data->signer_infos=infos;
    *capacity=new_capacity;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_parse_implicit_attributes_tlv(const hpkcs7_tlv_t *tlv,const hpkcs7_limits_t *limits,hpkcs7_attributes_t *attributes)
{
    if((tlv==NULL) || (limits==NULL) || (attributes==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((tlv->length<2) || (tlv->length>limits->max_input_length))
    {
        return (tlv->length<2)?HPKCS7_ERROR_MALFORMED:HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *temporary=(uint8_t *)hmalloc(tlv->length);
    if(temporary==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memcpy(temporary,tlv->raw,tlv->length);
    temporary[0]=0x31;
    hpkcs7_status_t status=hpkcs7_attributes_parse(temporary,tlv->length,limits,attributes);
    hsecure_zero(temporary,tlv->length);
    hfree(temporary);
    return status;
}

static bool hpkcs7_digest_set_contains(const hpkcs7_algorithm_identifier_set_t *set,const hpkcs7_oid_t *oid)
{
    if((set==NULL) || (oid==NULL))
    {
        return false;
    }
    for(size_t i=0; i<set->count; i++)
    {
        if(hpkcs7_oid_equals(set->items[i].algorithm.data,set->items[i].algorithm.length,oid->data,oid->length))
        {
            return true;
        }
    }
    return false;
}

static hpkcs7_status_t hpkcs7_parse_algorithm_set_tlv(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_set_t *set)
{
    if((state==NULL) || (tlv==NULL) || (limits==NULL) || (set==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SET,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,state,tlv->value,tlv->value_length,1);
    size_t capacity=0;
    const uint8_t *previous=NULL;
    size_t previous_length=0;
    while(hpkcs7_cursor_has_more(&cursor))
    {
        if(set->count>=limits->max_signers)
        {
            hpkcs7_algorithm_identifier_set_free(set);
            return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
        }
        hpkcs7_tlv_t algorithm_tlv;
        hpkcs7_status_t status=hpkcs7_cursor_next(&cursor,&algorithm_tlv);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_algorithm_identifier_set_free(set);
            return status;
        }
        if((previous!=NULL) && (hpkcs7_der_compare(previous,previous_length,algorithm_tlv.raw,algorithm_tlv.length)>0))
        {
            hpkcs7_algorithm_identifier_set_free(set);
            return HPKCS7_ERROR_NONCANONICAL;
        }
        hpkcs7_algorithm_identifier_t algorithm;
        hpkcs7_algorithm_identifier_init(&algorithm);
        status=hpkcs7_algorithm_identifier_parse(algorithm_tlv.raw,algorithm_tlv.length,&algorithm,limits);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_algorithm_identifier_free(&algorithm);
            hpkcs7_algorithm_identifier_set_free(set);
            return status;
        }
        hx509_digest_algorithm_t digest=HX509_DIGEST_ALGORITHM_NONE;
        status=hpkcs7_internal_validate_digest_algorithm(&algorithm,limits,&digest);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_algorithm_identifier_free(&algorithm);
            hpkcs7_algorithm_identifier_set_free(set);
            return status;
        }
        for(size_t i=0; i<set->count; i++)
        {
            if(hpkcs7_oid_equals(set->items[i].algorithm.data,set->items[i].algorithm.length,algorithm.algorithm.data,algorithm.algorithm.length))
            {
                hpkcs7_algorithm_identifier_free(&algorithm);
                hpkcs7_algorithm_identifier_set_free(set);
                return HPKCS7_ERROR_DUPLICATE;
            }
        }
        if(set->count>=capacity)
        {
            status=hpkcs7_algorithm_set_grow(set,&capacity,limits->max_signers);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_algorithm_identifier_free(&algorithm);
                hpkcs7_algorithm_identifier_set_free(set);
                return status;
            }
        }
        set->items[set->count]=algorithm;
        set->count++;
        previous=algorithm_tlv.raw;
        previous_length=algorithm_tlv.length;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_parse_encapsulated_content_info_tlv(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,const hpkcs7_limits_t *limits,hpkcs7_encapsulated_content_info_t *info)
{
    if((state==NULL) || (tlv==NULL) || (limits==NULL) || (info==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(info,0,sizeof(*info));
    if(!hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,state,tlv->value,tlv->value_length,1);
    hpkcs7_tlv_t oid_tlv;
    hpkcs7_status_t status=hpkcs7_read_oid(&cursor,state,&oid_tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    status=hpkcs7_oid_copy(&info->content_type,oid_tlv.value,oid_tlv.value_length,limits);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_encapsulated_content_info_free(info);
        return status;
    }
    if(hpkcs7_content_type_from_oid(info->content_type.data,info->content_type.length)==HPKCS7_CONTENT_TYPE_UNKNOWN)
    {
        hpkcs7_encapsulated_content_info_free(info);
        return HPKCS7_ERROR_UNKNOWN_OID;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t wrapper;
        status=hpkcs7_cursor_next(&cursor,&wrapper);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_encapsulated_content_info_free(info);
            return status;
        }
        if(!hpkcs7_tlv_is_context(&wrapper,0,true))
        {
            hpkcs7_encapsulated_content_info_free(info);
            return HPKCS7_ERROR_UNEXPECTED_TAG;
        }
        if(hpkcs7_cursor_has_more(&cursor))
        {
            hpkcs7_encapsulated_content_info_free(info);
            return HPKCS7_ERROR_TRAILING_DATA;
        }
        hpkcs7_cursor_t wrapper_cursor;
        hpkcs7_cursor_init(&wrapper_cursor,state,wrapper.value,wrapper.value_length,2);
        hpkcs7_tlv_t content_tlv;
        status=hpkcs7_cursor_next(&wrapper_cursor,&content_tlv);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_encapsulated_content_info_free(info);
            return status;
        }
        if(!hpkcs7_tlv_is_universal(&content_tlv,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
        {
            hpkcs7_encapsulated_content_info_free(info);
            return HPKCS7_ERROR_UNEXPECTED_TAG;
        }
        if(hpkcs7_cursor_has_more(&wrapper_cursor))
        {
            hpkcs7_encapsulated_content_info_free(info);
            return HPKCS7_ERROR_TRAILING_DATA;
        }
        if(content_tlv.value_length>limits->max_content_length)
        {
            hpkcs7_encapsulated_content_info_free(info);
            return HPKCS7_ERROR_TOO_LARGE;
        }
        if(content_tlv.value_length>0)
        {
            status=hpkcs7_alloc_copy(content_tlv.value,content_tlv.value_length,&info->content);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_encapsulated_content_info_free(info);
                return status;
            }
            info->content_length=content_tlv.value_length;
        }
        info->has_content=true;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_parse_signer_identifier_tlv(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,uint32_t version,const hpkcs7_limits_t *limits,hpkcs7_signer_identifier_t *identifier)
{
    if((state==NULL) || (tlv==NULL) || (limits==NULL) || (identifier==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(identifier,0,sizeof(*identifier));
    if(version==1)
    {
        if(!hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
        {
            return HPKCS7_ERROR_UNEXPECTED_TAG;
        }
        hpkcs7_cursor_t cursor;
        hpkcs7_cursor_init(&cursor,state,tlv->value,tlv->value_length,1);
        if(!hpkcs7_cursor_has_more(&cursor))
        {
            return HPKCS7_ERROR_MISSING;
        }
        hpkcs7_tlv_t issuer;
        hpkcs7_status_t status=hpkcs7_read_sequence(&cursor,&issuer);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        status=hpkcs7_validate_der_children(state,&issuer,1);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        hpkcs7_tlv_t serial;
        status=hpkcs7_read_integer_tlv(&cursor,&serial);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        if(hpkcs7_cursor_has_more(&cursor))
        {
            return HPKCS7_ERROR_TRAILING_DATA;
        }
        if(!hpkcs7_integer_nonnegative(&serial))
        {
            return HPKCS7_ERROR_INVALID_INTEGER;
        }
        status=hpkcs7_alloc_copy(issuer.raw,issuer.length,&identifier->issuer);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signer_identifier_free(identifier);
            return status;
        }
        identifier->issuer_length=issuer.length;
        status=hpkcs7_alloc_copy(serial.raw,serial.length,&identifier->serial_number);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signer_identifier_free(identifier);
            return status;
        }
        identifier->serial_number_length=serial.length;
        identifier->type=HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL;
        return HPKCS7_OK;
    }
    if(version==3)
    {
        if(!hpkcs7_tlv_is_context(tlv,0,false))
        {
            return HPKCS7_ERROR_UNEXPECTED_TAG;
        }
        if((tlv->value_length==0) || (tlv->value_length>limits->max_content_length))
        {
            return (tlv->value_length==0)?HPKCS7_ERROR_MISSING:HPKCS7_ERROR_TOO_LARGE;
        }
        hpkcs7_status_t status=hpkcs7_alloc_copy(tlv->value,tlv->value_length,&identifier->subject_key_identifier);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        identifier->subject_key_identifier_length=tlv->value_length;
        identifier->type=HPKCS7_SIGNER_IDENTIFIER_SUBJECT_KEY_IDENTIFIER;
        return HPKCS7_OK;
    }
    return HPKCS7_ERROR_INVALID_INTEGER;
}

static hpkcs7_status_t hpkcs7_validate_signature_digest_compatibility(const hpkcs7_algorithm_identifier_t *signature_algorithm,hx509_digest_algorithm_t digest,const hpkcs7_limits_t *limits)
{
    if((signature_algorithm==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hx509_signature_algorithm_t parsed=HX509_SIGNATURE_ALGORITHM_UNKNOWN;
    hx509_pss_parameters_t pss;
    memset(&pss,0,sizeof(pss));
    bool is_pss=false;
    bool is_generic_rsa=false;
    hpkcs7_status_t status=hpkcs7_internal_validate_signature_algorithm(signature_algorithm,limits,&parsed,&pss,&is_pss,&is_generic_rsa);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(is_pss)
    {
        if(pss.hash!=digest)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        return HPKCS7_OK;
    }
    if(is_generic_rsa)
    {
        hx509_signature_algorithm_t combined=HX509_SIGNATURE_ALGORITHM_UNKNOWN;
        if(!hpkcs7_internal_rsa_combined_algorithm(digest,&combined))
        {
            return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        }
        return HPKCS7_OK;
    }
    hx509_digest_algorithm_t required=HX509_DIGEST_ALGORITHM_NONE;
    if(hpkcs7_internal_signature_required_digest(parsed,&required))
    {
        if(required!=digest)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_parse_signer_info_tlv(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,const hpkcs7_limits_t *limits,const hpkcs7_algorithm_identifier_set_t *digest_algorithms,const hpkcs7_oid_t *content_type,hpkcs7_signer_info_t *info)
{
    if((state==NULL) || (tlv==NULL) || (limits==NULL) || (digest_algorithms==NULL) || (content_type==NULL) || (info==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(info,0,sizeof(*info));
    if(!hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,state,tlv->value,tlv->value_length,1);
    hpkcs7_tlv_t version_tlv;
    hpkcs7_status_t status=hpkcs7_read_integer_tlv(&cursor,&version_tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    uint32_t version=0;
    status=hpkcs7_integer_tlv_to_u32(&version_tlv,&version);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if((version!=1) && (version!=3))
    {
        return HPKCS7_ERROR_INVALID_INTEGER;
    }
    info->version=version;
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_signer_info_free(info);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t sid_tlv;
    status=hpkcs7_cursor_next(&cursor,&sid_tlv);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signer_info_free(info);
        return status;
    }
    status=hpkcs7_parse_signer_identifier_tlv(state,&sid_tlv,version,limits,&info->sid);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signer_info_free(info);
        return status;
    }
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_signer_info_free(info);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t digest_tlv;
    status=hpkcs7_cursor_next(&cursor,&digest_tlv);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signer_info_free(info);
        return status;
    }
    status=hpkcs7_algorithm_identifier_parse(digest_tlv.raw,digest_tlv.length,&info->digest_algorithm,limits);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signer_info_free(info);
        return status;
    }
    hx509_digest_algorithm_t digest=HX509_DIGEST_ALGORITHM_NONE;
    status=hpkcs7_internal_validate_digest_algorithm(&info->digest_algorithm,limits,&digest);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signer_info_free(info);
        return status;
    }
    if(!hpkcs7_digest_set_contains(digest_algorithms,&info->digest_algorithm.algorithm))
    {
        hpkcs7_signer_info_free(info);
        return HPKCS7_ERROR_MISSING;
    }
    bool has_pending=false;
    hpkcs7_tlv_t pending;
    memset(&pending,0,sizeof(pending));
    if(hpkcs7_cursor_has_more(&cursor))
    {
        status=hpkcs7_cursor_next(&cursor,&pending);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signer_info_free(info);
            return status;
        }
        has_pending=true;
    }
    if(has_pending && hpkcs7_tlv_is_context(&pending,0,true))
    {
        status=hpkcs7_parse_implicit_attributes_tlv(&pending,limits,&info->signed_attributes);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signer_info_free(info);
            return status;
        }
        info->has_signed_attributes=true;
        has_pending=false;
    }
    if(!has_pending)
    {
        if(!hpkcs7_cursor_has_more(&cursor))
        {
            hpkcs7_signer_info_free(info);
            return HPKCS7_ERROR_MISSING;
        }
        status=hpkcs7_cursor_next(&cursor,&pending);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signer_info_free(info);
            return status;
        }
    }
    if(!hpkcs7_tlv_is_universal(&pending,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        hpkcs7_signer_info_free(info);
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    status=hpkcs7_algorithm_identifier_parse(pending.raw,pending.length,&info->signature_algorithm,limits);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signer_info_free(info);
        return status;
    }
    status=hpkcs7_validate_signature_digest_compatibility(&info->signature_algorithm,digest,limits);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signer_info_free(info);
        return status;
    }
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_signer_info_free(info);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t signature_tlv;
    status=hpkcs7_cursor_next(&cursor,&signature_tlv);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signer_info_free(info);
        return status;
    }
    if(!hpkcs7_tlv_is_universal(&signature_tlv,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
    {
        hpkcs7_signer_info_free(info);
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    if((signature_tlv.value_length==0) || (signature_tlv.value_length>limits->max_signature_length)
            || (signature_tlv.value_length>limits->max_content_length))
    {
        hpkcs7_signer_info_free(info);
        return (signature_tlv.value_length==0)?HPKCS7_ERROR_MISSING:HPKCS7_ERROR_TOO_LARGE;
    }
    status=hpkcs7_alloc_copy(signature_tlv.value,signature_tlv.value_length,&info->signature);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signer_info_free(info);
        return status;
    }
    info->signature_length=signature_tlv.value_length;
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t unsigned_tlv;
        status=hpkcs7_cursor_next(&cursor,&unsigned_tlv);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signer_info_free(info);
            return status;
        }
        if(!hpkcs7_tlv_is_context(&unsigned_tlv,1,true))
        {
            hpkcs7_signer_info_free(info);
            return HPKCS7_ERROR_TRAILING_DATA;
        }
        status=hpkcs7_parse_implicit_attributes_tlv(&unsigned_tlv,limits,&info->unsigned_attributes);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signer_info_free(info);
            return status;
        }
        info->has_unsigned_attributes=true;
        if(hpkcs7_cursor_has_more(&cursor))
        {
            hpkcs7_signer_info_free(info);
            return HPKCS7_ERROR_TRAILING_DATA;
        }
    }
    if(info->has_signed_attributes)
    {
        status=hpkcs7_internal_validate_signed_attributes(&info->signed_attributes,content_type,digest,limits);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signer_info_free(info);
            return status;
        }
    }
    if(info->has_unsigned_attributes)
    {
        status=hpkcs7_internal_validate_unsigned_attributes(&info->unsigned_attributes,limits);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signer_info_free(info);
            return status;
        }
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_parse_signed_data_inner(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,const hpkcs7_limits_t *limits,hpkcs7_signed_data_t *signed_data)
{
    if((state==NULL) || (tlv==NULL) || (limits==NULL) || (signed_data==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,state,tlv->value,tlv->value_length,1);
    hpkcs7_tlv_t version_tlv;
    hpkcs7_status_t status=hpkcs7_read_integer_tlv(&cursor,&version_tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    status=hpkcs7_integer_tlv_to_u32(&version_tlv,&signed_data->version);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if((signed_data->version!=1) && (signed_data->version!=3) && (signed_data->version!=4) && (signed_data->version!=5))
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t digest_algorithms_tlv;
    status=hpkcs7_cursor_next(&cursor,&digest_algorithms_tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    status=hpkcs7_parse_algorithm_set_tlv(state,&digest_algorithms_tlv,limits,&signed_data->digest_algorithms);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signed_data_free(signed_data);
        return status;
    }
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_signed_data_free(signed_data);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t encap_tlv;
    status=hpkcs7_cursor_next(&cursor,&encap_tlv);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signed_data_free(signed_data);
        return status;
    }
    status=hpkcs7_parse_encapsulated_content_info_tlv(state,&encap_tlv,limits,&signed_data->encapsulated_content_info);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signed_data_free(signed_data);
        return status;
    }
    bool has_pending=false;
    hpkcs7_tlv_t pending;
    memset(&pending,0,sizeof(pending));
    if(hpkcs7_cursor_has_more(&cursor))
    {
        status=hpkcs7_cursor_next(&cursor,&pending);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signed_data_free(signed_data);
            return status;
        }
        has_pending=true;
    }
    if(has_pending && hpkcs7_tlv_is_context(&pending,0,true))
    {
        status=hpkcs7_certificate_set_parse(pending.raw,pending.length,limits,&signed_data->certificates);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signed_data_free(signed_data);
            return status;
        }
        signed_data->has_certificates=true;
        has_pending=false;
    }
    if(!has_pending && hpkcs7_cursor_has_more(&cursor))
    {
        status=hpkcs7_cursor_next(&cursor,&pending);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signed_data_free(signed_data);
            return status;
        }
        has_pending=true;
    }
    if(has_pending && hpkcs7_tlv_is_context(&pending,1,true))
    {
        status=hpkcs7_revocation_set_parse(pending.raw,pending.length,limits,&signed_data->crls);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signed_data_free(signed_data);
            return status;
        }
        signed_data->has_crls=true;
        has_pending=false;
    }
    if(!has_pending && hpkcs7_cursor_has_more(&cursor))
    {
        status=hpkcs7_cursor_next(&cursor,&pending);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signed_data_free(signed_data);
            return status;
        }
        has_pending=true;
    }
    if(!has_pending)
    {
        hpkcs7_signed_data_free(signed_data);
        return HPKCS7_ERROR_MISSING;
    }
    if(!hpkcs7_tlv_is_universal(&pending,HASN1_BER_TYPE_TAG_SET,true))
    {
        hpkcs7_signed_data_free(signed_data);
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_signed_data_free(signed_data);
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    hpkcs7_cursor_t signer_cursor;
    hpkcs7_cursor_init(&signer_cursor,state,pending.value,pending.value_length,1);
    size_t capacity=0;
    const uint8_t *previous=NULL;
    size_t previous_length=0;
    while(hpkcs7_cursor_has_more(&signer_cursor))
    {
        if(signed_data->signer_info_count>=limits->max_signers)
        {
            hpkcs7_signed_data_free(signed_data);
            return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
        }
        hpkcs7_tlv_t signer_tlv;
        status=hpkcs7_cursor_next(&signer_cursor,&signer_tlv);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signed_data_free(signed_data);
            return status;
        }
        if((previous!=NULL) && (hpkcs7_der_compare(previous,previous_length,signer_tlv.raw,signer_tlv.length)>0))
        {
            hpkcs7_signed_data_free(signed_data);
            return HPKCS7_ERROR_NONCANONICAL;
        }
        hpkcs7_signer_info_t signer_info;
        hpkcs7_signer_info_init(&signer_info);
        status=hpkcs7_parse_signer_info_tlv(state,&signer_tlv,limits,&signed_data->digest_algorithms,&signed_data->encapsulated_content_info.content_type,&signer_info);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_signer_info_free(&signer_info);
            hpkcs7_signed_data_free(signed_data);
            return status;
        }
        if(signed_data->signer_info_count>=capacity)
        {
            status=hpkcs7_signer_info_array_grow(signed_data,&capacity,limits->max_signers);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_signer_info_free(&signer_info);
                hpkcs7_signed_data_free(signed_data);
                return status;
            }
        }
        signed_data->signer_infos[signed_data->signer_info_count]=signer_info;
        signed_data->signer_info_count++;
        previous=signer_tlv.raw;
        previous_length=signer_tlv.length;
    }
    if(signed_data->signer_info_count==0)
    {
        hpkcs7_signed_data_free(signed_data);
        return HPKCS7_ERROR_MISSING;
    }
    if(signed_data->has_certificates)
    {
        for(size_t i=0; i<signed_data->certificates.count; i++)
        {
            const hpkcs7_certificate_choice_t *choice=&signed_data->certificates.items[i];
            if(choice->type==HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE)
            {
                hpkcs7_certificate_info_t certificate_info;
                status=hpkcs7_internal_parse_certificate(choice->der,choice->der_length,limits,&certificate_info);
                if(status!=HPKCS7_OK)
                {
                    hpkcs7_signed_data_free(signed_data);
                    return HPKCS7_ERROR_INVALID_CERTIFICATE;
                }
            }
        }
    }
    if(signed_data->has_crls)
    {
        for(size_t i=0; i<signed_data->crls.count; i++)
        {
            const hpkcs7_revocation_choice_t *choice=&signed_data->crls.items[i];
            if(choice->type==HPKCS7_REVOCATION_CHOICE_CRL)
            {
                hasn1_x509_crl_t crl;
                if(!hasn1_x509_crl_parse(choice->der,choice->der_length,&crl))
                {
                    hpkcs7_signed_data_free(signed_data);
                    return HPKCS7_ERROR_MALFORMED;
                }
            }
        }
    }
    uint32_t required_version=1;
    size_t data_oid_length=0;
    const uint8_t *data_oid=hpkcs7_content_type_oid(HPKCS7_CONTENT_TYPE_DATA,&data_oid_length);
    if(!hpkcs7_oid_equals(signed_data->encapsulated_content_info.content_type.data,
                       signed_data->encapsulated_content_info.content_type.length,
                       data_oid,data_oid_length))
    {
        required_version=3;
    }
    if(signed_data->has_certificates)
    {
        for(size_t i=0; i<signed_data->certificates.count; i++)
        {
            if(signed_data->certificates.items[i].type!=HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE)
            {
                if(required_version<3)
                {
                    required_version=3;
                }
            }
        }
    }
    if(signed_data->has_crls)
    {
        for(size_t i=0; i<signed_data->crls.count; i++)
        {
            if(signed_data->crls.items[i].type!=HPKCS7_REVOCATION_CHOICE_CRL)
            {
                required_version=5;
            }
        }
    }
    for(size_t i=0; i<signed_data->signer_info_count; i++)
    {
        if(signed_data->signer_infos[i].version==3)
        {
            if(required_version<3)
            {
                required_version=3;
            }
        }
    }
    if(signed_data->version<required_version)
    {
        hpkcs7_signed_data_free(signed_data);
        return HPKCS7_ERROR_MALFORMED;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_signed_data_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_signed_data_t *signed_data)
{
    if(signed_data==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(signed_data,0,sizeof(*signed_data));
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective;
    if(limits!=NULL)
    {
        effective=*limits;
    }
    else
    {
        hpkcs7_limits_init(&effective);
    }
    if(der_length>effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t root;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_read_der_shallow(&state,der,der_length,0,&root,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    if(!hpkcs7_tlv_is_universal(&root,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,root.value,root.value_length,1);
    hpkcs7_tlv_t content_type_tlv;
    status=hpkcs7_read_oid(&cursor,&state,&content_type_tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    size_t signed_data_oid_length=0;
    const uint8_t *signed_data_oid=hpkcs7_internal_oid_signed_data(&signed_data_oid_length);
    if(!hpkcs7_oid_equals(content_type_tlv.value,content_type_tlv.value_length,signed_data_oid,signed_data_oid_length))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t wrapper;
    status=hpkcs7_cursor_next(&cursor,&wrapper);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(!hpkcs7_tlv_is_context(&wrapper,0,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    hpkcs7_tlv_t inner;
    size_t inner_consumed=0;
    status=hpkcs7_read_der_shallow(&state,wrapper.value,wrapper.value_length,2,&inner,&inner_consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(inner_consumed!=wrapper.value_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    status=hpkcs7_parse_signed_data_inner(&state,&inner,&effective,signed_data);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signed_data_free(signed_data);
        return status;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_signed_data_parse_pem(const uint8_t *pem,size_t pem_length,const char *expected_label,const hpkcs7_limits_t *limits,hpkcs7_signed_data_t *signed_data)
{
    if(signed_data==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    memset(signed_data,0,sizeof(*signed_data));
    if((pem==NULL) || (pem_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective;
    if(limits!=NULL)
    {
        effective=*limits;
    }
    else
    {
        hpkcs7_limits_init(&effective);
    }
    size_t der_length=0;
    hpkcs7_status_t status=hpkcs7_pem_decode(pem,pem_length,expected_label,NULL,0,&der_length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if((der_length==0) || (der_length>effective.max_input_length))
    {
        return (der_length==0)?HPKCS7_ERROR_MALFORMED:HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *der=(uint8_t *)hmalloc(der_length);
    if(der==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    status=hpkcs7_pem_decode(pem,pem_length,expected_label,der,der_length,&der_length,&effective);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_signed_data_parse(der,der_length,&effective,signed_data);
    }
    hsecure_zero(der,der_length);
    hfree(der);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signed_data_free(signed_data);
    }
    return status;
}

/* SignedData编码 */

typedef struct
{
    uint8_t *data;
    size_t length;
}   hpkcs7_encoded_item_t;

static void hpkcs7_encoded_items_free(hpkcs7_encoded_item_t *items,size_t count)
{
    if(items==NULL)
    {
        return;
    }
    for(size_t i=0; i<count; i++)
    {
        if(items[i].data!=NULL)
        {
            if(items[i].length>0)
            {
                hsecure_zero(items[i].data,items[i].length);
            }
            hfree(items[i].data);
            items[i].data=NULL;
            items[i].length=0;
        }
    }
}

static hpkcs7_status_t hpkcs7_buffer_append_algorithm_identifier(hpkcs7_buffer_t *buffer,const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits)
{
    size_t length=0;
    hpkcs7_status_t status=hpkcs7_algorithm_identifier_encode(algorithm,NULL,0,&length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    uint8_t temporary[64];
    if(length<=sizeof(temporary))
    {
        status=hpkcs7_algorithm_identifier_encode(algorithm,temporary,sizeof(temporary),&length,limits);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append(buffer,temporary,length);
        }
        return status;
    }
    uint8_t *encoded=(uint8_t *)hmalloc(length);
    if(encoded==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    status=hpkcs7_algorithm_identifier_encode(algorithm,encoded,length,&length,limits);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append(buffer,encoded,length);
    }
    hsecure_zero(encoded,length);
    hfree(encoded);
    return status;
}

static hpkcs7_status_t hpkcs7_buffer_append_sorted_set(hpkcs7_encoded_item_t *items,size_t count,hpkcs7_buffer_t *output)
{
    if(output==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((count>0) && (items==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    for(size_t i=1; i<count; i++)
    {
        hpkcs7_encoded_item_t current=items[i];
        size_t j=i;
        while(j>0)
        {
            if(hpkcs7_der_compare(items[j-1].data,items[j-1].length,current.data,current.length)<=0)
            {
                break;
            }
            items[j]=items[j-1];
            j--;
        }
        items[j]=current;
    }
    hpkcs7_buffer_t content;
    hpkcs7_buffer_init(&content);
    hpkcs7_status_t status=HPKCS7_OK;
    for(size_t i=0; i<count; i++)
    {
        status=hpkcs7_buffer_append(&content,items[i].data,items[i].length);
        if(status!=HPKCS7_OK)
        {
            break;
        }
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(output,0x31,content.data,content.length);
    }
    hpkcs7_buffer_free(&content);
    return status;
}

static hpkcs7_status_t hpkcs7_encode_algorithm_set_buffer(const hpkcs7_algorithm_identifier_set_t *set,const hpkcs7_limits_t *limits,hpkcs7_buffer_t *output)
{
    if((set==NULL) || (limits==NULL) || (output==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(set->count>limits->max_signers)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    if((set->count>0) && (set->items==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    for(size_t i=0; i<set->count; i++)
    {
        hx509_digest_algorithm_t digest=HX509_DIGEST_ALGORITHM_NONE;
        hpkcs7_status_t status=hpkcs7_internal_validate_digest_algorithm(&set->items[i],limits,&digest);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        for(size_t j=0; j<i; j++)
        {
            if(hpkcs7_oid_equals(set->items[j].algorithm.data,set->items[j].algorithm.length,
                                 set->items[i].algorithm.data,set->items[i].algorithm.length))
            {
                return HPKCS7_ERROR_DUPLICATE;
            }
        }
    }
    if(set->count==0)
    {
        return hpkcs7_buffer_append_tlv(output,0x31,NULL,0);
    }
    size_t array_bytes=0;
    if(!hpkcs7_size_mul(set->count,sizeof(hpkcs7_encoded_item_t),&array_bytes))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_encoded_item_t *items=(hpkcs7_encoded_item_t *)hmalloc(array_bytes);
    if(items==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(items,0,array_bytes);
    hpkcs7_status_t status=HPKCS7_OK;
    for(size_t i=0; i<set->count; i++)
    {
        size_t length=0;
        status=hpkcs7_algorithm_identifier_encode(&set->items[i],NULL,0,&length,limits);
        if(status!=HPKCS7_OK)
        {
            break;
        }
        items[i].data=(uint8_t *)hmalloc(length);
        if(items[i].data==NULL)
        {
            status=HPKCS7_ERROR_ALLOCATION;
            break;
        }
        status=hpkcs7_algorithm_identifier_encode(&set->items[i],items[i].data,length,&length,limits);
        if(status!=HPKCS7_OK)
        {
            break;
        }
        items[i].length=length;
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_sorted_set(items,set->count,output);
    }
    hpkcs7_encoded_items_free(items,set->count);
    hfree(items);
    return status;
}

static hpkcs7_status_t hpkcs7_encode_encapsulated_content_info_buffer(const hpkcs7_encapsulated_content_info_t *info,const hpkcs7_limits_t *limits,hpkcs7_buffer_t *output)
{
    if((info==NULL) || (limits==NULL) || (output==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_status_t status=hpkcs7_oid_validate_content(info->content_type.data,info->content_type.length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(hpkcs7_content_type_from_oid(info->content_type.data,info->content_type.length)==HPKCS7_CONTENT_TYPE_UNKNOWN)
    {
        return HPKCS7_ERROR_UNKNOWN_OID;
    }
    if(info->has_content)
    {
        if((info->content==NULL) && (info->content_length!=0))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        if(info->content_length>limits->max_content_length)
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
    }
    else
    {
        if((info->content!=NULL) || (info->content_length!=0))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
    }
    hpkcs7_buffer_t content;
    hpkcs7_buffer_init(&content);
    status=hpkcs7_buffer_append_oid(&content,info->content_type.data,info->content_type.length);
    if((status==HPKCS7_OK) && info->has_content)
    {
        hpkcs7_buffer_t octet;
        hpkcs7_buffer_init(&octet);
        status=hpkcs7_buffer_append_tlv(&octet,0x04,info->content,info->content_length);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_tlv(&content,0xA0,octet.data,octet.length);
        }
        hpkcs7_buffer_free(&octet);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(output,0x30,content.data,content.length);
    }
    hpkcs7_buffer_free(&content);
    return status;
}

static hpkcs7_status_t hpkcs7_encode_signer_info_buffer(const hpkcs7_signer_info_t *info,const hpkcs7_oid_t *content_type,hx509_digest_algorithm_t digest,const hpkcs7_limits_t *limits,hpkcs7_buffer_t *output)
{
    if((info==NULL) || (content_type==NULL) || (limits==NULL) || (output==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((info->version!=1) && (info->version!=3))
    {
        return HPKCS7_ERROR_INVALID_INTEGER;
    }
    if(((info->version==1) && (info->sid.type!=HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL))
            || ((info->version==3) && (info->sid.type!=HPKCS7_SIGNER_IDENTIFIER_SUBJECT_KEY_IDENTIFIER)))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hx509_digest_algorithm_t parsed_digest=HX509_DIGEST_ALGORITHM_NONE;
    hpkcs7_status_t status=hpkcs7_internal_validate_digest_algorithm(&info->digest_algorithm,limits,&parsed_digest);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(parsed_digest!=digest)
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    status=hpkcs7_validate_signature_digest_compatibility(&info->signature_algorithm,digest,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if((info->signature==NULL) || (info->signature_length==0))
    {
        return HPKCS7_ERROR_MISSING;
    }
    if((info->signature_length>limits->max_signature_length) || (info->signature_length>limits->max_content_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    if(info->has_signed_attributes)
    {
        status=hpkcs7_internal_validate_signed_attributes(&info->signed_attributes,content_type,digest,limits);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
    }
    else if((info->signed_attributes.count!=0) || (info->signed_attributes.items!=NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(info->has_unsigned_attributes)
    {
        status=hpkcs7_internal_validate_unsigned_attributes(&info->unsigned_attributes,limits);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
    }
    else if((info->unsigned_attributes.count!=0) || (info->unsigned_attributes.items!=NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_buffer_t content;
    hpkcs7_buffer_init(&content);
    status=hpkcs7_buffer_append_integer(&content,info->version);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_encode_signer_identifier_buffer(&info->sid,limits,&content);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_algorithm_identifier(&content,&info->digest_algorithm,limits);
    }
    if((status==HPKCS7_OK) && info->has_signed_attributes)
    {
        status=hpkcs7_internal_encode_attributes_der(&info->signed_attributes,0xA0,&content,limits);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_algorithm_identifier(&content,&info->signature_algorithm,limits);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(&content,0x04,info->signature,info->signature_length);
    }
    if((status==HPKCS7_OK) && info->has_unsigned_attributes)
    {
        status=hpkcs7_internal_encode_attributes_der(&info->unsigned_attributes,0xA1,&content,limits);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(output,0x30,content.data,content.length);
    }
    hpkcs7_buffer_free(&content);
    return status;
}

static hpkcs7_status_t hpkcs7_buffer_append_choice_set(hpkcs7_buffer_t *output,const hpkcs7_certificate_set_t *certificates,const hpkcs7_revocation_set_t *crls,const hpkcs7_limits_t *limits)
{
    const void *set=(certificates!=NULL)?(const void *)certificates:(const void *)crls;
    if(set==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    size_t encoded_length=0;
    hpkcs7_status_t status;
    if(certificates!=NULL)
    {
        status=hpkcs7_certificate_set_encode(certificates,NULL,0,&encoded_length,limits);
    }
    else
    {
        status=hpkcs7_revocation_set_encode(crls,NULL,0,&encoded_length,limits);
    }
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    uint8_t *encoded=(uint8_t *)hmalloc(encoded_length);
    if(encoded==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    if(certificates!=NULL)
    {
        status=hpkcs7_certificate_set_encode(certificates,encoded,encoded_length,&encoded_length,limits);
    }
    else
    {
        status=hpkcs7_revocation_set_encode(crls,encoded,encoded_length,&encoded_length,limits);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append(output,encoded,encoded_length);
    }
    hsecure_zero(encoded,encoded_length);
    hfree(encoded);
    return status;
}

hpkcs7_status_t hpkcs7_signed_data_encode(const hpkcs7_signed_data_t *signed_data,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((signed_data==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective;
    if(limits!=NULL)
    {
        effective=*limits;
    }
    else
    {
        hpkcs7_limits_init(&effective);
    }
    if((signed_data->version!=1) && (signed_data->version!=3) && (signed_data->version!=4) && (signed_data->version!=5))
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    if((signed_data->signer_info_count==0) || (signed_data->signer_infos==NULL))
    {
        return HPKCS7_ERROR_MISSING;
    }
    if(signed_data->signer_info_count>effective.max_signers)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    if((signed_data->digest_algorithms.count==0) || (signed_data->digest_algorithms.items==NULL))
    {
        return HPKCS7_ERROR_MISSING;
    }
    if(!signed_data->has_certificates && ((signed_data->certificates.count!=0) || (signed_data->certificates.items!=NULL)))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(signed_data->has_certificates && (signed_data->certificates.count!=0) && (signed_data->certificates.items==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!signed_data->has_crls && ((signed_data->crls.count!=0) || (signed_data->crls.items!=NULL)))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(signed_data->has_crls && (signed_data->crls.count!=0) && (signed_data->crls.items==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    uint32_t required_version=1;
    size_t data_oid_length=0;
    const uint8_t *data_oid=hpkcs7_content_type_oid(HPKCS7_CONTENT_TYPE_DATA,&data_oid_length);
    if(!hpkcs7_oid_equals(signed_data->encapsulated_content_info.content_type.data,
                       signed_data->encapsulated_content_info.content_type.length,
                       data_oid,data_oid_length))
    {
        required_version=3;
    }
    if(signed_data->has_certificates)
    {
        for(size_t i=0; i<signed_data->certificates.count; i++)
        {
            if(signed_data->certificates.items[i].type!=HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE)
            {
                if(required_version<3)
                {
                    required_version=3;
                }
            }
        }
    }
    if(signed_data->has_crls)
    {
        for(size_t i=0; i<signed_data->crls.count; i++)
        {
            if(signed_data->crls.items[i].type!=HPKCS7_REVOCATION_CHOICE_CRL)
            {
                required_version=5;
            }
        }
    }
    for(size_t i=0; i<signed_data->signer_info_count; i++)
    {
        if(signed_data->signer_infos[i].version==3)
        {
            if(required_version<3)
            {
                required_version=3;
            }
        }
    }
    if(signed_data->version<required_version)
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    for(size_t i=0; i<signed_data->signer_info_count; i++)
    {
        if(!hpkcs7_digest_set_contains(&signed_data->digest_algorithms,&signed_data->signer_infos[i].digest_algorithm.algorithm))
        {
            return HPKCS7_ERROR_MISSING;
        }
    }
    if(signed_data->has_certificates)
    {
        for(size_t i=0; i<signed_data->certificates.count; i++)
        {
            const hpkcs7_certificate_choice_t *choice=&signed_data->certificates.items[i];
            if(choice->type==HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE)
            {
                hpkcs7_certificate_info_t certificate_info;
                hpkcs7_status_t certificate_status=hpkcs7_internal_parse_certificate(choice->der,choice->der_length,&effective,&certificate_info);
                if(certificate_status!=HPKCS7_OK)
                {
                    return HPKCS7_ERROR_INVALID_CERTIFICATE;
                }
            }
        }
    }
    if(signed_data->has_crls)
    {
        for(size_t i=0; i<signed_data->crls.count; i++)
        {
            const hpkcs7_revocation_choice_t *choice=&signed_data->crls.items[i];
            if(choice->type==HPKCS7_REVOCATION_CHOICE_CRL)
            {
                hasn1_x509_crl_t crl;
                if(!hasn1_x509_crl_parse(choice->der,choice->der_length,&crl))
                {
                    return HPKCS7_ERROR_MALFORMED;
                }
            }
        }
    }
    hpkcs7_buffer_t signed_data_content;
    hpkcs7_buffer_init(&signed_data_content);
    hpkcs7_status_t status=hpkcs7_buffer_append_integer(&signed_data_content,signed_data->version);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_encode_algorithm_set_buffer(&signed_data->digest_algorithms,&effective,&signed_data_content);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_encode_encapsulated_content_info_buffer(&signed_data->encapsulated_content_info,&effective,&signed_data_content);
    }
    if((status==HPKCS7_OK) && signed_data->has_certificates)
    {
        status=hpkcs7_buffer_append_choice_set(&signed_data_content,&signed_data->certificates,NULL,&effective);
    }
    if((status==HPKCS7_OK) && signed_data->has_crls)
    {
        status=hpkcs7_buffer_append_choice_set(&signed_data_content,NULL,&signed_data->crls,&effective);
    }
    if(status==HPKCS7_OK)
    {
        size_t array_bytes=0;
        if(!hpkcs7_size_mul(signed_data->signer_info_count,sizeof(hpkcs7_encoded_item_t),&array_bytes))
        {
            status=HPKCS7_ERROR_TOO_LARGE;
        }
        else
        {
            hpkcs7_encoded_item_t *items=(hpkcs7_encoded_item_t *)hmalloc(array_bytes);
            if(items==NULL)
            {
                status=HPKCS7_ERROR_ALLOCATION;
            }
            else
            {
                memset(items,0,array_bytes);
                for(size_t i=0; i<signed_data->signer_info_count; i++)
                {
                    hx509_digest_algorithm_t digest=HX509_DIGEST_ALGORITHM_NONE;
                    status=hpkcs7_internal_validate_digest_algorithm(&signed_data->signer_infos[i].digest_algorithm,&effective,&digest);
                    if(status!=HPKCS7_OK)
                    {
                        break;
                    }
                    hpkcs7_buffer_t signer_buffer;
                    hpkcs7_buffer_init(&signer_buffer);
                    status=hpkcs7_encode_signer_info_buffer(&signed_data->signer_infos[i],
                                                            &signed_data->encapsulated_content_info.content_type,
                                                            digest,&effective,&signer_buffer);
                    if(status==HPKCS7_OK)
                    {
                        items[i].data=signer_buffer.data;
                        items[i].length=signer_buffer.length;
                        signer_buffer.data=NULL;
                        signer_buffer.length=0;
                        signer_buffer.capacity=0;
                    }
                    hpkcs7_buffer_free(&signer_buffer);
                    if(status!=HPKCS7_OK)
                    {
                        break;
                    }
                }
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_buffer_append_sorted_set(items,signed_data->signer_info_count,&signed_data_content);
                }
                hpkcs7_encoded_items_free(items,signed_data->signer_info_count);
                hfree(items);
            }
        }
    }
    hpkcs7_buffer_t signed_data_sequence;
    hpkcs7_buffer_init(&signed_data_sequence);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(&signed_data_sequence,0x30,signed_data_content.data,signed_data_content.length);
    }
    hpkcs7_buffer_free(&signed_data_content);
    hpkcs7_buffer_t content_info_content;
    hpkcs7_buffer_init(&content_info_content);
    if(status==HPKCS7_OK)
    {
        size_t oid_length=0;
        const uint8_t *oid=hpkcs7_internal_oid_signed_data(&oid_length);
        status=hpkcs7_buffer_append_oid(&content_info_content,oid,oid_length);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(&content_info_content,0xA0,signed_data_sequence.data,signed_data_sequence.length);
    }
    hpkcs7_buffer_free(&signed_data_sequence);
    hpkcs7_buffer_t encoded;
    hpkcs7_buffer_init(&encoded);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(&encoded,0x30,content_info_content.data,content_info_content.length);
    }
    hpkcs7_buffer_free(&content_info_content);
    if((status==HPKCS7_OK) && (encoded.length>effective.max_input_length))
    {
        status=HPKCS7_ERROR_TOO_LARGE;
    }
    if(status!=HPKCS7_OK)
    {
        hpkcs7_buffer_free(&encoded);
        return status;
    }
    *output_length=encoded.length;
    if(output==NULL)
    {
        hpkcs7_buffer_free(&encoded);
        return HPKCS7_OK;
    }
    if(output_capacity<encoded.length)
    {
        hpkcs7_buffer_free(&encoded);
        return HPKCS7_ERROR_BUFFER_TOO_SMALL;
    }
    memcpy(output,encoded.data,encoded.length);
    hpkcs7_buffer_free(&encoded);
    return HPKCS7_OK;
}
