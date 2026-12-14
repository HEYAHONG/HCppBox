/*
 * hbox 单元测试
 * hx509对HSS/LMS(RFC 8554/RFC 8708)证书、CRL与公钥验签的支持测试。
 *
 * 由于本机OpenSSL不包含LMS实现,测试使用hcrypto的hlms/hhss接口由固定种子
 * 生成密钥,并手工构造最小DER向量;签名编码同时覆盖RFC 8708的HSS格式和
 * OpenSSL使用的单层LMS格式。测试运行时不依赖openssl可执行文件。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"

static const uint8_t hx509_lms_test_oid_hss_lms[] =
{
    0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x03,0x11
};
static const uint8_t hx509_lms_test_oid_ed25519[] = {0x2B,0x65,0x70};

static const uint8_t hx509_lms_test_seed[32] =
{
    0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,
    0x08,0x09,0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,
    0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,
    0x18,0x19,0x1A,0x1B,0x1C,0x1D,0x1E,0x1F
};
static const uint8_t hx509_lms_test_identifier[16] =
{
    0x20,0x21,0x22,0x23,0x24,0x25,0x26,0x27,
    0x28,0x29,0x2A,0x2B,0x2C,0x2D,0x2E,0x2F
};
static const uint8_t hx509_lms_test_randomizer[32] =
{
    0x40,0x41,0x42,0x43,0x44,0x45,0x46,0x47,
    0x48,0x49,0x4A,0x4B,0x4C,0x4D,0x4E,0x4F,
    0x50,0x51,0x52,0x53,0x54,0x55,0x56,0x57,
    0x58,0x59,0x5A,0x5B,0x5C,0x5D,0x5E,0x5F
};

#define HX509_LMS_TEST_LMS_TYPE HLMS_LMS_TYPE_SHA256_M32_H5
#define HX509_LMS_TEST_OTS_TYPE HLMS_LMOTS_TYPE_SHA256_N32_W4

#define HX509_LMS_TEST_LMS_PUBLIC_KEY_SIZE 56
#define HX509_LMS_TEST_LMS_PRIVATE_KEY_SIZE 52
#define HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE 60
#define HX509_LMS_TEST_HSS_PRIVATE_KEY_SIZE 64

static void hx509_lms_test_store_u32(uint8_t *output,uint32_t value)
{
    output[0]=(uint8_t)(value>>24);
    output[1]=(uint8_t)(value>>16);
    output[2]=(uint8_t)(value>>8);
    output[3]=(uint8_t)value;
}

static uint32_t hx509_lms_test_load_u32(const uint8_t *input)
{
    return ((uint32_t)input[0]<<24)|((uint32_t)input[1]<<16)|((uint32_t)input[2]<<8)|(uint32_t)input[3];
}

/*
 * 解析HSS私钥内部编码,返回底层(叶)签名的叶序号q。
 */
static bool hx509_lms_test_hss_leaf(const uint8_t *private_key,size_t private_key_length,uint32_t *leaf)
{
    if((private_key==NULL) || (leaf==NULL) || (private_key_length<4))
    {
        return false;
    }
    size_t levels=hx509_lms_test_load_u32(private_key);
    if((levels==0) || (levels>HLMS_MAX_LEVELS))
    {
        return false;
    }
    size_t offset=4;
    for(size_t i=0; i<levels; i++)
    {
        if((offset+8)>private_key_length)
        {
            return false;
        }
        hlms_params_t params;
        if(!hlms_params_init(&params,hx509_lms_test_load_u32(&private_key[offset]),hx509_lms_test_load_u32(&private_key[offset+4])))
        {
            return false;
        }
        size_t public_key_size=hlms_public_key_size(&params);
        if(public_key_size<24)
        {
            return false;
        }
        size_t record_length=8+(public_key_size-24)+16+4;
        if((offset+record_length)>private_key_length)
        {
            return false;
        }
        offset+=record_length;
    }
    *leaf=hx509_lms_test_load_u32(&private_key[offset-4]);
    return true;
}

static bool hx509_lms_test_make_keys(uint8_t *hss_public_key,size_t hss_public_key_length,uint8_t *hss_private_key,size_t hss_private_key_length,uint8_t *lms_private_key,size_t lms_private_key_length)
{
    hlms_params_t params;
    if(!hlms_params_init(&params,HX509_LMS_TEST_LMS_TYPE,HX509_LMS_TEST_OTS_TYPE))
    {
        return false;
    }
    if((hss_public_key_length!=HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE)
            || (hss_private_key_length!=HX509_LMS_TEST_HSS_PRIVATE_KEY_SIZE)
            || (lms_private_key_length!=HX509_LMS_TEST_LMS_PRIVATE_KEY_SIZE))
    {
        return false;
    }
    uint8_t lms_public_key[HX509_LMS_TEST_LMS_PUBLIC_KEY_SIZE];
    if(!hlms_keypair_derand(&params,lms_public_key,sizeof(lms_public_key),lms_private_key,lms_private_key_length,hx509_lms_test_seed,hx509_lms_test_identifier))
    {
        return false;
    }
    hx509_lms_test_store_u32(hss_public_key,1);
    memcpy(hss_public_key+4,lms_public_key,sizeof(lms_public_key));

    size_t offset=0;
    hx509_lms_test_store_u32(&hss_private_key[offset],1);
    offset+=4;
    hx509_lms_test_store_u32(&hss_private_key[offset],HX509_LMS_TEST_LMS_TYPE);
    offset+=4;
    hx509_lms_test_store_u32(&hss_private_key[offset],HX509_LMS_TEST_OTS_TYPE);
    offset+=4;
    memcpy(&hss_private_key[offset],hx509_lms_test_seed,sizeof(hx509_lms_test_seed));
    offset+=sizeof(hx509_lms_test_seed);
    memcpy(&hss_private_key[offset],hx509_lms_test_identifier,sizeof(hx509_lms_test_identifier));
    offset+=sizeof(hx509_lms_test_identifier);
    hx509_lms_test_store_u32(&hss_private_key[offset],0);
    offset+=4;
    return offset==hss_private_key_length;
}

static size_t hx509_lms_test_der_length_size(size_t length)
{
    if(length<128)
    {
        return 1;
    }
    if(length<256)
    {
        return 2;
    }
    return 3;
}

static size_t hx509_lms_test_der_write_length(uint8_t *output,size_t length)
{
    if(length<128)
    {
        output[0]=(uint8_t)length;
        return 1;
    }
    if(length<256)
    {
        output[0]=0x81;
        output[1]=(uint8_t)length;
        return 2;
    }
    output[0]=0x82;
    output[1]=(uint8_t)(length>>8);
    output[2]=(uint8_t)length;
    return 3;
}

static size_t hx509_lms_test_der_wrap(uint8_t *output,size_t capacity,uint8_t tag,const uint8_t *content,size_t content_length)
{
    size_t total_length=1+hx509_lms_test_der_length_size(content_length)+content_length;
    if(total_length>capacity)
    {
        return 0;
    }
    output[0]=tag;
    size_t offset=1+hx509_lms_test_der_write_length(&output[1],content_length);
    if(content_length>0)
    {
        memcpy(&output[offset],content,content_length);
    }
    return total_length;
}

static size_t hx509_lms_test_der_oid(uint8_t *output,size_t capacity,const uint8_t *oid,size_t oid_length)
{
    return hx509_lms_test_der_wrap(output,capacity,0x06,oid,oid_length);
}

static size_t hx509_lms_test_der_algorithm_identifier(uint8_t *output,size_t capacity,const uint8_t *oid,size_t oid_length)
{
    uint8_t oid_tlv[64];
    size_t oid_tlv_length=hx509_lms_test_der_oid(oid_tlv,sizeof(oid_tlv),oid,oid_length);
    if(oid_tlv_length==0)
    {
        return 0;
    }
    return hx509_lms_test_der_wrap(output,capacity,0x30,oid_tlv,oid_tlv_length);
}

static size_t hx509_lms_test_der_algorithm_identifier_with_null(uint8_t *output,size_t capacity,const uint8_t *oid,size_t oid_length)
{
    uint8_t oid_tlv[64];
    size_t oid_tlv_length=hx509_lms_test_der_oid(oid_tlv,sizeof(oid_tlv),oid,oid_length);
    if(oid_tlv_length==0 || (oid_tlv_length+2)>sizeof(oid_tlv))
    {
        return 0;
    }
    oid_tlv[oid_tlv_length++]=0x05;
    oid_tlv[oid_tlv_length++]=0x00;
    return hx509_lms_test_der_wrap(output,capacity,0x30,oid_tlv,oid_tlv_length);
}

static size_t hx509_lms_test_der_bit_string(uint8_t *output,size_t capacity,const uint8_t *value,size_t value_length)
{
    size_t content_length=value_length+1;
    size_t total_length=1+hx509_lms_test_der_length_size(content_length)+content_length;
    if(total_length>capacity)
    {
        return 0;
    }
    size_t offset=0;
    output[offset++]=0x03;
    offset+=hx509_lms_test_der_write_length(&output[offset],content_length);
    output[offset++]=0x00;
    memcpy(&output[offset],value,value_length);
    offset+=value_length;
    return offset;
}

static size_t hx509_lms_test_der_spki(uint8_t *output,size_t capacity,const uint8_t *oid,size_t oid_length,const uint8_t *public_key,size_t public_key_length)
{
    uint8_t algorithm[64];
    size_t algorithm_length=hx509_lms_test_der_algorithm_identifier(algorithm,sizeof(algorithm),oid,oid_length);
    if(algorithm_length==0)
    {
        return 0;
    }
    size_t content_capacity=capacity;
    if(content_capacity<(algorithm_length+1+hx509_lms_test_der_length_size(public_key_length+1)+public_key_length+1))
    {
        return 0;
    }
    uint8_t *content=(uint8_t *)hmalloc(content_capacity);
    if(content==NULL)
    {
        return 0;
    }
    memcpy(content,algorithm,algorithm_length);
    size_t bit_string_length=hx509_lms_test_der_bit_string(&content[algorithm_length],content_capacity-algorithm_length,public_key,public_key_length);
    size_t content_length=bit_string_length?algorithm_length+bit_string_length:0;
    size_t total_length=0;
    if(content_length>0)
    {
        total_length=hx509_lms_test_der_wrap(output,capacity,0x30,content,content_length);
    }
    hfree(content);
    return total_length;
}

static size_t hx509_lms_test_der_validity(uint8_t *output,size_t capacity)
{
    uint8_t not_before[32];
    uint8_t not_after[32];
    size_t not_before_length=hx509_lms_test_der_wrap(not_before,sizeof(not_before),0x17,(const uint8_t *)"260101000000Z",13);
    size_t not_after_length=hx509_lms_test_der_wrap(not_after,sizeof(not_after),0x17,(const uint8_t *)"300101000000Z",13);
    if(not_before_length==0 || not_after_length==0)
    {
        return 0;
    }
    uint8_t content[64];
    memcpy(content,not_before,not_before_length);
    memcpy(&content[not_before_length],not_after,not_after_length);
    return hx509_lms_test_der_wrap(output,capacity,0x30,content,not_before_length+not_after_length);
}

static size_t hx509_lms_test_der_tbs(uint8_t *output,size_t capacity,const uint8_t *signature_oid,size_t signature_oid_length,const uint8_t *spki,size_t spki_length)
{
    uint8_t version_integer[8];
    uint8_t version[16];
    size_t version_integer_length=hx509_lms_test_der_wrap(version_integer,sizeof(version_integer),0x02,(const uint8_t *)"\x02",1);
    if(version_integer_length==0)
    {
        return 0;
    }
    size_t version_length=hx509_lms_test_der_wrap(version,sizeof(version),0xA0,version_integer,version_integer_length);
    uint8_t serial[8];
    size_t serial_length=hx509_lms_test_der_wrap(serial,sizeof(serial),0x02,(const uint8_t *)"\x01",1);
    uint8_t algorithm[64];
    size_t algorithm_length=hx509_lms_test_der_algorithm_identifier(algorithm,sizeof(algorithm),signature_oid,signature_oid_length);
    uint8_t issuer[8];
    size_t issuer_length=hx509_lms_test_der_wrap(issuer,sizeof(issuer),0x30,NULL,0);
    uint8_t subject[8];
    size_t subject_length=hx509_lms_test_der_wrap(subject,sizeof(subject),0x30,NULL,0);
    uint8_t validity[64];
    size_t validity_length=hx509_lms_test_der_validity(validity,sizeof(validity));
    if((version_length==0) || (serial_length==0) || (algorithm_length==0)
            || (issuer_length==0) || (subject_length==0) || (validity_length==0))
    {
        return 0;
    }
    size_t content_length=version_length+serial_length+algorithm_length+issuer_length+validity_length+subject_length+spki_length;
    if(content_length>capacity)
    {
        return 0;
    }
    uint8_t *content=(uint8_t *)hmalloc(content_length);
    if(content==NULL)
    {
        return 0;
    }
    size_t offset=0;
    memcpy(&content[offset],version,version_length); offset+=version_length;
    memcpy(&content[offset],serial,serial_length); offset+=serial_length;
    memcpy(&content[offset],algorithm,algorithm_length); offset+=algorithm_length;
    memcpy(&content[offset],issuer,issuer_length); offset+=issuer_length;
    memcpy(&content[offset],validity,validity_length); offset+=validity_length;
    memcpy(&content[offset],subject,subject_length); offset+=subject_length;
    memcpy(&content[offset],spki,spki_length); offset+=spki_length;
    size_t total_length=hx509_lms_test_der_wrap(output,capacity,0x30,content,offset);
    hfree(content);
    return total_length;
}

static size_t hx509_lms_test_der_certificate(uint8_t *output,size_t capacity,const uint8_t *tbs,size_t tbs_length,const uint8_t *signature_oid,size_t signature_oid_length,const uint8_t *signature,size_t signature_length)
{
    uint8_t algorithm[64];
    size_t algorithm_length=hx509_lms_test_der_algorithm_identifier(algorithm,sizeof(algorithm),signature_oid,signature_oid_length);
    if(algorithm_length==0)
    {
        return 0;
    }
    size_t content_length=tbs_length+algorithm_length+1+hx509_lms_test_der_length_size(signature_length+1)+signature_length+1;
    if(content_length>capacity)
    {
        return 0;
    }
    uint8_t *content=(uint8_t *)hmalloc(content_length);
    if(content==NULL)
    {
        return 0;
    }
    memcpy(content,tbs,tbs_length);
    size_t offset=tbs_length;
    memcpy(&content[offset],algorithm,algorithm_length);
    offset+=algorithm_length;
    size_t bit_string_length=hx509_lms_test_der_bit_string(&content[offset],content_length-offset,signature,signature_length);
    if(bit_string_length==0)
    {
        hfree(content);
        return 0;
    }
    offset+=bit_string_length;
    size_t total_length=hx509_lms_test_der_wrap(output,capacity,0x30,content,offset);
    hfree(content);
    return total_length;
}

static size_t hx509_lms_test_der_crl(uint8_t *output,size_t capacity,const uint8_t *tbs,size_t tbs_length,const uint8_t *signature_oid,size_t signature_oid_length,const uint8_t *signature,size_t signature_length)
{
    /*
     * CRL与Certificate的外部结构相同,复用证书编码。
     */
    return hx509_lms_test_der_certificate(output,capacity,tbs,tbs_length,signature_oid,signature_oid_length,signature,signature_length);
}

static size_t hx509_lms_test_der_crl_tbs(uint8_t *output,size_t capacity,const uint8_t *signature_oid,size_t signature_oid_length)
{
    uint8_t version_integer[8];
    size_t version_integer_length=hx509_lms_test_der_wrap(version_integer,sizeof(version_integer),0x02,(const uint8_t *)"\x01",1);
    uint8_t algorithm[64];
    size_t algorithm_length=hx509_lms_test_der_algorithm_identifier(algorithm,sizeof(algorithm),signature_oid,signature_oid_length);
    uint8_t issuer[8];
    size_t issuer_length=hx509_lms_test_der_wrap(issuer,sizeof(issuer),0x30,NULL,0);
    uint8_t this_update[32];
    size_t this_update_length=hx509_lms_test_der_wrap(this_update,sizeof(this_update),0x17,(const uint8_t *)"260101000000Z",13);
    uint8_t next_update[32];
    size_t next_update_length=hx509_lms_test_der_wrap(next_update,sizeof(next_update),0x17,(const uint8_t *)"290101000000Z",13);
    if((version_integer_length==0) || (algorithm_length==0) || (issuer_length==0)
            || (this_update_length==0) || (next_update_length==0))
    {
        return 0;
    }
    size_t content_length=version_integer_length+algorithm_length+issuer_length+this_update_length+next_update_length;
    if(content_length>capacity)
    {
        return 0;
    }
    uint8_t *content=(uint8_t *)hmalloc(content_length);
    if(content==NULL)
    {
        return 0;
    }
    size_t offset=0;
    memcpy(&content[offset],version_integer,version_integer_length); offset+=version_integer_length;
    memcpy(&content[offset],algorithm,algorithm_length); offset+=algorithm_length;
    memcpy(&content[offset],issuer,issuer_length); offset+=issuer_length;
    memcpy(&content[offset],this_update,this_update_length); offset+=this_update_length;
    memcpy(&content[offset],next_update,next_update_length); offset+=next_update_length;
    size_t total_length=hx509_lms_test_der_wrap(output,capacity,0x30,content,offset);
    hfree(content);
    return total_length;
}

static bool hx509_lms_test_sign_hss(const uint8_t *tbs,size_t tbs_length,uint8_t *hss_private_key,uint8_t *signature,size_t *signature_length)
{
    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    key.hss_private_key=hss_private_key;
    key.hss_private_key_length=HX509_LMS_TEST_HSS_PRIVATE_KEY_SIZE;
    return hx509_tbs_sign_stateful(HX509_SIGNATURE_ALGORITHM_HSS_LMS,tbs,tbs_length,&key,signature,signature_length);
}

static bool hx509_lms_test_sign_lms(const uint8_t *tbs,size_t tbs_length,uint8_t *lms_private_key,uint8_t *signature,size_t *signature_length)
{
    hlms_params_t params;
    if(!hlms_params_init(&params,HX509_LMS_TEST_LMS_TYPE,HX509_LMS_TEST_OTS_TYPE))
    {
        return false;
    }
    size_t expected=hlms_signature_size(&params);
    if((expected==0) || (*signature_length<expected))
    {
        return false;
    }
    if(!hlms_sign_derand(&params,signature,expected,tbs,tbs_length,lms_private_key,HX509_LMS_TEST_LMS_PRIVATE_KEY_SIZE,hx509_lms_test_randomizer))
    {
        return false;
    }
    *signature_length=expected;
    return true;
}

static bool hx509_lms_test_oid_mapping(const uint8_t *certificate,size_t certificate_length,const uint8_t *spki,size_t spki_length)
{
    bool ok=true;
    ok = ok && (hx509_signature_algorithm_get(certificate,certificate_length)==HX509_SIGNATURE_ALGORITHM_HSS_LMS);
    ok = ok && (hx509_signature_digest_get(certificate,certificate_length)==HX509_DIGEST_ALGORITHM_NONE);
    ok = ok && hx509_certificate_verify_self(certificate,certificate_length);
    ok = ok && hx509_certificate_verify(certificate,certificate_length,spki,spki_length);

    uint8_t *patched=(uint8_t *)hmalloc(certificate_length);
    bool patched_ok=(patched!=NULL);
    if(patched_ok)
    {
        memcpy(patched,certificate,certificate_length);
        size_t oid_offset=certificate_length;
        for(size_t i=0; (i+sizeof(hx509_lms_test_oid_hss_lms))<=certificate_length; i++)
        {
            if(memcmp(&patched[i],hx509_lms_test_oid_hss_lms,sizeof(hx509_lms_test_oid_hss_lms))==0)
            {
                oid_offset=i;
            }
        }
        patched_ok = (oid_offset<certificate_length);
        if(patched_ok)
        {
            patched[oid_offset+sizeof(hx509_lms_test_oid_hss_lms)-1]=0x00;
            patched_ok = (hx509_signature_algorithm_get(patched,certificate_length)==HX509_SIGNATURE_ALGORITHM_UNKNOWN)
                         && !hx509_certificate_verify_self(patched,certificate_length);
        }
        hfree(patched);
    }
    ok = ok && patched_ok;
    printf("hx509 lms oid mapping: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hx509_lms_test_public_key_verify(const uint8_t *spki,size_t spki_length,const uint8_t *algorithm,size_t algorithm_length,const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length)
{
    bool ok=true;
    ok = ok && hx509_public_key_verify(spki,spki_length,algorithm,algorithm_length,signature,signature_length,message,message_length);

    /*
     * 负样本:篡改签名、消息与公钥。
     */
    uint8_t *tampered=(uint8_t *)hmalloc(signature_length);
    bool tampered_ok=(tampered!=NULL);
    if(tampered_ok)
    {
        memcpy(tampered,signature,signature_length);
        tampered[0]^=0x01;
        tampered_ok = !hx509_public_key_verify(spki,spki_length,algorithm,algorithm_length,tampered,signature_length,message,message_length);
        hfree(tampered);
    }
    ok = ok && tampered_ok;

    uint8_t *tampered_message=(uint8_t *)hmalloc(message_length);
    bool tampered_message_ok=(tampered_message!=NULL);
    if(tampered_message_ok)
    {
        memcpy(tampered_message,message,message_length);
        tampered_message[0]^=0x01;
        tampered_message_ok = !hx509_public_key_verify(spki,spki_length,algorithm,algorithm_length,signature,signature_length,tampered_message,message_length);
        hfree(tampered_message);
    }
    ok = ok && tampered_message_ok;

    uint8_t *tampered_spki=(uint8_t *)hmalloc(spki_length);
    bool tampered_spki_ok=(tampered_spki!=NULL);
    if(tampered_spki_ok)
    {
        memcpy(tampered_spki,spki,spki_length);
        tampered_spki[spki_length-1]^=0x01;
        tampered_spki_ok = !hx509_public_key_verify(tampered_spki,spki_length,algorithm,algorithm_length,signature,signature_length,message,message_length);
        memcpy(tampered_spki,spki,spki_length);
        tampered_spki_ok = tampered_spki_ok
                           && !hx509_public_key_verify(tampered_spki,spki_length-1,algorithm,algorithm_length,signature,signature_length,message,message_length);
        hfree(tampered_spki);
    }
    ok = ok && tampered_spki_ok;

    /*
     * 负样本:签名长度错误。
     */
    ok = ok && !hx509_public_key_verify(spki,spki_length,algorithm,algorithm_length,signature,signature_length-1,message,message_length);
    uint8_t *long_signature=(uint8_t *)hmalloc(signature_length+1);
    bool long_signature_ok=(long_signature!=NULL);
    if(long_signature_ok)
    {
        memcpy(long_signature,signature,signature_length);
        long_signature[signature_length]=0x00;
        long_signature_ok = !hx509_public_key_verify(spki,spki_length,algorithm,algorithm_length,long_signature,signature_length+1,message,message_length);
        hfree(long_signature);
    }
    ok = ok && long_signature_ok;

    /*
     * 负样本:算法与密钥不匹配、参数存在。
     */
    uint8_t other_algorithm[64];
    size_t other_algorithm_length=hx509_lms_test_der_algorithm_identifier(other_algorithm,sizeof(other_algorithm),hx509_lms_test_oid_ed25519,sizeof(hx509_lms_test_oid_ed25519));
    ok = ok && (other_algorithm_length>0)
         && !hx509_public_key_verify(spki,spki_length,other_algorithm,other_algorithm_length,signature,signature_length,message,message_length);
    uint8_t null_algorithm[64];
    size_t null_algorithm_length=hx509_lms_test_der_algorithm_identifier_with_null(null_algorithm,sizeof(null_algorithm),hx509_lms_test_oid_hss_lms,sizeof(hx509_lms_test_oid_hss_lms));
    ok = ok && (null_algorithm_length>0)
         && !hx509_public_key_verify(spki,spki_length,null_algorithm,null_algorithm_length,signature,signature_length,message,message_length);

    printf("hx509 lms public key verify: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hx509_lms_test_hss_certificate(const uint8_t *hss_public_key,uint8_t *hss_private_key,const uint8_t *message,size_t message_length)
{
    bool ok=true;
    const uint8_t *oid=hx509_lms_test_oid_hss_lms;
    size_t oid_length=sizeof(hx509_lms_test_oid_hss_lms);
    uint8_t spki[512];
    size_t spki_length=hx509_lms_test_der_spki(spki,sizeof(spki),oid,oid_length,hss_public_key,HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE);
    uint8_t tbs[512];
    size_t tbs_length=hx509_lms_test_der_tbs(tbs,sizeof(tbs),oid,oid_length,spki,spki_length);
    uint8_t signature[4096];
    size_t signature_length=sizeof(signature);
    ok = ok && (spki_length>0) && (tbs_length>0);
    ok = ok && hx509_lms_test_sign_hss(tbs,tbs_length,hss_private_key,signature,&signature_length);
    uint8_t certificate[8192];
    size_t certificate_length=0;
    if(ok)
    {
        certificate_length=hx509_lms_test_der_certificate(certificate,sizeof(certificate),tbs,tbs_length,oid,oid_length,signature,signature_length);
        ok = (certificate_length>0);
    }
    ok = ok && hx509_certificate_verify_self(certificate,certificate_length);
    ok = ok && hx509_certificate_verify(certificate,certificate_length,spki,spki_length);

    /*
     * 交叉验证:同一公钥/签名直接由hhss_verify验证。
     */
    ok = ok && hhss_verify(signature,signature_length,tbs,tbs_length,hss_public_key,HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE);

    /*
     * 负样本:篡改证书签名与TBS。
     */
    uint8_t *tampered=(uint8_t *)hmalloc(certificate_length);
    bool tampered_ok=(tampered!=NULL);
    if(tampered_ok)
    {
        memcpy(tampered,certificate,certificate_length);
        tampered[certificate_length-1]^=0x01;
        tampered_ok = !hx509_certificate_verify_self(tampered,certificate_length);
        hfree(tampered);
    }
    ok = ok && tampered_ok;
    uint8_t *tampered_tbs=(uint8_t *)hmalloc(certificate_length);
    bool tampered_tbs_ok=(tampered_tbs!=NULL);
    if(tampered_tbs_ok)
    {
        memcpy(tampered_tbs,certificate,certificate_length);
        /*
         * TBS中的签名算法OID位于证书内部,篡改其最后一个字节。
         */
        size_t oid_offset=0;
        for(size_t i=0; (i+oid_length)<=tbs_length; i++)
        {
            if(memcmp(&tampered_tbs[i],oid,oid_length)==0)
            {
                oid_offset=i;
                break;
            }
        }
        tampered_tbs_ok = (oid_offset>0);
        if(tampered_tbs_ok)
        {
            tampered_tbs[oid_offset+oid_length-1]^=0x01;
            tampered_tbs_ok = !hx509_certificate_verify_self(tampered_tbs,certificate_length);
        }
        hfree(tampered_tbs);
    }
    ok = ok && tampered_tbs_ok;

    /*
     * 负样本:私钥长度错误、签名字节不足、算法与密钥不匹配。
     * 旧接口对HSS/LMS必须失败,且任何失败的签名都不能推进叶序号。
     */
    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    key.hss_private_key=hss_private_key;
    key.hss_private_key_length=HX509_LMS_TEST_HSS_PRIVATE_KEY_SIZE;
    uint32_t leaf_before=0;
    uint32_t leaf_after=0;
    ok = ok && hx509_lms_test_hss_leaf(hss_private_key,HX509_LMS_TEST_HSS_PRIVATE_KEY_SIZE,&leaf_before);
    uint8_t small_signature[4096];
    size_t small_signature_length=16;
    ok = ok && !hx509_tbs_sign_stateful(HX509_SIGNATURE_ALGORITHM_HSS_LMS,tbs,tbs_length,&key,small_signature,&small_signature_length);
    ok = ok && hx509_lms_test_hss_leaf(hss_private_key,HX509_LMS_TEST_HSS_PRIVATE_KEY_SIZE,&leaf_after) && (leaf_after==leaf_before);
    size_t legacy_signature_length=sizeof(signature);
    ok = ok && !hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_HSS_LMS,tbs,tbs_length,&key,signature,&legacy_signature_length);
    ok = ok && hx509_lms_test_hss_leaf(hss_private_key,HX509_LMS_TEST_HSS_PRIVATE_KEY_SIZE,&leaf_after) && (leaf_after==leaf_before);
    hx509_private_key_t wrong_key=key;
    wrong_key.hss_private_key_length--;
    size_t wrong_key_signature_length=sizeof(signature);
    ok = ok && !hx509_tbs_sign_stateful(HX509_SIGNATURE_ALGORITHM_HSS_LMS,tbs,tbs_length,&wrong_key,signature,&wrong_key_signature_length);
    ok = ok && hx509_lms_test_hss_leaf(hss_private_key,HX509_LMS_TEST_HSS_PRIVATE_KEY_SIZE,&leaf_after) && (leaf_after==leaf_before);
    size_t mismatch_signature_length=sizeof(signature);
    ok = ok && !hx509_tbs_sign_stateful(HX509_SIGNATURE_ALGORITHM_RSA_SHA256,tbs,tbs_length,&key,signature,&mismatch_signature_length);
    hx509_private_key_t empty_key;
    memset(&empty_key,0,sizeof(empty_key));
    size_t empty_signature_length=sizeof(signature);
    ok = ok && !hx509_tbs_sign_stateful(HX509_SIGNATURE_ALGORITHM_HSS_LMS,tbs,tbs_length,&empty_key,signature,&empty_signature_length);
    ok = ok && hx509_lms_test_hss_leaf(hss_private_key,HX509_LMS_TEST_HSS_PRIVATE_KEY_SIZE,&leaf_after) && (leaf_after==leaf_before);
    ok = hx509_lms_test_oid_mapping(certificate,certificate_length,spki,spki_length) && ok;

    printf("hx509 lms hss certificate: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hx509_lms_test_openssl_certificate(const uint8_t *hss_public_key,uint8_t *lms_private_key,const uint8_t *message,size_t message_length)
{
    bool ok=true;
    const uint8_t *oid=hx509_lms_test_oid_hss_lms;
    size_t oid_length=sizeof(hx509_lms_test_oid_hss_lms);
    uint8_t spki[512];
    size_t spki_length=hx509_lms_test_der_spki(spki,sizeof(spki),oid,oid_length,hss_public_key,HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE);
    uint8_t tbs[512];
    size_t tbs_length=hx509_lms_test_der_tbs(tbs,sizeof(tbs),oid,oid_length,spki,spki_length);
    uint8_t signature[4096];
    size_t signature_length=sizeof(signature);
    ok = ok && (spki_length>0) && (tbs_length>0);
    ok = ok && hx509_lms_test_sign_lms(tbs,tbs_length,lms_private_key,signature,&signature_length);
    uint8_t certificate[8192];
    size_t certificate_length=0;
    if(ok)
    {
        certificate_length=hx509_lms_test_der_certificate(certificate,sizeof(certificate),tbs,tbs_length,oid,oid_length,signature,signature_length);
        ok = (certificate_length>0);
    }
    ok = ok && hx509_certificate_verify_self(certificate,certificate_length);
    ok = ok && hx509_certificate_verify(certificate,certificate_length,spki,spki_length);

    /*
     * 交叉验证:OpenSSL使用的原始LMS签名由hlms_verify直接验证。
     */
    hlms_params_t params;
    ok = ok && hlms_params_init(&params,HX509_LMS_TEST_LMS_TYPE,HX509_LMS_TEST_OTS_TYPE);
    ok = ok && hlms_verify(signature,signature_length,tbs,tbs_length,hss_public_key+4,HX509_LMS_TEST_LMS_PUBLIC_KEY_SIZE);

    /*
     * 同时验证仅含LMS公钥(无层数前缀)的公钥编码。
     */
    uint8_t bare_spki[512];
    size_t bare_spki_length=hx509_lms_test_der_spki(bare_spki,sizeof(bare_spki),oid,oid_length,hss_public_key+4,HX509_LMS_TEST_LMS_PUBLIC_KEY_SIZE);
    uint8_t algorithm[64];
    size_t algorithm_length=hx509_lms_test_der_algorithm_identifier(algorithm,sizeof(algorithm),oid,oid_length);
    ok = ok && (bare_spki_length>0) && (algorithm_length>0)
         && hx509_public_key_verify(bare_spki,bare_spki_length,algorithm,algorithm_length,signature,signature_length,tbs,tbs_length);

    printf("hx509 lms openssl certificate: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hx509_lms_test_crl(const uint8_t *hss_public_key,uint8_t *hss_private_key)
{
    bool ok=true;
    const uint8_t *oid=hx509_lms_test_oid_hss_lms;
    size_t oid_length=sizeof(hx509_lms_test_oid_hss_lms);
    uint8_t spki[512];
    size_t spki_length=hx509_lms_test_der_spki(spki,sizeof(spki),oid,oid_length,hss_public_key,HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE);
    uint8_t tbs[512];
    size_t tbs_length=hx509_lms_test_der_crl_tbs(tbs,sizeof(tbs),oid,oid_length);
    uint8_t signature[4096];
    size_t signature_length=sizeof(signature);
    ok = ok && (spki_length>0) && (tbs_length>0);
    ok = ok && hx509_lms_test_sign_hss(tbs,tbs_length,hss_private_key,signature,&signature_length);
    uint8_t crl[8192];
    size_t crl_length=0;
    if(ok)
    {
        crl_length=hx509_lms_test_der_crl(crl,sizeof(crl),tbs,tbs_length,oid,oid_length,signature,signature_length);
        ok = (crl_length>0);
    }
    uint8_t certificate[512];
    size_t certificate_length=hx509_lms_test_der_tbs(certificate,sizeof(certificate),oid,oid_length,spki,spki_length);
    /*
     * 证书仅用于提取序列号与issuer,外层结构需完整。
     */
    uint8_t certificate_der[8192];
    size_t certificate_der_length=0;
    if(certificate_length>0)
    {
        certificate_der_length=hx509_lms_test_der_certificate(certificate_der,sizeof(certificate_der),certificate,certificate_length,oid,oid_length,signature,signature_length);
    }
    ok = ok && (certificate_der_length>0);
    /*
     * 固定验证时间:2027-01-01 00:00:00 UTC。
     */
    if(ok)
    {
        bool revoked=true;
        ok = hx509_certificate_check_crl_at(certificate_der,certificate_der_length,crl,crl_length,spki,spki_length,1798761600,&revoked)
             && (!revoked);
    }
    uint8_t *tampered=(uint8_t *)hmalloc(crl_length);
    bool tampered_ok=(tampered!=NULL);
    if(tampered_ok)
    {
        memcpy(tampered,crl,crl_length);
        tampered[crl_length-1]^=0x01;
        bool revoked=true;
        tampered_ok = !hx509_certificate_check_crl_at(certificate_der,certificate_der_length,tampered,crl_length,spki,spki_length,1798761600,&revoked);
        hfree(tampered);
    }
    ok = ok && tampered_ok;
    printf("hx509 lms crl: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hx509_lms_test_negative_public_keys(const uint8_t *hss_public_key,const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length)
{
    bool ok=true;
    const uint8_t *oid=hx509_lms_test_oid_hss_lms;
    size_t oid_length=sizeof(hx509_lms_test_oid_hss_lms);
    uint8_t algorithm[64];
    size_t algorithm_length=hx509_lms_test_der_algorithm_identifier(algorithm,sizeof(algorithm),oid,oid_length);
    ok = ok && (algorithm_length>0);

    uint8_t spki[512];
    size_t spki_length=hx509_lms_test_der_spki(spki,sizeof(spki),oid,oid_length,hss_public_key,HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE);
    ok = ok && (spki_length>0);

    /*
     * 错误层数(u32 L=2)必须失败。
     */
    uint8_t bad_levels[HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE];
    memcpy(bad_levels,hss_public_key,sizeof(bad_levels));
    hx509_lms_test_store_u32(bad_levels,2);
    uint8_t bad_levels_spki[512];
    size_t bad_levels_spki_length=hx509_lms_test_der_spki(bad_levels_spki,sizeof(bad_levels_spki),oid,oid_length,bad_levels,sizeof(bad_levels));
    ok = ok && (bad_levels_spki_length>0)
         && !hx509_public_key_verify(bad_levels_spki,bad_levels_spki_length,algorithm,algorithm_length,signature,signature_length,message,message_length);

    /*
     * 错误LMS类型必须失败。
     */
    uint8_t bad_type[HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE];
    memcpy(bad_type,hss_public_key,sizeof(bad_type));
    hx509_lms_test_store_u32(&bad_type[4],0x7FFFFFFF);
    uint8_t bad_type_spki[512];
    size_t bad_type_spki_length=hx509_lms_test_der_spki(bad_type_spki,sizeof(bad_type_spki),oid,oid_length,bad_type,sizeof(bad_type));
    ok = ok && (bad_type_spki_length>0)
         && !hx509_public_key_verify(bad_type_spki,bad_type_spki_length,algorithm,algorithm_length,signature,signature_length,message,message_length);

    /*
     * 公钥长度错误:截短与追加。
     */
    uint8_t short_public_key[HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE-1];
    memcpy(short_public_key,hss_public_key,sizeof(short_public_key));
    uint8_t short_spki[512];
    size_t short_spki_length=hx509_lms_test_der_spki(short_spki,sizeof(short_spki),oid,oid_length,short_public_key,sizeof(short_public_key));
    ok = ok && (short_spki_length>0)
         && !hx509_public_key_verify(short_spki,short_spki_length,algorithm,algorithm_length,signature,signature_length,message,message_length);
    uint8_t long_public_key[HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE+1];
    memcpy(long_public_key,hss_public_key,HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE);
    long_public_key[HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE]=0;
    uint8_t long_spki[512];
    size_t long_spki_length=hx509_lms_test_der_spki(long_spki,sizeof(long_spki),oid,oid_length,long_public_key,sizeof(long_public_key));
    ok = ok && (long_spki_length>0)
         && !hx509_public_key_verify(long_spki,long_spki_length,algorithm,algorithm_length,signature,signature_length,message,message_length);

    /*
     * 公钥算法OID错误但公钥内容为LMS时必须失败。
     */
    uint8_t other_spki[512];
    size_t other_spki_length=hx509_lms_test_der_spki(other_spki,sizeof(other_spki),hx509_lms_test_oid_ed25519,sizeof(hx509_lms_test_oid_ed25519),hss_public_key,HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE);
    ok = ok && (other_spki_length>0)
         && !hx509_public_key_verify(other_spki,other_spki_length,algorithm,algorithm_length,signature,signature_length,message,message_length);

    printf("hx509 lms negative public keys: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hx509_lms_test_hss_stateful(void)
{
    bool ok=true;
    uint8_t hss_public_key[HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE];
    uint8_t hss_private_key[HX509_LMS_TEST_HSS_PRIVATE_KEY_SIZE];
    uint8_t lms_private_key[HX509_LMS_TEST_LMS_PRIVATE_KEY_SIZE];
    static const uint8_t message1[]="hx509 HSS stateful signature message 1";
    static const uint8_t message2[]="hx509 HSS stateful signature message 2";
    uint8_t signature1[4096];
    uint8_t signature2[4096];
    size_t signature1_length=sizeof(signature1);
    size_t signature2_length=sizeof(signature2);
    uint32_t leaf=0;
    uint32_t leaf_after=0;

    ok = ok && hx509_lms_test_make_keys(hss_public_key,sizeof(hss_public_key),hss_private_key,sizeof(hss_private_key),lms_private_key,sizeof(lms_private_key));
    ok = ok && hx509_lms_test_hss_leaf(hss_private_key,sizeof(hss_private_key),&leaf) && (leaf==0);

    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    key.hss_private_key=hss_private_key;
    key.hss_private_key_length=sizeof(hss_private_key);
    ok = ok && hx509_tbs_sign_stateful(HX509_SIGNATURE_ALGORITHM_HSS_LMS,message1,sizeof(message1)-1,&key,signature1,&signature1_length);
    ok = ok && hx509_lms_test_hss_leaf(hss_private_key,sizeof(hss_private_key),&leaf_after) && (leaf_after==1);
    ok = ok && hx509_tbs_sign_stateful(HX509_SIGNATURE_ALGORITHM_HSS_LMS,message2,sizeof(message2)-1,&key,signature2,&signature2_length);
    ok = ok && hx509_lms_test_hss_leaf(hss_private_key,sizeof(hss_private_key),&leaf_after) && (leaf_after==2);
    ok = ok && (signature1_length==signature2_length)
         && (memcmp(signature1,signature2,signature1_length)!=0);
    ok = ok && hhss_verify(signature1,signature1_length,message1,sizeof(message1)-1,hss_public_key,sizeof(hss_public_key));
    ok = ok && hhss_verify(signature2,signature2_length,message2,sizeof(message2)-1,hss_public_key,sizeof(hss_public_key));

    /*
     * 旧接口对HSS/LMS必须失败,且失败时不得推进叶序号。
     */
    size_t legacy_signature_length=sizeof(signature1);
    ok = ok && !hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_HSS_LMS,message1,sizeof(message1)-1,&key,signature1,&legacy_signature_length);
    ok = ok && hx509_lms_test_hss_leaf(hss_private_key,sizeof(hss_private_key),&leaf_after) && (leaf_after==2);

    printf("hx509 lms hss stateful: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hx509_lms_test_hss_multilevel(void)
{
    bool ok=true;
    const uint8_t *oid=hx509_lms_test_oid_hss_lms;
    size_t oid_length=sizeof(hx509_lms_test_oid_hss_lms);
    hlms_params_t level_params[2];
    hhss_params_t params;
    ok = ok && hlms_params_init(&level_params[0],HX509_LMS_TEST_LMS_TYPE,HX509_LMS_TEST_OTS_TYPE);
    ok = ok && hlms_params_init(&level_params[1],HX509_LMS_TEST_LMS_TYPE,HX509_LMS_TEST_OTS_TYPE);
    ok = ok && hhss_params_init(&params,2,level_params);
    size_t public_key_length=hhss_public_key_size(&params);
    size_t private_key_length=hhss_private_key_size(&params);
    size_t signature_capacity=hhss_signature_size(&params);
    uint8_t *public_key=(uint8_t *)hmalloc(public_key_length);
    uint8_t *private_key=(uint8_t *)hmalloc(private_key_length);
    uint8_t *signature=(uint8_t *)hmalloc(signature_capacity);
    uint8_t *signature2=(uint8_t *)hmalloc(signature_capacity);
    bool buffers_ok=(public_key!=NULL) && (private_key!=NULL) && (signature!=NULL) && (signature2!=NULL);
    ok = ok && buffers_ok && (public_key_length>0) && (private_key_length>0) && (signature_capacity>0);
    if(buffers_ok)
    {
        ok = ok && hhss_keypair(&params,public_key,public_key_length,private_key,private_key_length);
        uint8_t spki[512];
        size_t spki_length=hx509_lms_test_der_spki(spki,sizeof(spki),oid,oid_length,public_key,public_key_length);
        uint8_t tbs[512];
        size_t tbs_length=hx509_lms_test_der_tbs(tbs,sizeof(tbs),oid,oid_length,spki,spki_length);
        uint8_t algorithm[64];
        size_t algorithm_length=hx509_lms_test_der_algorithm_identifier(algorithm,sizeof(algorithm),oid,oid_length);
        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        key.hss_private_key=private_key;
        key.hss_private_key_length=private_key_length;
        uint32_t leaf=0;
        uint32_t leaf_after=0;
        size_t signature_length=signature_capacity;
        size_t signature2_length=signature_capacity;
        ok = ok && (spki_length>0) && (tbs_length>0) && (algorithm_length>0);
        ok = ok && hx509_lms_test_hss_leaf(private_key,private_key_length,&leaf) && (leaf==0);
        ok = ok && hx509_tbs_sign_stateful(HX509_SIGNATURE_ALGORITHM_HSS_LMS,tbs,tbs_length,&key,signature,&signature_length);
        ok = ok && (signature_length==signature_capacity);
        ok = ok && hx509_lms_test_hss_leaf(private_key,private_key_length,&leaf_after) && (leaf_after==1);
        ok = ok && hx509_tbs_sign_stateful(HX509_SIGNATURE_ALGORITHM_HSS_LMS,tbs,tbs_length,&key,signature2,&signature2_length);
        ok = ok && (signature2_length==signature_capacity);
        ok = ok && hx509_lms_test_hss_leaf(private_key,private_key_length,&leaf_after) && (leaf_after==2);
        ok = ok && (memcmp(signature,signature2,signature_capacity)!=0);
        ok = ok && hx509_public_key_verify(spki,spki_length,algorithm,algorithm_length,signature,signature_length,tbs,tbs_length);
        ok = ok && hx509_public_key_verify(spki,spki_length,algorithm,algorithm_length,signature2,signature2_length,tbs,tbs_length);
        ok = ok && hhss_verify(signature,signature_length,tbs,tbs_length,public_key,public_key_length);
        ok = ok && hhss_verify(signature2,signature2_length,tbs,tbs_length,public_key,public_key_length);
        /*
         * 旧接口对HSS必须失败,且不能推进叶序号。
         */
        size_t legacy_signature_length=signature_capacity;
        ok = ok && !hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_HSS_LMS,tbs,tbs_length,&key,signature,&legacy_signature_length);
        ok = ok && hx509_lms_test_hss_leaf(private_key,private_key_length,&leaf_after) && (leaf_after==2);
    }
    if(public_key!=NULL) hfree(public_key);
    if(private_key!=NULL) hfree(private_key);
    if(signature!=NULL) hfree(signature);
    if(signature2!=NULL) hfree(signature2);
    printf("hx509 lms hss multilevel: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hx509_lms_test(void)
{
    uint8_t hss_public_key[HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE];
    uint8_t hss_private_key[HX509_LMS_TEST_HSS_PRIVATE_KEY_SIZE];
    uint8_t lms_private_key[HX509_LMS_TEST_LMS_PRIVATE_KEY_SIZE];
    static const uint8_t message[]="hx509 HSS/LMS signature test message";
    bool ok=hx509_lms_test_make_keys(hss_public_key,sizeof(hss_public_key),hss_private_key,sizeof(hss_private_key),lms_private_key,sizeof(lms_private_key));
    if(!ok)
    {
        printf("hx509 lms key setup: failed\r\n");
        return false;
    }

    ok = hx509_lms_test_hss_certificate(hss_public_key,hss_private_key,message,sizeof(message)-1) && ok;
    ok = hx509_lms_test_openssl_certificate(hss_public_key,lms_private_key,message,sizeof(message)-1) && ok;
    ok = hx509_lms_test_crl(hss_public_key,hss_private_key) && ok;
    ok = hx509_lms_test_hss_stateful() && ok;
    ok = hx509_lms_test_hss_multilevel() && ok;

    /*
     * 用固定HSS签名做公钥验签与负样本测试。
     */
    uint8_t tbs[64];
    static const uint8_t short_message[]="hx509 HSS/LMS public key verify message";
    memcpy(tbs,short_message,sizeof(short_message)-1);
    uint8_t signature[4096];
    size_t signature_length=sizeof(signature);
    ok = hx509_lms_test_sign_hss(tbs,sizeof(short_message)-1,hss_private_key,signature,&signature_length) && ok;
    uint8_t algorithm[64];
    size_t algorithm_length=hx509_lms_test_der_algorithm_identifier(algorithm,sizeof(algorithm),hx509_lms_test_oid_hss_lms,sizeof(hx509_lms_test_oid_hss_lms));
    uint8_t spki[512];
    size_t spki_length=hx509_lms_test_der_spki(spki,sizeof(spki),hx509_lms_test_oid_hss_lms,sizeof(hx509_lms_test_oid_hss_lms),hss_public_key,HX509_LMS_TEST_HSS_PUBLIC_KEY_SIZE);
    ok = ok && (algorithm_length>0) && (spki_length>0);
    ok = hx509_lms_test_public_key_verify(spki,spki_length,algorithm,algorithm_length,signature,signature_length,tbs,sizeof(short_message)-1) && ok;
    ok = hx509_lms_test_negative_public_keys(hss_public_key,signature,signature_length,tbs,sizeof(short_message)-1) && ok;

    printf("hx509 lms: %s\r\n",ok?"ok":"failed");
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    return hx509_lms_test()?0:1;
}
