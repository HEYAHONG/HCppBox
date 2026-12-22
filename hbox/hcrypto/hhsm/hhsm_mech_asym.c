/***************************************************************
 * Name:      hhsm_mech_asym.c
 * Purpose:   实现传统非对称签名/验签/加解密机制引擎
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_mechanism_internal.h"

/*
 * 非对称密钥材料编码：
 * - 私钥/公钥对象优先使用带类型头的TLV blob：
 *   magic[4]="HHSK", version=1, kind(1=public,2=private), alg(uint16 LE),
 *   随后重复字段{tag(u8), length(u32 LE), value}。
 * - RSA字段: 1=n,2=e,3=d,4=p,5=q,6=dp,7=dq,8=qinv。
 * - DSA字段: 1=p,2=q,3=g,4=y,5=x。
 * - ECDSA/GOST字段: 1=private/public key,3=curve(uint32 LE)；也接受裸标量/公钥。
 * - EdDSA/SM2使用裸密钥字节（Ed25519私钥32/公钥32，Ed448私钥57/公钥57，
 *   SM2私钥32/公钥65）。
 */

void hhsm_asym_put_u32_le(uint8_t *out,uint32_t value)
{
    out[0]=(uint8_t)value;
    out[1]=(uint8_t)(value>>8);
    out[2]=(uint8_t)(value>>16);
    out[3]=(uint8_t)(value>>24);
}

uint32_t hhsm_asym_get_u32_le(const uint8_t *in)
{
    return (uint32_t)in[0]|((uint32_t)in[1]<<8)|((uint32_t)in[2]<<16)|((uint32_t)in[3]<<24);
}

size_t hhsm_asym_blob_size(const hhsm_asym_field_t *fields,size_t count)
{
    size_t total=8U;
    for(size_t i=0;i<count;i++)
    {
        if(fields[i].length>(SIZE_MAX-9U)) return 0U;
        total+=5U+fields[i].length;
    }
    return total;
}

bool hhsm_asym_blob_build(uint8_t kind,uint16_t algorithm,const hhsm_asym_field_t *fields,size_t count,
        uint8_t *output,size_t capacity,size_t *output_length)
{
    if((fields==NULL)&&(count>0U)) return false;
    if(output_length==NULL) return false;
    size_t total=hhsm_asym_blob_size(fields,count);
    *output_length=0U;
    if((total==0U)||(output==NULL)||(capacity<total)) return false;
    output[0]='H'; output[1]='H'; output[2]='S'; output[3]='K';
    output[4]=1U;
    output[5]=kind;
    output[6]=(uint8_t)(algorithm&0xFFU);
    output[7]=(uint8_t)((algorithm>>8)&0xFFU);
    size_t offset=8U;
    for(size_t i=0;i<count;i++)
    {
        if((fields[i].length>0U)&&(fields[i].data==NULL)) return false;
        output[offset++]=fields[i].tag;
        hhsm_asym_put_u32_le(output+offset,(uint32_t)fields[i].length);
        offset+=4U;
        if(fields[i].length>0U)
        {
            memcpy(output+offset,fields[i].data,fields[i].length);
            offset+=fields[i].length;
        }
    }
    *output_length=offset;
    return true;
}

bool hhsm_asym_blob_parse(const uint8_t *data,size_t length,hhsm_asym_blob_t *blob)
{
    if((data==NULL)||(length<8U)||(blob==NULL)) return false;
    if((data[0]!='H')||(data[1]!='H')||(data[2]!='S')||(data[3]!='K')||(data[4]!=1U)) return false;
    memset(blob,0,sizeof(*blob));
    blob->kind=data[5];
    blob->algorithm=(uint16_t)((uint16_t)data[6]|((uint16_t)data[7]<<8));
    if((blob->kind!=HHSM_ASYM_KIND_PUBLIC)&&(blob->kind!=HHSM_ASYM_KIND_PRIVATE)) return false;
    size_t offset=8U;
    while(offset<length)
    {
        if((length-offset)<5U) return false;
        if(blob->field_count>=12U) return false;
        hhsm_asym_field_t *f=&blob->fields[blob->field_count];
        f->tag=data[offset++];
        uint32_t flen=hhsm_asym_get_u32_le(data+offset);
        offset+=4U;
        if((size_t)flen>(length-offset)) return false;
        f->data=data+offset;
        f->length=flen;
        offset+=flen;
        blob->field_count++;
    }
    return true;
}

const hhsm_asym_field_t *hhsm_asym_field_find(const hhsm_asym_blob_t *blob,uint8_t tag)
{
    if(blob==NULL) return NULL;
    for(size_t i=0;i<blob->field_count;i++)
    {
        if(blob->fields[i].tag==tag) return &blob->fields[i];
    }
    return NULL;
}

bool hhsm_asym_is_blob(const uint8_t *data,size_t length)
{
    return (data!=NULL)&&(length>=8U)&&(data[0]=='H')&&(data[1]=='H')&&(data[2]=='S')&&(data[3]=='K')&&(data[4]==1U);
}

void hhsm_asym_normalize_field(const uint8_t **data,size_t *length)
{
    if((data==NULL)||(length==NULL)) return;
    const uint8_t *p=*data;
    size_t len=*length;
    while((len>0U)&&(p!=NULL)&&(p[0]==0U))
    {
        p++;
        len--;
    }
    *data=p;
    *length=len;
}

/* ------------------------------------------------------------------------- */
/* 跨算法辅助                                                                 */
/* ------------------------------------------------------------------------- */

static size_t hhsm_asym_hash_length(hhsm_hash_algorithm_t hash)
{
    switch(hash)
    {
    case HHSM_HASH_MD5: return 16U;
    case HHSM_HASH_SHA1: return 20U;
    case HHSM_HASH_SHA224: return 28U;
    case HHSM_HASH_SHA256: return 32U;
    case HHSM_HASH_SHA384: return 48U;
    case HHSM_HASH_SHA512: return 64U;
    case HHSM_HASH_SHA512_224: return 28U;
    case HHSM_HASH_SHA512_256: return 32U;
    case HHSM_HASH_SHA3_224: return 28U;
    case HHSM_HASH_SHA3_256: return 32U;
    case HHSM_HASH_SHA3_384: return 48U;
    case HHSM_HASH_SHA3_512: return 64U;
    case HHSM_HASH_SM3: return 32U;
    default: return 0U;
    }
}

static bool hhsm_asym_digest(const hhsm_mech_context_t *ctx,hhsm_hash_algorithm_t hash,
        const uint8_t *message,size_t message_length,uint8_t *digest,size_t *digest_length)
{
    if((ctx==NULL)||(digest==NULL)||(digest_length==NULL)) return false;
    if(message_length==0U)
    {
        static const uint8_t empty=0;
        if(message==NULL) message=&empty;
    }
    if((message==NULL)&&(message_length>0U)) return false;
    if(hhsm_asym_hash_length(hash)==0U) return false;
    return hhsm_mech_hash_oneshot(hash,message,message_length,digest,64U,digest_length)==0;
}

static bool hhsm_asym_hash_oid(hhsm_hash_algorithm_t hash,const uint8_t **oid,size_t *oid_length)
{
    static const uint8_t oid_md5[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x05};
    static const uint8_t oid_sha1[]={0x2B,0x0E,0x03,0x02,0x1A};
    static const uint8_t oid_sha224[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x04};
    static const uint8_t oid_sha256[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x01};
    static const uint8_t oid_sha384[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x02};
    static const uint8_t oid_sha512[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x03};
    static const uint8_t oid_sha512_224[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x05};
    static const uint8_t oid_sha512_256[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x06};
    static const uint8_t oid_sha3_224[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x07};
    static const uint8_t oid_sha3_256[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x08};
    static const uint8_t oid_sha3_384[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x09};
    static const uint8_t oid_sha3_512[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x0A};
    static const uint8_t oid_sm3[]={0x2A,0x81,0x1C,0xCF,0x55,0x01,0x83,0x11};
    switch(hash)
    {
    case HHSM_HASH_MD5: *oid=oid_md5; *oid_length=sizeof(oid_md5); return true;
    case HHSM_HASH_SHA1: *oid=oid_sha1; *oid_length=sizeof(oid_sha1); return true;
    case HHSM_HASH_SHA224: *oid=oid_sha224; *oid_length=sizeof(oid_sha224); return true;
    case HHSM_HASH_SHA256: *oid=oid_sha256; *oid_length=sizeof(oid_sha256); return true;
    case HHSM_HASH_SHA384: *oid=oid_sha384; *oid_length=sizeof(oid_sha384); return true;
    case HHSM_HASH_SHA512: *oid=oid_sha512; *oid_length=sizeof(oid_sha512); return true;
    case HHSM_HASH_SHA512_224: *oid=oid_sha512_224; *oid_length=sizeof(oid_sha512_224); return true;
    case HHSM_HASH_SHA512_256: *oid=oid_sha512_256; *oid_length=sizeof(oid_sha512_256); return true;
    case HHSM_HASH_SHA3_224: *oid=oid_sha3_224; *oid_length=sizeof(oid_sha3_224); return true;
    case HHSM_HASH_SHA3_256: *oid=oid_sha3_256; *oid_length=sizeof(oid_sha3_256); return true;
    case HHSM_HASH_SHA3_384: *oid=oid_sha3_384; *oid_length=sizeof(oid_sha3_384); return true;
    case HHSM_HASH_SHA3_512: *oid=oid_sha3_512; *oid_length=sizeof(oid_sha3_512); return true;
    case HHSM_HASH_SM3: *oid=oid_sm3; *oid_length=sizeof(oid_sm3); return true;
    default: return false;
    }
}

static size_t hhsm_asym_digest_info_build(hhsm_hash_algorithm_t hash,const uint8_t *digest,size_t digest_length,
        uint8_t *output,size_t capacity)
{
    const uint8_t *oid=NULL;
    size_t oid_length=0U;
    if(!hhsm_asym_hash_oid(hash,&oid,&oid_length)) return 0U;
    size_t algorithm_length=2U+oid_length+2U;
    size_t content_length=2U+algorithm_length+2U+digest_length;
    if((content_length>127U)||((content_length+2U)>capacity)) return 0U;
    uint8_t *p=output;
    *p++=0x30;
    *p++=(uint8_t)content_length;
    *p++=0x30;
    *p++=(uint8_t)algorithm_length;
    *p++=0x06;
    *p++=(uint8_t)oid_length;
    memcpy(p,oid,oid_length);
    p+=oid_length;
    *p++=0x05;
    *p++=0x00;
    *p++=0x04;
    *p++=(uint8_t)digest_length;
    memcpy(p,digest,digest_length);
    p+=digest_length;
    return (size_t)(p-output);
}

static size_t hhsm_asym_der_length_bytes(size_t length)
{
    if(length<128U) return 1U;
    size_t bytes=0U;
    size_t value=length;
    while(value>0U) { bytes++; value>>=8U; }
    return bytes+1U;
}

static bool hhsm_asym_der_write_length(uint8_t *out,size_t capacity,size_t *offset,size_t length)
{
    if((out==NULL)||(offset==NULL)) return false;
    if(length<128U)
    {
        if(*offset>=capacity) return false;
        out[(*offset)++]=(uint8_t)length;
        return true;
    }
    size_t bytes=hhsm_asym_der_length_bytes(length)-1U;
    if((*offset+1U+bytes)>capacity) return false;
    out[(*offset)++]=(uint8_t)(0x80U|bytes);
    for(size_t i=bytes;i>0U;i--)
    {
        out[(*offset)++]=(uint8_t)((length>>(8U*(i-1U)))&0xFFU);
    }
    return true;
}

static bool hhsm_asym_der_read_length(const uint8_t *data,size_t length,size_t *offset,size_t *value)
{
    if((data==NULL)||(offset==NULL)||(value==NULL)||(*offset>=length)) return false;
    uint8_t first=data[(*offset)++];
    if((first&0x80U)==0U)
    {
        *value=first;
        return *value<=(length-*offset);
    }
    size_t bytes=first&0x7FU;
    if((bytes==0U)||(bytes>4U)||((*offset+bytes)>length)) return false;
    size_t result=0U;
    for(size_t i=0U;i<bytes;i++)
    {
        result=(result<<8U)|data[*offset+i];
    }
    if((bytes>1U)&&(data[*offset]==0U))
    {
        return false;
    }
    if((bytes==1U)&&(result<128U))
    {
        return false;
    }
    *offset+=bytes;
    if(result>(length-*offset)) return false;
    *value=result;
    return true;
}

static bool hhsm_asym_der_write_integer(uint8_t *out,size_t capacity,size_t *offset,
        const uint8_t *value,size_t value_length)
{
    if((out==NULL)||(offset==NULL)) return false;
    while((value_length>0U)&&(value!=NULL)&&(value[0]==0U))
    {
        value++;
        value_length--;
    }
    bool negative=(value_length>0U)&&((value[0]&0x80U)!=0U);
    size_t encoded_length=(value_length==0U)?1U:(value_length+(negative?1U:0U));
    if((*offset+1U+hhsm_asym_der_length_bytes(encoded_length)+encoded_length)>capacity) return false;
    out[(*offset)++]=0x02;
    if(!hhsm_asym_der_write_length(out,capacity,offset,encoded_length)) return false;
    if(value_length==0U)
    {
        out[(*offset)++]=0U;
        return true;
    }
    if(negative)
    {
        out[(*offset)++]=0U;
    }
    memcpy(out+*offset,value,value_length);
    *offset+=value_length;
    return true;
}

static bool hhsm_asym_ecc_sig_to_der(const uint8_t *raw,size_t raw_length,
        uint8_t *output,size_t capacity,size_t *output_length)
{
    if((raw==NULL)||(output==NULL)||(output_length==NULL)||(raw_length==0U)||((raw_length%2U)!=0U))
    {
        return false;
    }
    size_t part_length=raw_length/2U;
    uint8_t temp[2U*140U];
    size_t offset=0U;
    if(!hhsm_asym_der_write_integer(temp,sizeof(temp),&offset,raw,part_length)||
            !hhsm_asym_der_write_integer(temp,sizeof(temp),&offset,raw+part_length,part_length))
    {
        hsecure_zero(temp,sizeof(temp));
        return false;
    }
    size_t total=1U+hhsm_asym_der_length_bytes(offset)+offset;
    if(capacity<total)
    {
        hsecure_zero(temp,sizeof(temp));
        return false;
    }
    size_t out_offset=0U;
    output[out_offset++]=0x30;
    if(!hhsm_asym_der_write_length(output,capacity,&out_offset,offset))
    {
        hsecure_zero(temp,sizeof(temp));
        return false;
    }
    memcpy(output+out_offset,temp,offset);
    out_offset+=offset;
    hsecure_zero(temp,sizeof(temp));
    *output_length=out_offset;
    return true;
}

static bool hhsm_asym_ecc_sig_from_der(const uint8_t *der,size_t der_length,
        uint8_t *signature,size_t signature_length,size_t *decoded_length)
{
    if((der==NULL)||(signature==NULL)||(decoded_length==NULL)||
            (signature_length==0U)||((signature_length%2U)!=0U)||(der_length<2U)||(der[0]!=0x30))
    {
        return false;
    }
    size_t part_length=signature_length/2U;
    if(part_length>66U) return false;
    size_t offset=1U;
    size_t content_length=0U;
    if(!hhsm_asym_der_read_length(der,der_length,&offset,&content_length))
    {
        return false;
    }
    if((offset+content_length)!=der_length) return false;
    size_t content_end=der_length;
    memset(signature,0,signature_length);
    for(size_t index=0U;index<2U;index++)
    {
        if((offset+2U)>content_end) return false;
        if(der[offset++]!=0x02) return false;
        size_t integer_length=0U;
        if(!hhsm_asym_der_read_length(der,content_end,&offset,&integer_length)) return false;
        if((integer_length==0U)||(offset+integer_length)>content_end) return false;
        const uint8_t *value=der+offset;
        offset+=integer_length;
        if((value[0]&0x80U)!=0U) return false;
        while((integer_length>0U)&&(value[0]==0U))
        {
            value++;
            integer_length--;
        }
        if(integer_length>part_length) return false;
        if(integer_length>0U)
        {
            memcpy(signature+index*part_length+part_length-integer_length,value,integer_length);
        }
    }
    if(offset!=content_end) return false;
    *decoded_length=signature_length;
    return true;
}

static bool hhsm_asym_hash_to_pss(hhsm_hash_algorithm_t hash,hpss_hash_algorithm_t *out)
{
    if(out==NULL) return false;
    switch(hash)
    {
    case HHSM_HASH_SHA1: *out=HPSS_HASH_SHA1; return true;
    case HHSM_HASH_SHA224: *out=HPSS_HASH_SHA224; return true;
    case HHSM_HASH_SHA256: *out=HPSS_HASH_SHA256; return true;
    case HHSM_HASH_SHA384: *out=HPSS_HASH_SHA384; return true;
    case HHSM_HASH_SHA512: *out=HPSS_HASH_SHA512; return true;
    default: return false;
    }
}

static bool hhsm_asym_hash_to_oaep(hhsm_hash_algorithm_t hash,hrsa_oaep_hash_t *out)
{
    if(out==NULL) return false;
    switch(hash)
    {
    case HHSM_HASH_SHA1: *out=HRSA_OAEP_HASH_SHA1; return true;
    case HHSM_HASH_SHA224: *out=HRSA_OAEP_HASH_SHA224; return true;
    case HHSM_HASH_SHA256: *out=HRSA_OAEP_HASH_SHA256; return true;
    case HHSM_HASH_SHA384: *out=HRSA_OAEP_HASH_SHA384; return true;
    case HHSM_HASH_SHA512: *out=HRSA_OAEP_HASH_SHA512; return true;
    default: return false;
    }
}

/* ------------------------------------------------------------------------- */
/* 曲线映射                                                                   */
/* ------------------------------------------------------------------------- */

static size_t hhsm_ec_prime_bytes(hhsm_curve_t curve,const void **curve_ptr)
{
    const void *ptr=NULL;
    size_t bytes=0U;
#define HHSM_EC_PRIME_MAP(name,bytes_val,symbol) case name: ptr=&symbol; bytes=bytes_val; break
    switch(curve)
    {
    HHSM_EC_PRIME_MAP(HHSM_CURVE_SECP112R1,14U,hecdsa112_curve_secp112r1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_SECP112R2,14U,hecdsa112_curve_secp112r2);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_SECP128R1,16U,hecdsa128_curve_secp128r1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_SECP128R2,16U,hecdsa128_curve_secp128r2);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_SECP160K1,20U,hecdsa160_curve_secp160k1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_SECP160R1,20U,hecdsa160_curve_secp160r1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_SECP160R2,20U,hecdsa160_curve_secp160r2);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_BRAINPOOL_P160R1,20U,hecdsa160_curve_brainpoolP160r1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_SECP192K1,24U,hecdsa192_curve_secp192k1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_SECP192R1,24U,hecdsa192_curve_secp192r1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_PRIME192V1,24U,hecdsa192_curve_prime192v1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_PRIME192V2,24U,hecdsa192_curve_prime192v2);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_PRIME192V3,24U,hecdsa192_curve_prime192v3);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_BRAINPOOL_P192R1,24U,hecdsa192_curve_brainpoolP192r1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_SECP224K1,28U,hecdsa224_curve_secp224k1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_SECP224R1,28U,hecdsa224_curve_secp224r1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_BRAINPOOL_P224R1,28U,hecdsa224_curve_brainpoolP224r1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_PRIME239V1,30U,hecdsa239_curve_prime239v1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_PRIME239V2,30U,hecdsa239_curve_prime239v2);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_PRIME239V3,30U,hecdsa239_curve_prime239v3);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_SECP256K1,32U,hecdsa256_curve_secp256k1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_P256,32U,hecdsa256_curve_secp256r1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_BRAINPOOL_P256R1,32U,hecdsa256_curve_brainpoolP256r1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_BRAINPOOL_P320R1,40U,hecdsa320_curve_brainpoolP320r1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_SECP384R1,48U,hecdsa384_curve_secp384r1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_BRAINPOOL_P384R1,48U,hecdsa384_curve_brainpoolP384r1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_BRAINPOOL_P512R1,64U,hecdsa512_curve_brainpoolP512r1);
    HHSM_EC_PRIME_MAP(HHSM_CURVE_P521,66U,hecdsa521_curve_secp521r1);
    default: break;
    }
#undef HHSM_EC_PRIME_MAP
    if(curve_ptr!=NULL) *curve_ptr=ptr;
    return (ptr!=NULL)?bytes:0U;
}

static const hecdsa_bin_curve_t *hhsm_ec_bin_curve(hhsm_curve_t curve)
{
#define HHSM_EC_BIN_MAP(name,symbol) case name: return &symbol
    switch(curve)
    {
    HHSM_EC_BIN_MAP(HHSM_CURVE_SECT113R1,hecdsa_bin_curve_sect113r1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_SECT113R2,hecdsa_bin_curve_sect113r2);
    HHSM_EC_BIN_MAP(HHSM_CURVE_SECT131R1,hecdsa_bin_curve_sect131r1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_SECT131R2,hecdsa_bin_curve_sect131r2);
    HHSM_EC_BIN_MAP(HHSM_CURVE_SECT163K1,hecdsa_bin_curve_sect163k1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_SECT163R1,hecdsa_bin_curve_sect163r1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_SECT233K1,hecdsa_bin_curve_sect233k1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_SECT233R1,hecdsa_bin_curve_sect233r1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_SECT283K1,hecdsa_bin_curve_sect283k1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_SECT283R1,hecdsa_bin_curve_sect283r1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_SECT409K1,hecdsa_bin_curve_sect409k1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_SECT409R1,hecdsa_bin_curve_sect409r1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_SECT571K1,hecdsa_bin_curve_sect571k1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_SECT571R1,hecdsa_bin_curve_sect571r1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2PNB163V1,hecdsa_bin_curve_c2pnb163v1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2PNB163V2,hecdsa_bin_curve_c2pnb163v2);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2PNB163V3,hecdsa_bin_curve_c2pnb163v3);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2PNB176V1,hecdsa_bin_curve_c2pnb176v1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2TNB191V1,hecdsa_bin_curve_c2tnb191v1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2TNB191V2,hecdsa_bin_curve_c2tnb191v2);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2TNB191V3,hecdsa_bin_curve_c2tnb191v3);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2PNB208W1,hecdsa_bin_curve_c2pnb208w1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2TNB239V1,hecdsa_bin_curve_c2tnb239v1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2TNB239V2,hecdsa_bin_curve_c2tnb239v2);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2TNB239V3,hecdsa_bin_curve_c2tnb239v3);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2PNB272W1,hecdsa_bin_curve_c2pnb272w1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2PNB304W1,hecdsa_bin_curve_c2pnb304w1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2TNB359V1,hecdsa_bin_curve_c2tnb359v1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2PNB368W1,hecdsa_bin_curve_c2pnb368w1);
    HHSM_EC_BIN_MAP(HHSM_CURVE_C2TNB431R1,hecdsa_bin_curve_c2tnb431r1);
    default: return NULL;
    }
#undef HHSM_EC_BIN_MAP
}

size_t hhsm_ec_curve_bytes(hhsm_curve_t curve)
{
    const void *ptr=NULL;
    size_t bytes=hhsm_ec_prime_bytes(curve,&ptr);
    if(bytes>0U) return bytes;
    const hecdsa_bin_curve_t *bin=hhsm_ec_bin_curve(curve);
    if(bin!=NULL) return bin->bytes;
    return 0U;
}

bool hhsm_ec_prime_keygen(hhsm_curve_t curve,uint8_t *pub,size_t pub_cap,size_t *pub_len,
        uint8_t *priv,size_t priv_cap,size_t *priv_len)
{
    const void *ptr=NULL;
    size_t bytes=hhsm_ec_prime_bytes(curve,&ptr);
    if((bytes==0U)&&(ptr==NULL)&&(hhsm_ec_bin_curve(curve)==NULL)) return false;
#define HHSM_EC_KEYGEN_CASE(name,bits,symbol) \
    case name: { \
        uint8_t p[HECDSA##bits##_PUBLIC_KEY_SIZE]; \
        uint8_t k[HECDSA##bits##_PRIVATE_KEY_SIZE]; \
        memset(p,0,sizeof(p)); \
        memset(k,0,sizeof(k)); \
        if(!hecdsa##bits##_keygen(&symbol,p,k)) \
        { \
            hsecure_zero(p,sizeof(p)); hsecure_zero(k,sizeof(k)); return false; \
        } \
        if((pub_cap<sizeof(p))||(priv_cap<sizeof(k))) \
        { \
            hsecure_zero(p,sizeof(p)); hsecure_zero(k,sizeof(k)); return false; \
        } \
        memcpy(pub,p,sizeof(p)); memcpy(priv,k,sizeof(k)); \
        *pub_len=sizeof(p); *priv_len=sizeof(k); \
        hsecure_zero(p,sizeof(p)); hsecure_zero(k,sizeof(k)); \
        return true; \
    }
    switch(curve)
    {
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_SECP112R1,112,hecdsa112_curve_secp112r1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_SECP112R2,112,hecdsa112_curve_secp112r2);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_SECP128R1,128,hecdsa128_curve_secp128r1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_SECP128R2,128,hecdsa128_curve_secp128r2);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_SECP160K1,160,hecdsa160_curve_secp160k1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_SECP160R1,160,hecdsa160_curve_secp160r1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_SECP160R2,160,hecdsa160_curve_secp160r2);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_BRAINPOOL_P160R1,160,hecdsa160_curve_brainpoolP160r1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_SECP192K1,192,hecdsa192_curve_secp192k1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_SECP192R1,192,hecdsa192_curve_secp192r1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_PRIME192V1,192,hecdsa192_curve_prime192v1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_PRIME192V2,192,hecdsa192_curve_prime192v2);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_PRIME192V3,192,hecdsa192_curve_prime192v3);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_BRAINPOOL_P192R1,192,hecdsa192_curve_brainpoolP192r1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_SECP224K1,224,hecdsa224_curve_secp224k1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_SECP224R1,224,hecdsa224_curve_secp224r1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_BRAINPOOL_P224R1,224,hecdsa224_curve_brainpoolP224r1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_PRIME239V1,239,hecdsa239_curve_prime239v1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_PRIME239V2,239,hecdsa239_curve_prime239v2);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_PRIME239V3,239,hecdsa239_curve_prime239v3);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_SECP256K1,256,hecdsa256_curve_secp256k1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_P256,256,hecdsa256_curve_secp256r1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_BRAINPOOL_P256R1,256,hecdsa256_curve_brainpoolP256r1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_BRAINPOOL_P320R1,320,hecdsa320_curve_brainpoolP320r1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_SECP384R1,384,hecdsa384_curve_secp384r1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_BRAINPOOL_P384R1,384,hecdsa384_curve_brainpoolP384r1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_BRAINPOOL_P512R1,512,hecdsa512_curve_brainpoolP512r1);
    HHSM_EC_KEYGEN_CASE(HHSM_CURVE_P521,521,hecdsa521_curve_secp521r1);
    default: break;
    }
#undef HHSM_EC_KEYGEN_CASE
    (void)bytes;
    const hecdsa_bin_curve_t *bin=hhsm_ec_bin_curve(curve);
    if(bin==NULL) return false;
    uint8_t p[HECDSA_BIN_MAX_PUBLIC_KEY_SIZE];
    uint8_t k[HECDSA_BIN_MAX_PRIVATE_KEY_SIZE];
    memset(p,0,sizeof(p));
    memset(k,0,sizeof(k));
    size_t pb=hecdsa_bin_public_key_size(bin);
    size_t kb=hecdsa_bin_private_key_size(bin);
    if((pb==0U)||(kb==0U)||(pb>sizeof(p))||(kb>sizeof(k))) { hsecure_zero(p,sizeof(p)); hsecure_zero(k,sizeof(k)); return false; }
    if(!hecdsa_bin_keygen(bin,p,k)) { hsecure_zero(p,sizeof(p)); hsecure_zero(k,sizeof(k)); return false; }
    if((pub_cap<pb)||(priv_cap<kb)) { hsecure_zero(p,sizeof(p)); hsecure_zero(k,sizeof(k)); return false; }
    memcpy(pub,p,pb);
    memcpy(priv,k,kb);
    *pub_len=pb;
    *priv_len=kb;
    hsecure_zero(p,sizeof(p));
    hsecure_zero(k,sizeof(k));
    return true;
}

bool hhsm_ec_prime_pub_from_priv(hhsm_curve_t curve,uint8_t *pub,size_t pub_cap,size_t *pub_len,
        const uint8_t *priv,size_t priv_len)
{
#define HHSM_EC_PUB_CASE(name,bits,symbol) \
    case name: { \
        if(priv_len!=HECDSA##bits##_PRIVATE_KEY_SIZE) return false; \
        uint8_t p[HECDSA##bits##_PUBLIC_KEY_SIZE]; \
        if(!hecdsa##bits##_public_key_from_private(&symbol,p,priv)) return false; \
        if(pub_cap<sizeof(p)) return false; \
        memcpy(pub,p,sizeof(p)); *pub_len=sizeof(p); return true; \
    }
    switch(curve)
    {
    HHSM_EC_PUB_CASE(HHSM_CURVE_SECP112R1,112,hecdsa112_curve_secp112r1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_SECP112R2,112,hecdsa112_curve_secp112r2);
    HHSM_EC_PUB_CASE(HHSM_CURVE_SECP128R1,128,hecdsa128_curve_secp128r1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_SECP128R2,128,hecdsa128_curve_secp128r2);
    HHSM_EC_PUB_CASE(HHSM_CURVE_SECP160K1,160,hecdsa160_curve_secp160k1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_SECP160R1,160,hecdsa160_curve_secp160r1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_SECP160R2,160,hecdsa160_curve_secp160r2);
    HHSM_EC_PUB_CASE(HHSM_CURVE_BRAINPOOL_P160R1,160,hecdsa160_curve_brainpoolP160r1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_SECP192K1,192,hecdsa192_curve_secp192k1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_SECP192R1,192,hecdsa192_curve_secp192r1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_PRIME192V1,192,hecdsa192_curve_prime192v1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_PRIME192V2,192,hecdsa192_curve_prime192v2);
    HHSM_EC_PUB_CASE(HHSM_CURVE_PRIME192V3,192,hecdsa192_curve_prime192v3);
    HHSM_EC_PUB_CASE(HHSM_CURVE_BRAINPOOL_P192R1,192,hecdsa192_curve_brainpoolP192r1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_SECP224K1,224,hecdsa224_curve_secp224k1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_SECP224R1,224,hecdsa224_curve_secp224r1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_BRAINPOOL_P224R1,224,hecdsa224_curve_brainpoolP224r1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_PRIME239V1,239,hecdsa239_curve_prime239v1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_PRIME239V2,239,hecdsa239_curve_prime239v2);
    HHSM_EC_PUB_CASE(HHSM_CURVE_PRIME239V3,239,hecdsa239_curve_prime239v3);
    HHSM_EC_PUB_CASE(HHSM_CURVE_SECP256K1,256,hecdsa256_curve_secp256k1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_P256,256,hecdsa256_curve_secp256r1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_BRAINPOOL_P256R1,256,hecdsa256_curve_brainpoolP256r1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_BRAINPOOL_P320R1,320,hecdsa320_curve_brainpoolP320r1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_SECP384R1,384,hecdsa384_curve_secp384r1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_BRAINPOOL_P384R1,384,hecdsa384_curve_brainpoolP384r1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_BRAINPOOL_P512R1,512,hecdsa512_curve_brainpoolP512r1);
    HHSM_EC_PUB_CASE(HHSM_CURVE_P521,521,hecdsa521_curve_secp521r1);
    default: break;
    }
#undef HHSM_EC_PUB_CASE
    const hecdsa_bin_curve_t *bin=hhsm_ec_bin_curve(curve);
    if(bin==NULL) return false;
    size_t pb=hecdsa_bin_public_key_size(bin);
    size_t kb=hecdsa_bin_private_key_size(bin);
    if((priv_len!=kb)||(pb==0U)||(pub_cap<pb)) return false;
    if(!hecdsa_bin_public_key_from_private(bin,pub,priv)) return false;
    *pub_len=pb;
    return true;
}

static bool hhsm_ec_prime_sign(hhsm_curve_t curve,const uint8_t *priv,size_t priv_len,
        const uint8_t *hash,size_t hash_len,uint8_t *sig,size_t *sig_len)
{
#define HHSM_EC_SIGN_CASE(name,bits,symbol) \
    case name: { \
        if(priv_len!=HECDSA##bits##_PRIVATE_KEY_SIZE) return false; \
        uint8_t h[HECDSA##bits##_BYTES]; \
        memset(h,0,sizeof(h)); \
        if(hash_len>=sizeof(h)) memcpy(h,hash,sizeof(h)); \
        else memcpy(h+sizeof(h)-hash_len,hash,hash_len); \
        uint8_t s[sizeof(h)*2U]; \
        memset(s,0,sizeof(s)); \
        if(!hecdsa##bits##_sign(&symbol,priv,h,s)) \
        { \
            hsecure_zero(h,sizeof(h)); hsecure_zero(s,sizeof(s)); return false; \
        } \
        memcpy(sig,s,sizeof(s)); *sig_len=sizeof(s); \
        hsecure_zero(h,sizeof(h)); hsecure_zero(s,sizeof(s)); \
        return true; \
    }
    switch(curve)
    {
    HHSM_EC_SIGN_CASE(HHSM_CURVE_SECP112R1,112,hecdsa112_curve_secp112r1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_SECP112R2,112,hecdsa112_curve_secp112r2);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_SECP128R1,128,hecdsa128_curve_secp128r1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_SECP128R2,128,hecdsa128_curve_secp128r2);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_SECP160K1,160,hecdsa160_curve_secp160k1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_SECP160R1,160,hecdsa160_curve_secp160r1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_SECP160R2,160,hecdsa160_curve_secp160r2);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_BRAINPOOL_P160R1,160,hecdsa160_curve_brainpoolP160r1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_SECP192K1,192,hecdsa192_curve_secp192k1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_SECP192R1,192,hecdsa192_curve_secp192r1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_PRIME192V1,192,hecdsa192_curve_prime192v1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_PRIME192V2,192,hecdsa192_curve_prime192v2);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_PRIME192V3,192,hecdsa192_curve_prime192v3);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_BRAINPOOL_P192R1,192,hecdsa192_curve_brainpoolP192r1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_SECP224K1,224,hecdsa224_curve_secp224k1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_SECP224R1,224,hecdsa224_curve_secp224r1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_BRAINPOOL_P224R1,224,hecdsa224_curve_brainpoolP224r1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_PRIME239V1,239,hecdsa239_curve_prime239v1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_PRIME239V2,239,hecdsa239_curve_prime239v2);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_PRIME239V3,239,hecdsa239_curve_prime239v3);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_SECP256K1,256,hecdsa256_curve_secp256k1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_P256,256,hecdsa256_curve_secp256r1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_BRAINPOOL_P256R1,256,hecdsa256_curve_brainpoolP256r1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_BRAINPOOL_P320R1,320,hecdsa320_curve_brainpoolP320r1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_SECP384R1,384,hecdsa384_curve_secp384r1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_BRAINPOOL_P384R1,384,hecdsa384_curve_brainpoolP384r1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_BRAINPOOL_P512R1,512,hecdsa512_curve_brainpoolP512r1);
    HHSM_EC_SIGN_CASE(HHSM_CURVE_P521,521,hecdsa521_curve_secp521r1);
    default: break;
    }
#undef HHSM_EC_SIGN_CASE
    const hecdsa_bin_curve_t *bin=hhsm_ec_bin_curve(curve);
    if(bin==NULL) return false;
    size_t kb=hecdsa_bin_private_key_size(bin);
    size_t sig_size=hecdsa_bin_signature_size(bin);
    if((priv_len!=kb)||(sig_size==0U)) return false;
    if(!hecdsa_bin_sign(bin,priv,hash,hash_len,sig)) return false;
    *sig_len=sig_size;
    return true;
}

static bool hhsm_ec_prime_verify(hhsm_curve_t curve,const uint8_t *pub,size_t pub_len,
        const uint8_t *hash,size_t hash_len,const uint8_t *sig,size_t sig_len)
{
#define HHSM_EC_VERIFY_CASE(name,bits,symbol) \
    case name: { \
        if((pub_len!=HECDSA##bits##_PUBLIC_KEY_SIZE)||(sig_len!=HECDSA##bits##_SIGNATURE_SIZE)) return false; \
        uint8_t h[HECDSA##bits##_BYTES]; \
        memset(h,0,sizeof(h)); \
        if(hash_len>=sizeof(h)) memcpy(h,hash,sizeof(h)); \
        else memcpy(h+sizeof(h)-hash_len,hash,hash_len); \
        bool ok=hecdsa##bits##_verify(&symbol,pub,h,sig)!=0; \
        hsecure_zero(h,sizeof(h)); \
        return ok; \
    }
    switch(curve)
    {
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_SECP112R1,112,hecdsa112_curve_secp112r1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_SECP112R2,112,hecdsa112_curve_secp112r2);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_SECP128R1,128,hecdsa128_curve_secp128r1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_SECP128R2,128,hecdsa128_curve_secp128r2);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_SECP160K1,160,hecdsa160_curve_secp160k1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_SECP160R1,160,hecdsa160_curve_secp160r1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_SECP160R2,160,hecdsa160_curve_secp160r2);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_BRAINPOOL_P160R1,160,hecdsa160_curve_brainpoolP160r1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_SECP192K1,192,hecdsa192_curve_secp192k1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_SECP192R1,192,hecdsa192_curve_secp192r1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_PRIME192V1,192,hecdsa192_curve_prime192v1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_PRIME192V2,192,hecdsa192_curve_prime192v2);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_PRIME192V3,192,hecdsa192_curve_prime192v3);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_BRAINPOOL_P192R1,192,hecdsa192_curve_brainpoolP192r1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_SECP224K1,224,hecdsa224_curve_secp224k1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_SECP224R1,224,hecdsa224_curve_secp224r1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_BRAINPOOL_P224R1,224,hecdsa224_curve_brainpoolP224r1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_PRIME239V1,239,hecdsa239_curve_prime239v1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_PRIME239V2,239,hecdsa239_curve_prime239v2);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_PRIME239V3,239,hecdsa239_curve_prime239v3);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_SECP256K1,256,hecdsa256_curve_secp256k1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_P256,256,hecdsa256_curve_secp256r1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_BRAINPOOL_P256R1,256,hecdsa256_curve_brainpoolP256r1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_BRAINPOOL_P320R1,320,hecdsa320_curve_brainpoolP320r1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_SECP384R1,384,hecdsa384_curve_secp384r1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_BRAINPOOL_P384R1,384,hecdsa384_curve_brainpoolP384r1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_BRAINPOOL_P512R1,512,hecdsa512_curve_brainpoolP512r1);
    HHSM_EC_VERIFY_CASE(HHSM_CURVE_P521,521,hecdsa521_curve_secp521r1);
    default: break;
    }
#undef HHSM_EC_VERIFY_CASE
    const hecdsa_bin_curve_t *bin=hhsm_ec_bin_curve(curve);
    if(bin==NULL) return false;
    size_t pb=hecdsa_bin_public_key_size(bin);
    size_t sb=hecdsa_bin_signature_size(bin);
    if((pub_len!=pb)||(sig_len!=sb)) return false;
    return hecdsa_bin_verify(bin,pub,hash,hash_len,sig);
}

hgost_curve_id_t hhsm_gost_curve_id(hhsm_curve_t curve)
{
    switch(curve)
    {
    case HHSM_CURVE_GC256A: return HGOST_CURVE_GC256A;
    case HHSM_CURVE_GC256B: return HGOST_CURVE_GC256B;
    case HHSM_CURVE_GC256C: return HGOST_CURVE_GC256C;
    case HHSM_CURVE_GC256D: return HGOST_CURVE_GC256D;
    case HHSM_CURVE_GC512A: return HGOST_CURVE_GC512A;
    case HHSM_CURVE_GC512B: return HGOST_CURVE_GC512B;
    case HHSM_CURVE_GC512C: return HGOST_CURVE_GC512C;
    default: return HGOST_CURVE_UNKNOWN;
    }
}

/* ------------------------------------------------------------------------- */
/* RSA                                                                        */
/* ------------------------------------------------------------------------- */

typedef struct hhsm_rsa_parsed
{
    const uint8_t *n; size_t n_length;
    const uint8_t *e; size_t e_length;
    const uint8_t *d; size_t d_length;
    const uint8_t *p; size_t p_length;
    const uint8_t *q; size_t q_length;
    const uint8_t *dp; size_t dp_length;
    const uint8_t *dq; size_t dq_length;
    const uint8_t *qinv; size_t qinv_length;
    size_t bits;
    size_t key_bytes;
    bool has_private;
    bool has_crt;
} hhsm_rsa_parsed_t;

static bool hhsm_rsa_parse(const uint8_t *data,size_t length,bool require_private,hhsm_rsa_parsed_t *parsed)
{
    if((data==NULL)||(parsed==NULL)) return false;
    memset(parsed,0,sizeof(*parsed));
    hhsm_asym_blob_t blob;
    if(!hhsm_asym_is_blob(data,length)||!hhsm_asym_blob_parse(data,length,&blob)||
            (blob.algorithm!=(uint16_t)HHSM_MECH_RSA_PKCS1_V15&&blob.algorithm!=(uint16_t)HHSM_MECH_RSA_PSS&&
             blob.algorithm!=(uint16_t)HHSM_MECH_RSA_OAEP&&blob.algorithm!=(uint16_t)HHSM_MECH_RSA_RSASVE))
    {
        return false;
    }
    if((require_private&&blob.kind!=HHSM_ASYM_KIND_PRIVATE)||
            ((!require_private)&&(blob.kind!=HHSM_ASYM_KIND_PUBLIC)&&(blob.kind!=HHSM_ASYM_KIND_PRIVATE)))
    {
        return false;
    }
#define HHSM_RSA_GET(tag,field) do { \
        const hhsm_asym_field_t *f=hhsm_asym_field_find(&blob,(tag)); \
        if(f!=NULL) { parsed->field=f->data; parsed->field##_length=f->length; hhsm_asym_normalize_field(&parsed->field,&parsed->field##_length); } \
    } while(0)
    HHSM_RSA_GET(1,n);
    HHSM_RSA_GET(2,e);
    HHSM_RSA_GET(3,d);
    HHSM_RSA_GET(4,p);
    HHSM_RSA_GET(5,q);
    HHSM_RSA_GET(6,dp);
    HHSM_RSA_GET(7,dq);
    HHSM_RSA_GET(8,qinv);
#undef HHSM_RSA_GET
    if((parsed->n_length==0U)||(parsed->e_length==0U)) return false;
    size_t top=parsed->n[0];
    size_t top_bits=0U;
    while(top!=0U) { top>>=1; top_bits++; }
    if((top_bits==0U)||(parsed->n_length>(SIZE_MAX/8U))) return false;
    parsed->key_bytes=parsed->n_length;
    parsed->bits=parsed->n_length*8U;
    (void)top_bits;
    if(blob.kind==HHSM_ASYM_KIND_PRIVATE)
    {
        parsed->has_private=(parsed->d_length>0U);
        parsed->has_crt=(parsed->p_length>0U)&&(parsed->q_length>0U)&&
                        (parsed->dp_length>0U)&&(parsed->dq_length>0U)&&(parsed->qinv_length>0U);
        if(require_private&&(!parsed->has_private))
        {
            return false;
        }
        if(require_private&&!parsed->has_crt)
        {
            if(parsed->d_length==0U) return false;
        }
    }
    return true;
}

static bool hhsm_rsa_validate_parsed(const hhsm_rsa_parsed_t *parsed,bool private_key)
{
    if((parsed==NULL)||(parsed->n==NULL)||(parsed->e==NULL)) return false;
    if(!hpss_rsa_modulus_policy_check(parsed->n,parsed->n_length,NULL,NULL)) return false;
    if(!hpss_rsa_public_exponent_policy_check(parsed->e,parsed->e_length,parsed->n_length)) return false;
    size_t bits=parsed->bits;
    if((bits!=parsed->key_bytes*8U)||(bits<hrsa_key_bytes(256U))) return false;
    size_t public_size=hrsa_public_key_size(bits);
    void *public_buffer=hmalloc(public_size);
    bool ok=false;
    if(public_buffer!=NULL)
    {
        hrsa_public_key_t *public_key=hrsa_public_key_init(public_buffer,public_size,bits);
        if(public_key!=NULL)
        {
            hrsa_public_key_load_n(public_key,parsed->n,parsed->n_length);
            hrsa_public_key_load_e(public_key,parsed->e,parsed->e_length);
            ok=hrsa_public_key_is_ok(public_key);
        }
        hsecure_zero(public_buffer,public_size);
        hfree(public_buffer);
    }
    if((!ok)||(!private_key))
    {
        return ok;
    }
    if(parsed->has_crt)
    {
        size_t crt_size=hrsa_private_key_crt_size(bits);
        void *crt_buffer=(crt_size>0U)?hmalloc(crt_size):NULL;
        ok=false;
        if(crt_buffer!=NULL)
        {
            hrsa_private_key_crt_t *crt=hrsa_private_key_crt_init(crt_buffer,crt_size,bits);
            if(crt!=NULL)
            {
                hrsa_private_key_crt_load_n(crt,parsed->n,parsed->n_length);
                hrsa_private_key_crt_load_e(crt,parsed->e,parsed->e_length);
                hrsa_private_key_crt_load_d(crt,parsed->d,parsed->d_length);
                hrsa_private_key_crt_load_p(crt,parsed->p,parsed->p_length);
                hrsa_private_key_crt_load_q(crt,parsed->q,parsed->q_length);
                hrsa_private_key_crt_load_dp(crt,parsed->dp,parsed->dp_length);
                hrsa_private_key_crt_load_dq(crt,parsed->dq,parsed->dq_length);
                hrsa_private_key_crt_load_qinv(crt,parsed->qinv,parsed->qinv_length);
                ok=hrsa_private_key_crt_is_ok(crt);
            }
            hsecure_zero(crt_buffer,crt_size);
            hfree(crt_buffer);
        }
        return ok;
    }
    size_t private_size=hrsa_private_key_size(bits);
    void *private_buffer=(private_size>0U)?hmalloc(private_size):NULL;
    ok=false;
    if(private_buffer!=NULL)
    {
        hrsa_private_key_t *key=hrsa_private_key_init(private_buffer,private_size,bits);
        if(key!=NULL)
        {
            hrsa_private_key_load_n(key,parsed->n,parsed->n_length);
            hrsa_private_key_load_d(key,parsed->d,parsed->d_length);
            ok=hrsa_private_key_is_ok(key);
        }
        hsecure_zero(private_buffer,private_size);
        hfree(private_buffer);
    }
    return ok;
}

static bool hhsm_rsa_fill_fixed_key(const hhsm_rsa_parsed_t *parsed,hrsa_key_t *key,bool private_key)
{
    if((parsed==NULL)||(key==NULL)||(parsed->bits>4096U)) return false;
    memset(key,0,sizeof(*key));
    if((parsed->n_length>HRSA_KEY_MAX_BYTES)||(parsed->e_length>HRSA_KEY_MAX_BYTES)||
            (parsed->d_length>HRSA_KEY_MAX_BYTES)||(parsed->p_length>HRSA_KEY_MAX_BYTES)||
            (parsed->q_length>HRSA_KEY_MAX_BYTES)||(parsed->dp_length>HRSA_KEY_MAX_BYTES)||
            (parsed->dq_length>HRSA_KEY_MAX_BYTES)||(parsed->qinv_length>HRSA_KEY_MAX_BYTES))
    {
        return false;
    }
    memcpy(key->n,parsed->n,parsed->n_length); key->n_length=parsed->n_length;
    memcpy(key->e,parsed->e,parsed->e_length); key->e_length=parsed->e_length;
    if(private_key)
    {
        memcpy(key->d,parsed->d,parsed->d_length); key->d_length=parsed->d_length;
        if(parsed->has_crt)
        {
            memcpy(key->p,parsed->p,parsed->p_length); key->p_length=parsed->p_length;
            memcpy(key->q,parsed->q,parsed->q_length); key->q_length=parsed->q_length;
            memcpy(key->dp,parsed->dp,parsed->dp_length); key->dp_length=parsed->dp_length;
            memcpy(key->dq,parsed->dq,parsed->dq_length); key->dq_length=parsed->dq_length;
            memcpy(key->qinv,parsed->qinv,parsed->qinv_length); key->qinv_length=parsed->qinv_length;
        }
    }
    return true;
}

static bool hhsm_rsa_private_raw(const hhsm_rsa_parsed_t *parsed,const uint8_t *input,uint8_t *output)
{
    size_t bits=parsed->bits;
    size_t key_bytes=parsed->key_bytes;
    bool ok=false;
    if(parsed->has_crt)
    {
        size_t crt_size=hrsa_private_key_crt_size(bits);
        void *crt_buffer=(crt_size>0U)?hmalloc(crt_size):NULL;
        if(crt_buffer!=NULL)
        {
            hrsa_private_key_crt_t *crt=hrsa_private_key_crt_init(crt_buffer,crt_size,bits);
            if(crt!=NULL)
            {
                hrsa_private_key_crt_load_n(crt,parsed->n,parsed->n_length);
                hrsa_private_key_crt_load_e(crt,parsed->e,parsed->e_length);
                hrsa_private_key_crt_load_d(crt,parsed->d,parsed->d_length);
                hrsa_private_key_crt_load_p(crt,parsed->p,parsed->p_length);
                hrsa_private_key_crt_load_q(crt,parsed->q,parsed->q_length);
                hrsa_private_key_crt_load_dp(crt,parsed->dp,parsed->dp_length);
                hrsa_private_key_crt_load_dq(crt,parsed->dq,parsed->dq_length);
                hrsa_private_key_crt_load_qinv(crt,parsed->qinv,parsed->qinv_length);
                hrsa_crt_context_t *crt_ctx=hrsa_crt_context_create_for_bits(bits);
                if(crt_ctx!=NULL)
                {
                    ok=hrsa_encipher_crt(crt_ctx,output,input,crt);
                    hrsa_crt_context_destroy(crt_ctx);
                }
            }
            hsecure_zero(crt_buffer,crt_size);
            hfree(crt_buffer);
        }
        return ok;
    }
    size_t private_size=hrsa_private_key_size(bits);
    size_t context_size=hrsa_context_size(bits);
    void *private_buffer=(private_size>0U)?hmalloc(private_size):NULL;
    void *context_buffer=(context_size>0U)?hmalloc(context_size):NULL;
    if((private_buffer!=NULL)&&(context_buffer!=NULL))
    {
        hrsa_private_key_t *key=hrsa_private_key_init(private_buffer,private_size,bits);
        hrsa_context_t *ctx=hrsa_context_init(context_buffer,context_size,bits);
        if((key!=NULL)&&(ctx!=NULL))
        {
            hrsa_private_key_load_n(key,parsed->n,parsed->n_length);
            hrsa_private_key_load_d(key,parsed->d,parsed->d_length);
            if(hrsa_private_key_is_ok(key))
            {
                ok=hrsa_encipher(ctx,output,input,key);
            }
        }
    }
    if(private_buffer!=NULL)
    {
        hsecure_zero(private_buffer,private_size);
        hfree(private_buffer);
    }
    if(context_buffer!=NULL)
    {
        hsecure_zero(context_buffer,context_size);
        hfree(context_buffer);
    }
    (void)key_bytes;
    return ok;
}

static bool hhsm_rsa_public_raw(const hhsm_rsa_parsed_t *parsed,const uint8_t *input,uint8_t *output)
{
    size_t bits=parsed->bits;
    size_t public_size=hrsa_public_key_size(bits);
    size_t context_size=hrsa_context_size(bits);
    void *public_buffer=(public_size>0U)?hmalloc(public_size):NULL;
    void *context_buffer=(context_size>0U)?hmalloc(context_size):NULL;
    bool ok=false;
    if((public_buffer!=NULL)&&(context_buffer!=NULL))
    {
        hrsa_public_key_t *key=hrsa_public_key_init(public_buffer,public_size,bits);
        hrsa_context_t *ctx=hrsa_context_init(context_buffer,context_size,bits);
        if((key!=NULL)&&(ctx!=NULL))
        {
            hrsa_public_key_load_n(key,parsed->n,parsed->n_length);
            hrsa_public_key_load_e(key,parsed->e,parsed->e_length);
            if(hrsa_public_key_is_ok(key))
            {
                ok=hrsa_decipher(ctx,output,input,key);
            }
        }
    }
    if(public_buffer!=NULL)
    {
        hsecure_zero(public_buffer,public_size);
        hfree(public_buffer);
    }
    if(context_buffer!=NULL)
    {
        hsecure_zero(context_buffer,context_size);
        hfree(context_buffer);
    }
    return ok;
}

static hhsm_error_t hhsm_rsa_generate(hhsm_object_record_t *record,const hhsm_mechanism_params_t *params)
{
    size_t bits=(params!=NULL&&params->key_bits!=0U)?params->key_bits:2048U;
    if((bits<256U)||((bits%32U)!=0U)||(bits>hpss_rsa_max_modulus_bits())||(bits<hpss_rsa_min_modulus_bits()))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint32_t exponent=(params!=NULL&&params->public_exponent!=0U)?params->public_exponent:65537U;
    if((exponent<3U)||((exponent&1U)==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t keygen_size=hrsa_keygen_context_size(bits);
    size_t public_size=hrsa_public_key_size(bits);
    size_t private_size=hrsa_private_key_size(bits);
    size_t crt_size=hrsa_private_key_crt_size(bits);
    void *keygen_buffer=(keygen_size>0U)?hmalloc(keygen_size):NULL;
    void *public_buffer=(public_size>0U)?hmalloc(public_size):NULL;
    void *private_buffer=(private_size>0U)?hmalloc(private_size):NULL;
    void *crt_buffer=(crt_size>0U)?hmalloc(crt_size):NULL;
    bool ok=false;
    hhsm_error_t err=HHSM_ERR_INTERNAL;
    if((keygen_buffer!=NULL)&&(public_buffer!=NULL)&&(private_buffer!=NULL)&&(crt_buffer!=NULL))
    {
        hrsa_keygen_context_t *kg=hrsa_keygen_context_init(keygen_buffer,keygen_size,bits);
        hrsa_public_key_t *pub=hrsa_public_key_init(public_buffer,public_size,bits);
        hrsa_private_key_t *priv=hrsa_private_key_init(private_buffer,private_size,bits);
        hrsa_private_key_crt_t *crt=hrsa_private_key_crt_init(crt_buffer,crt_size,bits);
        if((kg!=NULL)&&(pub!=NULL)&&(priv!=NULL)&&(crt!=NULL))
        {
            ok=hrsa_keygen_with_exponent(kg,pub,priv,crt,exponent);
        }
        if(ok)
        {
            size_t key_bytes=hrsa_key_bytes(bits);
            uint8_t field_data[8][HRSA_CRT_MAX_BYTES];
            size_t field_len[8]={0};
            bool stored=true;
            if(key_bytes==0U||key_bytes>HRSA_CRT_MAX_BYTES)
            {
                stored=false;
            }
            if(stored)
            {
                memset(field_data,0,sizeof(field_data));
                hrsa_private_key_crt_store_n(field_data[0],key_bytes,crt);
                field_len[0]=key_bytes;
                hrsa_private_key_crt_store_e(field_data[1],key_bytes,crt);
                field_len[1]=key_bytes;
                hrsa_private_key_crt_store_d(field_data[2],key_bytes,crt);
                field_len[2]=key_bytes;
                hrsa_private_key_crt_store_p(field_data[3],key_bytes,crt);
                field_len[3]=key_bytes;
                hrsa_private_key_crt_store_q(field_data[4],key_bytes,crt);
                field_len[4]=key_bytes;
                hrsa_private_key_crt_store_dp(field_data[5],key_bytes,crt);
                field_len[5]=key_bytes;
                hrsa_private_key_crt_store_dq(field_data[6],key_bytes,crt);
                field_len[6]=key_bytes;
                hrsa_private_key_crt_store_qinv(field_data[7],key_bytes,crt);
                field_len[7]=key_bytes;
                hhsm_asym_field_t fields[8];
                memset(fields,0,sizeof(fields));
                for(size_t i=0;i<8;i++)
                {
                    const uint8_t *p=field_data[i];
                    size_t len=field_len[i];
                    hhsm_asym_normalize_field(&p,&len);
                    if((len==0U)||(len>UINT32_MAX))
                    {
                        stored=false;
                        break;
                    }
                    fields[i].tag=(uint8_t)(i+1U);
                    fields[i].data=p;
                    fields[i].length=len;
                }
                if(stored)
                {
                    size_t blob_length=0U;
                    if(hhsm_asym_blob_build(HHSM_ASYM_KIND_PRIVATE,(uint16_t)record->algorithm,fields,8,
                            record->material,sizeof(record->material),&blob_length))
                    {
                        record->material_length=blob_length;
                        err=HHSM_OK;
                    }
                    else
                    {
                        err=HHSM_ERR_BUFFER_TOO_SMALL;
                    }
                }
                hsecure_zero(field_data,sizeof(field_data));
            }
        }
    }
    if(keygen_buffer!=NULL) { hsecure_zero(keygen_buffer,keygen_size); hfree(keygen_buffer); }
    if(public_buffer!=NULL) { hsecure_zero(public_buffer,public_size); hfree(public_buffer); }
    if(private_buffer!=NULL) { hsecure_zero(private_buffer,private_size); hfree(private_buffer); }
    if(crt_buffer!=NULL) { hsecure_zero(crt_buffer,crt_size); hfree(crt_buffer); }
    if(err!=HHSM_OK)
    {
        hsecure_zero(record->material,sizeof(record->material));
        record->material_length=0U;
    }
    return err;
}

static hhsm_error_t hhsm_rsa_sign_pkcs1(const hhsm_mech_context_t *ctx,const hhsm_rsa_parsed_t *parsed,
        const uint8_t *message,size_t message_length,uint8_t *output,size_t capacity,size_t *outlen)
{
    hhsm_hash_algorithm_t hash=(ctx->params.hash!=HHSM_HASH_NONE)?ctx->params.hash:HHSM_HASH_SHA256;
    uint8_t digest[64];
    size_t digest_length=0U;
    if(!hhsm_asym_digest(ctx,hash,message,message_length,digest,&digest_length))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t digest_info[96];
    size_t digest_info_length=hhsm_asym_digest_info_build(hash,digest,digest_length,digest_info,sizeof(digest_info));
    hsecure_zero(digest,sizeof(digest));
    if((digest_info_length==0U)||(capacity<parsed->key_bytes))
    {
        hsecure_zero(digest_info,sizeof(digest_info));
        return (digest_info_length==0U)?HHSM_ERR_INVALID_ARGUMENT:HHSM_ERR_BUFFER_TOO_SMALL;
    }
    uint8_t *block=(uint8_t *)hmalloc(parsed->key_bytes);
    if(block==NULL)
    {
        hsecure_zero(digest_info,sizeof(digest_info));
        return HHSM_ERR_NO_MEMORY;
    }
    bool ok=false;
    if(hpkcs1_padding(block,parsed->key_bytes,digest_info,digest_info_length,HPKCS1_BT_TYPE_1))
    {
        ok=hhsm_rsa_private_raw(parsed,block,output);
    }
    hsecure_zero(block,parsed->key_bytes);
    hfree(block);
    hsecure_zero(digest_info,sizeof(digest_info));
    if(!ok)
    {
        if(capacity>0U) hsecure_zero(output,capacity);
        return HHSM_ERR_INTERNAL;
    }
    *outlen=parsed->key_bytes;
    return HHSM_OK;
}

static hhsm_error_t hhsm_rsa_verify_pkcs1(const hhsm_mech_context_t *ctx,const hhsm_rsa_parsed_t *parsed,
        const uint8_t *message,size_t message_length,const uint8_t *signature,size_t signature_length)
{
    if((signature==NULL)||(signature_length!=parsed->key_bytes))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_hash_algorithm_t hash=(ctx->params.hash!=HHSM_HASH_NONE)?ctx->params.hash:HHSM_HASH_SHA256;
    uint8_t digest[64];
    size_t digest_length=0U;
    if(!hhsm_asym_digest(ctx,hash,message,message_length,digest,&digest_length))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t digest_info[96];
    size_t digest_info_length=hhsm_asym_digest_info_build(hash,digest,digest_length,digest_info,sizeof(digest_info));
    hsecure_zero(digest,sizeof(digest));
    if(digest_info_length==0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t *block=(uint8_t *)hmalloc(parsed->key_bytes);
    if(block==NULL)
    {
        hsecure_zero(digest_info,sizeof(digest_info));
        return HHSM_ERR_NO_MEMORY;
    }
    bool ok=false;
    if(hhsm_rsa_public_raw(parsed,signature,block))
    {
        const uint8_t *data=NULL;
        size_t data_length=0U;
        if(hpkcs1_check_padding_ex(block,parsed->key_bytes,&data,&data_length,HPKCS1_BT_TYPE_1,true)&&
                (data_length==digest_info_length)&&
                hhsm_constant_time_equal(data,digest_info,digest_info_length))
        {
            ok=true;
        }
    }
    hsecure_zero(block,parsed->key_bytes);
    hfree(block);
    hsecure_zero(digest_info,sizeof(digest_info));
    return ok?HHSM_OK:HHSM_ERR_AUTHENTICATION;
}

static hhsm_error_t hhsm_rsa_encrypt_pkcs1(const hhsm_mech_context_t *ctx,const hhsm_rsa_parsed_t *parsed,
        const uint8_t *input,size_t input_length,uint8_t *output,size_t capacity,size_t *outlen)
{
    (void)ctx;
    if(capacity<parsed->key_bytes) return HHSM_ERR_BUFFER_TOO_SMALL;
    size_t max_length=hpkcs1_data_block_max_data_length(parsed->key_bytes);
    if(input_length==0U||input_length>max_length)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t *block=(uint8_t *)hmalloc(parsed->key_bytes);
    if(block==NULL) return HHSM_ERR_NO_MEMORY;
    bool ok=false;
    if(hpkcs1_padding(block,parsed->key_bytes,input,input_length,HPKCS1_BT_TYPE_2))
    {
        ok=hhsm_rsa_public_raw(parsed,block,output);
    }
    hsecure_zero(block,parsed->key_bytes);
    hfree(block);
    if(!ok)
    {
        if(capacity>0U) hsecure_zero(output,capacity);
        return HHSM_ERR_INTERNAL;
    }
    *outlen=parsed->key_bytes;
    return HHSM_OK;
}

static hhsm_error_t hhsm_rsa_decrypt_pkcs1(const hhsm_mech_context_t *ctx,const hhsm_rsa_parsed_t *parsed,
        const uint8_t *input,size_t input_length,uint8_t *output,size_t capacity,size_t *outlen)
{
    (void)ctx;
    if((input==NULL)||(input_length!=parsed->key_bytes))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t *block=(uint8_t *)hmalloc(parsed->key_bytes);
    if(block==NULL) return HHSM_ERR_NO_MEMORY;
    bool ok=false;
    if(hhsm_rsa_private_raw(parsed,input,block))
    {
        const uint8_t *data=NULL;
        size_t data_length=0U;
        if(hpkcs1_check_padding_ex(block,parsed->key_bytes,&data,&data_length,HPKCS1_BT_TYPE_2,true))
        {
            if((data!=NULL)&&(data_length<=capacity)&&((data_length==0U)||(output!=NULL)))
            {
                if(data_length>0U) memcpy(output,data,data_length);
                *outlen=data_length;
                ok=true;
            }
            else
            {
                hsecure_zero(block,parsed->key_bytes);
                hfree(block);
                return HHSM_ERR_BUFFER_TOO_SMALL;
            }
        }
    }
    hsecure_zero(block,parsed->key_bytes);
    hfree(block);
    if(!ok)
    {
        if(capacity>0U) hsecure_zero(output,capacity);
        return HHSM_ERR_AUTHENTICATION;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_rsa_pss_sign(const hhsm_mech_context_t *ctx,const hhsm_rsa_parsed_t *parsed,
        const uint8_t *message,size_t message_length,uint8_t *output,size_t capacity,size_t *outlen)
{
    hpss_hash_algorithm_t hash=HPSS_HASH_SHA256;
    hhsm_hash_algorithm_t hash_alg=(ctx->params.hash!=HHSM_HASH_NONE)?ctx->params.hash:HHSM_HASH_SHA256;
    if(!hhsm_asym_hash_to_pss(hash_alg,&hash)) return HHSM_ERR_INVALID_ARGUMENT;
    hpss_hash_algorithm_t mgf=hash;
    if(ctx->params.mgf_hash!=HHSM_HASH_NONE)
    {
        if(!hhsm_asym_hash_to_pss(ctx->params.mgf_hash,&mgf)) return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t hash_length=hpss_hash_length(hash);
    size_t salt_length=hash_length;
    if((ctx->params.flags&HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT)!=0U)
    {
        salt_length=ctx->params.pss_salt_length;
    }
    size_t em_length=parsed->key_bytes;
    if((hash_length==0U)||(em_length<hash_length+2U)||(salt_length>em_length-hash_length-2U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((ctx->params.pss_salt!=NULL)&&(ctx->params.pss_salt_length!=salt_length))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(capacity<parsed->key_bytes) return HHSM_ERR_BUFFER_TOO_SMALL;
    hpss_dynamic_context_t *pctx=hpss_dynamic_context_create(parsed->key_bytes);
    if(pctx==NULL) return HHSM_ERR_NO_MEMORY;
    uint8_t *random_salt=NULL;
    const uint8_t *salt=ctx->params.pss_salt;
    if((salt_length>0U)&&(salt==NULL))
    {
        random_salt=(uint8_t *)hmalloc(salt_length);
        if(random_salt==NULL)
        {
            hpss_dynamic_context_destroy(pctx);
            return HHSM_ERR_NO_MEMORY;
        }
        if(hgetrandom(random_salt,salt_length,0)!=(hgetrandom_ssize_t)salt_length)
        {
            hsecure_zero(random_salt,salt_length);
            hfree(random_salt);
            hpss_dynamic_context_destroy(pctx);
            return HHSM_ERR_INTERNAL;
        }
        salt=random_salt;
    }
    hpss_dynamic_key_t key;
    memset(&key,0,sizeof(key));
    key.n=parsed->n; key.n_length=parsed->n_length;
    key.e=parsed->e; key.e_length=parsed->e_length;
    key.d=parsed->d; key.d_length=parsed->d_length;
    key.p=parsed->p; key.p_length=parsed->p_length;
    key.q=parsed->q; key.q_length=parsed->q_length;
    key.dp=parsed->dp; key.dp_length=parsed->dp_length;
    key.dq=parsed->dq; key.dq_length=parsed->dq_length;
    key.qinv=parsed->qinv; key.qinv_length=parsed->qinv_length;
    size_t sig_length=capacity;
    bool ok=hpss_dynamic_sign_with_salt_ex(pctx,hash,mgf,message,message_length,&key,salt,salt_length,output,&sig_length);
    if(random_salt!=NULL)
    {
        hsecure_zero(random_salt,salt_length);
        hfree(random_salt);
    }
    hpss_dynamic_context_destroy(pctx);
    if(!ok)
    {
        if(capacity>0U) hsecure_zero(output,capacity);
        return HHSM_ERR_INTERNAL;
    }
    *outlen=sig_length;
    return HHSM_OK;
}

static hhsm_error_t hhsm_rsa_pss_verify(const hhsm_mech_context_t *ctx,const hhsm_rsa_parsed_t *parsed,
        const uint8_t *message,size_t message_length,const uint8_t *signature,size_t signature_length)
{
    if((signature==NULL)||(signature_length!=parsed->key_bytes)) return HHSM_ERR_INVALID_ARGUMENT;
    hpss_hash_algorithm_t hash=HPSS_HASH_SHA256;
    hhsm_hash_algorithm_t hash_alg=(ctx->params.hash!=HHSM_HASH_NONE)?ctx->params.hash:HHSM_HASH_SHA256;
    if(!hhsm_asym_hash_to_pss(hash_alg,&hash)) return HHSM_ERR_INVALID_ARGUMENT;
    hpss_hash_algorithm_t mgf=hash;
    if(ctx->params.mgf_hash!=HHSM_HASH_NONE)
    {
        if(!hhsm_asym_hash_to_pss(ctx->params.mgf_hash,&mgf)) return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t salt_length=ctx->params.pss_salt_length;
    bool explicit_salt=(ctx->params.flags&HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT)!=0U;
    if(explicit_salt)
    {
        size_t hash_length=hpss_hash_length(hash);
        if((hash_length==0U)||(parsed->key_bytes<hash_length+2U)||
                (salt_length>parsed->key_bytes-hash_length-2U))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
    }
    hpss_dynamic_context_t *pctx=hpss_dynamic_context_create(parsed->key_bytes);
    if(pctx==NULL) return HHSM_ERR_NO_MEMORY;
    hpss_dynamic_key_t key;
    memset(&key,0,sizeof(key));
    key.n=parsed->n; key.n_length=parsed->n_length;
    key.e=parsed->e; key.e_length=parsed->e_length;
    key.d=parsed->d; key.d_length=parsed->d_length;
    key.p=parsed->p; key.p_length=parsed->p_length;
    key.q=parsed->q; key.q_length=parsed->q_length;
    key.dp=parsed->dp; key.dp_length=parsed->dp_length;
    key.dq=parsed->dq; key.dq_length=parsed->dq_length;
    key.qinv=parsed->qinv; key.qinv_length=parsed->qinv_length;
    bool ok=false;
    if(explicit_salt)
    {
        ok=hpss_dynamic_verify_with_salt_length_ex(pctx,hash,mgf,message,message_length,&key,
                signature,signature_length,salt_length);
    }
    else
    {
        ok=hpss_dynamic_verify_ex(pctx,hash,mgf,message,message_length,&key,signature,signature_length);
    }
    hpss_dynamic_context_destroy(pctx);
    return ok?HHSM_OK:HHSM_ERR_AUTHENTICATION;
}

static hhsm_error_t hhsm_rsa_oaep(const hhsm_mech_context_t *ctx,const hhsm_rsa_parsed_t *parsed,
        bool encrypt,const uint8_t *input,size_t input_length,uint8_t *output,size_t capacity,size_t *outlen)
{
    hrsa_oaep_hash_t hash=HRSA_OAEP_HASH_SHA256;
    hrsa_oaep_hash_t mgf_hash=HRSA_OAEP_HASH_SHA256;
    hhsm_hash_algorithm_t hash_alg=(ctx->params.hash!=HHSM_HASH_NONE)?ctx->params.hash:HHSM_HASH_SHA256;
    hhsm_hash_algorithm_t mgf_alg=(ctx->params.mgf_hash!=HHSM_HASH_NONE)?ctx->params.mgf_hash:hash_alg;
    if(!hhsm_asym_hash_to_oaep(hash_alg,&hash) || !hhsm_asym_hash_to_oaep(mgf_alg,&mgf_hash)) return HHSM_ERR_INVALID_ARGUMENT;
    hrsa_key_t key;
    if(!hhsm_rsa_fill_fixed_key(parsed,&key,!encrypt))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hrsa_oaep_context_t *octx=(hrsa_oaep_context_t *)hmalloc(sizeof(hrsa_oaep_context_t));
    if(octx==NULL)
    {
        hsecure_zero(&key,sizeof(key));
        return HHSM_ERR_NO_MEMORY;
    }
    memset(octx,0,sizeof(*octx));
    size_t result_length=capacity;
    bool ok;
    if(encrypt)
    {
        ok=hrsa_oaep_encrypt_ex(octx,hash,mgf_hash,ctx->params.label,ctx->params.label_length,input,input_length,&key,output,&result_length);
    }
    else
    {
        ok=hrsa_oaep_decrypt_ex(octx,hash,mgf_hash,ctx->params.label,ctx->params.label_length,input,input_length,&key,output,&result_length);
    }
    hsecure_zero(octx,sizeof(*octx));
    hfree(octx);
    hsecure_zero(&key,sizeof(key));
    if(!ok)
    {
        if(capacity>0U) hsecure_zero(output,capacity);
        return encrypt?HHSM_ERR_INTERNAL:HHSM_ERR_AUTHENTICATION;
    }
    *outlen=result_length;
    return HHSM_OK;
}

static hhsm_error_t hhsm_rsa_rsasve(const hhsm_mech_context_t *ctx,const hhsm_rsa_parsed_t *parsed,
        bool encapsulate,uint8_t *output,size_t capacity,size_t *outlen)
{
    hrsa_key_t key;
    if(!hhsm_rsa_fill_fixed_key(parsed,&key,!encapsulate))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((ctx->params.shared_secret==NULL)||(ctx->params.shared_secret_length==NULL))
    {
        hsecure_zero(&key,sizeof(key));
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hrsa_kem_context_t *kctx=(hrsa_kem_context_t *)hmalloc(sizeof(hrsa_kem_context_t));
    if(kctx==NULL)
    {
        hsecure_zero(&key,sizeof(key));
        return HHSM_ERR_NO_MEMORY;
    }
    memset(kctx,0,sizeof(*kctx));
    size_t secret_length=ctx->params.shared_secret_capacity;
    size_t cipher_length=capacity;
    bool ok=false;
    if(encapsulate)
    {
        if(capacity<parsed->key_bytes)
        {
            hsecure_zero(kctx,sizeof(*kctx));
            hfree(kctx);
            hsecure_zero(&key,sizeof(key));
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        if((ctx->params.secret!=NULL)&&(ctx->params.secret_length==parsed->key_bytes))
        {
            ok=hrsa_kem_encapsulate_with_secret(kctx,&key,ctx->params.secret,ctx->params.secret_length,
                    output,&cipher_length,ctx->params.shared_secret,&secret_length);
        }
        else
        {
            ok=hrsa_kem_encapsulate(kctx,&key,output,&cipher_length,ctx->params.shared_secret,&secret_length);
        }
        if(ok)
        {
            *outlen=cipher_length;
            *ctx->params.shared_secret_length=secret_length;
        }
    }
    else
    {
        if(ctx->input_length==0U)
        {
            hsecure_zero(kctx,sizeof(*kctx));
            hfree(kctx);
            hsecure_zero(&key,sizeof(key));
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        ok=hrsa_kem_decapsulate(kctx,&key,ctx->input,ctx->input_length,ctx->params.shared_secret,&secret_length);
        if(ok)
        {
            *outlen=0U;
            *ctx->params.shared_secret_length=secret_length;
        }
    }
    hsecure_zero(kctx,sizeof(*kctx));
    hfree(kctx);
    hsecure_zero(&key,sizeof(key));
    if(!ok)
    {
        if(capacity>0U) hsecure_zero(output,capacity);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    return HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* DSA                                                                        */
/* ------------------------------------------------------------------------- */

static bool hhsm_dsa_parse_blob(const uint8_t *data,size_t length,bool private_key,hhsm_asym_blob_t *blob,hdsa_key_t *key)
{
    if((blob==NULL)||(key==NULL)) return false;
    memset(key,0,sizeof(*key));
    if(!hhsm_asym_is_blob(data,length)||!hhsm_asym_blob_parse(data,length,blob)) return false;
    if(blob->algorithm!=(uint16_t)HHSM_MECH_DSA) return false;
    if((blob->kind!=HHSM_ASYM_KIND_PRIVATE)&&(blob->kind!=HHSM_ASYM_KIND_PUBLIC)) return false;
    if(private_key&&blob->kind!=HHSM_ASYM_KIND_PRIVATE) return false;
#define HHSM_DSA_FIELD(tag,dst,cap) do { \
        const hhsm_asym_field_t *f=hhsm_asym_field_find(blob,(tag)); \
        if(f==NULL) return false; \
        const uint8_t *p=f->data; size_t len=f->length; \
        hhsm_asym_normalize_field(&p,&len); \
        if((len==0U)||(len>(cap))) return false; \
        memcpy((dst),p,len); (dst##_length)=len; \
    } while(0)
    HHSM_DSA_FIELD(1,key->p,sizeof(key->p));
    HHSM_DSA_FIELD(2,key->q,sizeof(key->q));
    HHSM_DSA_FIELD(3,key->g,sizeof(key->g));
    HHSM_DSA_FIELD(4,key->y,sizeof(key->y));
    if(blob->kind==HHSM_ASYM_KIND_PRIVATE)
    {
        const hhsm_asym_field_t *fx=hhsm_asym_field_find(blob,5);
        if(fx==NULL) return false;
        const uint8_t *p=fx->data; size_t len=fx->length;
        hhsm_asym_normalize_field(&p,&len);
        if((len==0U)||(len>sizeof(key->x))) return false;
        memcpy(key->x,p,len); key->x_length=len;
    }
#undef HHSM_DSA_FIELD
    return true;
}

/* ------------------------------------------------------------------------- */
/* EdDSA/SM2/GOST辅助                                                         */
/* ------------------------------------------------------------------------- */

static bool hhsm_eddsa_algorithm_from_params(const hhsm_mech_context_t *ctx,const uint8_t *key,size_t key_length,
        hhsm_eddsa_algorithm_t *algorithm,hhsm_eddsa_variant_t *variant)
{
    (void)key;
    hhsm_eddsa_algorithm_t alg=HHSM_EDDSA_ED25519;
    if(ctx->params.algorithm==HHSM_EDDSA_ED448)
    {
        alg=HHSM_EDDSA_ED448;
    }
    else if(ctx->params.algorithm==HHSM_EDDSA_ED25519)
    {
        alg=HHSM_EDDSA_ED25519;
    }
    else if(key_length==HED448_SECRET_KEY_SIZE||key_length==HED448_PUBLIC_KEY_SIZE)
    {
        alg=HHSM_EDDSA_ED448;
    }
    else if(key_length==HED25519_EDSIGN_SECRET_KEY_SIZE||key_length==HED25519_EDSIGN_PUBLIC_KEY_SIZE)
    {
        alg=HHSM_EDDSA_ED25519;
    }
    else
    {
        return false;
    }
    uint32_t v=ctx->params.variant;
    if(v==HHSM_EDDSA_VARIANT_DEFAULT)
    {
        v=HHSM_EDDSA_VARIANT_PURE;
    }
    if((v!=HHSM_EDDSA_VARIANT_PURE)&&(v!=HHSM_EDDSA_VARIANT_CTX)&&(v!=HHSM_EDDSA_VARIANT_PH))
    {
        return false;
    }
    *algorithm=alg;
    *variant=(hhsm_eddsa_variant_t)v;
    return true;
}

bool hhsm_gost_curve_from_enum(hhsm_curve_t curve,const hgost_curve_t **out)
{
    hgost_curve_id_t id=hhsm_gost_curve_id(curve);
    if(id==HGOST_CURVE_UNKNOWN) return false;
    const hgost_curve_t *c=hgost_curve_get(id);
    if(c==NULL) return false;
    *out=c;
    return true;
}


const void *hhsm_ec_bin_curve_raw(hhsm_curve_t curve)
{
    return (const void *)hhsm_ec_bin_curve(curve);
}

bool hhsm_ec_agree(hhsm_curve_t curve,const uint8_t *priv,size_t priv_len,
        const uint8_t *peer_pub,size_t peer_pub_len,uint8_t *shared,size_t shared_cap,size_t *shared_len)
{
    if((priv==NULL)||(peer_pub==NULL)||(shared==NULL)||(shared_len==NULL)) return false;
    *shared_len=0U;
    size_t bytes=hhsm_ec_curve_bytes(curve);
    if((bytes==0U)||(peer_pub_len!=bytes+1U)||(shared_cap<bytes)) return false;
#define HHSM_EC_AGREE_CASE(name,bits,symbol) \
    case name: { \
        if(priv_len!=HECDSA##bits##_PRIVATE_KEY_SIZE) return false; \
        hecdsa##bits##_shared_key_t secret; \
        memset(secret,0,sizeof(secret)); \
        if(!hecdsa##bits##_ecdh256_keygen(&symbol,peer_pub,priv,secret)) \
        { \
            hsecure_zero(secret,sizeof(secret)); \
            return false; \
        } \
        memcpy(shared,secret,sizeof(secret)); \
        *shared_len=sizeof(secret); \
        hsecure_zero(secret,sizeof(secret)); \
        return true; \
    }
    switch(curve)
    {
    HHSM_EC_AGREE_CASE(HHSM_CURVE_SECP112R1,112,hecdsa112_curve_secp112r1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_SECP112R2,112,hecdsa112_curve_secp112r2);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_SECP128R1,128,hecdsa128_curve_secp128r1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_SECP128R2,128,hecdsa128_curve_secp128r2);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_SECP160K1,160,hecdsa160_curve_secp160k1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_SECP160R1,160,hecdsa160_curve_secp160r1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_SECP160R2,160,hecdsa160_curve_secp160r2);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_BRAINPOOL_P160R1,160,hecdsa160_curve_brainpoolP160r1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_SECP192K1,192,hecdsa192_curve_secp192k1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_SECP192R1,192,hecdsa192_curve_secp192r1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_PRIME192V1,192,hecdsa192_curve_prime192v1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_PRIME192V2,192,hecdsa192_curve_prime192v2);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_PRIME192V3,192,hecdsa192_curve_prime192v3);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_BRAINPOOL_P192R1,192,hecdsa192_curve_brainpoolP192r1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_SECP224K1,224,hecdsa224_curve_secp224k1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_SECP224R1,224,hecdsa224_curve_secp224r1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_BRAINPOOL_P224R1,224,hecdsa224_curve_brainpoolP224r1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_PRIME239V1,239,hecdsa239_curve_prime239v1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_PRIME239V2,239,hecdsa239_curve_prime239v2);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_PRIME239V3,239,hecdsa239_curve_prime239v3);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_SECP256K1,256,hecdsa256_curve_secp256k1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_P256,256,hecdsa256_curve_secp256r1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_BRAINPOOL_P256R1,256,hecdsa256_curve_brainpoolP256r1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_BRAINPOOL_P320R1,320,hecdsa320_curve_brainpoolP320r1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_SECP384R1,384,hecdsa384_curve_secp384r1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_BRAINPOOL_P384R1,384,hecdsa384_curve_brainpoolP384r1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_BRAINPOOL_P512R1,512,hecdsa512_curve_brainpoolP512r1);
    HHSM_EC_AGREE_CASE(HHSM_CURVE_P521,521,hecdsa521_curve_secp521r1);
    default: break;
    }
#undef HHSM_EC_AGREE_CASE
    const hecdsa_bin_curve_t *bin=hhsm_ec_bin_curve(curve);
    if(bin==NULL) return false;
    if((priv_len!=hecdsa_bin_private_key_size(bin))||(shared_cap<bytes)) return false;
    if(!hecdsa_bin_ecdh(bin,shared,peer_pub,priv))
    {
        hsecure_zero(shared,shared_cap);
        return false;
    }
    *shared_len=bytes;
    return true;
}

bool hhsm_ec_uncompress_public(hhsm_curve_t curve,const uint8_t *pub,size_t pub_len,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((pub==NULL)||(output==NULL)||(output_length==NULL)) return false;
    *output_length=0U;
    size_t bytes=hhsm_ec_curve_bytes(curve);
    if((bytes==0U)||(pub_len!=bytes+1U)||(output_capacity<1U+2U*bytes)) return false;
    if((pub[0]!=0x02U)&&(pub[0]!=0x03U)) return false;
#define HHSM_EC_UNCOMPRESS_CASE(name,bits,symbol) \
    case name: { \
        hecdsa##bits##_public_decompress_key_t decompressed; \
        if(!hecdsa##bits##_public_key_decompress(&symbol,pub,decompressed)) return false; \
        output[0]=0x04U; \
        memcpy(output+1U,decompressed,sizeof(decompressed)); \
        *output_length=1U+sizeof(decompressed); \
        hsecure_zero(decompressed,sizeof(decompressed)); \
        return true; \
    }
    switch(curve)
    {
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_SECP112R1,112,hecdsa112_curve_secp112r1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_SECP112R2,112,hecdsa112_curve_secp112r2);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_SECP128R1,128,hecdsa128_curve_secp128r1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_SECP128R2,128,hecdsa128_curve_secp128r2);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_SECP160K1,160,hecdsa160_curve_secp160k1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_SECP160R1,160,hecdsa160_curve_secp160r1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_SECP160R2,160,hecdsa160_curve_secp160r2);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_BRAINPOOL_P160R1,160,hecdsa160_curve_brainpoolP160r1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_SECP192K1,192,hecdsa192_curve_secp192k1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_SECP192R1,192,hecdsa192_curve_secp192r1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_PRIME192V1,192,hecdsa192_curve_prime192v1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_PRIME192V2,192,hecdsa192_curve_prime192v2);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_PRIME192V3,192,hecdsa192_curve_prime192v3);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_BRAINPOOL_P192R1,192,hecdsa192_curve_brainpoolP192r1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_SECP224K1,224,hecdsa224_curve_secp224k1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_SECP224R1,224,hecdsa224_curve_secp224r1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_BRAINPOOL_P224R1,224,hecdsa224_curve_brainpoolP224r1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_PRIME239V1,239,hecdsa239_curve_prime239v1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_PRIME239V2,239,hecdsa239_curve_prime239v2);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_PRIME239V3,239,hecdsa239_curve_prime239v3);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_SECP256K1,256,hecdsa256_curve_secp256k1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_P256,256,hecdsa256_curve_secp256r1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_BRAINPOOL_P256R1,256,hecdsa256_curve_brainpoolP256r1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_BRAINPOOL_P320R1,320,hecdsa320_curve_brainpoolP320r1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_SECP384R1,384,hecdsa384_curve_secp384r1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_BRAINPOOL_P384R1,384,hecdsa384_curve_brainpoolP384r1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_BRAINPOOL_P512R1,512,hecdsa512_curve_brainpoolP512r1);
    HHSM_EC_UNCOMPRESS_CASE(HHSM_CURVE_P521,521,hecdsa521_curve_secp521r1);
    default: break;
    }
#undef HHSM_EC_UNCOMPRESS_CASE
    return false;
}

/* ------------------------------------------------------------------------- */
/* 引擎上下文操作                                                             */
/* ------------------------------------------------------------------------- */

bool hhsm_mech_asym_handles(hhsm_mechanism_t mechanism)
{
    switch(mechanism)
    {
    case HHSM_MECH_RSA_PKCS1_V15:
    case HHSM_MECH_RSA_PSS:
    case HHSM_MECH_RSA_OAEP:
    case HHSM_MECH_RSA_RSASVE:
    case HHSM_MECH_ECDSA:
    case HHSM_MECH_EDDSA:
    case HHSM_MECH_SM2:
    case HHSM_MECH_DSA:
    case HHSM_MECH_GOST_R3410_2012:
        return true;
    default:
        return false;
    }
}

hhsm_curve_t hhsm_asym_curve_from_key_blob(const hhsm_asym_blob_t *blob)
{
    const hhsm_asym_field_t *f=hhsm_asym_field_find(blob,3);
    if((f==NULL)||(f->length!=4U)) return HHSM_CURVE_NONE;
    return (hhsm_curve_t)hhsm_asym_get_u32_le(f->data);
}

hhsm_error_t hhsm_mech_asym_init(hhsm_mech_context_t *ctx)
{
    if((ctx==NULL)||(ctx->mechanism==HHSM_MECH_NONE))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    switch(ctx->mechanism)
    {
    case HHSM_MECH_RSA_PKCS1_V15:
    case HHSM_MECH_RSA_PSS:
    case HHSM_MECH_RSA_OAEP:
    case HHSM_MECH_RSA_RSASVE:
    {
        hhsm_rsa_parsed_t parsed;
        bool private_op=(ctx->kind==HHSM_OPERATION_KIND_SIGN||ctx->kind==HHSM_OPERATION_KIND_DECRYPT);
        if(ctx->kind==HHSM_OPERATION_KIND_VERIFY||ctx->kind==HHSM_OPERATION_KIND_ENCRYPT)
        {
            private_op=false;
        }
        if((ctx->key==NULL)||(!hhsm_rsa_parse(ctx->key,ctx->key_length,false,&parsed)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(private_op||(ctx->kind==HHSM_OPERATION_KIND_DECRYPT))
        {
            if(!parsed.has_private) return HHSM_ERR_POLICY;
        }
        if(ctx->mechanism==HHSM_MECH_RSA_PSS)
        {
            hhsm_hash_algorithm_t hash=(ctx->params.hash!=HHSM_HASH_NONE)?ctx->params.hash:HHSM_HASH_SHA256;
            hpss_hash_algorithm_t tmp=HPSS_HASH_SHA256;
            if(!hhsm_asym_hash_to_pss(hash,&tmp)) return HHSM_ERR_INVALID_ARGUMENT;
            if(ctx->params.mgf_hash!=HHSM_HASH_NONE && !hhsm_asym_hash_to_pss(ctx->params.mgf_hash,&tmp))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
        }
        if(ctx->mechanism==HHSM_MECH_RSA_OAEP)
        {
            hhsm_hash_algorithm_t hash=(ctx->params.hash!=HHSM_HASH_NONE)?ctx->params.hash:HHSM_HASH_SHA256;
            hhsm_hash_algorithm_t mgf_hash=(ctx->params.mgf_hash!=HHSM_HASH_NONE)?ctx->params.mgf_hash:hash;
            hrsa_oaep_hash_t tmp=HRSA_OAEP_HASH_SHA256;
            if(!hhsm_asym_hash_to_oaep(hash,&tmp) || !hhsm_asym_hash_to_oaep(mgf_hash,&tmp)) return HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_OK;
    }
    case HHSM_MECH_ECDSA:
    {
        hhsm_curve_t curve=ctx->params.curve;
        if(curve==HHSM_CURVE_NONE) curve=HHSM_CURVE_P256;
        bool blob_mode=hhsm_asym_is_blob(ctx->key,ctx->key_length);
        hhsm_asym_blob_t blob;
        if(blob_mode)
        {
            if(!hhsm_asym_blob_parse(ctx->key,ctx->key_length,&blob)||blob.algorithm!=(uint16_t)HHSM_MECH_ECDSA)
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            hhsm_curve_t embedded=hhsm_asym_curve_from_key_blob(&blob);
            if(embedded!=HHSM_CURVE_NONE)
            {
                if((ctx->params.curve!=HHSM_CURVE_NONE)&&(ctx->params.curve!=embedded))
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
                curve=embedded;
            }
        }
        if(hhsm_ec_curve_bytes(curve)==0U) return HHSM_ERR_INVALID_ARGUMENT;
        return HHSM_OK;
    }
    case HHSM_MECH_EDDSA:
    {
        hhsm_eddsa_algorithm_t alg;
        hhsm_eddsa_variant_t var;
        if(!hhsm_eddsa_algorithm_from_params(ctx,ctx->key,ctx->key_length,&alg,&var))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if((ctx->params.context_length>HED25519_EDSIGN_CONTEXT_MAX_SIZE)&&(alg==HHSM_EDDSA_ED25519))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if((ctx->params.context_length>HED448_CONTEXT_MAX_SIZE)&&(alg==HHSM_EDDSA_ED448))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_OK;
    }
    case HHSM_MECH_SM2:
        if(ctx->key_length!=HSM2_PRIVATE_KEY_SIZE&&ctx->key_length!=HSM2_PUBLIC_KEY_SIZE&&ctx->key_length!=33U)
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_OK;
    case HHSM_MECH_DSA:
    {
        hhsm_asym_blob_t blob;
        hdsa_key_t key;
        memset(&key,0,sizeof(key));
        bool ok=hhsm_dsa_parse_blob(ctx->key,ctx->key_length,ctx->kind==HHSM_OPERATION_KIND_SIGN,&blob,&key);
        hsecure_zero(&key,sizeof(key));
        return ok?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
    }
    case HHSM_MECH_GOST_R3410_2012:
    {
        hhsm_curve_t curve=ctx->params.curve;
        bool blob_mode=hhsm_asym_is_blob(ctx->key,ctx->key_length);
        if(blob_mode)
        {
            hhsm_asym_blob_t blob;
            if(!hhsm_asym_blob_parse(ctx->key,ctx->key_length,&blob)||blob.algorithm!=(uint16_t)HHSM_MECH_GOST_R3410_2012)
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            hhsm_curve_t embedded=hhsm_asym_curve_from_key_blob(&blob);
            if(embedded!=HHSM_CURVE_NONE)
            {
                if((ctx->params.curve!=HHSM_CURVE_NONE)&&(ctx->params.curve!=embedded))
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
                curve=embedded;
            }
        }
        if(curve==HHSM_CURVE_NONE)
        {
            curve=(ctx->key_length==64U||ctx->key_length==128U)?HHSM_CURVE_GC512B:HHSM_CURVE_GC256B;
        }
        const hgost_curve_t *gc=NULL;
        if(!hhsm_gost_curve_from_enum(curve,&gc)||gc==NULL) return HHSM_ERR_INVALID_ARGUMENT;
        return HHSM_OK;
    }
    default:
        return HHSM_ERR_NOT_SUPPORTED;
    }
}

hhsm_error_t hhsm_mech_asym_update(hhsm_mech_context_t *ctx,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *outlen)
{
    (void)output; (void)output_capacity;
    *outlen=0U;
    if(!hhsm_mech_buffer_append(ctx,input,input_length,HHSM_MECHANISM_MAX_INPUT_LENGTH))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    return HHSM_OK;
}

/* 从私钥/公钥记录提取公钥字节或解析参数。 */
static bool hhsm_asym_public_from_record(const hhsm_mech_context_t *ctx,const uint8_t *material,size_t material_length,
        bool material_is_private,uint8_t *public_data,size_t public_capacity,size_t *public_length)
{
    if((public_length==NULL)||(public_data==NULL)) return false;
    *public_length=0U;
    switch(ctx->mechanism)
    {
    case HHSM_MECH_ECDSA:
    {
        hhsm_curve_t curve=ctx->params.curve;
        if(curve==HHSM_CURVE_NONE) curve=HHSM_CURVE_P256;
        const uint8_t *priv=material;
        size_t priv_len=material_length;
        if(hhsm_asym_is_blob(material,material_length))
        {
            hhsm_asym_blob_t blob;
            if(!hhsm_asym_blob_parse(material,material_length,&blob)) return false;
            const hhsm_asym_field_t *keyf=hhsm_asym_field_find(&blob,material_is_private?1:2);
            if(keyf==NULL) return false;
            priv=keyf->data; priv_len=keyf->length;
            hhsm_curve_t embedded=hhsm_asym_curve_from_key_blob(&blob);
            if(embedded!=HHSM_CURVE_NONE) curve=embedded;
        }
        if(material_is_private)
        {
            return hhsm_ec_prime_pub_from_priv(curve,public_data,public_capacity,public_length,priv,priv_len);
        }
        if(public_capacity<priv_len) return false;
        memcpy(public_data,priv,priv_len);
        *public_length=priv_len;
        return true;
    }
    case HHSM_MECH_EDDSA:
    {
        if(material_is_private)
        {
            if(material_length==HED25519_EDSIGN_SECRET_KEY_SIZE)
            {
                if(public_capacity<HED25519_EDSIGN_PUBLIC_KEY_SIZE) return false;
                hed25519_edsign_sec_to_pub(NULL,public_data,material);
                *public_length=HED25519_EDSIGN_PUBLIC_KEY_SIZE;
                return true;
            }
            if(material_length==HED448_SECRET_KEY_SIZE)
            {
                if(public_capacity<HED448_PUBLIC_KEY_SIZE) return false;
                hed448_context_t edctx;
                memset(&edctx,0,sizeof(edctx));
                hed448_sec_to_pub(&edctx,public_data,material);
                hsecure_zero(&edctx,sizeof(edctx));
                *public_length=HED448_PUBLIC_KEY_SIZE;
                return true;
            }
            return false;
        }
        if(public_capacity<material_length) return false;
        memcpy(public_data,material,material_length);
        *public_length=material_length;
        return true;
    }
    case HHSM_MECH_SM2:
    {
        if(material_is_private)
        {
            if(material_length!=HSM2_PRIVATE_KEY_SIZE) return false;
            if(public_capacity<HSM2_PUBLIC_KEY_SIZE) return false;
            if(!hsm2_public_key_from_private(&hsm2_curve_sm2,public_data,material)) return false;
            *public_length=HSM2_PUBLIC_KEY_SIZE;
            return true;
        }
        if(public_capacity<material_length) return false;
        memcpy(public_data,material,material_length);
        *public_length=material_length;
        return true;
    }
    case HHSM_MECH_GOST_R3410_2012:
    {
        hhsm_curve_t curve=ctx->params.curve;
        const uint8_t *priv=material;
        size_t priv_len=material_length;
        if(hhsm_asym_is_blob(material,material_length))
        {
            hhsm_asym_blob_t blob;
            if(!hhsm_asym_blob_parse(material,material_length,&blob)) return false;
            const hhsm_asym_field_t *keyf=hhsm_asym_field_find(&blob,material_is_private?1:2);
            if(keyf==NULL) return false;
            priv=keyf->data; priv_len=keyf->length;
            hhsm_curve_t embedded=hhsm_asym_curve_from_key_blob(&blob);
            if(embedded!=HHSM_CURVE_NONE) curve=embedded;
        }
        if(curve==HHSM_CURVE_NONE)
        {
            curve=(priv_len==64U||priv_len==128U)?HHSM_CURVE_GC512B:HHSM_CURVE_GC256B;
        }
        const hgost_curve_t *gc=NULL;
        if(!hhsm_gost_curve_from_enum(curve,&gc)||gc==NULL) return false;
        if(material_is_private)
        {
            if(priv_len!=gc->bytes) return false;
            if(public_capacity<(2U*gc->bytes)) return false;
            if(!hgost_public_key_from_private(gc,priv,public_data)) return false;
            *public_length=2U*gc->bytes;
            return true;
        }
        if(public_capacity<priv_len) return false;
        memcpy(public_data,priv,priv_len);
        *public_length=priv_len;
        return true;
    }
    case HHSM_MECH_DSA:
    {
        hhsm_asym_blob_t blob;
        hdsa_key_t key;
        memset(&key,0,sizeof(key));
        bool parsed=hhsm_dsa_parse_blob(material,material_length,false,&blob,&key);
        hsecure_zero(&key,sizeof(key));
        if(!parsed) return false;
        if(!material_is_private) return false;
        /* 私钥导出公钥需要blob中已含y */
        return false;
    }
    case HHSM_MECH_RSA_PKCS1_V15:
    case HHSM_MECH_RSA_PSS:
    case HHSM_MECH_RSA_OAEP:
    case HHSM_MECH_RSA_RSASVE:
    {
        hhsm_rsa_parsed_t parsed;
        if(!hhsm_rsa_parse(material,material_length,false,&parsed)||!material_is_private) return false;
        hhsm_asym_field_t fields[2];
        memset(fields,0,sizeof(fields));
        fields[0].tag=1; fields[0].data=parsed.n; fields[0].length=parsed.n_length;
        fields[1].tag=2; fields[1].data=parsed.e; fields[1].length=parsed.e_length;
        size_t length=0U;
        if(!hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)ctx->mechanism,fields,2,
                public_data,public_capacity,&length))
        {
            return false;
        }
        *public_length=length;
        return true;
    }
    default:
        return false;
    }
}

static bool hhsm_asym_public_for_op(const hhsm_mech_context_t *ctx,uint8_t *pub,size_t cap,size_t *pub_len)
{
    /* 根据密钥材料判断公私钥；blob kind可能为private/public，裸密钥根据长度与上下文判断 */
    if(hhsm_asym_is_blob(ctx->key,ctx->key_length))
    {
        hhsm_asym_blob_t blob;
        if(!hhsm_asym_blob_parse(ctx->key,ctx->key_length,&blob)) return false;
        bool is_private=(blob.kind==HHSM_ASYM_KIND_PRIVATE);
        return hhsm_asym_public_from_record(ctx,ctx->key,ctx->key_length,is_private,pub,cap,pub_len);
    }
    bool is_private=false;
    switch(ctx->mechanism)
    {
    case HHSM_MECH_ECDSA:
        is_private=(ctx->kind==HHSM_OPERATION_KIND_SIGN);
        break;
    case HHSM_MECH_EDDSA:
        is_private=(ctx->key_length==HED25519_EDSIGN_SECRET_KEY_SIZE&&ctx->kind==HHSM_OPERATION_KIND_SIGN)||
                   (ctx->key_length==HED448_SECRET_KEY_SIZE&&ctx->kind==HHSM_OPERATION_KIND_SIGN);
        break;
    case HHSM_MECH_SM2:
        is_private=(ctx->kind==HHSM_OPERATION_KIND_SIGN)||(ctx->kind==HHSM_OPERATION_KIND_DECRYPT);
        break;
    case HHSM_MECH_GOST_R3410_2012:
        is_private=(ctx->kind==HHSM_OPERATION_KIND_SIGN);
        break;
    default:
        is_private=false;
        break;
    }
    return hhsm_asym_public_from_record(ctx,ctx->key,ctx->key_length,is_private,pub,cap,pub_len);
}

static hhsm_error_t hhsm_ecdsa_sign(const hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    hhsm_curve_t curve=ctx->params.curve;
    if(curve==HHSM_CURVE_NONE) curve=HHSM_CURVE_P256;
    const uint8_t *priv=ctx->key;
    size_t priv_len=ctx->key_length;
    if(hhsm_asym_is_blob(ctx->key,ctx->key_length))
    {
        hhsm_asym_blob_t blob;
        if(!hhsm_asym_blob_parse(ctx->key,ctx->key_length,&blob)||blob.kind!=HHSM_ASYM_KIND_PRIVATE) return HHSM_ERR_POLICY;
        const hhsm_asym_field_t *f=hhsm_asym_field_find(&blob,1);
        if(f==NULL) return HHSM_ERR_INVALID_ARGUMENT;
        priv=f->data; priv_len=f->length;
        hhsm_curve_t embedded=hhsm_asym_curve_from_key_blob(&blob);
        if(embedded!=HHSM_CURVE_NONE)
        {
            if((ctx->params.curve!=HHSM_CURVE_NONE)&&(ctx->params.curve!=embedded)) return HHSM_ERR_INVALID_ARGUMENT;
            curve=embedded;
        }
    }
    hhsm_hash_algorithm_t hash=(ctx->params.hash!=HHSM_HASH_NONE)?ctx->params.hash:HHSM_HASH_SHA256;
    size_t curve_bytes=hhsm_ec_curve_bytes(curve);
    if((curve_bytes==0U)||(priv_len!=curve_bytes)) return HHSM_ERR_INVALID_ARGUMENT;
    uint8_t digest[HECDSA521_BYTES];
    memset(digest,0,sizeof(digest));
    size_t digest_length=0U;
    if(!hhsm_asym_digest(ctx,hash,ctx->input,ctx->input_length,digest,&digest_length))
    {
        hsecure_zero(digest,sizeof(digest));
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t raw[132];
    size_t raw_len=0U;
    bool ok=hhsm_ec_prime_sign(curve,priv,priv_len,digest,digest_length,raw,&raw_len);
    hsecure_zero(digest,sizeof(digest));
    if(!ok)
    {
        hsecure_zero(raw,sizeof(raw));
        return HHSM_ERR_INTERNAL;
    }
    if((ctx->params.flags&HHSM_PARAM_FLAG_RAW_SIGNATURE)!=0U)
    {
        if(capacity<raw_len)
        {
            hsecure_zero(raw,sizeof(raw));
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        memcpy(output,raw,raw_len);
        *outlen=raw_len;
    }
    else
    {
        size_t der_len=0U;
        if(!hhsm_asym_ecc_sig_to_der(raw,raw_len,output,capacity,&der_len))
        {
            hsecure_zero(raw,sizeof(raw));
            if(capacity>0U) hsecure_zero(output,capacity);
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        *outlen=der_len;
    }
    hsecure_zero(raw,sizeof(raw));
    return HHSM_OK;
}

static hhsm_error_t hhsm_ecdsa_verify(const hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    (void)output; (void)capacity; (void)outlen;
    if((ctx->params.tag==NULL)||(ctx->params.tag_length==0U)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_curve_t curve=ctx->params.curve;
    if(curve==HHSM_CURVE_NONE) curve=HHSM_CURVE_P256;
    uint8_t pub[132];
    size_t pub_len=0U;
    if(!hhsm_asym_public_for_op(ctx,pub,sizeof(pub),&pub_len))
    {
        hsecure_zero(pub,sizeof(pub));
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(hhsm_asym_is_blob(ctx->key,ctx->key_length))
    {
        hhsm_asym_blob_t blob;
        if(hhsm_asym_blob_parse(ctx->key,ctx->key_length,&blob))
        {
            hhsm_curve_t embedded=hhsm_asym_curve_from_key_blob(&blob);
            if(embedded!=HHSM_CURVE_NONE) curve=embedded;
        }
    }
    size_t curve_bytes=hhsm_ec_curve_bytes(curve);
    if((curve_bytes==0U)||(pub_len!=curve_bytes+1U))
    {
        hsecure_zero(pub,sizeof(pub));
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_hash_algorithm_t hash=(ctx->params.hash!=HHSM_HASH_NONE)?ctx->params.hash:HHSM_HASH_SHA256;
    uint8_t digest[HECDSA521_BYTES];
    memset(digest,0,sizeof(digest));
    size_t digest_length=0U;
    if(!hhsm_asym_digest(ctx,hash,ctx->input,ctx->input_length,digest,&digest_length))
    {
        hsecure_zero(pub,sizeof(pub));
        hsecure_zero(digest,sizeof(digest));
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t raw[132];
    size_t raw_len=curve_bytes*2U;
    bool decoded=false;
    if((ctx->params.flags&HHSM_PARAM_FLAG_RAW_SIGNATURE)!=0U)
    {
        if(ctx->params.tag_length!=raw_len)
        {
            hsecure_zero(pub,sizeof(pub));
            hsecure_zero(digest,sizeof(digest));
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        memcpy(raw,ctx->params.tag,raw_len);
        decoded=true;
    }
    else
    {
        size_t sig_len=0U;
        if(hhsm_asym_ecc_sig_from_der(ctx->params.tag,ctx->params.tag_length,raw,raw_len,&sig_len)&&sig_len==raw_len)
        {
            decoded=true;
        }
    }
    bool ok=false;
    if(decoded)
    {
        ok=hhsm_ec_prime_verify(curve,pub,pub_len,digest,digest_length,raw,raw_len);
    }
    hsecure_zero(pub,sizeof(pub));
    hsecure_zero(digest,sizeof(digest));
    hsecure_zero(raw,sizeof(raw));
    return ok?HHSM_OK:HHSM_ERR_AUTHENTICATION;
}

static hhsm_error_t hhsm_eddsa_sign(const hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    hhsm_eddsa_algorithm_t alg;
    hhsm_eddsa_variant_t var;
    if(!hhsm_eddsa_algorithm_from_params(ctx,ctx->key,ctx->key_length,&alg,&var))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(alg==HHSM_EDDSA_ED25519)
    {
        if((ctx->key_length!=HED25519_EDSIGN_SECRET_KEY_SIZE)||(capacity<HED25519_EDSIGN_SIGNATURE_SIZE))
        {
            return (ctx->key_length!=HED25519_EDSIGN_SECRET_KEY_SIZE)?HHSM_ERR_INVALID_ARGUMENT:HHSM_ERR_BUFFER_TOO_SMALL;
        }
        hed25519_edsign_public_key_t pub;
        hed25519_edsign_sec_to_pub(NULL,pub,ctx->key);
        hed25519_edsign_signature_t sig;
        bool ok=true;
        if(var==HHSM_EDDSA_VARIANT_CTX)
        {
            ok=hed25519_edsign_sign_ctx(sig,NULL,pub,ctx->key,ctx->input,ctx->input_length,ctx->params.context,ctx->params.context_length);
        }
        else if(var==HHSM_EDDSA_VARIANT_PH)
        {
            ok=hed25519_edsign_sign_ph(sig,NULL,pub,ctx->key,ctx->input,ctx->input_length,ctx->params.context,ctx->params.context_length);
        }
        else
        {
            hed25519_edsign_sign(sig,NULL,pub,ctx->key,ctx->input,ctx->input_length);
        }
        hsecure_zero(pub,sizeof(pub));
        if(!ok)
        {
            hsecure_zero(sig,sizeof(sig));
            return HHSM_ERR_INTERNAL;
        }
        memcpy(output,sig,sizeof(sig));
        *outlen=sizeof(sig);
        hsecure_zero(sig,sizeof(sig));
        return HHSM_OK;
    }
    if((ctx->key_length!=HED448_SECRET_KEY_SIZE)||(capacity<HED448_SIGNATURE_SIZE))
    {
        return (ctx->key_length!=HED448_SECRET_KEY_SIZE)?HHSM_ERR_INVALID_ARGUMENT:HHSM_ERR_BUFFER_TOO_SMALL;
    }
    hed448_context_t edctx;
    memset(&edctx,0,sizeof(edctx));
    hed448_public_key_t pub;
    hed448_sec_to_pub(&edctx,pub,ctx->key);
    bool ok=true;
    if(var==HHSM_EDDSA_VARIANT_PH)
    {
        ok=hed448_sign_ph(&edctx,output,pub,ctx->key,ctx->input,ctx->input_length,ctx->params.context,ctx->params.context_length);
    }
    else if((var==HHSM_EDDSA_VARIANT_CTX)||(ctx->params.context_length>0U))
    {
        hed448_sign_with_context(&edctx,output,pub,ctx->key,ctx->input,ctx->input_length,ctx->params.context,ctx->params.context_length);
    }
    else
    {
        hed448_sign(&edctx,output,pub,ctx->key,ctx->input,ctx->input_length);
    }
    hsecure_zero(&edctx,sizeof(edctx));
    hsecure_zero(pub,sizeof(pub));
    if(!ok)
    {
        if(capacity>0U) hsecure_zero(output,capacity);
        return HHSM_ERR_INTERNAL;
    }
    *outlen=HED448_SIGNATURE_SIZE;
    return HHSM_OK;
}

static hhsm_error_t hhsm_eddsa_verify(const hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    (void)output; (void)capacity; (void)outlen;
    if((ctx->params.tag==NULL)||(ctx->params.tag_length==0U)) return HHSM_ERR_INVALID_ARGUMENT;
    uint8_t pub[HED448_PUBLIC_KEY_SIZE];
    size_t pub_len=0U;
    if(!hhsm_asym_public_for_op(ctx,pub,sizeof(pub),&pub_len))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_eddsa_algorithm_t alg;
    hhsm_eddsa_variant_t var;
    if(!hhsm_eddsa_algorithm_from_params(ctx,pub,pub_len,&alg,&var))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    bool ok=false;
    if(alg==HHSM_EDDSA_ED25519)
    {
        if((pub_len!=HED25519_EDSIGN_PUBLIC_KEY_SIZE)||(ctx->params.tag_length!=HED25519_EDSIGN_SIGNATURE_SIZE))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(var==HHSM_EDDSA_VARIANT_CTX)
        {
            ok=hed25519_edsign_verify_ctx(NULL,ctx->params.tag,pub,ctx->input,ctx->input_length,
                    ctx->params.context,ctx->params.context_length);
        }
        else if(var==HHSM_EDDSA_VARIANT_PH)
        {
            ok=hed25519_edsign_verify_ph(NULL,ctx->params.tag,pub,ctx->input,ctx->input_length,
                    ctx->params.context,ctx->params.context_length);
        }
        else
        {
            hed25519_edsign_verify_state_t st;
            hed25519_edsign_verify_init(&st,NULL,ctx->params.tag,pub);
            if(ctx->input_length<=0x7FFFFFFFU)
            {
                hed25519_edsign_verify_add(&st,ctx->input,(int)ctx->input_length);
                ok=hed25519_edsign_verify(&st,ctx->params.tag,pub);
            }
        }
    }
    else
    {
        if((pub_len!=HED448_PUBLIC_KEY_SIZE)||(ctx->params.tag_length!=HED448_SIGNATURE_SIZE))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        hed448_context_t edctx;
        memset(&edctx,0,sizeof(edctx));
        if(var==HHSM_EDDSA_VARIANT_PH)
        {
            ok=hed448_verify_ph(&edctx,ctx->params.tag,pub,ctx->input,ctx->input_length,
                    ctx->params.context,ctx->params.context_length);
        }
        else if((var==HHSM_EDDSA_VARIANT_CTX)||(ctx->params.context_length>0U))
        {
            ok=hed448_verify_with_context(&edctx,ctx->params.tag,pub,ctx->input,ctx->input_length,
                    ctx->params.context,ctx->params.context_length);
        }
        else
        {
            ok=hed448_verify(&edctx,ctx->params.tag,pub,ctx->input,ctx->input_length);
        }
        hsecure_zero(&edctx,sizeof(edctx));
    }
    hsecure_zero(pub,sizeof(pub));
    return ok?HHSM_OK:HHSM_ERR_AUTHENTICATION;
}

static hhsm_error_t hhsm_sm2_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    switch(ctx->kind)
    {
    case HHSM_OPERATION_KIND_SIGN:
    {
        if(ctx->key_length!=HSM2_PRIVATE_KEY_SIZE) return HHSM_ERR_INVALID_ARGUMENT;
        uint8_t raw[HSM2_SIGNATURE_SIZE];
        if(!hsm2_sign(&hsm2_curve_sm2,ctx->key,ctx->params.id,ctx->params.id_length,
                ctx->input,ctx->input_length,raw))
        {
            hsecure_zero(raw,sizeof(raw));
            return HHSM_ERR_INTERNAL;
        }
        if((ctx->params.flags&HHSM_PARAM_FLAG_RAW_SIGNATURE)!=0U)
        {
            if(capacity<sizeof(raw))
            {
                hsecure_zero(raw,sizeof(raw));
                return HHSM_ERR_BUFFER_TOO_SMALL;
            }
            memcpy(output,raw,sizeof(raw));
            *outlen=sizeof(raw);
        }
        else
        {
            size_t der_len=0U;
            if(!hhsm_asym_ecc_sig_to_der(raw,sizeof(raw),output,capacity,&der_len))
            {
                hsecure_zero(raw,sizeof(raw));
                if(capacity>0U) hsecure_zero(output,capacity);
                return HHSM_ERR_BUFFER_TOO_SMALL;
            }
            *outlen=der_len;
        }
        hsecure_zero(raw,sizeof(raw));
        return HHSM_OK;
    }
    case HHSM_OPERATION_KIND_VERIFY:
    {
        if((ctx->params.tag==NULL)||(ctx->params.tag_length==0U)) return HHSM_ERR_INVALID_ARGUMENT;
        uint8_t pub[HSM2_PUBLIC_KEY_SIZE];
        size_t pub_len=0U;
        if(!hhsm_asym_public_for_op(ctx,pub,sizeof(pub),&pub_len)||
                ((pub_len!=HSM2_PUBLIC_KEY_SIZE)&&(pub_len!=HSM2_PUBLIC_DECOMPRESS_KEY_SIZE)&&(pub_len!=33U)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        uint8_t raw[HSM2_SIGNATURE_SIZE];
        size_t raw_len=0U;
        bool decoded=false;
        if((ctx->params.flags&HHSM_PARAM_FLAG_RAW_SIGNATURE)!=0U)
        {
            if(ctx->params.tag_length!=sizeof(raw)) return HHSM_ERR_INVALID_ARGUMENT;
            memcpy(raw,ctx->params.tag,sizeof(raw));
            raw_len=sizeof(raw);
            decoded=true;
        }
        else
        {
            raw_len=0U;
            if(hhsm_asym_ecc_sig_from_der(ctx->params.tag,ctx->params.tag_length,raw,sizeof(raw),&raw_len)&&
                    raw_len==sizeof(raw))
            {
                decoded=true;
            }
        }
        bool ok=false;
        if(decoded)
        {
            ok=hsm2_verify(&hsm2_curve_sm2,pub,ctx->params.id,ctx->params.id_length,
                    ctx->input,ctx->input_length,raw)!=0;
        }
        hsecure_zero(raw,sizeof(raw));
        hsecure_zero(pub,sizeof(pub));
        return ok?HHSM_OK:HHSM_ERR_AUTHENTICATION;
    }
    case HHSM_OPERATION_KIND_ENCRYPT:
    {
        uint8_t pub[HSM2_PUBLIC_KEY_SIZE];
        size_t pub_len=0U;
        if(!hhsm_asym_public_for_op(ctx,pub,sizeof(pub),&pub_len)||
                ((pub_len!=HSM2_PUBLIC_KEY_SIZE)&&(pub_len!=HSM2_PUBLIC_DECOMPRESS_KEY_SIZE)&&(pub_len!=33U)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        size_t length=capacity;
        if(!hsm2_encrypt(&hsm2_curve_sm2,pub,ctx->input,ctx->input_length,output,&length))
        {
            if(capacity>0U) hsecure_zero(output,capacity);
            hsecure_zero(pub,sizeof(pub));
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        hsecure_zero(pub,sizeof(pub));
        *outlen=length;
        return HHSM_OK;
    }
    case HHSM_OPERATION_KIND_DECRYPT:
    {
        if(ctx->key_length!=HSM2_PRIVATE_KEY_SIZE) return HHSM_ERR_INVALID_ARGUMENT;
        size_t length=capacity;
        if(!hsm2_decrypt(&hsm2_curve_sm2,ctx->key,ctx->input,ctx->input_length,output,&length))
        {
            if(capacity>0U) hsecure_zero(output,capacity);
            return HHSM_ERR_AUTHENTICATION;
        }
        *outlen=length;
        return HHSM_OK;
    }
    default:
        return HHSM_ERR_INVALID_ARGUMENT;
    }
}

static hhsm_error_t hhsm_dsa_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    hhsm_asym_blob_t blob;
    hdsa_key_t key;
    memset(&key,0,sizeof(key));
    bool private_op=(ctx->kind==HHSM_OPERATION_KIND_SIGN);
    if(!hhsm_dsa_parse_blob(ctx->key,ctx->key_length,private_op,&blob,&key))
    {
        hsecure_zero(&key,sizeof(key));
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_hash_algorithm_t hash=(ctx->params.hash!=HHSM_HASH_NONE)?ctx->params.hash:HHSM_HASH_SHA256;
    uint8_t digest[64];
    memset(digest,0,sizeof(digest));
    size_t digest_length=0U;
    if(!hhsm_asym_digest(ctx,hash,ctx->input,ctx->input_length,digest,&digest_length))
    {
        hsecure_zero(&key,sizeof(key));
        hsecure_zero(digest,sizeof(digest));
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hdsa_context_t *dctx=(hdsa_context_t *)hmalloc(sizeof(hdsa_context_t));
    if(dctx==NULL)
    {
        hsecure_zero(&key,sizeof(key));
        hsecure_zero(digest,sizeof(digest));
        return HHSM_ERR_NO_MEMORY;
    }
    memset(dctx,0,sizeof(*dctx));
    hhsm_error_t err=HHSM_OK;
    if(private_op)
    {
        uint8_t raw[HDSA_SIGNATURE_SIZE];
        memset(raw,0,sizeof(raw));
        size_t raw_len=sizeof(raw);
        if(!hdsa_sign_ex(dctx,&key,digest,digest_length,raw,&raw_len)||raw_len==0U)
        {
            err=HHSM_ERR_INTERNAL;
        }
        else if((ctx->params.flags&HHSM_PARAM_FLAG_RAW_SIGNATURE)!=0U)
        {
            if(capacity<raw_len) err=HHSM_ERR_BUFFER_TOO_SMALL;
            else
            {
                memcpy(output,raw,raw_len);
                *outlen=raw_len;
            }
        }
        else
        {
            size_t der_len=0U;
            if(!hhsm_asym_ecc_sig_to_der(raw,raw_len,output,capacity,&der_len))
            {
                if(capacity>0U) hsecure_zero(output,capacity);
                err=HHSM_ERR_BUFFER_TOO_SMALL;
            }
            else
            {
                *outlen=der_len;
            }
        }
        hsecure_zero(raw,sizeof(raw));
    }
    else
    {
        if((ctx->params.tag==NULL)||(ctx->params.tag_length==0U))
        {
            err=HHSM_ERR_INVALID_ARGUMENT;
        }
        else
        {
            uint8_t raw[HDSA_SIGNATURE_SIZE];
            memset(raw,0,sizeof(raw));
            size_t raw_len=key.q_length*2U;
            bool decoded=false;
            if((ctx->params.flags&HHSM_PARAM_FLAG_RAW_SIGNATURE)!=0U)
            {
                if((raw_len>0U)&&(raw_len<=sizeof(raw))&&(ctx->params.tag_length==raw_len))
                {
                    memcpy(raw,ctx->params.tag,raw_len);
                    decoded=true;
                }
            }
            else
            {
                size_t sig_len=0U;
                if((raw_len>0U)&&(raw_len<=sizeof(raw))&&
                        hhsm_asym_ecc_sig_from_der(ctx->params.tag,ctx->params.tag_length,raw,raw_len,&sig_len)&&
                        sig_len==raw_len)
                {
                    decoded=true;
                }
            }
            if(decoded)
            {
                bool ok=hdsa_verify(dctx,&key,digest,digest_length,raw,raw_len);
                if(!ok) err=HHSM_ERR_AUTHENTICATION;
            }
            else
            {
                err=HHSM_ERR_INVALID_ARGUMENT;
            }
            hsecure_zero(raw,sizeof(raw));
        }
    }
    hsecure_zero(dctx,sizeof(*dctx));
    hfree(dctx);
    hsecure_zero(&key,sizeof(key));
    hsecure_zero(digest,sizeof(digest));
    return err;
}

static hhsm_error_t hhsm_gost_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    hhsm_curve_t curve=ctx->params.curve;
    const uint8_t *priv=ctx->key;
    size_t priv_len=ctx->key_length;
    if(hhsm_asym_is_blob(ctx->key,ctx->key_length))
    {
        hhsm_asym_blob_t blob;
        if(!hhsm_asym_blob_parse(ctx->key,ctx->key_length,&blob)) return HHSM_ERR_INVALID_ARGUMENT;
        const hhsm_asym_field_t *f=hhsm_asym_field_find(&blob,(ctx->kind==HHSM_OPERATION_KIND_SIGN)?1:2);
        if(f==NULL) return HHSM_ERR_INVALID_ARGUMENT;
        priv=f->data; priv_len=f->length;
        hhsm_curve_t embedded=hhsm_asym_curve_from_key_blob(&blob);
        if(embedded!=HHSM_CURVE_NONE)
        {
            if((ctx->params.curve!=HHSM_CURVE_NONE)&&(ctx->params.curve!=embedded)) return HHSM_ERR_INVALID_ARGUMENT;
            curve=embedded;
        }
    }
    if(curve==HHSM_CURVE_NONE)
    {
        curve=(priv_len==64U||priv_len==128U)?HHSM_CURVE_GC512B:HHSM_CURVE_GC256B;
    }
    const hgost_curve_t *gc=NULL;
    if(!hhsm_gost_curve_from_enum(curve,&gc)||gc==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    size_t bytes=gc->bytes;
    uint8_t digest[64];
    bool digest_ok=false;
    if(bytes==32U) digest_ok=(hstreebog256(ctx->input,ctx->input_length,digest)==0);
    else digest_ok=(hstreebog512(ctx->input,ctx->input_length,digest)==0);
    if(!digest_ok) return HHSM_ERR_INTERNAL;
    if(ctx->kind==HHSM_OPERATION_KIND_SIGN)
    {
        if(priv_len!=bytes) { hsecure_zero(digest,sizeof(digest)); return HHSM_ERR_INVALID_ARGUMENT; }
        if(capacity<2U*bytes) { hsecure_zero(digest,sizeof(digest)); return HHSM_ERR_BUFFER_TOO_SMALL; }
        uint8_t rs[128];
        bool ok=hgost_sign_digest(gc,priv,digest,bytes,NULL,rs);
        hsecure_zero(digest,sizeof(digest));
        if(!ok)
        {
            hsecure_zero(rs,sizeof(rs));
            if(capacity>0U) hsecure_zero(output,capacity);
            return HHSM_ERR_INTERNAL;
        }
        if((ctx->params.flags&HHSM_PARAM_FLAG_RAW_SIGNATURE)!=0U)
        {
            memcpy(output,rs,2U*bytes);
        }
        else
        {
            for(size_t i=0;i<bytes;i++)
            {
                output[i]=rs[2U*bytes-1U-i];
                output[bytes+i]=rs[bytes-1U-i];
            }
        }
        hsecure_zero(rs,sizeof(rs));
        *outlen=2U*bytes;
        return HHSM_OK;
    }
    if(ctx->kind==HHSM_OPERATION_KIND_VERIFY)
    {
        if((ctx->params.tag==NULL)||(ctx->params.tag_length!=2U*bytes))
        {
            hsecure_zero(digest,sizeof(digest));
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        uint8_t pub[128];
        size_t pub_len=0U;
        if(!hhsm_asym_public_for_op(ctx,pub,sizeof(pub),&pub_len)||pub_len!=2U*bytes)
        {
            hsecure_zero(digest,sizeof(digest));
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        uint8_t rs[128];
        if((ctx->params.flags&HHSM_PARAM_FLAG_RAW_SIGNATURE)!=0U)
        {
            memcpy(rs,ctx->params.tag,2U*bytes);
        }
        else
        {
            for(size_t i=0;i<bytes;i++)
            {
                rs[i]=ctx->params.tag[2U*bytes-1U-i];
                rs[bytes+i]=ctx->params.tag[bytes-1U-i];
            }
        }
        bool ok=hgost_verify_digest(gc,pub,digest,bytes,rs);
        hsecure_zero(rs,sizeof(rs));
        hsecure_zero(pub,sizeof(pub));
        hsecure_zero(digest,sizeof(digest));
        return ok?HHSM_OK:HHSM_ERR_AUTHENTICATION;
    }
    hsecure_zero(digest,sizeof(digest));
    return HHSM_ERR_INVALID_ARGUMENT;
}

hhsm_error_t hhsm_mech_asym_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t output_capacity,size_t *outlen)
{
    *outlen=0U;
    if((ctx==NULL)||(ctx->key==NULL)||(ctx->key_length==0U)) return HHSM_ERR_INVALID_ARGUMENT;
    switch(ctx->mechanism)
    {
    case HHSM_MECH_RSA_PKCS1_V15:
    case HHSM_MECH_RSA_PSS:
    case HHSM_MECH_RSA_OAEP:
    case HHSM_MECH_RSA_RSASVE:
    {
        hhsm_rsa_parsed_t parsed;
        bool private_needed=(ctx->kind==HHSM_OPERATION_KIND_SIGN)||(ctx->kind==HHSM_OPERATION_KIND_DECRYPT)||
                            ((ctx->mechanism==HHSM_MECH_RSA_RSASVE)&&(ctx->kind==HHSM_OPERATION_KIND_DECRYPT));
        if(!hhsm_rsa_parse(ctx->key,ctx->key_length,private_needed,&parsed))
        {
            /* 若是公钥操作但传入私钥blob,parse(require_private=false)允许私钥 */
            if(!hhsm_rsa_parse(ctx->key,ctx->key_length,false,&parsed))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if(private_needed&&!parsed.has_private) return HHSM_ERR_POLICY;
        }
        if(ctx->mechanism==HHSM_MECH_RSA_RSASVE)
        {
            bool encapsulate=(ctx->kind==HHSM_OPERATION_KIND_ENCRYPT);
            if(encapsulate)
            {
                if(!parsed.has_private&&!hpss_rsa_public_exponent_policy_check(parsed.e,parsed.e_length,parsed.n_length))
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
                return hhsm_rsa_rsasve(ctx,&parsed,true,output,output_capacity,outlen);
            }
            return hhsm_rsa_rsasve(ctx,&parsed,false,output,output_capacity,outlen);
        }
        if(ctx->kind==HHSM_OPERATION_KIND_SIGN)
        {
            if(ctx->mechanism==HHSM_MECH_RSA_PKCS1_V15)
            {
                return hhsm_rsa_sign_pkcs1(ctx,&parsed,ctx->input,ctx->input_length,output,output_capacity,outlen);
            }
            if(ctx->mechanism==HHSM_MECH_RSA_PSS)
            {
                return hhsm_rsa_pss_sign(ctx,&parsed,ctx->input,ctx->input_length,output,output_capacity,outlen);
            }
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(ctx->kind==HHSM_OPERATION_KIND_VERIFY)
        {
            if((ctx->params.tag==NULL)||(ctx->params.tag_length==0U)) return HHSM_ERR_INVALID_ARGUMENT;
            if(ctx->mechanism==HHSM_MECH_RSA_PKCS1_V15)
            {
                return hhsm_rsa_verify_pkcs1(ctx,&parsed,ctx->input,ctx->input_length,ctx->params.tag,ctx->params.tag_length);
            }
            if(ctx->mechanism==HHSM_MECH_RSA_PSS)
            {
                return hhsm_rsa_pss_verify(ctx,&parsed,ctx->input,ctx->input_length,ctx->params.tag,ctx->params.tag_length);
            }
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(ctx->kind==HHSM_OPERATION_KIND_ENCRYPT)
        {
            if(ctx->mechanism==HHSM_MECH_RSA_PKCS1_V15)
            {
                return hhsm_rsa_encrypt_pkcs1(ctx,&parsed,ctx->input,ctx->input_length,output,output_capacity,outlen);
            }
            if(ctx->mechanism==HHSM_MECH_RSA_OAEP)
            {
                return hhsm_rsa_oaep(ctx,&parsed,true,ctx->input,ctx->input_length,output,output_capacity,outlen);
            }
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(ctx->kind==HHSM_OPERATION_KIND_DECRYPT)
        {
            if(ctx->mechanism==HHSM_MECH_RSA_PKCS1_V15)
            {
                return hhsm_rsa_decrypt_pkcs1(ctx,&parsed,ctx->input,ctx->input_length,output,output_capacity,outlen);
            }
            if(ctx->mechanism==HHSM_MECH_RSA_OAEP)
            {
                return hhsm_rsa_oaep(ctx,&parsed,false,ctx->input,ctx->input_length,output,output_capacity,outlen);
            }
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    case HHSM_MECH_ECDSA:
        if(ctx->kind==HHSM_OPERATION_KIND_SIGN) return hhsm_ecdsa_sign(ctx,output,output_capacity,outlen);
        if(ctx->kind==HHSM_OPERATION_KIND_VERIFY) return hhsm_ecdsa_verify(ctx,output,output_capacity,outlen);
        return HHSM_ERR_INVALID_ARGUMENT;
    case HHSM_MECH_EDDSA:
        if(ctx->kind==HHSM_OPERATION_KIND_SIGN) return hhsm_eddsa_sign(ctx,output,output_capacity,outlen);
        if(ctx->kind==HHSM_OPERATION_KIND_VERIFY) return hhsm_eddsa_verify(ctx,output,output_capacity,outlen);
        return HHSM_ERR_INVALID_ARGUMENT;
    case HHSM_MECH_SM2:
        return hhsm_sm2_final(ctx,output,output_capacity,outlen);
    case HHSM_MECH_DSA:
        return hhsm_dsa_final(ctx,output,output_capacity,outlen);
    case HHSM_MECH_GOST_R3410_2012:
        return hhsm_gost_final(ctx,output,output_capacity,outlen);
    default:
        return HHSM_ERR_NOT_SUPPORTED;
    }
}

/* ------------------------------------------------------------------------- */
/* 密钥生成                                                                   */
/* ------------------------------------------------------------------------- */

static hhsm_error_t hhsm_ecdsa_generate_blob(hhsm_object_record_t *record,const hhsm_mechanism_params_t *params)
{
    hhsm_curve_t curve=(params!=NULL&&params->curve!=HHSM_CURVE_NONE)?params->curve:HHSM_CURVE_P256;
    size_t curve_bytes=hhsm_ec_curve_bytes(curve);
    if(curve_bytes==0U) return HHSM_ERR_INVALID_ARGUMENT;
    uint8_t pub[132];
    uint8_t priv[66];
    size_t pub_len=0U,priv_len=0U;
    if(!hhsm_ec_prime_keygen(curve,pub,sizeof(pub),&pub_len,priv,sizeof(priv),&priv_len))
    {
        hsecure_zero(priv,sizeof(priv));
        return HHSM_ERR_INTERNAL;
    }
    if(priv_len!=curve_bytes)
    {
        hsecure_zero(priv,sizeof(priv));
        return HHSM_ERR_INTERNAL;
    }
    uint8_t curve_le[4];
    hhsm_asym_put_u32_le(curve_le,(uint32_t)curve);
    hhsm_asym_field_t fields[2];
    memset(fields,0,sizeof(fields));
    fields[0].tag=1; fields[0].data=priv; fields[0].length=priv_len;
    fields[1].tag=3; fields[1].data=curve_le; fields[1].length=sizeof(curve_le);
    size_t blob_len=0U;
    bool ok=hhsm_asym_blob_build(HHSM_ASYM_KIND_PRIVATE,(uint16_t)record->algorithm,fields,2,
            record->material,sizeof(record->material),&blob_len);
    hsecure_zero(priv,sizeof(priv));
    hsecure_zero(pub,sizeof(pub));
    if(!ok) return HHSM_ERR_BUFFER_TOO_SMALL;
    record->material_length=blob_len;
    return HHSM_OK;
}

static hhsm_error_t hhsm_gost_generate_blob(hhsm_object_record_t *record,const hhsm_mechanism_params_t *params)
{
    hhsm_curve_t curve=(params!=NULL&&params->curve!=HHSM_CURVE_NONE)?params->curve:HHSM_CURVE_GC256B;
    const hgost_curve_t *gc=NULL;
    if(!hhsm_gost_curve_from_enum(curve,&gc)||gc==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    uint8_t pub[128];
    uint8_t priv[64];
    memset(pub,0,sizeof(pub));
    memset(priv,0,sizeof(priv));
    if(!hgost_keygen(gc,pub,priv))
    {
        hsecure_zero(priv,sizeof(priv));
        hsecure_zero(pub,sizeof(pub));
        return HHSM_ERR_INTERNAL;
    }
    uint8_t curve_le[4];
    hhsm_asym_put_u32_le(curve_le,(uint32_t)curve);
    hhsm_asym_field_t fields[2];
    memset(fields,0,sizeof(fields));
    fields[0].tag=1; fields[0].data=priv; fields[0].length=gc->bytes;
    fields[1].tag=3; fields[1].data=curve_le; fields[1].length=sizeof(curve_le);
    size_t blob_len=0U;
    bool ok=hhsm_asym_blob_build(HHSM_ASYM_KIND_PRIVATE,(uint16_t)record->algorithm,fields,2,
            record->material,sizeof(record->material),&blob_len);
    hsecure_zero(priv,sizeof(priv));
    hsecure_zero(pub,sizeof(pub));
    if(!ok) return HHSM_ERR_BUFFER_TOO_SMALL;
    record->material_length=blob_len;
    return HHSM_OK;
}

static hhsm_error_t hhsm_eddsa_generate_raw(hhsm_object_record_t *record,const hhsm_mechanism_params_t *params)
{
    hhsm_eddsa_algorithm_t alg=HHSM_EDDSA_ED25519;
    if(params!=NULL)
    {
        if(params->algorithm==HHSM_EDDSA_ED448) alg=HHSM_EDDSA_ED448;
        else if(params->algorithm==HHSM_EDDSA_ED25519) alg=HHSM_EDDSA_ED25519;
        else if(params->key_bits==448U||params->key_bits==456U) alg=HHSM_EDDSA_ED448;
    }
    if(alg==HHSM_EDDSA_ED25519)
    {
        if(!hed25519_edsign_sec_generate_ex(record->material))
        {
            hsecure_zero(record->material,sizeof(record->material));
            return HHSM_ERR_INTERNAL;
        }
        record->material_length=HED25519_EDSIGN_SECRET_KEY_SIZE;
    }
    else
    {
        if(!hed448_sec_generate_ex(record->material))
        {
            hsecure_zero(record->material,sizeof(record->material));
            return HHSM_ERR_INTERNAL;
        }
        record->material_length=HED448_SECRET_KEY_SIZE;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_sm2_generate_raw(hhsm_object_record_t *record)
{
    uint8_t pub[HSM2_PUBLIC_KEY_SIZE];
    uint8_t priv[HSM2_PRIVATE_KEY_SIZE];
    memset(pub,0,sizeof(pub));
    memset(priv,0,sizeof(priv));
    if(!hsm2_keygen(&hsm2_curve_sm2,pub,priv))
    {
        hsecure_zero(priv,sizeof(priv));
        hsecure_zero(pub,sizeof(pub));
        return HHSM_ERR_INTERNAL;
    }
    memcpy(record->material,priv,sizeof(priv));
    record->material_length=sizeof(priv);
    hsecure_zero(priv,sizeof(priv));
    hsecure_zero(pub,sizeof(pub));
    return HHSM_OK;
}

static hhsm_error_t hhsm_dsa_generate_blob(hhsm_object_record_t *record,const hhsm_mechanism_params_t *params)
{
    uint16_t p_bits=2048U;
    uint16_t q_bits=0U;
    if(params!=NULL&&params->key_bits!=0U)
    {
        if(params->key_bits>65535U) return HHSM_ERR_INVALID_ARGUMENT;
        p_bits=(uint16_t)params->key_bits;
    }
    if(params!=NULL&&params->q_bits!=0U)
    {
        if(params->q_bits>65535U) return HHSM_ERR_INVALID_ARGUMENT;
        q_bits=(uint16_t)params->q_bits;
    }
    if(q_bits==0U)
    {
        q_bits=(p_bits==1024U)?160U:256U;
    }
    hdsa_key_t *key=(hdsa_key_t *)hmalloc(sizeof(hdsa_key_t));
    if(key==NULL) return HHSM_ERR_NO_MEMORY;
    memset(key,0,sizeof(*key));
    hhsm_error_t err=HHSM_ERR_INTERNAL;
    if(hdsa_params_generate(key,p_bits,q_bits))
    {
        uint8_t x_bytes[HDSA_MAX_Q_BYTES];
        bool got_x=false;
        huint1024_t q,one;
        huint1024_load_be(&q,key->q,key->q_length);
        huint1024_load_uint32(&one,1U);
        for(size_t attempt=0;attempt<128U&&!got_x;attempt++)
        {
            if(hgetrandom(x_bytes,key->q_length,0)!=(hgetrandom_ssize_t)key->q_length) break;
            huint1024_t x;
            huint1024_load_be(&x,x_bytes,key->q_length);
            if(huint1024_t_is_zero(&x)) continue;
            if(huint1024_compare(&x,&one)<=0) continue;
            if(huint1024_compare(&x,&q)>=0) continue;
            memcpy(key->x,x_bytes,key->q_length);
            key->x_length=key->q_length;
            got_x=true;
            hsecure_zero(&x,sizeof(x));
        }
        hsecure_zero(x_bytes,sizeof(x_bytes));
        if(got_x)
        {
            huint6144_t *states=(huint6144_t *)hmalloc(sizeof(huint6144_t)*8U);
            if(states!=NULL)
            {
                memset(states,0,sizeof(huint6144_t)*8U);
                huint6144_t *p=&states[0],*g=&states[1],*exp=&states[2],*y=&states[3];
                huint6144_load_be(p,key->p,key->p_length);
                huint6144_load_be(g,key->g,key->g_length);
                uint8_t xq[HDSA_MAX_Q_BYTES];
                memcpy(xq,key->x,key->q_length);
                huint6144_load_be(exp,xq,key->q_length);
                hsecure_zero(xq,sizeof(xq));
                huint6144_power_mod(&states[4],&states[5],&states[6],&states[7],y,g,exp,p);
                uint8_t y_bytes[HDSA_MAX_P_BYTES];
                memset(y_bytes,0,key->p_length);
                huint6144_store_be(y,y_bytes,key->p_length);
                const uint8_t *yp=y_bytes;
                size_t ylen=key->p_length;
                hhsm_asym_normalize_field(&yp,&ylen);
                if((ylen>0U)&&(ylen<=sizeof(key->y)))
                {
                    memcpy(key->y,yp,ylen);
                    key->y_length=ylen;
                    hhsm_asym_field_t fields[5];
                    memset(fields,0,sizeof(fields));
                    fields[0].tag=1; fields[0].data=key->p; fields[0].length=key->p_length;
                    fields[1].tag=2; fields[1].data=key->q; fields[1].length=key->q_length;
                    fields[2].tag=3; fields[2].data=key->g; fields[2].length=key->g_length;
                    fields[3].tag=4; fields[3].data=key->y; fields[3].length=key->y_length;
                    fields[4].tag=5; fields[4].data=key->x; fields[4].length=key->x_length;
                    size_t blob_len=0U;
                    if(hhsm_asym_blob_build(HHSM_ASYM_KIND_PRIVATE,(uint16_t)record->algorithm,fields,5,
                            record->material,sizeof(record->material),&blob_len))
                    {
                        record->material_length=blob_len;
                        err=HHSM_OK;
                    }
                    else
                    {
                        err=HHSM_ERR_BUFFER_TOO_SMALL;
                    }
                }
                hsecure_zero(y_bytes,sizeof(y_bytes));
                hsecure_zero(states,sizeof(huint6144_t)*8U);
                hfree(states);
            }
            else
            {
                err=HHSM_ERR_NO_MEMORY;
            }
        }
    }
    hsecure_zero(key,sizeof(*key));
    hfree(key);
    if(err!=HHSM_OK)
    {
        hsecure_zero(record->material,sizeof(record->material));
        record->material_length=0U;
    }
    return err;
}

hhsm_error_t hhsm_mech_asym_generate_key(hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const hhsm_services_t *services)
{
    (void)services;
    if((record==NULL)||(record->object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err;
    switch(record->algorithm)
    {
    case HHSM_MECH_RSA_PKCS1_V15:
    case HHSM_MECH_RSA_PSS:
    case HHSM_MECH_RSA_OAEP:
    case HHSM_MECH_RSA_RSASVE:
        err=hhsm_rsa_generate(record,params);
        break;
    case HHSM_MECH_ECDSA:
        err=hhsm_ecdsa_generate_blob(record,params);
        break;
    case HHSM_MECH_EDDSA:
        err=hhsm_eddsa_generate_raw(record,params);
        break;
    case HHSM_MECH_SM2:
        err=hhsm_sm2_generate_raw(record);
        break;
    case HHSM_MECH_DSA:
        err=hhsm_dsa_generate_blob(record,params);
        break;
    case HHSM_MECH_GOST_R3410_2012:
        err=hhsm_gost_generate_blob(record,params);
        break;
    default:
        return HHSM_ERR_NOT_SUPPORTED;
    }
    if(err!=HHSM_OK)
    {
        hsecure_zero(record->material,sizeof(record->material));
        record->material_length=0U;
    }
    return err;
}

/* ------------------------------------------------------------------------- */
/* 密钥校验与公钥导出                                                         */
/* ------------------------------------------------------------------------- */

static bool hhsm_ec_size_matches(size_t length,bool public_key)
{
    for(uint32_t c=HHSM_CURVE_SECP112R1;c<=HHSM_CURVE_P521;c++)
    {
        size_t bytes=hhsm_ec_curve_bytes((hhsm_curve_t)c);
        if(bytes==0U) continue;
        if(public_key? (length==bytes+1U):(length==bytes)) return true;
    }
    for(uint32_t c=HHSM_CURVE_SECT113R1;c<=HHSM_CURVE_C2TNB431R1;c++)
    {
        size_t bytes=hhsm_ec_curve_bytes((hhsm_curve_t)c);
        if(bytes==0U) continue;
        if(public_key? (length==bytes+1U):(length==bytes)) return true;
    }
    return false;
}

hhsm_error_t hhsm_mech_asym_validate_key(const hhsm_object_record_t *record)
{
    if(record==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    bool is_private=(record->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY);
    bool is_public=(record->object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY);
    if((!is_private)&&(!is_public)) return HHSM_ERR_INVALID_ARGUMENT;
    const uint8_t *material=record->material;
    size_t length=record->material_length;
    if((material==NULL)||(length==0U)) return HHSM_ERR_INVALID_ARGUMENT;
    switch(record->algorithm)
    {
    case HHSM_MECH_RSA_PKCS1_V15:
    case HHSM_MECH_RSA_PSS:
    case HHSM_MECH_RSA_OAEP:
    case HHSM_MECH_RSA_RSASVE:
    {
        hhsm_asym_blob_t blob;
        if(!hhsm_asym_is_blob(material,length)||!hhsm_asym_blob_parse(material,length,&blob)) return HHSM_ERR_INVALID_ARGUMENT;
        if((is_private&&blob.kind!=HHSM_ASYM_KIND_PRIVATE)||(is_public&&blob.kind!=HHSM_ASYM_KIND_PUBLIC))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if((blob.algorithm!=(uint16_t)HHSM_MECH_RSA_PKCS1_V15&&blob.algorithm!=(uint16_t)HHSM_MECH_RSA_PSS&&
                blob.algorithm!=(uint16_t)HHSM_MECH_RSA_OAEP&&blob.algorithm!=(uint16_t)HHSM_MECH_RSA_RSASVE))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        hhsm_rsa_parsed_t parsed;
        if(!hhsm_rsa_parse(material,length,is_private,&parsed)) return HHSM_ERR_INVALID_ARGUMENT;
        if(!hhsm_rsa_validate_parsed(&parsed,is_private)) return HHSM_ERR_INVALID_ARGUMENT;
        return HHSM_OK;
    }
    case HHSM_MECH_ECDSA:
    {
        if(hhsm_asym_is_blob(material,length))
        {
            hhsm_asym_blob_t blob;
            if(!hhsm_asym_blob_parse(material,length,&blob)||blob.algorithm!=(uint16_t)HHSM_MECH_ECDSA)
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if((is_private&&blob.kind!=HHSM_ASYM_KIND_PRIVATE)||(is_public&&blob.kind!=HHSM_ASYM_KIND_PUBLIC))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            hhsm_curve_t curve=hhsm_asym_curve_from_key_blob(&blob);
            size_t bytes=hhsm_ec_curve_bytes(curve);
            if(bytes==0U) return HHSM_ERR_INVALID_ARGUMENT;
            const hhsm_asym_field_t *f=hhsm_asym_field_find(&blob,is_private?1:2);
            if(f==NULL) return HHSM_ERR_INVALID_ARGUMENT;
            if(is_private? (f->length!=bytes):(f->length!=bytes+1U)) return HHSM_ERR_INVALID_ARGUMENT;
            return HHSM_OK;
        }
        if(is_private)
        {
            if(!hhsm_ec_size_matches(length,false)) return HHSM_ERR_INVALID_ARGUMENT;
            uint8_t acc=0;
            for(size_t i=0;i<length;i++) acc|=material[i];
            return (acc!=0U)?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
        }
        return hhsm_ec_size_matches(length,true)?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
    }
    case HHSM_MECH_EDDSA:
    {
        if(is_private)
        {
            return ((length==HED25519_EDSIGN_SECRET_KEY_SIZE)||(length==HED448_SECRET_KEY_SIZE))?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
        }
        return ((length==HED25519_EDSIGN_PUBLIC_KEY_SIZE)||(length==HED448_PUBLIC_KEY_SIZE))?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
    }
    case HHSM_MECH_SM2:
        if(is_private) return (length==HSM2_PRIVATE_KEY_SIZE)?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
        return ((length==HSM2_PUBLIC_KEY_SIZE)||(length==HSM2_PUBLIC_DECOMPRESS_KEY_SIZE)||(length==33U))?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
    case HHSM_MECH_DSA:
    {
        hhsm_asym_blob_t blob;
        hdsa_key_t *key=(hdsa_key_t *)hmalloc(sizeof(hdsa_key_t));
        if(key==NULL) return HHSM_ERR_NO_MEMORY;
        bool ok=hhsm_dsa_parse_blob(material,length,is_private,&blob,key);
        hhsm_error_t err=HHSM_ERR_INVALID_ARGUMENT;
        if(ok)
        {
            if((is_private&&blob.kind!=HHSM_ASYM_KIND_PRIVATE)||(is_public&&blob.kind!=HHSM_ASYM_KIND_PUBLIC))
            {
                ok=false;
            }
            else if(hdsa_params_is_ok(key))
            {
                if(!is_private||(key->x_length>0U&&key->x_length<=HDSA_MAX_Q_BYTES))
                {
                    err=HHSM_OK;
                }
            }
        }
        hsecure_zero(key,sizeof(*key));
        hfree(key);
        return err;
    }
    case HHSM_MECH_GOST_R3410_2012:
    {
        if(hhsm_asym_is_blob(material,length))
        {
            hhsm_asym_blob_t blob;
            if(!hhsm_asym_blob_parse(material,length,&blob)||blob.algorithm!=(uint16_t)HHSM_MECH_GOST_R3410_2012)
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if((is_private&&blob.kind!=HHSM_ASYM_KIND_PRIVATE)||(is_public&&blob.kind!=HHSM_ASYM_KIND_PUBLIC))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            hhsm_curve_t curve=hhsm_asym_curve_from_key_blob(&blob);
            const hgost_curve_t *gc=NULL;
            if(!hhsm_gost_curve_from_enum(curve,&gc)||gc==NULL) return HHSM_ERR_INVALID_ARGUMENT;
            const hhsm_asym_field_t *f=hhsm_asym_field_find(&blob,is_private?1:2);
            if(f==NULL) return HHSM_ERR_INVALID_ARGUMENT;
            if(is_private) return (f->length==gc->bytes)?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
            return (f->length==2U*gc->bytes)?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
        }
        if(is_private)
        {
            if((length!=32U)&&(length!=64U)) return HHSM_ERR_INVALID_ARGUMENT;
            return HHSM_OK;
        }
        if((length!=64U)&&(length!=128U)) return HHSM_ERR_INVALID_ARGUMENT;
        hhsm_curve_t curve=(length==64U)?HHSM_CURVE_GC256B:HHSM_CURVE_GC512B;
        const hgost_curve_t *gc=NULL;
        if(!hhsm_gost_curve_from_enum(curve,&gc)||gc==NULL) return HHSM_ERR_INVALID_ARGUMENT;
        return hgost_public_key_check(gc,material)?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
    }
    default:
        return HHSM_ERR_INVALID_ARGUMENT;
    }
}

hhsm_error_t hhsm_mech_asym_export_public_key(const hhsm_object_record_t *record,
        uint8_t *output,size_t output_capacity,size_t *output_length,const hhsm_services_t *services)
{
    (void)services;
    if((record==NULL)||(output_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=0U;
    if(record->object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY) return HHSM_ERR_POLICY;
    const uint8_t *material=record->material;
    size_t length=record->material_length;
    switch(record->algorithm)
    {
    case HHSM_MECH_RSA_PKCS1_V15:
    case HHSM_MECH_RSA_PSS:
    case HHSM_MECH_RSA_OAEP:
    case HHSM_MECH_RSA_RSASVE:
    {
        hhsm_rsa_parsed_t parsed;
        if(!hhsm_rsa_parse(material,length,true,&parsed)) return HHSM_ERR_INVALID_ARGUMENT;
        hhsm_asym_field_t fields[2];
        memset(fields,0,sizeof(fields));
        fields[0].tag=1; fields[0].data=parsed.n; fields[0].length=parsed.n_length;
        fields[1].tag=2; fields[1].data=parsed.e; fields[1].length=parsed.e_length;
        size_t needed=hhsm_asym_blob_size(fields,2);
        *output_length=needed;
        if((output==NULL)||(output_capacity<needed)) return HHSM_ERR_BUFFER_TOO_SMALL;
        size_t blob_len=0U;
        if(!hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)record->algorithm,fields,2,output,output_capacity,&blob_len))
        {
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        *output_length=blob_len;
        return HHSM_OK;
    }
    case HHSM_MECH_ECDSA:
    {
        hhsm_curve_t curve=HHSM_CURVE_P256;
        const uint8_t *priv=material;
        size_t priv_len=length;
        if(hhsm_asym_is_blob(material,length))
        {
            hhsm_asym_blob_t blob;
            if(!hhsm_asym_blob_parse(material,length,&blob)) return HHSM_ERR_INVALID_ARGUMENT;
            const hhsm_asym_field_t *f=hhsm_asym_field_find(&blob,1);
            if(f==NULL) return HHSM_ERR_INVALID_ARGUMENT;
            priv=f->data; priv_len=f->length;
            hhsm_curve_t c=hhsm_asym_curve_from_key_blob(&blob);
            if(c!=HHSM_CURVE_NONE) curve=c;
        }
        uint8_t pub[132];
        size_t pub_len=0U;
        if(!hhsm_ec_prime_pub_from_priv(curve,pub,sizeof(pub),&pub_len,priv,priv_len))
        {
            return HHSM_ERR_INTERNAL;
        }
        uint8_t curve_le[4];
        hhsm_asym_put_u32_le(curve_le,(uint32_t)curve);
        hhsm_asym_field_t fields[2];
        memset(fields,0,sizeof(fields));
        fields[0].tag=2; fields[0].data=pub; fields[0].length=pub_len;
        fields[1].tag=3; fields[1].data=curve_le; fields[1].length=sizeof(curve_le);
        size_t blob_len=0U;
        size_t needed=hhsm_asym_blob_size(fields,2);
        *output_length=needed;
        bool ok=false;
        if((output!=NULL)&&(output_capacity>=needed))
        {
            ok=hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)record->algorithm,fields,2,
                    output,output_capacity,&blob_len);
        }
        hsecure_zero(pub,sizeof(pub));
        if(!ok) return HHSM_ERR_BUFFER_TOO_SMALL;
        *output_length=blob_len;
        return HHSM_OK;
    }
    case HHSM_MECH_EDDSA:
    {
        if(length==HED25519_EDSIGN_SECRET_KEY_SIZE)
        {
            *output_length=HED25519_EDSIGN_PUBLIC_KEY_SIZE;
            if((output==NULL)||(output_capacity<HED25519_EDSIGN_PUBLIC_KEY_SIZE)) return HHSM_ERR_BUFFER_TOO_SMALL;
            hed25519_edsign_sec_to_pub(NULL,output,material);
            return HHSM_OK;
        }
        if(length==HED448_SECRET_KEY_SIZE)
        {
            *output_length=HED448_PUBLIC_KEY_SIZE;
            if((output==NULL)||(output_capacity<HED448_PUBLIC_KEY_SIZE)) return HHSM_ERR_BUFFER_TOO_SMALL;
            hed448_context_t edctx;
            memset(&edctx,0,sizeof(edctx));
            hed448_sec_to_pub(&edctx,output,material);
            hsecure_zero(&edctx,sizeof(edctx));
            return HHSM_OK;
        }
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    case HHSM_MECH_SM2:
    {
        if(length!=HSM2_PRIVATE_KEY_SIZE) return HHSM_ERR_INVALID_ARGUMENT;
        *output_length=HSM2_PUBLIC_KEY_SIZE;
        if((output==NULL)||(output_capacity<HSM2_PUBLIC_KEY_SIZE)) return HHSM_ERR_BUFFER_TOO_SMALL;
        if(!hsm2_public_key_from_private(&hsm2_curve_sm2,output,material)) return HHSM_ERR_INTERNAL;
        return HHSM_OK;
    }
    case HHSM_MECH_DSA:
    {
        hhsm_asym_blob_t blob;
        hdsa_key_t *key=(hdsa_key_t *)hmalloc(sizeof(hdsa_key_t));
        if(key==NULL) return HHSM_ERR_NO_MEMORY;
        bool parsed=hhsm_dsa_parse_blob(material,length,true,&blob,key);
        hhsm_error_t err=HHSM_ERR_INVALID_ARGUMENT;
        if(parsed&&(key->y_length>0U))
        {
            hhsm_asym_field_t fields[4];
            memset(fields,0,sizeof(fields));
            fields[0].tag=1; fields[0].data=key->p; fields[0].length=key->p_length;
            fields[1].tag=2; fields[1].data=key->q; fields[1].length=key->q_length;
            fields[2].tag=3; fields[2].data=key->g; fields[2].length=key->g_length;
            fields[3].tag=4; fields[3].data=key->y; fields[3].length=key->y_length;
            size_t blob_len=0U;
            size_t needed=hhsm_asym_blob_size(fields,4);
            *output_length=needed;
            if((output!=NULL)&&(output_capacity>=needed)&&
                    hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)HHSM_MECH_DSA,fields,4,
                        output,output_capacity,&blob_len))
            {
                *output_length=blob_len;
                err=HHSM_OK;
            }
            else
            {
                err=HHSM_ERR_BUFFER_TOO_SMALL;
            }
        }
        hsecure_zero(key,sizeof(*key));
        hfree(key);
        return err;
    }
    case HHSM_MECH_GOST_R3410_2012:
    {
        hhsm_curve_t curve=HHSM_CURVE_GC256B;
        const uint8_t *priv=material;
        size_t priv_len=length;
        if(hhsm_asym_is_blob(material,length))
        {
            hhsm_asym_blob_t blob;
            if(!hhsm_asym_blob_parse(material,length,&blob)) return HHSM_ERR_INVALID_ARGUMENT;
            const hhsm_asym_field_t *f=hhsm_asym_field_find(&blob,1);
            if(f==NULL) return HHSM_ERR_INVALID_ARGUMENT;
            priv=f->data; priv_len=f->length;
            hhsm_curve_t c=hhsm_asym_curve_from_key_blob(&blob);
            if(c!=HHSM_CURVE_NONE) curve=c;
        }
        else if(priv_len==64U)
        {
            curve=HHSM_CURVE_GC512B;
        }
        const hgost_curve_t *gc=NULL;
        if(!hhsm_gost_curve_from_enum(curve,&gc)||gc==NULL) return HHSM_ERR_INVALID_ARGUMENT;
        uint8_t pub[128];
        if(priv_len!=gc->bytes) return HHSM_ERR_INVALID_ARGUMENT;
        if(!hgost_public_key_from_private(gc,priv,pub)) return HHSM_ERR_INTERNAL;
        uint8_t curve_le[4];
        hhsm_asym_put_u32_le(curve_le,(uint32_t)curve);
        hhsm_asym_field_t fields[2];
        memset(fields,0,sizeof(fields));
        fields[0].tag=2; fields[0].data=pub; fields[0].length=2U*gc->bytes;
        fields[1].tag=3; fields[1].data=curve_le; fields[1].length=sizeof(curve_le);
        size_t blob_len=0U;
        size_t needed=hhsm_asym_blob_size(fields,2);
        *output_length=needed;
        bool ok=false;
        if((output!=NULL)&&(output_capacity>=needed))
        {
            ok=hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)record->algorithm,fields,2,
                    output,output_capacity,&blob_len);
        }
        hsecure_zero(pub,sizeof(pub));
        if(!ok) return HHSM_ERR_BUFFER_TOO_SMALL;
        *output_length=blob_len;
        return HHSM_OK;
    }
    default:
        return HHSM_ERR_NOT_SUPPORTED;
    }
}
