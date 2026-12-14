/*
 * hbox 单元测试
 * hx509后量子(ML-DSA/SLH-DSA)证书测试。
 *
 * 证书向量由系统OpenSSL 3.5.5生成,固定DER直接嵌入,参见
 * hx509_pq_test_vectors.h。测试运行时不依赖openssl可执行文件。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"
#include "hx509_pq_test_vectors.h"

static const uint8_t hx509_pq_test_oid_ml_dsa_44[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x11};
static const uint8_t hx509_pq_test_oid_ml_dsa_65[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x12};
static const uint8_t hx509_pq_test_oid_ml_dsa_87[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x13};
static const uint8_t hx509_pq_test_oid_slh_dsa_sha2_128s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x14};
static const uint8_t hx509_pq_test_oid_slh_dsa_sha2_128f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x15};
static const uint8_t hx509_pq_test_oid_slh_dsa_sha2_192s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x16};
static const uint8_t hx509_pq_test_oid_slh_dsa_sha2_192f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x17};
static const uint8_t hx509_pq_test_oid_slh_dsa_sha2_256s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x18};
static const uint8_t hx509_pq_test_oid_slh_dsa_sha2_256f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x19};
static const uint8_t hx509_pq_test_oid_slh_dsa_shake_128s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1A};
static const uint8_t hx509_pq_test_oid_slh_dsa_shake_128f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1B};
static const uint8_t hx509_pq_test_oid_slh_dsa_shake_192s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1C};
static const uint8_t hx509_pq_test_oid_slh_dsa_shake_192f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1D};
static const uint8_t hx509_pq_test_oid_slh_dsa_shake_256s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1E};
static const uint8_t hx509_pq_test_oid_slh_dsa_shake_256f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1F};

typedef struct
{
    const char *name;
    hx509_signature_algorithm_t algorithm;
    const char *certificate_hex;
    const char *seed_hex;
    const uint8_t *oid;
    size_t oid_length;
    size_t public_key_length;
    size_t secret_key_length;
    size_t signature_length;
} hx509_pq_test_vector_t;

static const hx509_pq_test_vector_t hx509_pq_test_vectors[] =
{
    {
        "ML-DSA-44",HX509_SIGNATURE_ALGORITHM_ML_DSA_44,
        hx509_pq_test_ml_dsa_44_certificate,hx509_pq_test_ml_dsa_44_seed,
        hx509_pq_test_oid_ml_dsa_44,sizeof(hx509_pq_test_oid_ml_dsa_44),
        HMLDSA44_PUBLIC_KEY_BYTES,HMLDSA44_SECRET_KEY_BYTES,HMLDSA44_SIGNATURE_BYTES
    },
    {
        "ML-DSA-65",HX509_SIGNATURE_ALGORITHM_ML_DSA_65,
        hx509_pq_test_ml_dsa_65_certificate,hx509_pq_test_ml_dsa_65_seed,
        hx509_pq_test_oid_ml_dsa_65,sizeof(hx509_pq_test_oid_ml_dsa_65),
        HMLDSA65_PUBLIC_KEY_BYTES,HMLDSA65_SECRET_KEY_BYTES,HMLDSA65_SIGNATURE_BYTES
    },
    {
        "ML-DSA-87",HX509_SIGNATURE_ALGORITHM_ML_DSA_87,
        hx509_pq_test_ml_dsa_87_certificate,hx509_pq_test_ml_dsa_87_seed,
        hx509_pq_test_oid_ml_dsa_87,sizeof(hx509_pq_test_oid_ml_dsa_87),
        HMLDSA87_PUBLIC_KEY_BYTES,HMLDSA87_SECRET_KEY_BYTES,HMLDSA87_SIGNATURE_BYTES
    },
    {
        "SLH-DSA-SHA2-128s",HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S,
        hx509_pq_test_slh_dsa_sha2_128s_certificate,hx509_pq_test_slh_dsa_sha2_128s_seed,
        hx509_pq_test_oid_slh_dsa_sha2_128s,sizeof(hx509_pq_test_oid_slh_dsa_sha2_128s),
        HSLHDSA_SHA2_128S_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_128S_SECRET_KEY_BYTES,HSLHDSA_SHA2_128S_SIGNATURE_BYTES
    },
    {
        "SLH-DSA-SHA2-128f",HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F,
        hx509_pq_test_slh_dsa_sha2_128f_certificate,hx509_pq_test_slh_dsa_sha2_128f_seed,
        hx509_pq_test_oid_slh_dsa_sha2_128f,sizeof(hx509_pq_test_oid_slh_dsa_sha2_128f),
        HSLHDSA_SHA2_128F_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_128F_SECRET_KEY_BYTES,HSLHDSA_SHA2_128F_SIGNATURE_BYTES
    },
    {
        "SLH-DSA-SHAKE-128f",HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F,
        hx509_pq_test_slh_dsa_shake_128f_certificate,hx509_pq_test_slh_dsa_shake_128f_seed,
        hx509_pq_test_oid_slh_dsa_shake_128f,sizeof(hx509_pq_test_oid_slh_dsa_shake_128f),
        HSLHDSA_SHAKE_128F_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_128F_SECRET_KEY_BYTES,HSLHDSA_SHAKE_128F_SIGNATURE_BYTES
    }
};

static const size_t hx509_pq_test_vector_count=sizeof(hx509_pq_test_vectors)/sizeof(hx509_pq_test_vectors[0]);

static bool hx509_pq_test_hex(const char *hex,uint8_t *value,size_t value_length)
{
    if(strlen(hex) != value_length*2)
    {
        return false;
    }
    for(size_t i=0; i<value_length; i++)
    {
        unsigned int byte=0;
        if(sscanf(&hex[i*2],"%02x",&byte)!=1)
        {
            return false;
        }
        value[i]=(uint8_t)byte;
    }
    return true;
}

static uint8_t *hx509_pq_test_decode(const char *hex,size_t *length)
{
    size_t value_length=strlen(hex)/2;
    uint8_t *value=(uint8_t *)hmalloc(value_length);
    if(value==NULL)
    {
        return NULL;
    }
    if(!hx509_pq_test_hex(hex,value,value_length))
    {
        hfree(value);
        return NULL;
    }
    *length=value_length;
    return value;
}

static size_t hx509_pq_test_der_length_size(size_t content_length)
{
    if(content_length < 128)
    {
        return 1;
    }
    if(content_length < 256)
    {
        return 2;
    }
    return 3;
}

static size_t hx509_pq_test_der_write_length(uint8_t *output,size_t content_length)
{
    if(content_length < 128)
    {
        output[0]=(uint8_t)content_length;
        return 1;
    }
    if(content_length < 256)
    {
        output[0]=0x81;
        output[1]=(uint8_t)content_length;
        return 2;
    }
    output[0]=0x82;
    output[1]=(uint8_t)(content_length>>8);
    output[2]=(uint8_t)content_length;
    return 3;
}

static size_t hx509_pq_test_build_algorithm_identifier(uint8_t *output,size_t capacity,const uint8_t *oid,size_t oid_length)
{
    size_t oid_tlv_length=2+oid_length;
    size_t content_length=oid_tlv_length;
    size_t total_length=1+hx509_pq_test_der_length_size(content_length)+content_length;
    if(total_length > capacity)
    {
        return 0;
    }
    size_t offset=0;
    output[offset++]=0x30;
    offset+=hx509_pq_test_der_write_length(&output[offset],content_length);
    output[offset++]=0x06;
    output[offset++]=(uint8_t)oid_length;
    memcpy(&output[offset],oid,oid_length);
    offset+=oid_length;
    return (offset==total_length)?offset:0;
}

static size_t hx509_pq_test_build_spki(uint8_t *output,size_t capacity,const uint8_t *oid,size_t oid_length,const uint8_t *public_key,size_t public_key_length)
{
    size_t oid_tlv_length=2+oid_length;
    size_t algorithm_content_length=oid_tlv_length;
    size_t algorithm_length=1+hx509_pq_test_der_length_size(algorithm_content_length)+algorithm_content_length;
    size_t bit_string_content_length=1+public_key_length;
    size_t bit_string_length=1+hx509_pq_test_der_length_size(bit_string_content_length)+bit_string_content_length;
    size_t content_length=algorithm_length+bit_string_length;
    size_t total_length=1+hx509_pq_test_der_length_size(content_length)+content_length;
    if(total_length > capacity)
    {
        return 0;
    }
    size_t offset=0;
    output[offset++]=0x30;
    offset+=hx509_pq_test_der_write_length(&output[offset],content_length);

    output[offset++]=0x30;
    offset+=hx509_pq_test_der_write_length(&output[offset],algorithm_content_length);
    output[offset++]=0x06;
    output[offset++]=(uint8_t)oid_length;
    memcpy(&output[offset],oid,oid_length);
    offset+=oid_length;

    output[offset++]=0x03;
    offset+=hx509_pq_test_der_write_length(&output[offset],bit_string_content_length);
    output[offset++]=0;
    memcpy(&output[offset],public_key,public_key_length);
    offset+=public_key_length;
    return (offset==total_length)?offset:0;
}

static size_t hx509_pq_test_build_algorithm_identifier_null(uint8_t *output,size_t capacity,const uint8_t *oid,size_t oid_length)
{
    size_t oid_tlv_length=2+oid_length;
    size_t content_length=oid_tlv_length+2;
    size_t total_length=1+hx509_pq_test_der_length_size(content_length)+content_length;
    if(total_length > capacity)
    {
        return 0;
    }
    size_t offset=0;
    output[offset++]=0x30;
    offset+=hx509_pq_test_der_write_length(&output[offset],content_length);
    output[offset++]=0x06;
    output[offset++]=(uint8_t)oid_length;
    memcpy(&output[offset],oid,oid_length);
    offset+=oid_length;
    output[offset++]=0x05;
    output[offset++]=0x00;
    return (offset==total_length)?offset:0;
}

static size_t hx509_pq_test_build_spki_null(uint8_t *output,size_t capacity,const uint8_t *oid,size_t oid_length,const uint8_t *public_key,size_t public_key_length)
{
    size_t oid_tlv_length=2+oid_length;
    size_t algorithm_content_length=oid_tlv_length+2;
    size_t algorithm_length=1+hx509_pq_test_der_length_size(algorithm_content_length)+algorithm_content_length;
    size_t bit_string_content_length=1+public_key_length;
    size_t bit_string_length=1+hx509_pq_test_der_length_size(bit_string_content_length)+bit_string_content_length;
    size_t content_length=algorithm_length+bit_string_length;
    size_t total_length=1+hx509_pq_test_der_length_size(content_length)+content_length;
    if(total_length > capacity)
    {
        return 0;
    }
    size_t offset=0;
    output[offset++]=0x30;
    offset+=hx509_pq_test_der_write_length(&output[offset],content_length);

    output[offset++]=0x30;
    offset+=hx509_pq_test_der_write_length(&output[offset],algorithm_content_length);
    output[offset++]=0x06;
    output[offset++]=(uint8_t)oid_length;
    memcpy(&output[offset],oid,oid_length);
    offset+=oid_length;
    output[offset++]=0x05;
    output[offset++]=0x00;

    output[offset++]=0x03;
    offset+=hx509_pq_test_der_write_length(&output[offset],bit_string_content_length);
    output[offset++]=0;
    memcpy(&output[offset],public_key,public_key_length);
    offset+=public_key_length;
    return (offset==total_length)?offset:0;
}

static bool hx509_pq_test_keypair(const hx509_pq_test_vector_t *vector,uint8_t *public_key,uint8_t *secret_key)
{
    size_t seed_length=strlen(vector->seed_hex)/2;
    uint8_t seed[96];
    if(seed_length > sizeof(seed))
    {
        return false;
    }
    if(!hx509_pq_test_hex(vector->seed_hex,seed,seed_length))
    {
        return false;
    }
    bool ok=false;
    switch(vector->algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_44:
        ok=hmldsa44_keypair_derand(public_key,secret_key,seed);
        break;
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_65:
        ok=hmldsa65_keypair_derand(public_key,secret_key,seed);
        break;
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_87:
        ok=hmldsa87_keypair_derand(public_key,secret_key,seed);
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S:
        ok=hslhdsa_sha2_128s_keypair_derand(public_key,secret_key,seed);
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F:
        ok=hslhdsa_sha2_128f_keypair_derand(public_key,secret_key,seed);
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F:
        ok=hslhdsa_shake_128f_keypair_derand(public_key,secret_key,seed);
        break;
    default:
        break;
    }
    return ok;
}

static bool hx509_pq_test_set_private_key(const hx509_pq_test_vector_t *vector,const uint8_t *secret_key,hx509_private_key_t *key)
{
    memset(key,0,sizeof(*key));
    switch(vector->algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_44:
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_65:
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_87:
        key->ml_dsa_secret=secret_key;
        key->ml_dsa_secret_length=vector->secret_key_length;
        return true;
    default:
        key->slh_dsa_secret=secret_key;
        key->slh_dsa_secret_length=vector->secret_key_length;
        return true;
    }
}

static bool hx509_pq_test_certificate_vector(const hx509_pq_test_vector_t *vector)
{
    bool ok=true;
    size_t cert_length=0;
    uint8_t *cert=hx509_pq_test_decode(vector->certificate_hex,&cert_length);
    if(cert==NULL)
    {
        printf("hx509 pq %s: decode failed\r\n",vector->name);
        return false;
    }
    ok = ok && (hx509_signature_algorithm_get(cert,cert_length)==vector->algorithm);
    ok = ok && (hx509_signature_digest_get(cert,cert_length)==HX509_DIGEST_ALGORITHM_NONE);
    ok = ok && hx509_certificate_verify_self(cert,cert_length);

    hasn1_file_pem_object_t object;
    memset(&object,0,sizeof(object));
    bool parsed=hasn1_file_pem_parse_object(cert,cert_length,"CERTIFICATE",&object,NULL,NULL);
    ok = ok && parsed;
    if(parsed)
    {
        hasn1_file_pem_slice_t spki=object.data.certificate.subject_public_key_info;
        ok = ok && hx509_certificate_verify(cert,cert_length,spki.data,spki.length);
    }

    /*
     * 篡改签名(证书DER末尾为签名BIT STRING)。
     */
    uint8_t *tampered=(uint8_t *)hmalloc(cert_length);
    bool tamper_ok=(tampered!=NULL);
    if(tamper_ok)
    {
        memcpy(tampered,cert,cert_length);
        tampered[cert_length-1]^=0x01;
        tamper_ok = !hx509_certificate_verify_self(tampered,cert_length);
    }
    if(tampered!=NULL)
    {
        hfree(tampered);
    }
    ok = ok && tamper_ok;

    /*
     * 篡改TBS(修改主题CN中的固定文本)。
     */
    uint8_t *tampered_tbs=(uint8_t *)hmalloc(cert_length);
    bool tbs_ok=false;
    if(tampered_tbs!=NULL)
    {
        memcpy(tampered_tbs,cert,cert_length);
        for(size_t i=0; (i+5)<cert_length; i++)
        {
            if(memcmp(&tampered_tbs[i],"HCert",5)==0)
            {
                tampered_tbs[i]^=0x01;
                tbs_ok=true;
                break;
            }
        }
        tbs_ok = tbs_ok && !hx509_certificate_verify_self(tampered_tbs,cert_length);
        hfree(tampered_tbs);
    }
    ok = ok && tbs_ok;

    printf("hx509 pq certificate %s: %s\r\n",vector->name,ok?"ok":"failed");
    hfree(cert);
    return ok;
}

static bool hx509_pq_test_oid_mapping(void)
{
    static const struct
    {
        const uint8_t *oid;
        size_t oid_length;
        hx509_signature_algorithm_t algorithm;
    } vectors[] =
    {
        {hx509_pq_test_oid_ml_dsa_44,sizeof(hx509_pq_test_oid_ml_dsa_44),HX509_SIGNATURE_ALGORITHM_ML_DSA_44},
        {hx509_pq_test_oid_ml_dsa_65,sizeof(hx509_pq_test_oid_ml_dsa_65),HX509_SIGNATURE_ALGORITHM_ML_DSA_65},
        {hx509_pq_test_oid_ml_dsa_87,sizeof(hx509_pq_test_oid_ml_dsa_87),HX509_SIGNATURE_ALGORITHM_ML_DSA_87},
        {hx509_pq_test_oid_slh_dsa_sha2_128s,sizeof(hx509_pq_test_oid_slh_dsa_sha2_128s),HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S},
        {hx509_pq_test_oid_slh_dsa_sha2_128f,sizeof(hx509_pq_test_oid_slh_dsa_sha2_128f),HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F},
        {hx509_pq_test_oid_slh_dsa_sha2_192s,sizeof(hx509_pq_test_oid_slh_dsa_sha2_192s),HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S},
        {hx509_pq_test_oid_slh_dsa_sha2_192f,sizeof(hx509_pq_test_oid_slh_dsa_sha2_192f),HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F},
        {hx509_pq_test_oid_slh_dsa_sha2_256s,sizeof(hx509_pq_test_oid_slh_dsa_sha2_256s),HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S},
        {hx509_pq_test_oid_slh_dsa_sha2_256f,sizeof(hx509_pq_test_oid_slh_dsa_sha2_256f),HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F},
        {hx509_pq_test_oid_slh_dsa_shake_128s,sizeof(hx509_pq_test_oid_slh_dsa_shake_128s),HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S},
        {hx509_pq_test_oid_slh_dsa_shake_128f,sizeof(hx509_pq_test_oid_slh_dsa_shake_128f),HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F},
        {hx509_pq_test_oid_slh_dsa_shake_192s,sizeof(hx509_pq_test_oid_slh_dsa_shake_192s),HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S},
        {hx509_pq_test_oid_slh_dsa_shake_192f,sizeof(hx509_pq_test_oid_slh_dsa_shake_192f),HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F},
        {hx509_pq_test_oid_slh_dsa_shake_256s,sizeof(hx509_pq_test_oid_slh_dsa_shake_256s),HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S},
        {hx509_pq_test_oid_slh_dsa_shake_256f,sizeof(hx509_pq_test_oid_slh_dsa_shake_256f),HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F}
    };
    size_t vector_count=sizeof(vectors)/sizeof(vectors[0]);
    const hx509_pq_test_vector_t *base=&hx509_pq_test_vectors[3];
    size_t cert_length=0;
    uint8_t *cert=hx509_pq_test_decode(base->certificate_hex,&cert_length);
    if(cert==NULL)
    {
        return false;
    }
    bool ok=true;
    /*
     * 证书中最后一次出现签名算法OID的位置为外层signatureAlgorithm。
     */
    size_t oid_offset=cert_length;
    for(size_t i=0; (i+base->oid_length)<=cert_length; i++)
    {
        if(memcmp(&cert[i],base->oid,base->oid_length)==0)
        {
            oid_offset=i;
        }
    }
    ok = ok && (oid_offset<cert_length);
    if(oid_offset<cert_length)
    {
        uint8_t *patched=(uint8_t *)hmalloc(cert_length);
        if(patched==NULL)
        {
            hfree(cert);
            return false;
        }
        for(size_t i=0; i<vector_count; i++)
        {
            memcpy(patched,cert,cert_length);
            if(vectors[i].oid_length!=base->oid_length)
            {
                ok=false;
                continue;
            }
            memcpy(&patched[oid_offset],vectors[i].oid,vectors[i].oid_length);
            ok = ok && (hx509_signature_algorithm_get(patched,cert_length)==vectors[i].algorithm);
            ok = ok && (hx509_signature_digest_get(patched,cert_length)==HX509_DIGEST_ALGORITHM_NONE);
        }
        /*
         * 未知OID必须映射为UNKNOWN且验签失败。
         */
        memcpy(patched,cert,cert_length);
        patched[oid_offset+base->oid_length-1]=0x00;
        ok = ok && (hx509_signature_algorithm_get(patched,cert_length)==HX509_SIGNATURE_ALGORITHM_UNKNOWN);
        ok = ok && !hx509_certificate_verify_self(patched,cert_length);
        hfree(patched);
    }
    printf("hx509 pq oid mapping: %s\r\n",ok?"ok":"failed");
    hfree(cert);
    return ok;
}

static bool hx509_pq_test_sign_vector(const hx509_pq_test_vector_t *vector)
{
    static const uint8_t tbs[]="hx509 PQ TBS signature test message";
    bool ok=true;
    size_t public_key_length=vector->public_key_length;
    size_t secret_key_length=vector->secret_key_length;
    uint8_t *public_key=(uint8_t *)hmalloc(public_key_length);
    uint8_t *secret_key=(uint8_t *)hmalloc(secret_key_length);
    size_t signature_capacity=vector->signature_length;
    uint8_t *signature=(uint8_t *)hmalloc(signature_capacity);
    uint8_t spki[8000];
    uint8_t algorithm_identifier[64];
    bool buffers_ok=(public_key!=NULL) && (secret_key!=NULL) && (signature!=NULL);
    ok = ok && buffers_ok;
    if(buffers_ok)
    {
        ok = ok && hx509_pq_test_keypair(vector,public_key,secret_key);
        size_t spki_length=hx509_pq_test_build_spki(spki,sizeof(spki),vector->oid,vector->oid_length,public_key,public_key_length);
        size_t algorithm_identifier_length=hx509_pq_test_build_algorithm_identifier(algorithm_identifier,sizeof(algorithm_identifier),vector->oid,vector->oid_length);
        ok = ok && (spki_length>0) && (algorithm_identifier_length>0);

        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        ok = ok && hx509_pq_test_set_private_key(vector,secret_key,&key);

        size_t signature_length=signature_capacity;
        ok = ok && hx509_tbs_sign(vector->algorithm,tbs,sizeof(tbs)-1,&key,signature,&signature_length);
        ok = ok && (signature_length==vector->signature_length);
        ok = ok && hx509_public_key_verify(spki,spki_length,algorithm_identifier,algorithm_identifier_length,signature,signature_length,tbs,sizeof(tbs)-1);

        /*
         * 负样本:签名错误。
         */
        uint8_t *tampered_signature=(uint8_t *)hmalloc(signature_length);
        bool tampered_signature_ok=(tampered_signature!=NULL);
        if(tampered_signature_ok)
        {
            memcpy(tampered_signature,signature,signature_length);
            tampered_signature[0]^=0x01;
            tampered_signature_ok = !hx509_public_key_verify(spki,spki_length,algorithm_identifier,algorithm_identifier_length,tampered_signature,signature_length,tbs,sizeof(tbs)-1);
            hfree(tampered_signature);
        }
        ok = ok && tampered_signature_ok;

        /*
         * 负样本:消息错误。
         */
        uint8_t tampered_tbs[sizeof(tbs)];
        memcpy(tampered_tbs,tbs,sizeof(tbs));
        tampered_tbs[0]^=0x01;
        ok = ok && !hx509_public_key_verify(spki,spki_length,algorithm_identifier,algorithm_identifier_length,signature,signature_length,tampered_tbs,sizeof(tbs)-1);

        /*
         * 负样本:公钥错误、公钥长度错误。
         */
        uint8_t *tampered_spki=(uint8_t *)hmalloc(spki_length);
        bool tampered_spki_ok=(tampered_spki!=NULL);
        if(tampered_spki_ok)
        {
            memcpy(tampered_spki,spki,spki_length);
            tampered_spki[spki_length-1]^=0x01;
            tampered_spki_ok = !hx509_public_key_verify(tampered_spki,spki_length,algorithm_identifier,algorithm_identifier_length,signature,signature_length,tbs,sizeof(tbs)-1);
            memcpy(tampered_spki,spki,spki_length);
            tampered_spki_ok = tampered_spki_ok && !hx509_public_key_verify(tampered_spki,spki_length-1,algorithm_identifier,algorithm_identifier_length,signature,signature_length,tbs,sizeof(tbs)-1);
            hfree(tampered_spki);
        }
        ok = ok && tampered_spki_ok;

        uint8_t short_spki[8000];
        size_t short_spki_length=hx509_pq_test_build_spki(short_spki,sizeof(short_spki),vector->oid,vector->oid_length,public_key,public_key_length-1);
        ok = ok && (short_spki_length>0)
             && !hx509_public_key_verify(short_spki,short_spki_length,algorithm_identifier,algorithm_identifier_length,signature,signature_length,tbs,sizeof(tbs)-1);

        uint8_t *long_public_key=(uint8_t *)hmalloc(public_key_length+1);
        uint8_t long_spki[8000];
        size_t long_spki_length=0;
        bool long_spki_ok=(long_public_key!=NULL);
        if(long_spki_ok)
        {
            memcpy(long_public_key,public_key,public_key_length);
            long_public_key[public_key_length]=0x00;
            long_spki_length=hx509_pq_test_build_spki(long_spki,sizeof(long_spki),vector->oid,vector->oid_length,long_public_key,public_key_length+1);
            hfree(long_public_key);
        }
        ok = ok && long_spki_ok && (long_spki_length>0)
             && !hx509_public_key_verify(long_spki,long_spki_length,algorithm_identifier,algorithm_identifier_length,signature,signature_length,tbs,sizeof(tbs)-1);

        /*
         * 负样本:签名长度错误。
         */
        ok = ok && !hx509_public_key_verify(spki,spki_length,algorithm_identifier,algorithm_identifier_length,signature,signature_length-1,tbs,sizeof(tbs)-1);
        uint8_t *long_signature=(uint8_t *)hmalloc(signature_length+1);
        bool long_signature_ok=(long_signature!=NULL);
        if(long_signature_ok)
        {
            memcpy(long_signature,signature,signature_length);
            long_signature[signature_length]=0;
            long_signature_ok = !hx509_public_key_verify(spki,spki_length,algorithm_identifier,algorithm_identifier_length,long_signature,signature_length+1,tbs,sizeof(tbs)-1);
            hfree(long_signature);
        }
        ok = ok && long_signature_ok;

        /*
         * 负样本:算法与密钥不匹配。
         */
        const hx509_pq_test_vector_t *other=&hx509_pq_test_vectors[(size_t)(vector-&hx509_pq_test_vectors[0])+1];
        if(other>=&hx509_pq_test_vectors[hx509_pq_test_vector_count])
        {
            other=&hx509_pq_test_vectors[0];
        }
        uint8_t other_algorithm_identifier[64];
        size_t other_algorithm_identifier_length=hx509_pq_test_build_algorithm_identifier(other_algorithm_identifier,sizeof(other_algorithm_identifier),other->oid,other->oid_length);
        ok = ok && (other_algorithm_identifier_length>0)
             && !hx509_public_key_verify(spki,spki_length,other_algorithm_identifier,other_algorithm_identifier_length,signature,signature_length,tbs,sizeof(tbs)-1);
        uint8_t *other_public_key=(uint8_t *)hmalloc(other->public_key_length);
        uint8_t *other_secret_key=(uint8_t *)hmalloc(other->secret_key_length);
        uint8_t other_spki[8000];
        size_t other_spki_length=0;
        bool other_ok=(other_public_key!=NULL) && (other_secret_key!=NULL)
                      && hx509_pq_test_keypair(other,other_public_key,other_secret_key);
        if(other_ok)
        {
            other_spki_length=hx509_pq_test_build_spki(other_spki,sizeof(other_spki),other->oid,other->oid_length,other_public_key,other->public_key_length);
        }
        ok = ok && other_ok && (other_spki_length>0)
             && !hx509_public_key_verify(other_spki,other_spki_length,algorithm_identifier,algorithm_identifier_length,signature,signature_length,tbs,sizeof(tbs)-1);
        if(other_public_key!=NULL) hfree(other_public_key);
        if(other_secret_key!=NULL) hfree(other_secret_key);

        /*
         * 负样本:签名缓冲区不足、私钥长度错误。
         */
        size_t small_signature_length=vector->signature_length-1;
        ok = ok && !hx509_tbs_sign(vector->algorithm,tbs,sizeof(tbs)-1,&key,signature,&small_signature_length);
        hx509_private_key_t wrong_key=key;
        if(wrong_key.ml_dsa_secret!=NULL)
        {
            wrong_key.ml_dsa_secret_length--;
        }
        else
        {
            wrong_key.slh_dsa_secret_length--;
        }
        size_t wrong_key_signature_length=signature_capacity;
        ok = ok && !hx509_tbs_sign(vector->algorithm,tbs,sizeof(tbs)-1,&wrong_key,signature,&wrong_key_signature_length);
    }
    if(public_key!=NULL) hfree(public_key);
    if(secret_key!=NULL) hfree(secret_key);
    if(signature!=NULL) hfree(signature);
    printf("hx509 pq sign %s: %s\r\n",vector->name,ok?"ok":"failed");
    return ok;
}

static bool hx509_pq_test_crl_vector(void)
{
    /*
     * CRL固定验证时间:2027-01-01 00:00:00 UTC,位于CRL有效期内。
     */
    const int64_t validation_time=1798761600;
    bool ok=true;
    size_t leaf_length=0,crl_length=0,spki_length=0;
    uint8_t *leaf=hx509_pq_test_decode(hx509_pq_test_crl_leaf_certificate,&leaf_length);
    uint8_t *crl=hx509_pq_test_decode(hx509_pq_test_crl,&crl_length);
    uint8_t *spki=hx509_pq_test_decode(hx509_pq_test_crl_issuer_spki,&spki_length);
    ok = ok && (leaf!=NULL) && (crl!=NULL) && (spki!=NULL);
    if(ok)
    {
        bool revoked=true;
        ok = hx509_certificate_check_crl_at(leaf,leaf_length,crl,crl_length,spki,spki_length,validation_time,&revoked) && (!revoked);

        bool expired_revoked=true;
        ok = ok && !hx509_certificate_check_crl_at(leaf,leaf_length,crl,crl_length,spki,spki_length,validation_time+400*86400,&expired_revoked);

        uint8_t *tampered_crl=(uint8_t *)hmalloc(crl_length);
        bool tampered_crl_ok=(tampered_crl!=NULL);
        if(tampered_crl_ok)
        {
            memcpy(tampered_crl,crl,crl_length);
            tampered_crl[crl_length-1]^=0x01;
            bool tampered_revoked=true;
            tampered_crl_ok = !hx509_certificate_check_crl_at(leaf,leaf_length,tampered_crl,crl_length,spki,spki_length,validation_time,&tampered_revoked);
            hfree(tampered_crl);
        }
        ok = ok && tampered_crl_ok;

        size_t other_length=0;
        uint8_t *other=hx509_pq_test_decode(hx509_pq_test_vectors[0].certificate_hex,&other_length);
        bool other_ok=(other!=NULL);
        if(other_ok)
        {
            hasn1_file_pem_object_t object;
            memset(&object,0,sizeof(object));
            other_ok = hasn1_file_pem_parse_object(other,other_length,"CERTIFICATE",&object,NULL,NULL);
            if(other_ok)
            {
                hasn1_file_pem_slice_t other_spki=object.data.certificate.subject_public_key_info;
                bool other_revoked=true;
                other_ok = !hx509_certificate_check_crl_at(leaf,leaf_length,crl,crl_length,other_spki.data,other_spki.length,validation_time,&other_revoked);
            }
            hfree(other);
        }
        ok = ok && other_ok;
    }
    printf("hx509 pq crl ML-DSA-44: %s\r\n",ok?"ok":"failed");
    if(leaf!=NULL) hfree(leaf);
    if(crl!=NULL) hfree(crl);
    if(spki!=NULL) hfree(spki);
    return ok;
}

static bool hx509_pq_test_certificate_mismatch(void)
{
    size_t ml_length=0,slh_length=0;
    uint8_t *ml=hx509_pq_test_decode(hx509_pq_test_ml_dsa_44_certificate,&ml_length);
    uint8_t *slh=hx509_pq_test_decode(hx509_pq_test_slh_dsa_sha2_128s_certificate,&slh_length);
    bool ok=(ml!=NULL) && (slh!=NULL);
    if(ok)
    {
        hasn1_file_pem_object_t object;
        memset(&object,0,sizeof(object));
        ok = hasn1_file_pem_parse_object(slh,slh_length,"CERTIFICATE",&object,NULL,NULL);
        if(ok)
        {
            hasn1_file_pem_slice_t spki=object.data.certificate.subject_public_key_info;
            ok = !hx509_certificate_verify(ml,ml_length,spki.data,spki.length);
        }
    }
    printf("hx509 pq certificate mismatch: %s\r\n",ok?"ok":"failed");
    if(ml!=NULL) hfree(ml);
    if(slh!=NULL) hfree(slh);
    return ok;
}

static bool hx509_pq_test_parameters_absent(void)
{
    static const uint8_t message[]="hx509 PQ parameters test message";
    const size_t indices[]={0,5};
    bool ok=true;
    for(size_t k=0; k<sizeof(indices)/sizeof(indices[0]); k++)
    {
        const hx509_pq_test_vector_t *vector=&hx509_pq_test_vectors[indices[k]];
        bool vector_ok=true;
        uint8_t *public_key=(uint8_t *)hmalloc(vector->public_key_length);
        uint8_t *secret_key=(uint8_t *)hmalloc(vector->secret_key_length);
        uint8_t *signature=(uint8_t *)hmalloc(vector->signature_length);
        uint8_t spki[8000];
        uint8_t spki_null[8000];
        uint8_t algorithm_identifier[64];
        uint8_t algorithm_identifier_null[64];
        bool buffers_ok=(public_key!=NULL) && (secret_key!=NULL) && (signature!=NULL);
        vector_ok=buffers_ok
                  && hx509_pq_test_keypair(vector,public_key,secret_key);
        size_t spki_length=0;
        size_t spki_null_length=0;
        size_t algorithm_identifier_length=0;
        size_t algorithm_identifier_null_length=0;
        if(vector_ok)
        {
            spki_length=hx509_pq_test_build_spki(spki,sizeof(spki),vector->oid,vector->oid_length,public_key,vector->public_key_length);
            spki_null_length=hx509_pq_test_build_spki_null(spki_null,sizeof(spki_null),vector->oid,vector->oid_length,public_key,vector->public_key_length);
            algorithm_identifier_length=hx509_pq_test_build_algorithm_identifier(algorithm_identifier,sizeof(algorithm_identifier),vector->oid,vector->oid_length);
            algorithm_identifier_null_length=hx509_pq_test_build_algorithm_identifier_null(algorithm_identifier_null,sizeof(algorithm_identifier_null),vector->oid,vector->oid_length);
            vector_ok=(spki_length>0) && (spki_null_length>0)
                      && (algorithm_identifier_length>0) && (algorithm_identifier_null_length>0);
        }
        if(vector_ok)
        {
            hx509_private_key_t key;
            memset(&key,0,sizeof(key));
            vector_ok=hx509_pq_test_set_private_key(vector,secret_key,&key);
            size_t signature_length=vector->signature_length;
            vector_ok=vector_ok && hx509_tbs_sign(vector->algorithm,message,sizeof(message)-1,&key,signature,&signature_length);
            vector_ok=vector_ok
                      && hx509_public_key_verify(spki,spki_length,algorithm_identifier,algorithm_identifier_length,signature,signature_length,message,sizeof(message)-1);
            /*
             * 公钥或签名AlgorithmIdentifier携带参数时必须拒绝。
             */
            vector_ok=vector_ok
                      && !hx509_public_key_verify(spki_null,spki_null_length,algorithm_identifier,algorithm_identifier_length,signature,signature_length,message,sizeof(message)-1)
                      && !hx509_public_key_verify(spki,spki_length,algorithm_identifier_null,algorithm_identifier_null_length,signature,signature_length,message,sizeof(message)-1);
        }
        if(public_key!=NULL) hfree(public_key);
        if(secret_key!=NULL) hfree(secret_key);
        if(signature!=NULL) hfree(signature);
        printf("hx509 pq parameters absent %s: %s\r\n",vector->name,vector_ok?"ok":"failed");
        ok=vector_ok && ok;
    }
    return ok;
}

static bool hx509_pq_test(void)
{
    bool ok=true;
    ok = hx509_pq_test_oid_mapping() && ok;
    for(size_t i=0; i<hx509_pq_test_vector_count; i++)
    {
        ok = hx509_pq_test_certificate_vector(&hx509_pq_test_vectors[i]) && ok;
        ok = hx509_pq_test_sign_vector(&hx509_pq_test_vectors[i]) && ok;
    }
    ok = hx509_pq_test_certificate_mismatch() && ok;
    ok = hx509_pq_test_crl_vector() && ok;
    ok = hx509_pq_test_parameters_absent() && ok;
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    return hx509_pq_test()?0:1;
}
