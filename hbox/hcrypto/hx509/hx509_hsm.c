/***************************************************************
 * Name:      hx509_hsm.c
 * Purpose:   实现hx509 HSM密钥句柄绑定、签名、导入导出与公钥封装
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hx509.h"
#include "../../hdefaults.h"
#include "../hasn1.h"
#include "../hsecurezero.h"
#include "../hpkcs12.h"

#define XH509_HSM_BLOB_MAX_FIELDS       (12U)
#define XH509_HSM_PEM_MAX_DER_LENGTH    (65536U)
#define XH509_HSM_PUBLIC_MAX_LENGTH     (65536U)

static hhsm_error_t xh509_hsm_decode_pem_or_der(const uint8_t *input,size_t input_length,uint8_t **out_der,size_t *out_length);

typedef struct
{
    uint8_t tag;
    const uint8_t *data;
    size_t length;
} xh509_hsm_field_t;

typedef struct
{
    uint8_t kind;
    uint16_t algorithm;
    xh509_hsm_field_t fields[XH509_HSM_BLOB_MAX_FIELDS];
    size_t field_count;
} xh509_hsm_blob_t;

static uint32_t xh509_hsm_get_u32_le(const uint8_t *data)
{
    return (uint32_t)data[0]|((uint32_t)data[1]<<8)|((uint32_t)data[2]<<16)|((uint32_t)data[3]<<24);
}

static void xh509_hsm_put_u32_le(uint8_t *data,uint32_t value)
{
    data[0]=(uint8_t)value;
    data[1]=(uint8_t)(value>>8);
    data[2]=(uint8_t)(value>>16);
    data[3]=(uint8_t)(value>>24);
}

static void xh509_hsm_scrub_free(uint8_t *buffer,size_t length)
{
    if(buffer!=NULL)
    {
        hsecure_zero(buffer,length);
        hfree(buffer);
    }
}

static bool xh509_hsm_blob_build(uint8_t kind,uint16_t algorithm,const xh509_hsm_field_t *fields,size_t count,
        uint8_t **output,size_t *output_length)
{
    if((output==NULL)||(output_length==NULL)||(count>XH509_HSM_BLOB_MAX_FIELDS))
    {
        return false;
    }
    *output=NULL;
    *output_length=0U;
    size_t total=8U;
    for(size_t i=0U;i<count;i++)
    {
        if((fields[i].length>0U)&&(fields[i].data==NULL))
        {
            return false;
        }
        if(fields[i].length>(SIZE_MAX-total-5U))
        {
            return false;
        }
        total+=5U+fields[i].length;
    }
    uint8_t *blob=(uint8_t *)hmalloc(total);
    if(blob==NULL)
    {
        return false;
    }
    blob[0]='H';
    blob[1]='H';
    blob[2]='S';
    blob[3]='K';
    blob[4]=1U;
    blob[5]=kind;
    blob[6]=(uint8_t)(algorithm&0xFFU);
    blob[7]=(uint8_t)((algorithm>>8)&0xFFU);
    size_t offset=8U;
    for(size_t i=0U;i<count;i++)
    {
        blob[offset++]=fields[i].tag;
        xh509_hsm_put_u32_le(blob+offset,(uint32_t)fields[i].length);
        offset+=4U;
        if(fields[i].length>0U)
        {
            memcpy(blob+offset,fields[i].data,fields[i].length);
            offset+=fields[i].length;
        }
    }
    *output=blob;
    *output_length=offset;
    return true;
}

static bool xh509_hsm_blob_parse(const uint8_t *data,size_t length,xh509_hsm_blob_t *blob)
{
    if((data==NULL)||(blob==NULL)||(length<8U))
    {
        return false;
    }
    if((data[0]!='H')||(data[1]!='H')||(data[2]!='S')||(data[3]!='K')||(data[4]!=1U))
    {
        return false;
    }
    uint8_t kind=data[5];
    if((kind!=1U)&&(kind!=2U))
    {
        return false;
    }
    memset(blob,0,sizeof(*blob));
    blob->kind=kind;
    blob->algorithm=(uint16_t)((uint16_t)data[6]|((uint16_t)data[7]<<8));
    size_t offset=8U;
    while(offset<length)
    {
        if((length-offset)<5U)
        {
            return false;
        }
        if(blob->field_count>=XH509_HSM_BLOB_MAX_FIELDS)
        {
            return false;
        }
        uint8_t tag=data[offset++];
        uint32_t field_length=xh509_hsm_get_u32_le(data+offset);
        offset+=4U;
        if((size_t)field_length>(length-offset))
        {
            return false;
        }
        blob->fields[blob->field_count].tag=tag;
        blob->fields[blob->field_count].data=data+offset;
        blob->fields[blob->field_count].length=field_length;
        blob->field_count++;
        offset+=field_length;
    }
    return offset==length;
}

static const xh509_hsm_field_t *xh509_hsm_blob_find(const xh509_hsm_blob_t *blob,uint8_t tag)
{
    if(blob==NULL)
    {
        return NULL;
    }
    for(size_t i=0U;i<blob->field_count;i++)
    {
        if(blob->fields[i].tag==tag)
        {
            return &blob->fields[i];
        }
    }
    return NULL;
}

static bool xh509_hsm_asn1_uint(const hasn1_file_pem_slice_t *slice,const uint8_t **value,size_t *value_length)
{
    if((slice==NULL)||(value==NULL)||(value_length==NULL))
    {
        return false;
    }
    hasn1_file_pem_slice_t raw;
    if(!hasn1_file_pem_slice_value(slice,&raw))
    {
        return false;
    }
    if((raw.length==0U)||((raw.data[0]&0x80U)!=0U))
    {
        return false;
    }
    if((raw.length>1U)&&(raw.data[0]==0U)&&((raw.data[1]&0x80U)==0U))
    {
        return false;
    }
    size_t offset=((raw.length>1U)&&(raw.data[0]==0U))?1U:0U;
    if(offset>=raw.length)
    {
        return false;
    }
    *value=&raw.data[offset];
    *value_length=raw.length-offset;
    return true;
}

static bool xh509_hsm_der_uint(const uint8_t *der,size_t der_length,const uint8_t **value,size_t *value_length)
{
    if((der==NULL)||(value==NULL)||(value_length==NULL))
    {
        return false;
    }
    hx509_cursor_t cursor={der,der_length};
    hx509_tlv_t tlv;
    if(!hx509_cursor_next(&cursor,&tlv)||(cursor.length!=0U))
    {
        return false;
    }
    return hx509_tlv_integer_bytes(&tlv,value,value_length);
}

/* ------------------------------------------------------------------------- */
/* 曲线与OID辅助                                                              */
/* ------------------------------------------------------------------------- */

static const uint8_t xh509_hsm_oid_ec_public_key[]={0x2A,0x86,0x48,0xCE,0x3D,0x02,0x01};
static const uint8_t xh509_hsm_oid_x25519[]={0x2B,0x65,0x6E};
static const uint8_t xh509_hsm_oid_x448[]={0x2B,0x65,0x6F};
static const uint8_t xh509_hsm_oid_ed25519[]={0x2B,0x65,0x70};
static const uint8_t xh509_hsm_oid_ed448[]={0x2B,0x65,0x71};
static const uint8_t xh509_hsm_oid_sm2_curve[]={0x2A,0x81,0x1C,0xCF,0x55,0x01,0x82,0x2D};
static const uint8_t xh509_hsm_oid_p224[]={0x2B,0x81,0x04,0x00,0x21};
static const uint8_t xh509_hsm_oid_p256[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x01,0x07};
static const uint8_t xh509_hsm_oid_p384[]={0x2B,0x81,0x04,0x00,0x22};
static const uint8_t xh509_hsm_oid_p521[]={0x2B,0x81,0x04,0x00,0x23};
static const uint8_t xh509_hsm_oid_k256[]={0x2B,0x81,0x04,0x00,0x0A};
static const uint8_t xh509_hsm_oid_bp256[]={0x2B,0x24,0x03,0x03,0x02,0x08,0x01,0x01,0x07};
static const uint8_t xh509_hsm_oid_bp384[]={0x2B,0x24,0x03,0x03,0x02,0x08,0x01,0x01,0x0B};
static const uint8_t xh509_hsm_oid_bp512[]={0x2B,0x24,0x03,0x03,0x02,0x08,0x01,0x01,0x0D};
static const uint8_t xh509_hsm_oid_sect113r1[]={0x2B,0x81,0x04,0x00,0x04};
static const uint8_t xh509_hsm_oid_sect113r2[]={0x2B,0x81,0x04,0x00,0x05};
static const uint8_t xh509_hsm_oid_sect131r1[]={0x2B,0x81,0x04,0x00,0x16};
static const uint8_t xh509_hsm_oid_sect131r2[]={0x2B,0x81,0x04,0x00,0x17};
static const uint8_t xh509_hsm_oid_sect163k1[]={0x2B,0x81,0x04,0x00,0x01};
static const uint8_t xh509_hsm_oid_sect163r1[]={0x2B,0x81,0x04,0x00,0x02};
static const uint8_t xh509_hsm_oid_sect233k1[]={0x2B,0x81,0x04,0x00,0x1A};
static const uint8_t xh509_hsm_oid_sect233r1[]={0x2B,0x81,0x04,0x00,0x1B};
static const uint8_t xh509_hsm_oid_sect283k1[]={0x2B,0x81,0x04,0x00,0x10};
static const uint8_t xh509_hsm_oid_sect283r1[]={0x2B,0x81,0x04,0x00,0x11};
static const uint8_t xh509_hsm_oid_sect409k1[]={0x2B,0x81,0x04,0x00,0x24};
static const uint8_t xh509_hsm_oid_sect409r1[]={0x2B,0x81,0x04,0x00,0x25};
static const uint8_t xh509_hsm_oid_sect571k1[]={0x2B,0x81,0x04,0x00,0x26};
static const uint8_t xh509_hsm_oid_sect571r1[]={0x2B,0x81,0x04,0x00,0x27};

static bool xh509_hsm_curve_from_oid(const uint8_t *oid,size_t oid_length,hhsm_curve_t *curve)
{
    if((oid==NULL)||(curve==NULL))
    {
        return false;
    }
#define XH509_HSM_CURVE_OID_MATCH(curve_value,oid_value) \
    if((oid_length==sizeof(oid_value))&&(memcmp(oid,oid_value,oid_length)==0)) \
    { \
        *curve=(curve_value); \
        return true; \
    }
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECP224R1,xh509_hsm_oid_p224);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_P256,xh509_hsm_oid_p256);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECP384R1,xh509_hsm_oid_p384);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_P521,xh509_hsm_oid_p521);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECP256K1,xh509_hsm_oid_k256);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_BRAINPOOL_P256R1,xh509_hsm_oid_bp256);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_BRAINPOOL_P384R1,xh509_hsm_oid_bp384);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_BRAINPOOL_P512R1,xh509_hsm_oid_bp512);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECT113R1,xh509_hsm_oid_sect113r1);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECT113R2,xh509_hsm_oid_sect113r2);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECT131R1,xh509_hsm_oid_sect131r1);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECT131R2,xh509_hsm_oid_sect131r2);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECT163K1,xh509_hsm_oid_sect163k1);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECT163R1,xh509_hsm_oid_sect163r1);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECT233K1,xh509_hsm_oid_sect233k1);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECT233R1,xh509_hsm_oid_sect233r1);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECT283K1,xh509_hsm_oid_sect283k1);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECT283R1,xh509_hsm_oid_sect283r1);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECT409K1,xh509_hsm_oid_sect409k1);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECT409R1,xh509_hsm_oid_sect409r1);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECT571K1,xh509_hsm_oid_sect571k1);
    XH509_HSM_CURVE_OID_MATCH(HHSM_CURVE_SECT571R1,xh509_hsm_oid_sect571r1);
#undef XH509_HSM_CURVE_OID_MATCH
    for(size_t i=0U;i<sizeof(hx509_bin_curves)/sizeof(hx509_bin_curves[0]);i++)
    {
        if((oid_length==hx509_bin_curves[i].oid_length)
                &&(memcmp(oid,hx509_bin_curves[i].oid,oid_length)==0))
        {
            hx509_ec_curve_t ec=hx509_bin_curves[i].curve;
            switch(ec)
            {
            case HX509_EC_CURVE_C2PNB163V1: *curve=HHSM_CURVE_C2PNB163V1; return true;
            case HX509_EC_CURVE_C2PNB163V2: *curve=HHSM_CURVE_C2PNB163V2; return true;
            case HX509_EC_CURVE_C2PNB163V3: *curve=HHSM_CURVE_C2PNB163V3; return true;
            case HX509_EC_CURVE_C2PNB176V1: *curve=HHSM_CURVE_C2PNB176V1; return true;
            case HX509_EC_CURVE_C2TNB191V1: *curve=HHSM_CURVE_C2TNB191V1; return true;
            case HX509_EC_CURVE_C2TNB191V2: *curve=HHSM_CURVE_C2TNB191V2; return true;
            case HX509_EC_CURVE_C2TNB191V3: *curve=HHSM_CURVE_C2TNB191V3; return true;
            case HX509_EC_CURVE_C2PNB208W1: *curve=HHSM_CURVE_C2PNB208W1; return true;
            case HX509_EC_CURVE_C2TNB239V1: *curve=HHSM_CURVE_C2TNB239V1; return true;
            case HX509_EC_CURVE_C2TNB239V2: *curve=HHSM_CURVE_C2TNB239V2; return true;
            case HX509_EC_CURVE_C2TNB239V3: *curve=HHSM_CURVE_C2TNB239V3; return true;
            case HX509_EC_CURVE_C2PNB272W1: *curve=HHSM_CURVE_C2PNB272W1; return true;
            case HX509_EC_CURVE_C2PNB304W1: *curve=HHSM_CURVE_C2PNB304W1; return true;
            case HX509_EC_CURVE_C2TNB359V1: *curve=HHSM_CURVE_C2TNB359V1; return true;
            case HX509_EC_CURVE_C2PNB368W1: *curve=HHSM_CURVE_C2PNB368W1; return true;
            case HX509_EC_CURVE_C2TNB431R1: *curve=HHSM_CURVE_C2TNB431R1; return true;
            default: break;
            }
        }
    }
    return false;
}

static bool xh509_hsm_curve_oid(hhsm_curve_t curve,const uint8_t **oid,size_t *oid_length)
{
    if((oid==NULL)||(oid_length==NULL))
    {
        return false;
    }
#define XH509_HSM_CURVE_RETURN(curve_value,oid_value) \
    case curve_value: *oid=oid_value; *oid_length=sizeof(oid_value); return true
    switch(curve)
    {
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECP224R1,xh509_hsm_oid_p224);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_P256,xh509_hsm_oid_p256);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECP384R1,xh509_hsm_oid_p384);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_P521,xh509_hsm_oid_p521);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECP256K1,xh509_hsm_oid_k256);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_BRAINPOOL_P256R1,xh509_hsm_oid_bp256);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_BRAINPOOL_P384R1,xh509_hsm_oid_bp384);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_BRAINPOOL_P512R1,xh509_hsm_oid_bp512);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECT113R1,xh509_hsm_oid_sect113r1);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECT113R2,xh509_hsm_oid_sect113r2);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECT131R1,xh509_hsm_oid_sect131r1);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECT131R2,xh509_hsm_oid_sect131r2);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECT163K1,xh509_hsm_oid_sect163k1);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECT163R1,xh509_hsm_oid_sect163r1);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECT233K1,xh509_hsm_oid_sect233k1);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECT233R1,xh509_hsm_oid_sect233r1);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECT283K1,xh509_hsm_oid_sect283k1);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECT283R1,xh509_hsm_oid_sect283r1);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECT409K1,xh509_hsm_oid_sect409k1);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECT409R1,xh509_hsm_oid_sect409r1);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECT571K1,xh509_hsm_oid_sect571k1);
    XH509_HSM_CURVE_RETURN(HHSM_CURVE_SECT571R1,xh509_hsm_oid_sect571r1);
    default: break;
    }
#undef XH509_HSM_CURVE_RETURN
    return false;
}

static hx509_ec_curve_t xh509_hsm_curve_to_x509(hhsm_curve_t curve)
{
    switch(curve)
    {
    case HHSM_CURVE_SECP224R1: return HX509_EC_CURVE_P224;
    case HHSM_CURVE_P256: return HX509_EC_CURVE_P256;
    case HHSM_CURVE_SECP384R1: return HX509_EC_CURVE_P384;
    case HHSM_CURVE_P521: return HX509_EC_CURVE_P521;
    case HHSM_CURVE_SECP256K1: return HX509_EC_CURVE_SECP256K1;
    case HHSM_CURVE_BRAINPOOL_P256R1: return HX509_EC_CURVE_BRAINPOOL_P256R1;
    case HHSM_CURVE_BRAINPOOL_P384R1: return HX509_EC_CURVE_BRAINPOOL_P384R1;
    case HHSM_CURVE_BRAINPOOL_P512R1: return HX509_EC_CURVE_BRAINPOOL_P512R1;
    case HHSM_CURVE_C2PNB163V1: return HX509_EC_CURVE_C2PNB163V1;
    case HHSM_CURVE_C2PNB163V2: return HX509_EC_CURVE_C2PNB163V2;
    case HHSM_CURVE_C2PNB163V3: return HX509_EC_CURVE_C2PNB163V3;
    case HHSM_CURVE_C2PNB176V1: return HX509_EC_CURVE_C2PNB176V1;
    case HHSM_CURVE_C2TNB191V1: return HX509_EC_CURVE_C2TNB191V1;
    case HHSM_CURVE_C2TNB191V2: return HX509_EC_CURVE_C2TNB191V2;
    case HHSM_CURVE_C2TNB191V3: return HX509_EC_CURVE_C2TNB191V3;
    case HHSM_CURVE_C2PNB208W1: return HX509_EC_CURVE_C2PNB208W1;
    case HHSM_CURVE_C2TNB239V1: return HX509_EC_CURVE_C2TNB239V1;
    case HHSM_CURVE_C2TNB239V2: return HX509_EC_CURVE_C2TNB239V2;
    case HHSM_CURVE_C2TNB239V3: return HX509_EC_CURVE_C2TNB239V3;
    case HHSM_CURVE_C2PNB272W1: return HX509_EC_CURVE_C2PNB272W1;
    case HHSM_CURVE_C2PNB304W1: return HX509_EC_CURVE_C2PNB304W1;
    case HHSM_CURVE_C2TNB359V1: return HX509_EC_CURVE_C2TNB359V1;
    case HHSM_CURVE_C2PNB368W1: return HX509_EC_CURVE_C2PNB368W1;
    case HHSM_CURVE_C2TNB431R1: return HX509_EC_CURVE_C2TNB431R1;
    default: return HX509_EC_CURVE_UNKNOWN;
    }
}

static bool xh509_hsm_curve_from_x509(hx509_ec_curve_t ec,hhsm_curve_t *curve)
{
    switch(ec)
    {
    case HX509_EC_CURVE_P224: *curve=HHSM_CURVE_SECP224R1; return true;
    case HX509_EC_CURVE_P256: *curve=HHSM_CURVE_P256; return true;
    case HX509_EC_CURVE_P384: *curve=HHSM_CURVE_SECP384R1; return true;
    case HX509_EC_CURVE_P521: *curve=HHSM_CURVE_P521; return true;
    case HX509_EC_CURVE_SECP256K1: *curve=HHSM_CURVE_SECP256K1; return true;
    case HX509_EC_CURVE_BRAINPOOL_P256R1: *curve=HHSM_CURVE_BRAINPOOL_P256R1; return true;
    case HX509_EC_CURVE_BRAINPOOL_P384R1: *curve=HHSM_CURVE_BRAINPOOL_P384R1; return true;
    case HX509_EC_CURVE_BRAINPOOL_P512R1: *curve=HHSM_CURVE_BRAINPOOL_P512R1; return true;
    case HX509_EC_CURVE_C2PNB163V1: *curve=HHSM_CURVE_C2PNB163V1; return true;
    case HX509_EC_CURVE_C2PNB163V2: *curve=HHSM_CURVE_C2PNB163V2; return true;
    case HX509_EC_CURVE_C2PNB163V3: *curve=HHSM_CURVE_C2PNB163V3; return true;
    case HX509_EC_CURVE_C2PNB176V1: *curve=HHSM_CURVE_C2PNB176V1; return true;
    case HX509_EC_CURVE_C2TNB191V1: *curve=HHSM_CURVE_C2TNB191V1; return true;
    case HX509_EC_CURVE_C2TNB191V2: *curve=HHSM_CURVE_C2TNB191V2; return true;
    case HX509_EC_CURVE_C2TNB191V3: *curve=HHSM_CURVE_C2TNB191V3; return true;
    case HX509_EC_CURVE_C2PNB208W1: *curve=HHSM_CURVE_C2PNB208W1; return true;
    case HX509_EC_CURVE_C2TNB239V1: *curve=HHSM_CURVE_C2TNB239V1; return true;
    case HX509_EC_CURVE_C2TNB239V2: *curve=HHSM_CURVE_C2TNB239V2; return true;
    case HX509_EC_CURVE_C2TNB239V3: *curve=HHSM_CURVE_C2TNB239V3; return true;
    case HX509_EC_CURVE_C2PNB272W1: *curve=HHSM_CURVE_C2PNB272W1; return true;
    case HX509_EC_CURVE_C2PNB304W1: *curve=HHSM_CURVE_C2PNB304W1; return true;
    case HX509_EC_CURVE_C2TNB359V1: *curve=HHSM_CURVE_C2TNB359V1; return true;
    case HX509_EC_CURVE_C2PNB368W1: *curve=HHSM_CURVE_C2PNB368W1; return true;
    case HX509_EC_CURVE_C2TNB431R1: *curve=HHSM_CURVE_C2TNB431R1; return true;
    default: return false;
    }
}

static size_t xh509_hsm_curve_bytes(hhsm_curve_t curve)
{
    switch(curve)
    {
    case HHSM_CURVE_SECP112R1:
    case HHSM_CURVE_SECP112R2:
        return 14U;
    case HHSM_CURVE_SECP128R1:
    case HHSM_CURVE_SECP128R2:
        return 16U;
    case HHSM_CURVE_SECP160K1:
    case HHSM_CURVE_SECP160R1:
    case HHSM_CURVE_SECP160R2:
    case HHSM_CURVE_BRAINPOOL_P160R1:
        return 20U;
    case HHSM_CURVE_SECP192K1:
    case HHSM_CURVE_SECP192R1:
    case HHSM_CURVE_PRIME192V1:
    case HHSM_CURVE_PRIME192V2:
    case HHSM_CURVE_PRIME192V3:
    case HHSM_CURVE_BRAINPOOL_P192R1:
        return 24U;
    case HHSM_CURVE_SECP224K1:
    case HHSM_CURVE_SECP224R1:
    case HHSM_CURVE_BRAINPOOL_P224R1:
        return 28U;
    case HHSM_CURVE_PRIME239V1:
    case HHSM_CURVE_PRIME239V2:
    case HHSM_CURVE_PRIME239V3:
        return 30U;
    case HHSM_CURVE_SECP256K1:
    case HHSM_CURVE_P256:
    case HHSM_CURVE_BRAINPOOL_P256R1:
        return 32U;
    case HHSM_CURVE_BRAINPOOL_P320R1:
        return 40U;
    case HHSM_CURVE_SECP384R1:
    case HHSM_CURVE_BRAINPOOL_P384R1:
        return 48U;
    case HHSM_CURVE_BRAINPOOL_P512R1:
        return 64U;
    case HHSM_CURVE_P521:
        return 66U;
    default:
        break;
    }
    hx509_ec_curve_t ec=xh509_hsm_curve_to_x509(curve);
    const hx509_bin_curve_info_t *bin_curve=hx509_bin_curve_get(ec);
    if((bin_curve!=NULL)&&(bin_curve->bin_curve!=NULL))
    {
        return bin_curve->bin_curve->bytes;
    }
    return 0U;
}

static hhsm_curve_t xh509_hsm_gost_curve(hgost_curve_id_t id,bool is512)
{
    switch(id)
    {
    case HGOST_CURVE_GC256A: return HHSM_CURVE_GC256A;
    case HGOST_CURVE_GC256B: return HHSM_CURVE_GC256B;
    case HGOST_CURVE_GC256C: return HHSM_CURVE_GC256C;
    case HGOST_CURVE_GC256D: return HHSM_CURVE_GC256D;
    case HGOST_CURVE_GC512A: return HHSM_CURVE_GC512A;
    case HGOST_CURVE_GC512B: return HHSM_CURVE_GC512B;
    case HGOST_CURVE_GC512C: return HHSM_CURVE_GC512C;
    case HGOST_CURVE_GC512_TEST: return HHSM_CURVE_GC512B;
    default: return is512?HHSM_CURVE_GC512B:HHSM_CURVE_GC256B;
    }
}

static hgost_curve_id_t xh509_hsm_gost_curve_id(hhsm_curve_t curve,bool is512)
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
    default: return is512?HGOST_CURVE_GC512B:HGOST_CURVE_GC256B;
    }
}

static hhsm_hash_algorithm_t xh509_hsm_pss_hash(hpss_hash_algorithm_t hash)
{
    switch(hash)
    {
    case HPSS_HASH_SHA1: return HHSM_HASH_SHA1;
    case HPSS_HASH_SHA224: return HHSM_HASH_SHA224;
    case HPSS_HASH_SHA256: return HHSM_HASH_SHA256;
    case HPSS_HASH_SHA384: return HHSM_HASH_SHA384;
    case HPSS_HASH_SHA512: return HHSM_HASH_SHA512;
    default: return HHSM_HASH_NONE;
    }
}

/* ------------------------------------------------------------------------- */
/* 密钥绑定与参数构造                                                         */
/* ------------------------------------------------------------------------- */

void hx509_hsm_key_binding_init(hx509_hsm_key_binding_t *binding,hhsm_session_t *session,hhsm_object_t *key)
{
    if(binding==NULL)
    {
        return;
    }
    memset(binding,0,sizeof(*binding));
    binding->struct_size=(uint32_t)sizeof(*binding);
    binding->abi_version=HX509_HSM_KEY_BINDING_ABI_VERSION;
    binding->session=session;
    binding->key=key;
}

bool hx509_hsm_key_binding_valid(const hx509_hsm_key_binding_t *binding)
{
    if(binding==NULL)
    {
        return false;
    }
    if((size_t)binding->struct_size<(offsetof(hx509_hsm_key_binding_t,reserved)+sizeof(binding->reserved)))
    {
        return false;
    }
    if(binding->abi_version!=HX509_HSM_KEY_BINDING_ABI_VERSION)
    {
        return false;
    }
    if((binding->session==NULL)||(binding->key==NULL)||(binding->flags!=0U))
    {
        return false;
    }
    return true;
}

void hx509_private_key_bind_hsm(hx509_private_key_t *key,const hx509_hsm_key_binding_t *binding)
{
    if(key==NULL)
    {
        return;
    }
    key->hsm_key=binding;
}

bool hx509_private_key_is_hsm(const hx509_private_key_t *key)
{
    return (key!=NULL)&&(key->hsm_key!=NULL);
}

static bool xh509_hsm_params_copy(hhsm_mechanism_params_t *output,const hhsm_mechanism_params_t *input)
{
    if(output==NULL)
    {
        return false;
    }
    hhsm_mechanism_params_init(output);
    if(input!=NULL)
    {
        size_t copy_size=sizeof(*output);
        if((input->struct_size!=0U)&&((size_t)input->struct_size<copy_size))
        {
            copy_size=input->struct_size;
        }
        if(copy_size>0U)
        {
            memcpy(output,input,copy_size);
        }
        output->struct_size=(uint32_t)sizeof(*output);
    }
    return true;
}

static bool xh509_hsm_pss_digest_to_hash(hx509_digest_algorithm_t digest,hhsm_hash_algorithm_t *hash)
{
    if(hash==NULL)
    {
        return false;
    }
    switch(digest)
    {
    case HX509_DIGEST_ALGORITHM_SHA1: *hash=HHSM_HASH_SHA1; return true;
    case HX509_DIGEST_ALGORITHM_SHA224: *hash=HHSM_HASH_SHA224; return true;
    case HX509_DIGEST_ALGORITHM_SHA256: *hash=HHSM_HASH_SHA256; return true;
    case HX509_DIGEST_ALGORITHM_SHA384: *hash=HHSM_HASH_SHA384; return true;
    case HX509_DIGEST_ALGORITHM_SHA512: *hash=HHSM_HASH_SHA512; return true;
    default: break;
    }
    return false;
}

static bool xh509_hsm_rsa_algorithm_parse(const hasn1_file_pem_slice_t *algorithm,bool *is_pss,hx509_pss_parameters_t *pss)
{
    static const uint8_t oid_rsa_encryption[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x01};
    static const uint8_t oid_rsa_pss[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0A};
    if((is_pss==NULL)||(pss==NULL))
    {
        return false;
    }
    *is_pss=false;
    memset(pss,0,sizeof(*pss));
    if((algorithm==NULL)||(algorithm->data==NULL)||(algorithm->length==0U))
    {
        return true;
    }
    hx509_cursor_t cursor={algorithm->data,algorithm->length};
    hx509_tlv_t sequence;
    if(!hx509_cursor_next(&cursor,&sequence)||(cursor.length!=0U)||!hx509_tlv_is_sequence(&sequence))
    {
        return false;
    }
    hx509_cursor_t algorithm_cursor={sequence.value,sequence.value_length};
    hx509_tlv_t oid;
    if(!hx509_cursor_next(&algorithm_cursor,&oid)||!hx509_tlv_is_oid(&oid))
    {
        return false;
    }
    if(hx509_oid_equals(oid.value,oid.value_length,oid_rsa_pss,sizeof(oid_rsa_pss)))
    {
        if(!hx509_pss_parameters_parse(algorithm->data,algorithm->length,pss))
        {
            return false;
        }
        *is_pss=true;
        return true;
    }
    if(hx509_oid_equals(oid.value,oid.value_length,oid_rsa_encryption,sizeof(oid_rsa_encryption)))
    {
        return true;
    }
    return false;
}

static hhsm_error_t xh509_hsm_pss_template_prepare(const hhsm_object_template_t *key_template,hhsm_object_template_t *local,const hhsm_object_template_t **effective)
{
    if((local==NULL)||(effective==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(key_template!=NULL)
    {
        if((key_template->algorithm!=HHSM_MECH_NONE)&&(key_template->algorithm!=HHSM_MECH_RSA_PSS))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        memset(local,0,sizeof(*local));
        size_t copy_size=sizeof(*local);
        if((key_template->struct_size!=0U)&&((size_t)key_template->struct_size<copy_size))
        {
            copy_size=key_template->struct_size;
        }
        if(copy_size>0U)
        {
            memcpy(local,key_template,copy_size);
        }
        local->struct_size=(uint32_t)sizeof(*local);
        if(local->allowed_mechanism_count>0U)
        {
            for(uint32_t i=0U;i<local->allowed_mechanism_count;i++)
            {
                if(local->allowed_mechanisms[i]!=HHSM_MECH_RSA_PSS)
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
            }
        }
        else
        {
            local->allowed_mechanisms[0]=HHSM_MECH_RSA_PSS;
            local->allowed_mechanism_count=1U;
        }
    }
    else
    {
        hhsm_object_template_init(local);
        local->allowed_mechanisms[0]=HHSM_MECH_RSA_PSS;
        local->allowed_mechanism_count=1U;
    }
    local->algorithm=HHSM_MECH_RSA_PSS;
    *effective=local;
    return HHSM_OK;
}

static hhsm_error_t xh509_hsm_pss_params_prepare(const hx509_pss_parameters_t *pss,const hhsm_object_template_t *key_template,hhsm_mechanism_params_t *params)
{
    if((pss==NULL)||(params==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mechanism_params_init(params);
    if((key_template!=NULL)&&(key_template->parameters!=NULL))
    {
        if(!xh509_hsm_params_copy(params,key_template->parameters))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if((params->mechanism!=HHSM_MECH_NONE)&&(params->mechanism!=HHSM_MECH_RSA_PSS))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
    }
    if(pss->has_parameters)
    {
        hhsm_hash_algorithm_t hash=HHSM_HASH_NONE;
        hhsm_hash_algorithm_t mgf_hash=HHSM_HASH_NONE;
        if(!xh509_hsm_pss_digest_to_hash(pss->hash,&hash)||
                !xh509_hsm_pss_digest_to_hash(pss->mgf_hash,&mgf_hash))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        if((params->hash!=HHSM_HASH_NONE)&&(params->hash!=hash))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if((params->mgf_hash!=HHSM_HASH_NONE)&&(params->mgf_hash!=mgf_hash))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(((params->flags&HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT)!=0U)&&
                (params->pss_salt_length!=pss->salt_length))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        params->hash=hash;
        params->mgf_hash=mgf_hash;
        params->flags|=HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT;
        params->pss_salt_length=pss->salt_length;
    }
    params->mechanism=HHSM_MECH_RSA_PSS;
    params->struct_size=(uint32_t)sizeof(*params);
    return HHSM_OK;
}

static bool xh509_hsm_signature_params(hx509_signature_algorithm_t algorithm,const hx509_private_key_t *key,
        hhsm_mechanism_params_t *params)
{
    if(params==NULL)
    {
        return false;
    }
    if(hhsm_mechanism_params_from_signature_algorithm(algorithm,params)!=HHSM_OK)
    {
        return false;
    }
    params->kind=HHSM_OPERATION_KIND_SIGN;
    if(params->mechanism==HHSM_MECH_RSA_PSS)
    {
        if((key!=NULL)&&(key->pss_hash!=0))
        {
            hhsm_hash_algorithm_t hash=xh509_hsm_pss_hash(key->pss_hash);
            if(hash==HHSM_HASH_NONE)
            {
                return false;
            }
            params->hash=hash;
            if(key->pss_mgf1_hash==0)
            {
                params->mgf_hash=hash;
            }
        }
        if((key!=NULL)&&(key->pss_mgf1_hash!=0))
        {
            hhsm_hash_algorithm_t mgf=xh509_hsm_pss_hash(key->pss_mgf1_hash);
            if(mgf==HHSM_HASH_NONE)
            {
                return false;
            }
            params->mgf_hash=mgf;
        }
        if((key!=NULL)&&(key->pss_salt_length>0U))
        {
            params->flags|=HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT;
            params->pss_salt_length=key->pss_salt_length;
        }
    }
    else if(params->mechanism==HHSM_MECH_ECDSA)
    {
        params->curve=HHSM_CURVE_NONE;
    }
    else if(params->mechanism==HHSM_MECH_GOST_R3410_2012)
    {
        params->curve=HHSM_CURVE_NONE;
    }
    return true;
}

static void xh509_hsm_zero_output(uint8_t *output,size_t capacity)
{
    if((output!=NULL)&&(capacity>0U))
    {
        hsecure_zero(output,capacity);
    }
}

static hhsm_error_t xh509_hsm_sign_params_run(const hx509_hsm_key_binding_t *binding,
        const hhsm_mechanism_params_t *params,const uint8_t *tbs,size_t tbs_length,
        uint8_t *signature,size_t *signature_length)
{
    if((signature==NULL)||(signature_length==NULL))
    {
        if(signature_length!=NULL)
        {
            *signature_length=0U;
        }
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t capacity=*signature_length;
    *signature_length=0U;
    if(!hx509_hsm_key_binding_valid(binding))
    {
        xh509_hsm_zero_output(signature,capacity);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((tbs==NULL)&&(tbs_length!=0U))
    {
        xh509_hsm_zero_output(signature,capacity);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(tbs==NULL)
    {
        tbs=(const uint8_t *)"";
    }
    hhsm_object_operation_request_t request;
    hhsm_object_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_SIGN;
    request.mechanism=params->mechanism;
    request.parameters=params;
    request.input=tbs;
    request.input_length=tbs_length;
    request.output=signature;
    request.output_capacity=capacity;
    request.output_length=signature_length;
    hhsm_error_t err=hhsm_object_use(binding->key,&request);
    if(err!=HHSM_OK)
    {
        xh509_hsm_zero_output(signature,capacity);
        *signature_length=0U;
    }
    return err;
}

hhsm_error_t hx509_hsm_tbs_sign(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length)
{
    if(signature_length==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t capacity=*signature_length;
    if((key==NULL)||(signature==NULL)||(key->hsm_key==NULL))
    {
        xh509_hsm_zero_output(signature,capacity);
        *signature_length=0U;
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(algorithm==HX509_SIGNATURE_ALGORITHM_HSS_LMS)
    {
        /* 有状态签名必须走hx509_hsm_tbs_sign_stateful或hx509_hsm_stateful_sign。 */
        xh509_hsm_zero_output(signature,capacity);
        *signature_length=0U;
        return HHSM_ERR_NOT_SUPPORTED;
    }
    hhsm_mechanism_params_t params;
    if(!xh509_hsm_signature_params(algorithm,key,&params))
    {
        xh509_hsm_zero_output(signature,capacity);
        *signature_length=0U;
        return HHSM_ERR_NOT_SUPPORTED;
    }
    return xh509_hsm_sign_params_run(key->hsm_key,&params,tbs,tbs_length,signature,signature_length);
}

hhsm_error_t hx509_hsm_tbs_sign_pss_ex(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,const uint8_t *salt,size_t salt_length,uint8_t *signature,size_t *signature_length)
{
    if(signature_length==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t capacity=*signature_length;
    if((key==NULL)||(signature==NULL)||(key->hsm_key==NULL)||(algorithm!=HX509_SIGNATURE_ALGORITHM_RSA_PSS))
    {
        xh509_hsm_zero_output(signature,capacity);
        *signature_length=0U;
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mechanism_params_t params;
    if(!xh509_hsm_signature_params(algorithm,key,&params))
    {
        xh509_hsm_zero_output(signature,capacity);
        *signature_length=0U;
        return HHSM_ERR_NOT_SUPPORTED;
    }
    params.flags=(params.flags&~(HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT|HHSM_PARAM_FLAG_DETERMINISTIC))|HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT;
    params.pss_salt_length=salt_length;
    if((salt!=NULL)&&(salt_length>0U))
    {
        params.pss_salt=salt;
        params.flags|=HHSM_PARAM_FLAG_DETERMINISTIC;
    }
    else
    {
        params.pss_salt=NULL;
    }
    return xh509_hsm_sign_params_run(key->hsm_key,&params,tbs,tbs_length,signature,signature_length);
}

hhsm_error_t hx509_hsm_stateful_sign(const hx509_hsm_key_binding_t *binding,hhsm_mechanism_t mechanism,const uint8_t *tbs,size_t tbs_length,const hhsm_mechanism_params_t *params,uint8_t *signature,size_t *signature_length)
{
    if(signature_length==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t capacity=*signature_length;
    if((binding==NULL)||(signature==NULL)||(!hx509_hsm_key_binding_valid(binding)))
    {
        xh509_hsm_zero_output(signature,capacity);
        *signature_length=0U;
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((tbs==NULL)&&(tbs_length!=0U))
    {
        xh509_hsm_zero_output(signature,capacity);
        *signature_length=0U;
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(tbs==NULL)
    {
        tbs=(const uint8_t *)"";
    }
    hhsm_mechanism_params_t local;
    hhsm_mechanism_params_init(&local);
    if(params!=NULL)
    {
        if(!xh509_hsm_params_copy(&local,params))
        {
            xh509_hsm_zero_output(signature,capacity);
            *signature_length=0U;
            return HHSM_ERR_INVALID_ARGUMENT;
        }
    }
    local.mechanism=mechanism;
    local.kind=HHSM_OPERATION_KIND_SIGN;
    local.struct_size=(uint32_t)sizeof(local);
    hhsm_object_operation_request_t request;
    hhsm_object_operation_request_init(&request);
    request.kind=HHSM_OPERATION_KIND_SIGN;
    request.mechanism=mechanism;
    request.parameters=&local;
    request.input=tbs;
    request.input_length=tbs_length;
    request.output=signature;
    request.output_capacity=capacity;
    request.output_length=signature_length;
    hhsm_error_t err=hhsm_object_stateful_sign(binding->key,&request);
    if(err!=HHSM_OK)
    {
        xh509_hsm_zero_output(signature,capacity);
        *signature_length=0U;
    }
    return err;
}

hhsm_error_t hx509_hsm_tbs_sign_stateful(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length)
{
    if(signature_length==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t capacity=*signature_length;
    if((key==NULL)||(signature==NULL)||(key->hsm_key==NULL)||(!hx509_hsm_key_binding_valid(key->hsm_key)))
    {
        xh509_hsm_zero_output(signature,capacity);
        *signature_length=0U;
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(algorithm!=HX509_SIGNATURE_ALGORITHM_HSS_LMS)
    {
        return hx509_hsm_tbs_sign(algorithm,tbs,tbs_length,key,signature,signature_length);
    }
    hhsm_object_attributes_t attributes;
    hhsm_error_t err=hhsm_object_get_attributes(key->hsm_key->key,&attributes);
    if(err!=HHSM_OK)
    {
        xh509_hsm_zero_output(signature,capacity);
        *signature_length=0U;
        return err;
    }
    hhsm_mechanism_t stateful_mechanism=attributes.algorithm;
    if((stateful_mechanism!=HHSM_MECH_LMS)&&(stateful_mechanism!=HHSM_MECH_HSS)&&
            (stateful_mechanism!=HHSM_MECH_XMSS))
    {
        xh509_hsm_zero_output(signature,capacity);
        *signature_length=0U;
        return HHSM_ERR_POLICY;
    }
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=stateful_mechanism;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    return hx509_hsm_stateful_sign(key->hsm_key,stateful_mechanism,tbs,tbs_length,&params,signature,signature_length);
}

/* ------------------------------------------------------------------------- */
/* 通用密钥操作与验签解密协商                                                 */
/* ------------------------------------------------------------------------- */

static hhsm_error_t xh509_hsm_key_use_prepared(const hx509_hsm_key_binding_t *binding,hhsm_operation_kind_t kind,
        const hhsm_mechanism_params_t *params,const uint8_t *input,size_t input_length,
        const uint8_t *tag,size_t tag_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    size_t local_length=0U;
    if(output_length==NULL)
    {
        output_length=&local_length;
    }
    *output_length=0U;
    if(!hx509_hsm_key_binding_valid(binding))
    {
        xh509_hsm_zero_output(output,output_capacity);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params==NULL)||(params->mechanism==HHSM_MECH_NONE))
    {
        xh509_hsm_zero_output(output,output_capacity);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((input==NULL)&&(input_length!=0U))
    {
        xh509_hsm_zero_output(output,output_capacity);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mechanism_params_t local;
    if(!xh509_hsm_params_copy(&local,params))
    {
        xh509_hsm_zero_output(output,output_capacity);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    local.kind=kind;
    if((tag!=NULL)||(tag_length>0U))
    {
        local.tag=tag;
        local.tag_length=tag_length;
    }
    local.struct_size=(uint32_t)sizeof(local);
    hhsm_object_operation_request_t request;
    hhsm_object_operation_request_init(&request);
    request.kind=kind;
    request.mechanism=local.mechanism;
    request.parameters=&local;
    request.input=input;
    request.input_length=input_length;
    request.output=output;
    request.output_capacity=output_capacity;
    request.output_length=output_length;
    hhsm_error_t err=hhsm_object_use(binding->key,&request);
    if(err!=HHSM_OK)
    {
        xh509_hsm_zero_output(output,output_capacity);
        *output_length=0U;
    }
    return err;
}

hhsm_error_t hx509_hsm_key_use(const hx509_hsm_key_binding_t *binding,hhsm_operation_kind_t kind,const hhsm_mechanism_params_t *params,const uint8_t *input,size_t input_length,const uint8_t *tag,size_t tag_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((kind==HHSM_OPERATION_KIND_NONE)||(kind==HHSM_OPERATION_KIND_ADMIN)||(kind==HHSM_OPERATION_KIND_OBJECT))
    {
        if(output_length!=NULL)
        {
            *output_length=0U;
        }
        xh509_hsm_zero_output(output,output_capacity);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    return xh509_hsm_key_use_prepared(binding,kind,params,input,input_length,tag,tag_length,output,output_capacity,output_length);
}

hhsm_error_t hx509_hsm_key_encrypt(const hx509_hsm_key_binding_t *binding,const hhsm_mechanism_params_t *params,const uint8_t *plaintext,size_t plaintext_length,uint8_t *ciphertext,size_t ciphertext_capacity,size_t *ciphertext_length)
{
    return xh509_hsm_key_use_prepared(binding,HHSM_OPERATION_KIND_ENCRYPT,params,plaintext,plaintext_length,NULL,0U,ciphertext,ciphertext_capacity,ciphertext_length);
}

hhsm_error_t hx509_hsm_key_decrypt(const hx509_hsm_key_binding_t *binding,const hhsm_mechanism_params_t *params,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length)
{
    return xh509_hsm_key_use_prepared(binding,HHSM_OPERATION_KIND_DECRYPT,params,ciphertext,ciphertext_length,NULL,0U,plaintext,plaintext_capacity,plaintext_length);
}

hhsm_error_t hx509_hsm_key_agree(const hx509_hsm_key_binding_t *binding,const hhsm_mechanism_params_t *params,const uint8_t *peer_public,size_t peer_public_length,uint8_t *shared_secret,size_t shared_capacity,size_t *shared_length)
{
    return xh509_hsm_key_use_prepared(binding,HHSM_OPERATION_KIND_DERIVE,params,peer_public,peer_public_length,NULL,0U,shared_secret,shared_capacity,shared_length);
}

hhsm_error_t hx509_hsm_key_verify(const hx509_hsm_key_binding_t *binding,hx509_signature_algorithm_t algorithm,const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,bool *valid)
{
    if(valid==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *valid=false;
    hhsm_mechanism_params_t params;
    if(!xh509_hsm_signature_params(algorithm,NULL,&params))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    size_t verify_length=0U;
    hhsm_error_t err=xh509_hsm_key_use_prepared(binding,HHSM_OPERATION_KIND_VERIFY,&params,message,message_length,signature,signature_length,NULL,0U,&verify_length);
    if(err==HHSM_OK)
    {
        *valid=true;
        return HHSM_OK;
    }
    if(err==HHSM_ERR_AUTHENTICATION)
    {
        return HHSM_OK;
    }
    return err;
}

hhsm_error_t hx509_hsm_export_private_key_plaintext(const hx509_hsm_key_binding_t *binding,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    (void)binding;
    if(output_length!=NULL)
    {
        *output_length=0U;
    }
    xh509_hsm_zero_output(output,output_capacity);
    return HHSM_ERR_POLICY;
}

/* ------------------------------------------------------------------------- */
/* 密钥导入模板辅助与原生材料导入                                             */
/* ------------------------------------------------------------------------- */

static bool xh509_hsm_mechanism_is_rsa(hhsm_mechanism_t mechanism)
{
    return (mechanism==HHSM_MECH_RSA_PKCS1_V15)||(mechanism==HHSM_MECH_RSA_PSS)||
           (mechanism==HHSM_MECH_RSA_OAEP)||(mechanism==HHSM_MECH_RSA_RSASVE);
}

static bool xh509_hsm_mechanism_is_ecdsa_family(hhsm_mechanism_t mechanism)
{
    return (mechanism==HHSM_MECH_ECDSA)||(mechanism==HHSM_MECH_ECDH);
}

static uint32_t xh509_hsm_default_usage(hhsm_object_class_t object_class,hhsm_mechanism_t mechanism)
{
    if(object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY)
    {
        if(xh509_hsm_mechanism_is_rsa(mechanism)||(mechanism==HHSM_MECH_SM2))
        {
            return HHSM_OBJECT_USAGE_VERIFY|HHSM_OBJECT_USAGE_ENCRYPT;
        }
        if((mechanism==HHSM_MECH_ECDSA)||(mechanism==HHSM_MECH_EDDSA)||(mechanism==HHSM_MECH_DSA)||
                (mechanism==HHSM_MECH_GOST_R3410_2012)||(mechanism==HHSM_MECH_ML_DSA)||
                (mechanism==HHSM_MECH_SLH_DSA)||(mechanism==HHSM_MECH_FALCON)||
                (mechanism==HHSM_MECH_LMS)||(mechanism==HHSM_MECH_HSS)||(mechanism==HHSM_MECH_XMSS))
        {
            return HHSM_OBJECT_USAGE_VERIFY;
        }
        return HHSM_OBJECT_USAGE_ENCRYPT;
    }
    if(xh509_hsm_mechanism_is_rsa(mechanism))
    {
        return HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT;
    }
    if(mechanism==HHSM_MECH_SM2)
    {
        return HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT;
    }
    if((mechanism==HHSM_MECH_ECDSA)||(mechanism==HHSM_MECH_EDDSA)||(mechanism==HHSM_MECH_DSA)||
            (mechanism==HHSM_MECH_GOST_R3410_2012)||(mechanism==HHSM_MECH_ML_DSA)||
            (mechanism==HHSM_MECH_SLH_DSA)||(mechanism==HHSM_MECH_FALCON)||
            (mechanism==HHSM_MECH_LMS)||(mechanism==HHSM_MECH_HSS)||(mechanism==HHSM_MECH_XMSS))
    {
        return HHSM_OBJECT_USAGE_SIGN;
    }
    if(mechanism==HHSM_MECH_HPKE)
    {
        return HHSM_OBJECT_USAGE_DECRYPT|HHSM_OBJECT_USAGE_DERIVE;
    }
    if(mechanism==HHSM_MECH_KEM)
    {
        return HHSM_OBJECT_USAGE_DECRYPT;
    }
    return HHSM_OBJECT_USAGE_DERIVE;
}

static uint32_t xh509_hsm_default_allowed_mechanisms(hhsm_object_class_t object_class,hhsm_mechanism_t mechanism,
        hhsm_mechanism_t *allowed)
{
    if(allowed==NULL)
    {
        return 0U;
    }
    if(mechanism==HHSM_MECH_RSA_PSS)
    {
        allowed[0]=HHSM_MECH_RSA_PSS;
        return 1U;
    }
    if(xh509_hsm_mechanism_is_rsa(mechanism))
    {
        allowed[0]=HHSM_MECH_RSA_PKCS1_V15;
        allowed[1]=HHSM_MECH_RSA_PSS;
        allowed[2]=HHSM_MECH_RSA_OAEP;
        allowed[3]=HHSM_MECH_RSA_RSASVE;
        return 4U;
    }
    if(mechanism==HHSM_MECH_SM2)
    {
        allowed[0]=HHSM_MECH_SM2;
        allowed[1]=HHSM_MECH_SM2_ECDH;
        return 2U;
    }
    if(mechanism==HHSM_MECH_SM2_ECDH)
    {
        allowed[0]=HHSM_MECH_SM2_ECDH;
        allowed[1]=HHSM_MECH_SM2;
        return 2U;
    }
    if(mechanism==HHSM_MECH_ECDSA)
    {
        allowed[0]=HHSM_MECH_ECDSA;
        allowed[1]=HHSM_MECH_ECDH;
        return 2U;
    }
    if(mechanism==HHSM_MECH_ECDH)
    {
        allowed[0]=HHSM_MECH_ECDH;
        return 1U;
    }
    if(mechanism==HHSM_MECH_GOST_R3410_2012)
    {
        allowed[0]=HHSM_MECH_GOST_R3410_2012;
        allowed[1]=HHSM_MECH_GOST_VKO;
        return 2U;
    }
    if(mechanism==HHSM_MECH_GOST_VKO)
    {
        allowed[0]=HHSM_MECH_GOST_VKO;
        return 1U;
    }
    (void)object_class;
    allowed[0]=mechanism;
    return 1U;
}

static hhsm_error_t xh509_hsm_import_material_common(hhsm_session_t *session,hhsm_mechanism_t mechanism,
        const hhsm_mechanism_params_t *params,const uint8_t *material,size_t material_length,
        const hhsm_object_template_t *template_in,hhsm_object_class_t object_class,hhsm_object_t **out_object)
{
    if(out_object==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_object=NULL;
    if((session==NULL)||(mechanism==HHSM_MECH_NONE)||((material==NULL)&&(material_length>0U)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_object_template_t local;
    hhsm_object_template_init(&local);
    if(template_in!=NULL)
    {
        size_t copy_size=sizeof(local);
        if((template_in->struct_size!=0U)&&((size_t)template_in->struct_size<copy_size))
        {
            copy_size=template_in->struct_size;
        }
        if(copy_size>0U)
        {
            memcpy(&local,template_in,copy_size);
        }
        local.struct_size=(uint32_t)sizeof(local);
    }
    if((local.object_class!=HHSM_OBJECT_CLASS_NONE)&&(local.object_class!=object_class))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    local.object_class=object_class;
    if((local.algorithm!=HHSM_MECH_NONE)&&(local.algorithm!=mechanism))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    local.algorithm=mechanism;
    if(local.usage==HHSM_OBJECT_USAGE_NONE)
    {
        local.usage=xh509_hsm_default_usage(object_class,mechanism);
    }
    if(local.allowed_mechanism_count==0U)
    {
        local.allowed_mechanism_count=xh509_hsm_default_allowed_mechanisms(object_class,mechanism,local.allowed_mechanisms);
    }
    if(local.label[0]=='\0')
    {
        const char *default_label=(object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY)?"hx509-hsm-public":"hx509-hsm-private";
        size_t label_length=strlen(default_label);
        if(label_length>=sizeof(local.label))
        {
            label_length=sizeof(local.label)-1U;
        }
        memcpy(local.label,default_label,label_length);
        local.label[label_length]='\0';
    }
    hhsm_mechanism_params_t local_params;
    if(!xh509_hsm_params_copy(&local_params,params))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    local_params.mechanism=mechanism;
    local_params.struct_size=(uint32_t)sizeof(local_params);
    local.parameters=&local_params;
    local.material=material;
    local.material_length=material_length;
    local.create_flags=HHSM_OBJECT_CREATE_FLAG_IMPORT;
    hhsm_error_t err=hhsm_object_import(session,&local,out_object);
    hsecure_zero(&local_params,sizeof(local_params));
    return err;
}

hhsm_error_t hx509_hsm_import_private_key_material(hhsm_session_t *session,hhsm_mechanism_t algorithm,const hhsm_mechanism_params_t *params,const uint8_t *material,size_t material_length,const hhsm_object_template_t *key_template,hhsm_object_t **out_object)
{
    return xh509_hsm_import_material_common(session,algorithm,params,material,material_length,
            key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
}

/* ------------------------------------------------------------------------- */
/* 从hx509_private_key_t导入                                                   */
/* ------------------------------------------------------------------------- */

static bool xh509_hsm_mechanism_from_signature_algorithm(hx509_signature_algorithm_t algorithm,hhsm_mechanism_t *mechanism)
{
    hhsm_hash_algorithm_t hash=HHSM_HASH_NONE;
    if(algorithm==HX509_SIGNATURE_ALGORITHM_UNKNOWN)
    {
        return false;
    }
    if(hhsm_signature_algorithm_to_mechanism(algorithm,mechanism,&hash)!=HHSM_OK)
    {
        return false;
    }
    return true;
}

static bool xh509_hsm_infer_mechanism(const hx509_private_key_t *key,hx509_signature_algorithm_t algorithm,hhsm_mechanism_t *mechanism)
{
    if(key==NULL)
    {
        return false;
    }
    if((algorithm!=HX509_SIGNATURE_ALGORITHM_UNKNOWN)&&xh509_hsm_mechanism_from_signature_algorithm(algorithm,mechanism))
    {
        return true;
    }
    if((key->rsa_n!=NULL)&&(key->rsa_n_length>0U))
    {
        if((key->pss_hash!=0)||(key->pss_mgf1_hash!=0)||(key->pss_salt_length>0U))
        {
            *mechanism=HHSM_MECH_RSA_PSS;
        }
        else
        {
            *mechanism=HHSM_MECH_RSA_PKCS1_V15;
        }
        return true;
    }
    if((key->ec_private_key!=NULL)&&(key->ec_private_key_length>0U))
    {
        *mechanism=HHSM_MECH_ECDSA;
        return true;
    }
    if((key->eddsa_secret!=NULL)&&(key->eddsa_secret_length>0U))
    {
        *mechanism=HHSM_MECH_EDDSA;
        return true;
    }
    if((key->sm2_private_key!=NULL)&&(key->sm2_private_key_length>0U))
    {
        *mechanism=HHSM_MECH_SM2;
        return true;
    }
    if(key->dsa_key!=NULL)
    {
        *mechanism=HHSM_MECH_DSA;
        return true;
    }
    if((key->gost_private_key!=NULL)&&(key->gost_private_key_length>0U))
    {
        *mechanism=HHSM_MECH_GOST_R3410_2012;
        return true;
    }
    if((key->ml_dsa_secret!=NULL)&&(key->ml_dsa_secret_length>0U))
    {
        *mechanism=HHSM_MECH_ML_DSA;
        return true;
    }
    if((key->slh_dsa_secret!=NULL)&&(key->slh_dsa_secret_length>0U))
    {
        *mechanism=HHSM_MECH_SLH_DSA;
        return true;
    }
    if((key->hss_private_key!=NULL)&&(key->hss_private_key_length>0U))
    {
        *mechanism=HHSM_MECH_HSS;
        return true;
    }
    return false;
}

static bool xh509_hsm_pq_variant_from_length(hhsm_mechanism_t mechanism,size_t length,uint32_t *variant)
{
    if(mechanism==HHSM_MECH_ML_DSA)
    {
        if(length==HMLDSA44_SECRET_KEY_BYTES) { *variant=HHSM_MLDSA_44; return true; }
        if(length==HMLDSA65_SECRET_KEY_BYTES) { *variant=HHSM_MLDSA_65; return true; }
        if(length==HMLDSA87_SECRET_KEY_BYTES) { *variant=HHSM_MLDSA_87; return true; }
    }
    else if(mechanism==HHSM_MECH_SLH_DSA)
    {
        if(length==HSLHDSA_SHA2_128S_SECRET_KEY_BYTES) { *variant=HHSM_SLHDSA_SHA2_128S; return true; }
        if(length==HSLHDSA_SHA2_128F_SECRET_KEY_BYTES) { *variant=HHSM_SLHDSA_SHA2_128F; return true; }
        if(length==HSLHDSA_SHA2_192S_SECRET_KEY_BYTES) { *variant=HHSM_SLHDSA_SHA2_192S; return true; }
        if(length==HSLHDSA_SHA2_192F_SECRET_KEY_BYTES) { *variant=HHSM_SLHDSA_SHA2_192F; return true; }
        if(length==HSLHDSA_SHA2_256S_SECRET_KEY_BYTES) { *variant=HHSM_SLHDSA_SHA2_256S; return true; }
        if(length==HSLHDSA_SHA2_256F_SECRET_KEY_BYTES) { *variant=HHSM_SLHDSA_SHA2_256F; return true; }
        if(length==HSLHDSA_SHAKE_128S_SECRET_KEY_BYTES) { *variant=HHSM_SLHDSA_SHAKE_128S; return true; }
        if(length==HSLHDSA_SHAKE_128F_SECRET_KEY_BYTES) { *variant=HHSM_SLHDSA_SHAKE_128F; return true; }
        if(length==HSLHDSA_SHAKE_192S_SECRET_KEY_BYTES) { *variant=HHSM_SLHDSA_SHAKE_192S; return true; }
        if(length==HSLHDSA_SHAKE_192F_SECRET_KEY_BYTES) { *variant=HHSM_SLHDSA_SHAKE_192F; return true; }
        if(length==HSLHDSA_SHAKE_256S_SECRET_KEY_BYTES) { *variant=HHSM_SLHDSA_SHAKE_256S; return true; }
        if(length==HSLHDSA_SHAKE_256F_SECRET_KEY_BYTES) { *variant=HHSM_SLHDSA_SHAKE_256F; return true; }
    }
    return false;
}

static uint32_t xh509_hsm_pq_variant_from_algorithm(hx509_signature_algorithm_t algorithm,hhsm_mechanism_t mechanism)
{
    if(mechanism==HHSM_MECH_ML_DSA)
    {
        if(algorithm==HX509_SIGNATURE_ALGORITHM_ML_DSA_44) return HHSM_MLDSA_44;
        if(algorithm==HX509_SIGNATURE_ALGORITHM_ML_DSA_65) return HHSM_MLDSA_65;
        if(algorithm==HX509_SIGNATURE_ALGORITHM_ML_DSA_87) return HHSM_MLDSA_87;
    }
    else if(mechanism==HHSM_MECH_SLH_DSA)
    {
        switch(algorithm)
        {
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S: return HHSM_SLHDSA_SHA2_128S;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F: return HHSM_SLHDSA_SHA2_128F;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S: return HHSM_SLHDSA_SHA2_192S;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F: return HHSM_SLHDSA_SHA2_192F;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S: return HHSM_SLHDSA_SHA2_256S;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F: return HHSM_SLHDSA_SHA2_256F;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S: return HHSM_SLHDSA_SHAKE_128S;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F: return HHSM_SLHDSA_SHAKE_128F;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S: return HHSM_SLHDSA_SHAKE_192S;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F: return HHSM_SLHDSA_SHAKE_192F;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S: return HHSM_SLHDSA_SHAKE_256S;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F: return HHSM_SLHDSA_SHAKE_256F;
        default: break;
        }
    }
    return 0U;
}

hhsm_error_t hx509_hsm_import_private_key_struct(hhsm_session_t *session,const hx509_private_key_t *key,hx509_signature_algorithm_t algorithm,const hhsm_object_template_t *key_template,hhsm_object_t **out_object)
{
    if(out_object==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_object=NULL;
    if((session==NULL)||(key==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mechanism_t mechanism=HHSM_MECH_NONE;
    if((key_template!=NULL)&&(key_template->algorithm!=HHSM_MECH_NONE))
    {
        mechanism=key_template->algorithm;
    }
    else if(!xh509_hsm_infer_mechanism(key,algorithm,&mechanism))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    if((key_template!=NULL)&&(key_template->parameters!=NULL))
    {
        if(!xh509_hsm_params_copy(&params,key_template->parameters))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
    }
    if(mechanism==HHSM_MECH_RSA_PSS)
    {
        if(key->pss_hash!=0)
        {
            hhsm_hash_algorithm_t hash=xh509_hsm_pss_hash(key->pss_hash);
            if(hash==HHSM_HASH_NONE)
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if((params.hash!=HHSM_HASH_NONE)&&(params.hash!=hash))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            params.hash=hash;
            if(key->pss_mgf1_hash==0)
            {
                if((params.mgf_hash!=HHSM_HASH_NONE)&&(params.mgf_hash!=hash))
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
                params.mgf_hash=hash;
            }
        }
        if(key->pss_mgf1_hash!=0)
        {
            hhsm_hash_algorithm_t mgf=xh509_hsm_pss_hash(key->pss_mgf1_hash);
            if(mgf==HHSM_HASH_NONE)
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if((params.mgf_hash!=HHSM_HASH_NONE)&&(params.mgf_hash!=mgf))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            params.mgf_hash=mgf;
        }
        if(key->pss_salt_length>0U)
        {
            if(((params.flags&HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT)!=0U)&&
                    (params.pss_salt_length!=key->pss_salt_length))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            params.flags|=HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT;
            params.pss_salt_length=key->pss_salt_length;
        }
    }
    params.mechanism=mechanism;
    params.struct_size=(uint32_t)sizeof(params);
    if(mechanism==HHSM_MECH_SM2_ECDH)
    {
        if((key->sm2_private_key==NULL)||(key->sm2_private_key_length!=HSM2_PRIVATE_KEY_SIZE))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        return xh509_hsm_import_material_common(session,HHSM_MECH_SM2_ECDH,&params,
                key->sm2_private_key,key->sm2_private_key_length,key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
    }
    if((mechanism==HHSM_MECH_SM2)&&(key->sm2_private_key!=NULL))
    {
        if(key->sm2_private_key_length!=HSM2_PRIVATE_KEY_SIZE)
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        return xh509_hsm_import_material_common(session,mechanism,&params,
                key->sm2_private_key,key->sm2_private_key_length,key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
    }
    if(xh509_hsm_mechanism_is_rsa(mechanism))
    {
        if((key->rsa_n==NULL)||(key->rsa_n_length==0U)||(key->rsa_d==NULL)||(key->rsa_d_length==0U))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        static const uint8_t default_exponent[]={0x01,0x00,0x01};
        xh509_hsm_field_t fields[8];
        memset(fields,0,sizeof(fields));
        const uint8_t *values[8]={key->rsa_n,key->rsa_e,key->rsa_d,key->rsa_p,key->rsa_q,key->rsa_dp,key->rsa_dq,key->rsa_qinv};
        size_t lengths[8]={key->rsa_n_length,key->rsa_e_length,key->rsa_d_length,key->rsa_p_length,key->rsa_q_length,key->rsa_dp_length,key->rsa_dq_length,key->rsa_qinv_length};
        if((values[1]==NULL)||(lengths[1]==0U))
        {
            values[1]=default_exponent;
            lengths[1]=sizeof(default_exponent);
        }
        for(size_t i=0U;i<8U;i++)
        {
            fields[i].tag=(uint8_t)(i+1U);
            fields[i].data=values[i];
            fields[i].length=lengths[i];
        }
        uint8_t *blob=NULL;
        size_t blob_length=0U;
        if(!xh509_hsm_blob_build(2U,(uint16_t)mechanism,fields,8U,&blob,&blob_length))
        {
            return HHSM_ERR_NO_MEMORY;
        }
        hhsm_error_t err=xh509_hsm_import_material_common(session,mechanism,&params,blob,blob_length,key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
        xh509_hsm_scrub_free(blob,blob_length);
        return err;
    }
    if(xh509_hsm_mechanism_is_ecdsa_family(mechanism))
    {
        if((key->ec_private_key==NULL)||(key->ec_private_key_length==0U))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        hhsm_curve_t curve=params.curve;
        if(curve==HHSM_CURVE_NONE)
        {
            if(!xh509_hsm_curve_from_x509(key->ec_curve,&curve))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
        }
        size_t bytes=xh509_hsm_curve_bytes(curve);
        if((bytes==0U)||(key->ec_private_key_length>bytes))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        uint8_t *scalar=(uint8_t *)hmalloc(bytes);
        if(scalar==NULL)
        {
            return HHSM_ERR_NO_MEMORY;
        }
        memset(scalar,0,bytes);
        memcpy(scalar+bytes-key->ec_private_key_length,key->ec_private_key,key->ec_private_key_length);
        uint8_t curve_le[4];
        xh509_hsm_put_u32_le(curve_le,(uint32_t)curve);
        xh509_hsm_field_t fields[2];
        memset(fields,0,sizeof(fields));
        fields[0].tag=1U;
        fields[0].data=scalar;
        fields[0].length=bytes;
        fields[1].tag=3U;
        fields[1].data=curve_le;
        fields[1].length=sizeof(curve_le);
        uint8_t *blob=NULL;
        size_t blob_length=0U;
        bool built=xh509_hsm_blob_build(2U,(uint16_t)mechanism,fields,2U,&blob,&blob_length);
        hsecure_zero(scalar,bytes);
        hfree(scalar);
        if(!built)
        {
            return HHSM_ERR_NO_MEMORY;
        }
        hhsm_error_t err=xh509_hsm_import_material_common(session,mechanism,&params,blob,blob_length,key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
        xh509_hsm_scrub_free(blob,blob_length);
        return err;
    }
    if(mechanism==HHSM_MECH_EDDSA)
    {
        if((key->eddsa_secret==NULL)||
                ((key->eddsa_secret_length!=HED25519_EDSIGN_SECRET_KEY_SIZE)&&
                 (key->eddsa_secret_length!=HED448_SECRET_KEY_SIZE)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(params.algorithm==0U)
        {
            if(algorithm==HX509_SIGNATURE_ALGORITHM_ED448)
            {
                params.algorithm=HHSM_EDDSA_ED448;
            }
            else if(algorithm==HX509_SIGNATURE_ALGORITHM_ED25519)
            {
                params.algorithm=HHSM_EDDSA_ED25519;
            }
            else if(key->eddsa_secret_length==HED448_SECRET_KEY_SIZE)
            {
                params.algorithm=HHSM_EDDSA_ED448;
            }
            else
            {
                params.algorithm=HHSM_EDDSA_ED25519;
            }
        }
        if((params.algorithm==HHSM_EDDSA_ED448)&&(key->eddsa_secret_length!=HED448_SECRET_KEY_SIZE))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if((params.algorithm==HHSM_EDDSA_ED25519)&&(key->eddsa_secret_length!=HED25519_EDSIGN_SECRET_KEY_SIZE))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(params.variant==0U)
        {
            params.variant=HHSM_EDDSA_VARIANT_PURE;
        }
        return xh509_hsm_import_material_common(session,mechanism,&params,
                key->eddsa_secret,key->eddsa_secret_length,key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
    }
    if(mechanism==HHSM_MECH_DSA)
    {
        if(key->dsa_key==NULL)
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        const hdsa_key_t *dsa=key->dsa_key;
        if((dsa->p_length==0U)||(dsa->q_length==0U)||(dsa->g_length==0U)||
                (dsa->y_length==0U)||(dsa->x_length==0U))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        xh509_hsm_field_t fields[5];
        memset(fields,0,sizeof(fields));
        fields[0].tag=1U; fields[0].data=dsa->p; fields[0].length=dsa->p_length;
        fields[1].tag=2U; fields[1].data=dsa->q; fields[1].length=dsa->q_length;
        fields[2].tag=3U; fields[2].data=dsa->g; fields[2].length=dsa->g_length;
        fields[3].tag=4U; fields[3].data=dsa->y; fields[3].length=dsa->y_length;
        fields[4].tag=5U; fields[4].data=dsa->x; fields[4].length=dsa->x_length;
        uint8_t *blob=NULL;
        size_t blob_length=0U;
        if(!xh509_hsm_blob_build(2U,(uint16_t)mechanism,fields,5U,&blob,&blob_length))
        {
            return HHSM_ERR_NO_MEMORY;
        }
        hhsm_error_t err=xh509_hsm_import_material_common(session,mechanism,&params,blob,blob_length,key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
        xh509_hsm_scrub_free(blob,blob_length);
        return err;
    }
    if((mechanism==HHSM_MECH_GOST_R3410_2012)||(mechanism==HHSM_MECH_GOST_VKO))
    {
        if((key->gost_private_key==NULL)||
                ((key->gost_private_key_length!=32U)&&(key->gost_private_key_length!=64U)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        bool is512=(key->gost_private_key_length==64U);
        hhsm_curve_t curve=params.curve;
        if(curve==HHSM_CURVE_NONE)
        {
            curve=xh509_hsm_gost_curve(key->gost_curve,is512);
        }
        const hgost_curve_t *gc=hgost_curve_get(xh509_hsm_gost_curve_id(curve,is512));
        if((gc==NULL)||(gc->bytes!=key->gost_private_key_length))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        uint8_t *private_le=(uint8_t *)hmalloc(key->gost_private_key_length);
        if(private_le==NULL)
        {
            return HHSM_ERR_NO_MEMORY;
        }
        for(size_t i=0U;i<key->gost_private_key_length;i++)
        {
            private_le[i]=key->gost_private_key[key->gost_private_key_length-1U-i];
        }
        uint8_t curve_le[4];
        xh509_hsm_put_u32_le(curve_le,(uint32_t)curve);
        xh509_hsm_field_t fields[2];
        memset(fields,0,sizeof(fields));
        fields[0].tag=1U;
        fields[0].data=private_le;
        fields[0].length=key->gost_private_key_length;
        fields[1].tag=3U;
        fields[1].data=curve_le;
        fields[1].length=sizeof(curve_le);
        uint8_t *blob=NULL;
        size_t blob_length=0U;
        bool built=xh509_hsm_blob_build(2U,(uint16_t)mechanism,fields,2U,&blob,&blob_length);
        hsecure_zero(private_le,key->gost_private_key_length);
        hfree(private_le);
        if(!built)
        {
            return HHSM_ERR_NO_MEMORY;
        }
        hhsm_error_t err=xh509_hsm_import_material_common(session,mechanism,&params,blob,blob_length,key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
        xh509_hsm_scrub_free(blob,blob_length);
        return err;
    }
    if((mechanism==HHSM_MECH_ML_DSA)||(mechanism==HHSM_MECH_SLH_DSA)||(mechanism==HHSM_MECH_FALCON))
    {
        const uint8_t *secret=NULL;
        size_t secret_length=0U;
        if(mechanism==HHSM_MECH_ML_DSA)
        {
            secret=key->ml_dsa_secret;
            secret_length=key->ml_dsa_secret_length;
        }
        else if(mechanism==HHSM_MECH_SLH_DSA)
        {
            secret=key->slh_dsa_secret;
            secret_length=key->slh_dsa_secret_length;
        }
        if((secret==NULL)||(secret_length==0U))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(params.variant==0U)
        {
            params.variant=xh509_hsm_pq_variant_from_algorithm(algorithm,mechanism);
            if((params.variant==0U)&&!xh509_hsm_pq_variant_from_length(mechanism,secret_length,&params.variant))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
        }
        return xh509_hsm_import_material_common(session,mechanism,&params,secret,secret_length,key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
    }
    if((mechanism==HHSM_MECH_LMS)||(mechanism==HHSM_MECH_HSS)||(mechanism==HHSM_MECH_XMSS))
    {
        if((key->hss_private_key==NULL)||(key->hss_private_key_length==0U))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        return xh509_hsm_import_material_common(session,mechanism,&params,key->hss_private_key,key->hss_private_key_length,key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
    }
    if((mechanism==HHSM_MECH_X25519)||(mechanism==HHSM_MECH_X448)||(mechanism==HHSM_MECH_DH)||
            (mechanism==HHSM_MECH_KEM)||(mechanism==HHSM_MECH_HPKE))
    {
        const uint8_t *material=NULL;
        size_t material_length=0U;
        if((mechanism==HHSM_MECH_X25519)||(mechanism==HHSM_MECH_X448))
        {
            material=key->eddsa_secret;
            material_length=key->eddsa_secret_length;
        }
        if((material==NULL)||(material_length==0U))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        return xh509_hsm_import_material_common(session,mechanism,&params,material,material_length,key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
    }
    return HHSM_ERR_NOT_SUPPORTED;
}

/* ------------------------------------------------------------------------- */
/* DER/PEM/PKCS#12私钥解析与导入                                              */
/* ------------------------------------------------------------------------- */

static bool xh509_hsm_parse_private_der(const uint8_t *der,size_t der_length,const char *hint_label,
        hasn1_file_pem_object_t *object)
{
    static const char *labels[]=
    {
        "PRIVATE KEY",
        "RSA PRIVATE KEY",
        "EC PRIVATE KEY",
        "SM2 PRIVATE KEY",
        "DSA PRIVATE KEY"
    };
    if((der==NULL)||(der_length==0U)||(object==NULL))
    {
        return false;
    }
    if((hint_label!=NULL)&&(hasn1_file_pem_object_type_get(hint_label,strlen(hint_label))!=HASN1_FILE_PEM_OBJECT_TYPE_UNKNOWN))
    {
        if(hasn1_file_pem_parse_object(der,der_length,hint_label,object,NULL,NULL))
        {
            return true;
        }
    }
    for(size_t i=0U;i<sizeof(labels)/sizeof(labels[0]);i++)
    {
        if((hint_label!=NULL)&&(strcmp(hint_label,labels[i])==0))
        {
            continue;
        }
        if(hasn1_file_pem_parse_object(der,der_length,labels[i],object,NULL,NULL))
        {
            return true;
        }
    }
    return false;
}

static bool xh509_hsm_oid_slice_from_parameters(const hasn1_file_pem_slice_t *parameters,const uint8_t **oid,size_t *oid_length)
{
    if((parameters==NULL)||(parameters->data==NULL)||(parameters->length==0U))
    {
        return false;
    }
    hx509_cursor_t cursor={parameters->data,parameters->length};
    hx509_tlv_t tlv;
    if(!hx509_cursor_next(&cursor,&tlv)||(cursor.length!=0U)||!hx509_tlv_is_oid(&tlv))
    {
        return false;
    }
    *oid=tlv.value;
    *oid_length=tlv.value_length;
    return true;
}

static bool xh509_hsm_unwrap_octet_string(const uint8_t *data,size_t length,const uint8_t **value,size_t *value_length)
{
    if((data==NULL)||(value==NULL)||(value_length==NULL)||(length==0U))
    {
        return false;
    }
    hx509_cursor_t cursor={data,length};
    hx509_tlv_t tlv;
    if(hx509_cursor_next(&cursor,&tlv)&&(cursor.length==0U)&&hx509_tlv_is_octet_string(&tlv))
    {
        *value=tlv.value;
        *value_length=tlv.value_length;
        return true;
    }
    return false;
}

static hhsm_error_t xh509_hsm_import_rsa_fields(hhsm_session_t *session,const hasn1_file_pem_rsa_private_key_t *rsa,
        const hasn1_file_pem_slice_t *outer_algorithm,const hhsm_object_template_t *key_template,hhsm_object_t **out_object)
{
    const uint8_t *n=NULL; size_t n_length=0U;
    const uint8_t *e=NULL; size_t e_length=0U;
    const uint8_t *d=NULL; size_t d_length=0U;
    const uint8_t *p=NULL; size_t p_length=0U;
    const uint8_t *q=NULL; size_t q_length=0U;
    const uint8_t *dp=NULL; size_t dp_length=0U;
    const uint8_t *dq=NULL; size_t dq_length=0U;
    const uint8_t *qinv=NULL; size_t qinv_length=0U;
    if(!xh509_hsm_asn1_uint(&rsa->modulus,&n,&n_length)||
            !xh509_hsm_asn1_uint(&rsa->public_exponent,&e,&e_length)||
            !xh509_hsm_asn1_uint(&rsa->private_exponent,&d,&d_length))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    bool has_crt=xh509_hsm_asn1_uint(&rsa->prime1,&p,&p_length)&&
                 xh509_hsm_asn1_uint(&rsa->prime2,&q,&q_length)&&
                 xh509_hsm_asn1_uint(&rsa->exponent1,&dp,&dp_length)&&
                 xh509_hsm_asn1_uint(&rsa->exponent2,&dq,&dq_length)&&
                 xh509_hsm_asn1_uint(&rsa->coefficient,&qinv,&qinv_length);
    xh509_hsm_field_t fields[8];
    memset(fields,0,sizeof(fields));
    fields[0].tag=1U; fields[0].data=n; fields[0].length=n_length;
    fields[1].tag=2U; fields[1].data=e; fields[1].length=e_length;
    fields[2].tag=3U; fields[2].data=d; fields[2].length=d_length;
    size_t count=3U;
    if(has_crt)
    {
        fields[3].tag=4U; fields[3].data=p; fields[3].length=p_length;
        fields[4].tag=5U; fields[4].data=q; fields[4].length=q_length;
        fields[5].tag=6U; fields[5].data=dp; fields[5].length=dp_length;
        fields[6].tag=7U; fields[6].data=dq; fields[6].length=dq_length;
        fields[7].tag=8U; fields[7].data=qinv; fields[7].length=qinv_length;
        count=8U;
    }
    bool pss_input=false;
    hx509_pss_parameters_t pss;
    if(!xh509_hsm_rsa_algorithm_parse(outer_algorithm,&pss_input,&pss))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mechanism_t mechanism=HHSM_MECH_RSA_PKCS1_V15;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    hhsm_object_template_t local_template;
    memset(&local_template,0,sizeof(local_template));
    const hhsm_object_template_t *effective_template=key_template;
    if(pss_input)
    {
        hhsm_error_t err=xh509_hsm_pss_template_prepare(key_template,&local_template,&effective_template);
        if(err!=HHSM_OK)
        {
            return err;
        }
        err=xh509_hsm_pss_params_prepare(&pss,key_template,&params);
        if(err!=HHSM_OK)
        {
            return err;
        }
        mechanism=HHSM_MECH_RSA_PSS;
    }
    else
    {
        if((key_template!=NULL)&&xh509_hsm_mechanism_is_rsa(key_template->algorithm))
        {
            mechanism=key_template->algorithm;
        }
        params.mechanism=mechanism;
    }
    uint8_t *blob=NULL;
    size_t blob_length=0U;
    if(!xh509_hsm_blob_build(2U,(uint16_t)mechanism,fields,count,&blob,&blob_length))
    {
        return HHSM_ERR_NO_MEMORY;
    }
    hhsm_error_t err=xh509_hsm_import_material_common(session,mechanism,&params,blob,blob_length,
            effective_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
    xh509_hsm_scrub_free(blob,blob_length);
    return err;
}

static hhsm_error_t xh509_hsm_import_ec_der(hhsm_session_t *session,const hasn1_file_pem_ec_private_key_t *ec,
        const hasn1_file_pem_slice_t *outer_algorithm,const char *label,bool is_sm2,
        const hhsm_object_template_t *key_template,hhsm_object_t **out_object)
{
    hasn1_file_pem_slice_t key_value;
    if(!hasn1_file_pem_slice_value(&ec->private_key,&key_value)||(key_value.length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(is_sm2)
    {
        hhsm_mechanism_t mechanism=HHSM_MECH_SM2;
        if((key_template!=NULL)&&((key_template->algorithm==HHSM_MECH_SM2)||(key_template->algorithm==HHSM_MECH_SM2_ECDH)))
        {
            mechanism=key_template->algorithm;
        }
        if(key_value.length>HSM2_PRIVATE_KEY_SIZE)
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        uint8_t scalar[HSM2_PRIVATE_KEY_SIZE];
        memset(scalar,0,sizeof(scalar));
        memcpy(scalar+HSM2_PRIVATE_KEY_SIZE-key_value.length,key_value.data,key_value.length);
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=mechanism;
        hhsm_error_t err=xh509_hsm_import_material_common(session,mechanism,&params,scalar,sizeof(scalar),
                key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
        hsecure_zero(scalar,sizeof(scalar));
        return err;
    }
    hhsm_curve_t curve=HHSM_CURVE_NONE;
    const uint8_t *oid=NULL;
    size_t oid_length=0U;
    if(xh509_hsm_oid_slice_from_parameters(&ec->parameters,&oid,&oid_length))
    {
        xh509_hsm_curve_from_oid(oid,oid_length,&curve);
    }
    if((curve==HHSM_CURVE_NONE)&&(outer_algorithm!=NULL)&&(outer_algorithm->data!=NULL))
    {
        hx509_cursor_t cursor={outer_algorithm->data,outer_algorithm->length};
        hx509_tlv_t sequence;
        if(hx509_cursor_next(&cursor,&sequence)&&(cursor.length==0U)&&hx509_tlv_is_sequence(&sequence))
        {
            hx509_cursor_t alg_cursor={sequence.value,sequence.value_length};
            hx509_tlv_t alg_oid;
            hx509_tlv_t parameters;
            if(hx509_cursor_next(&alg_cursor,&alg_oid)&&hx509_tlv_is_oid(&alg_oid)&&
                    hx509_cursor_next(&alg_cursor,&parameters)&&(alg_cursor.length==0U))
            {
                const uint8_t *param_oid=NULL;
                size_t param_oid_length=0U;
                if(hx509_tlv_is_oid(&parameters))
                {
                    param_oid=parameters.value;
                    param_oid_length=parameters.value_length;
                }
                else if(hx509_tlv_is_sequence(&parameters))
                {
                    hx509_cursor_t param_cursor={parameters.value,parameters.value_length};
                    hx509_tlv_t curve_tlv;
                    if(hx509_cursor_next(&param_cursor,&curve_tlv)&&hx509_tlv_is_oid(&curve_tlv))
                    {
                        param_oid=curve_tlv.value;
                        param_oid_length=curve_tlv.value_length;
                    }
                }
                if((param_oid!=NULL)&&(param_oid_length==(sizeof(xh509_hsm_oid_sm2_curve))&&
                        memcmp(param_oid,xh509_hsm_oid_sm2_curve,param_oid_length)==0))
                {
                    is_sm2=true;
                }
                else if(param_oid!=NULL)
                {
                    xh509_hsm_curve_from_oid(param_oid,param_oid_length,&curve);
                }
            }
        }
    }
    if(is_sm2)
    {
        return xh509_hsm_import_ec_der(session,ec,outer_algorithm,label,true,key_template,out_object);
    }
    if(curve==HHSM_CURVE_NONE)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t bytes=xh509_hsm_curve_bytes(curve);
    if((bytes==0U)||(key_value.length>bytes))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t *scalar=(uint8_t *)hmalloc(bytes);
    if(scalar==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    memset(scalar,0,bytes);
    memcpy(scalar+bytes-key_value.length,key_value.data,key_value.length);
    hhsm_mechanism_t mechanism=HHSM_MECH_ECDSA;
    if((key_template!=NULL)&&((key_template->algorithm==HHSM_MECH_ECDSA)||(key_template->algorithm==HHSM_MECH_ECDH)))
    {
        mechanism=key_template->algorithm;
    }
    uint8_t curve_le[4];
    xh509_hsm_put_u32_le(curve_le,(uint32_t)curve);
    xh509_hsm_field_t fields[2];
    memset(fields,0,sizeof(fields));
    fields[0].tag=1U; fields[0].data=scalar; fields[0].length=bytes;
    fields[1].tag=3U; fields[1].data=curve_le; fields[1].length=sizeof(curve_le);
    uint8_t *blob=NULL;
    size_t blob_length=0U;
    bool built=xh509_hsm_blob_build(2U,(uint16_t)mechanism,fields,2U,&blob,&blob_length);
    hsecure_zero(scalar,bytes);
    hfree(scalar);
    if(!built)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=mechanism;
    params.curve=curve;
    hhsm_error_t err=xh509_hsm_import_material_common(session,mechanism,&params,blob,blob_length,
            key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
    xh509_hsm_scrub_free(blob,blob_length);
    return err;
}

static hhsm_error_t xh509_hsm_import_dsa_fields(hhsm_session_t *session,const hasn1_file_pem_dsa_private_key_t *dsa,
        const hhsm_object_template_t *key_template,hhsm_object_t **out_object)
{
    const uint8_t *p=NULL; size_t p_length=0U;
    const uint8_t *q=NULL; size_t q_length=0U;
    const uint8_t *g=NULL; size_t g_length=0U;
    const uint8_t *y=NULL; size_t y_length=0U;
    const uint8_t *x=NULL; size_t x_length=0U;
    if(!xh509_hsm_asn1_uint(&dsa->p,&p,&p_length)||!xh509_hsm_asn1_uint(&dsa->q,&q,&q_length)||
            !xh509_hsm_asn1_uint(&dsa->g,&g,&g_length)||!xh509_hsm_asn1_uint(&dsa->public_key,&y,&y_length)||
            !xh509_hsm_asn1_uint(&dsa->private_key,&x,&x_length))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    xh509_hsm_field_t fields[5];
    memset(fields,0,sizeof(fields));
    fields[0].tag=1U; fields[0].data=p; fields[0].length=p_length;
    fields[1].tag=2U; fields[1].data=q; fields[1].length=q_length;
    fields[2].tag=3U; fields[2].data=g; fields[2].length=g_length;
    fields[3].tag=4U; fields[3].data=y; fields[3].length=y_length;
    fields[4].tag=5U; fields[4].data=x; fields[4].length=x_length;
    uint8_t *blob=NULL;
    size_t blob_length=0U;
    if(!xh509_hsm_blob_build(2U,(uint16_t)HHSM_MECH_DSA,fields,5U,&blob,&blob_length))
    {
        return HHSM_ERR_NO_MEMORY;
    }
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_DSA;
    hhsm_error_t err=xh509_hsm_import_material_common(session,HHSM_MECH_DSA,&params,blob,blob_length,
            key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
    xh509_hsm_scrub_free(blob,blob_length);
    return err;
}

static hhsm_error_t xh509_hsm_import_der_impl(hhsm_session_t *session,const uint8_t *der,size_t der_length,
        const char *hint_label,const hhsm_object_template_t *key_template,hhsm_object_t **out_object)
{
    hasn1_file_pem_object_t object;
    if(!xh509_hsm_parse_private_der(der,der_length,hint_label,&object))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(object.type==HASN1_FILE_PEM_OBJECT_TYPE_RSA_PRIVATE_KEY)
    {
        return xh509_hsm_import_rsa_fields(session,&object.data.rsa_private_key,NULL,key_template,out_object);
    }
    if(object.type==HASN1_FILE_PEM_OBJECT_TYPE_EC_PRIVATE_KEY)
    {
        bool is_sm2=((hint_label!=NULL)&&(strcmp(hint_label,"SM2 PRIVATE KEY")==0));
        if((hint_label!=NULL)&&(strcmp(hint_label,"EC PRIVATE KEY")!=0)&&(strcmp(hint_label,"SM2 PRIVATE KEY")!=0))
        {
            is_sm2=false;
        }
        return xh509_hsm_import_ec_der(session,&object.data.ec_private_key,NULL,hint_label,is_sm2,key_template,out_object);
    }
    if(object.type==HASN1_FILE_PEM_OBJECT_TYPE_DSA_PRIVATE_KEY)
    {
        return xh509_hsm_import_dsa_fields(session,&object.data.dsa_private_key,key_template,out_object);
    }
    if(object.type==HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY)
    {
        hasn1_file_pem_slice_t inner;
        if(object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
        {
            return xh509_hsm_import_rsa_fields(session,&object.data.rsa_private_key,
                    &object.data.pkey.algorithm,key_template,out_object);
        }
        if((object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_EC)||
                (object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_SM2))
        {
            if(!hasn1_file_pem_slice_value(&object.data.pkey.private_key,&inner))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            hasn1_file_pem_object_t inner_object;
            if(!hasn1_file_pem_parse_object(inner.data,inner.length,"EC PRIVATE KEY",&inner_object,NULL,NULL))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            bool is_sm2=(object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_SM2);
            return xh509_hsm_import_ec_der(session,&inner_object.data.ec_private_key,
                    &object.data.pkey.algorithm,"EC PRIVATE KEY",is_sm2,key_template,out_object);
        }
        if(object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_DSA)
        {
            if(!hasn1_file_pem_slice_value(&object.data.pkey.private_key,&inner))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            hasn1_file_pem_object_t inner_object;
            if(!hasn1_file_pem_parse_object(inner.data,inner.length,"DSA PRIVATE KEY",&inner_object,NULL,NULL))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            return xh509_hsm_import_dsa_fields(session,&inner_object.data.dsa_private_key,key_template,out_object);
        }
        if((object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519)||
                (object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED448))
        {
            if(!hasn1_file_pem_slice_value(&object.data.pkey.private_key,&inner)||(inner.length==0U))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            const uint8_t *secret=inner.data;
            size_t secret_length=inner.length;
            const uint8_t *unwrapped=NULL;
            size_t unwrapped_length=0U;
            if(xh509_hsm_unwrap_octet_string(inner.data,inner.length,&unwrapped,&unwrapped_length))
            {
                secret=unwrapped;
                secret_length=unwrapped_length;
            }
            hhsm_mechanism_params_t params;
            hhsm_mechanism_params_init(&params);
            params.mechanism=HHSM_MECH_EDDSA;
            if(object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED448)
            {
                params.algorithm=HHSM_EDDSA_ED448;
                if(secret_length!=HED448_SECRET_KEY_SIZE)
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
            }
            else
            {
                params.algorithm=HHSM_EDDSA_ED25519;
                if(secret_length!=HED25519_EDSIGN_SECRET_KEY_SIZE)
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
            }
            params.variant=HHSM_EDDSA_VARIANT_PURE;
            return xh509_hsm_import_material_common(session,HHSM_MECH_EDDSA,&params,secret,secret_length,
                    key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
        }
        if((object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_X25519)||
                (object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_X448))
        {
            if(!hasn1_file_pem_slice_value(&object.data.pkey.private_key,&inner)||(inner.length==0U))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            const uint8_t *secret=inner.data;
            size_t secret_length=inner.length;
            const uint8_t *unwrapped=NULL;
            size_t unwrapped_length=0U;
            if(xh509_hsm_unwrap_octet_string(inner.data,inner.length,&unwrapped,&unwrapped_length))
            {
                secret=unwrapped;
                secret_length=unwrapped_length;
            }
            bool x448=(object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_X448);
            hhsm_mechanism_t mechanism=x448?HHSM_MECH_X448:HHSM_MECH_X25519;
            if(((x448)&&(secret_length!=HX448_BYTES))||((!x448)&&(secret_length!=HX25519_BYTES)))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            hhsm_mechanism_params_t params;
            hhsm_mechanism_params_init(&params);
            params.mechanism=mechanism;
            return xh509_hsm_import_material_common(session,mechanism,&params,secret,secret_length,
                    key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
        }
        if((object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_256)||
                (object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512))
        {
            if(!hasn1_file_pem_slice_value(&object.data.pkey.private_key,&inner)||(inner.length==0U))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            const uint8_t *secret=inner.data;
            size_t secret_length=inner.length;
            const uint8_t *unwrapped=NULL;
            size_t unwrapped_length=0U;
            if(xh509_hsm_unwrap_octet_string(inner.data,inner.length,&unwrapped,&unwrapped_length))
            {
                secret=unwrapped;
                secret_length=unwrapped_length;
            }
            bool is512=(object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512);
            if(secret_length!=(is512?64U:32U))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            hhsm_mechanism_t mechanism=HHSM_MECH_GOST_R3410_2012;
            if((key_template!=NULL)&&((key_template->algorithm==HHSM_MECH_GOST_R3410_2012)||(key_template->algorithm==HHSM_MECH_GOST_VKO)))
            {
                mechanism=key_template->algorithm;
            }
            hhsm_curve_t curve=is512?HHSM_CURVE_GC512B:HHSM_CURVE_GC256B;
            uint8_t curve_le[4];
            xh509_hsm_put_u32_le(curve_le,(uint32_t)curve);
            xh509_hsm_field_t fields[2];
            memset(fields,0,sizeof(fields));
            fields[0].tag=1U; fields[0].data=secret; fields[0].length=secret_length;
            fields[1].tag=3U; fields[1].data=curve_le; fields[1].length=sizeof(curve_le);
            uint8_t *blob=NULL;
            size_t blob_length=0U;
            if(!xh509_hsm_blob_build(2U,(uint16_t)mechanism,fields,2U,&blob,&blob_length))
            {
                return HHSM_ERR_NO_MEMORY;
            }
            hhsm_mechanism_params_t params;
            hhsm_mechanism_params_init(&params);
            params.mechanism=mechanism;
            params.curve=curve;
            hhsm_error_t err=xh509_hsm_import_material_common(session,mechanism,&params,blob,blob_length,
                    key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
            xh509_hsm_scrub_free(blob,blob_length);
            return err;
        }
        if((object.data.pkey.algorithm_type>=HASN1_FILE_PEM_PKEY_ALGORITHM_ML_DSA_44)&&
                (object.data.pkey.algorithm_type<=HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHAKE_256F))
        {
            if(!hasn1_file_pem_slice_value(&object.data.pkey.private_key,&inner)||(inner.length==0U))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            const uint8_t *secret=inner.data;
            size_t secret_length=inner.length;
            const uint8_t *unwrapped=NULL;
            size_t unwrapped_length=0U;
            if(xh509_hsm_unwrap_octet_string(inner.data,inner.length,&unwrapped,&unwrapped_length))
            {
                secret=unwrapped;
                secret_length=unwrapped_length;
            }
            hhsm_mechanism_t mechanism=HHSM_MECH_ML_DSA;
            uint32_t variant=0U;
            if(object.data.pkey.algorithm_type<=HASN1_FILE_PEM_PKEY_ALGORITHM_ML_DSA_87)
            {
                mechanism=HHSM_MECH_ML_DSA;
                variant=(uint32_t)(HHSM_MLDSA_44+(object.data.pkey.algorithm_type-HASN1_FILE_PEM_PKEY_ALGORITHM_ML_DSA_44));
            }
            else
            {
                mechanism=HHSM_MECH_SLH_DSA;
                variant=(uint32_t)(HHSM_SLHDSA_SHA2_128S+(object.data.pkey.algorithm_type-HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHA2_128S));
            }
            hhsm_mechanism_params_t params;
            hhsm_mechanism_params_init(&params);
            params.mechanism=mechanism;
            params.variant=variant;
            return xh509_hsm_import_material_common(session,mechanism,&params,secret,secret_length,
                    key_template,HHSM_OBJECT_CLASS_PRIVATE_KEY,out_object);
        }
    }
    return HHSM_ERR_NOT_SUPPORTED;
}

hhsm_error_t hx509_hsm_import_private_key_der(hhsm_session_t *session,const uint8_t *der,size_t der_length,const uint8_t *password,size_t password_length,const hhsm_object_template_t *key_template,hhsm_object_t **out_object)
{
    hhsm_error_t err=xh509_hsm_import_der_impl(session,der,der_length,NULL,key_template,out_object);
    if((err==HHSM_ERR_INVALID_ARGUMENT)&&(password!=NULL))
    {
        uint8_t *plain=NULL;
        size_t plain_length=0U;
        if(hpkcs8_decrypt(der,der_length,password,password_length,&plain,&plain_length)&&
                (plain!=NULL)&&(plain_length>0U))
        {
            err=xh509_hsm_import_der_impl(session,plain,plain_length,NULL,key_template,out_object);
        }
        else
        {
            err=HHSM_ERR_AUTHENTICATION;
        }
        if(plain!=NULL)
        {
            hsecure_zero(plain,plain_length);
            hfree(plain);
        }
    }
    return err;
}

hhsm_error_t hx509_hsm_import_private_key_pem(hhsm_session_t *session,const uint8_t *pem,size_t pem_length,const uint8_t *password,size_t password_length,const hhsm_object_template_t *key_template,hhsm_object_t **out_object)
{
    if(out_object!=NULL)
    {
        *out_object=NULL;
    }
    if((session==NULL)||(pem==NULL)||(pem_length==0U)||(out_object==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    /* 纯DER输入直接走DER路径（含口令加密PKCS#8）。 */
    if(pem[0]==0x30U)
    {
        return hx509_hsm_import_private_key_der(session,pem,pem_length,password,password_length,
                key_template,out_object);
    }
    uint8_t *der=(uint8_t *)hmalloc(XH509_HSM_PEM_MAX_DER_LENGTH);
    if(der==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    size_t der_length=0U;
    char label[HASN1_FILE_PEM_LABEL_MAX_LENGTH+1];
    memset(label,0,sizeof(label));
    bool decoded=hasn1_file_pem_private_key_read_ex(pem,pem_length,password,password_length,
            der,XH509_HSM_PEM_MAX_DER_LENGTH,&der_length,label,sizeof(label));
    hhsm_error_t err=HHSM_ERR_INVALID_ARGUMENT;
    if(decoded)
    {
        err=xh509_hsm_import_der_impl(session,der,der_length,label,key_template,out_object);
    }
    xh509_hsm_scrub_free(der,XH509_HSM_PEM_MAX_DER_LENGTH);
    return err;
}

hhsm_error_t hx509_hsm_import_private_key_pkcs12(hhsm_session_t *session,const uint8_t *pfx,size_t pfx_length,const uint8_t *password,size_t password_length,const hhsm_object_template_t *key_template,hhsm_object_t **out_object)
{
    if(out_object!=NULL)
    {
        *out_object=NULL;
    }
    if((session==NULL)||(pfx==NULL)||(pfx_length==0U)||(out_object==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hpkcs12_result_t result;
    if(!hpkcs12_parse_selective(pfx,pfx_length,password,password_length,HPKCS12_PARSE_ITEM_KEY,&result,NULL))
    {
        return HHSM_ERR_AUTHENTICATION;
    }
    hhsm_error_t err=HHSM_ERR_INVALID_ARGUMENT;
    if((result.key_der!=NULL)&&(result.key_length>0U))
    {
        err=xh509_hsm_import_der_impl(session,result.key_der,result.key_length,NULL,key_template,out_object);
    }
    hpkcs12_result_free(&result);
    return err;
}

/* ------------------------------------------------------------------------- */
/* 公钥SPKI解析导入与导出                                                     */
/* ------------------------------------------------------------------------- */

static bool xh509_hsm_compress_point(hhsm_curve_t curve,const uint8_t *point,size_t point_length,
        uint8_t *output,size_t capacity,size_t *output_length)
{
    size_t bytes=xh509_hsm_curve_bytes(curve);
    if((bytes==0U)||(point==NULL)||(output==NULL)||(output_length==NULL))
    {
        return false;
    }
    if(point_length==(bytes+1U))
    {
        if((point[0]!=0x02U)&&(point[0]!=0x03U))
        {
            return false;
        }
        if(capacity<point_length)
        {
            return false;
        }
        memcpy(output,point,point_length);
        *output_length=point_length;
        return true;
    }
    if((point_length==(2U*bytes+1U))&&(point[0]==0x04U))
    {
        if(capacity<(bytes+1U))
        {
            return false;
        }
        output[0]=(uint8_t)(0x02U|(point[2U*bytes]&0x01U));
        memcpy(output+1,point+1,bytes);
        *output_length=bytes+1U;
        return true;
    }
    return false;
}

static bool xh509_hsm_decompress_point(hhsm_curve_t curve,const uint8_t *point,size_t point_length,
        uint8_t *output,size_t capacity,size_t *output_length)
{
    size_t bytes=xh509_hsm_curve_bytes(curve);
    if((bytes==0U)||(point==NULL)||(output==NULL)||(output_length==NULL))
    {
        return false;
    }
    if(point_length==(2U*bytes+1U))
    {
        if(capacity<point_length)
        {
            return false;
        }
        memcpy(output,point,point_length);
        *output_length=point_length;
        return true;
    }
    if((point_length!=(bytes+1U))||((point[0]!=0x02U)&&(point[0]!=0x03U)))
    {
        return false;
    }
    if(capacity<(2U*bytes+1U))
    {
        return false;
    }
    uint8_t *uncompressed=(uint8_t *)hmalloc(2U*bytes+1U);
    if(uncompressed==NULL)
    {
        return false;
    }
    hx509_ec_curve_t ec=xh509_hsm_curve_to_x509(curve);
    const hx509_bin_curve_info_t *bin_curve=hx509_bin_curve_get(ec);
    bool ok=false;
    if(bin_curve!=NULL)
    {
        ok=hecdsa_bin_public_key_decompress(bin_curve->bin_curve,uncompressed,point);
    }
    else
    {
        switch(ec)
        {
        case HX509_EC_CURVE_P224:
            ok=hecdsa224_public_key_decompress(&hecdsa224_curve_secp224r1,point,uncompressed)!=0;
            break;
        case HX509_EC_CURVE_P256:
            ok=hecdsa256_public_key_decompress(&hecdsa256_curve_secp256r1,point,uncompressed)!=0;
            break;
        case HX509_EC_CURVE_P384:
            ok=hecdsa384_public_key_decompress(&hecdsa384_curve_secp384r1,point,uncompressed)!=0;
            break;
        case HX509_EC_CURVE_P521:
            ok=hecdsa521_public_key_decompress(&hecdsa521_curve_secp521r1,point,uncompressed)!=0;
            break;
        case HX509_EC_CURVE_SECP256K1:
            ok=hecdsa256_public_key_decompress(&hecdsa256_curve_secp256k1,point,uncompressed)!=0;
            break;
        case HX509_EC_CURVE_BRAINPOOL_P256R1:
            ok=hecdsa256_public_key_decompress(&hecdsa256_curve_brainpoolP256r1,point,uncompressed)!=0;
            break;
        case HX509_EC_CURVE_BRAINPOOL_P384R1:
            ok=hecdsa384_public_key_decompress(&hecdsa384_curve_brainpoolP384r1,point,uncompressed)!=0;
            break;
        case HX509_EC_CURVE_BRAINPOOL_P512R1:
            ok=hecdsa512_public_key_decompress(&hecdsa512_curve_brainpoolP512r1,point,uncompressed)!=0;
            break;
        default:
            break;
        }
    }
    if(ok)
    {
        output[0]=0x04U;
        memcpy(output+1U,uncompressed,2U*bytes);
        *output_length=2U*bytes+1U;
    }
    hsecure_zero(uncompressed,2U*bytes+1U);
    hfree(uncompressed);
    return ok;
}

static hhsm_error_t xh509_hsm_import_public_key_spki_der(hhsm_session_t *session,const uint8_t *spki,size_t spki_length,const hhsm_object_template_t *key_template,hhsm_object_t **out_object)
{
    if(out_object==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_object=NULL;
    if((session==NULL)||(spki==NULL)||(spki_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(spki,spki_length,"PUBLIC KEY",&object,NULL,NULL)||
            (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
    {
        const uint8_t *n=NULL; size_t n_length=0U;
        const uint8_t *e=NULL; size_t e_length=0U;
        if(!xh509_hsm_asn1_uint(&object.data.rsa_public_key.modulus,&n,&n_length)||
                !xh509_hsm_asn1_uint(&object.data.rsa_public_key.public_exponent,&e,&e_length))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        bool pss_input=false;
        hx509_pss_parameters_t pss;
        if(!xh509_hsm_rsa_algorithm_parse(&object.data.pkey.algorithm,&pss_input,&pss))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        hhsm_mechanism_t mechanism=HHSM_MECH_RSA_PKCS1_V15;
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        hhsm_object_template_t local_template;
        memset(&local_template,0,sizeof(local_template));
        const hhsm_object_template_t *effective_template=key_template;
        if(pss_input)
        {
            hhsm_error_t err=xh509_hsm_pss_template_prepare(key_template,&local_template,&effective_template);
            if(err!=HHSM_OK)
            {
                return err;
            }
            err=xh509_hsm_pss_params_prepare(&pss,key_template,&params);
            if(err!=HHSM_OK)
            {
                return err;
            }
            mechanism=HHSM_MECH_RSA_PSS;
        }
        else
        {
            if((key_template!=NULL)&&xh509_hsm_mechanism_is_rsa(key_template->algorithm))
            {
                mechanism=key_template->algorithm;
            }
            params.mechanism=mechanism;
        }
        xh509_hsm_field_t fields[2];
        memset(fields,0,sizeof(fields));
        fields[0].tag=1U; fields[0].data=n; fields[0].length=n_length;
        fields[1].tag=2U; fields[1].data=e; fields[1].length=e_length;
        uint8_t *blob=NULL;
        size_t blob_length=0U;
        if(!xh509_hsm_blob_build(1U,(uint16_t)mechanism,fields,2U,&blob,&blob_length))
        {
            return HHSM_ERR_NO_MEMORY;
        }
        hhsm_error_t err=xh509_hsm_import_material_common(session,mechanism,&params,blob,blob_length,
                effective_template,HHSM_OBJECT_CLASS_PUBLIC_KEY,out_object);
        xh509_hsm_scrub_free(blob,blob_length);
        return err;
    }
    const uint8_t *bit_value=NULL;
    size_t bit_length=0U;
    if(!hx509_bit_string_value(&object.data.pkey.public_key,&bit_value,&bit_length))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_EC)||
            (object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_SM2))
    {
        hhsm_curve_t curve=HHSM_CURVE_NONE;
        hx509_cursor_t cursor={object.data.pkey.algorithm.data,object.data.pkey.algorithm.length};
        hx509_tlv_t sequence;
        if(hx509_cursor_next(&cursor,&sequence)&&(cursor.length==0U)&&hx509_tlv_is_sequence(&sequence))
        {
            hx509_cursor_t alg_cursor={sequence.value,sequence.value_length};
            hx509_tlv_t alg_oid;
            hx509_tlv_t parameters;
            if(hx509_cursor_next(&alg_cursor,&alg_oid)&&hx509_tlv_is_oid(&alg_oid)&&
                    hx509_cursor_next(&alg_cursor,&parameters)&&(alg_cursor.length==0U)&&
                    hx509_tlv_is_oid(&parameters))
            {
                xh509_hsm_curve_from_oid(parameters.value,parameters.value_length,&curve);
            }
        }
        if(object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_SM2)
        {
            hhsm_mechanism_t mechanism=HHSM_MECH_SM2;
            if((key_template!=NULL)&&((key_template->algorithm==HHSM_MECH_SM2)||(key_template->algorithm==HHSM_MECH_SM2_ECDH)))
            {
                mechanism=key_template->algorithm;
            }
            if((bit_length!=HSM2_PUBLIC_KEY_SIZE)&&(bit_length!=HSM2_PUBLIC_DECOMPRESS_KEY_SIZE)&&(bit_length!=33U))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            hhsm_mechanism_params_t params;
            hhsm_mechanism_params_init(&params);
            params.mechanism=mechanism;
            return xh509_hsm_import_material_common(session,mechanism,&params,bit_value,bit_length,
                    key_template,HHSM_OBJECT_CLASS_PUBLIC_KEY,out_object);
        }
        if(curve==HHSM_CURVE_NONE)
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        size_t bytes=xh509_hsm_curve_bytes(curve);
        uint8_t compressed[136];
        size_t compressed_length=0U;
        if(!xh509_hsm_compress_point(curve,bit_value,bit_length,compressed,sizeof(compressed),&compressed_length))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        (void)bytes;
        hhsm_mechanism_t mechanism=HHSM_MECH_ECDSA;
        if((key_template!=NULL)&&((key_template->algorithm==HHSM_MECH_ECDSA)||(key_template->algorithm==HHSM_MECH_ECDH)))
        {
            mechanism=key_template->algorithm;
        }
        uint8_t curve_le[4];
        xh509_hsm_put_u32_le(curve_le,(uint32_t)curve);
        xh509_hsm_field_t fields[2];
        memset(fields,0,sizeof(fields));
        fields[0].tag=2U; fields[0].data=compressed; fields[0].length=compressed_length;
        fields[1].tag=3U; fields[1].data=curve_le; fields[1].length=sizeof(curve_le);
        uint8_t *blob=NULL;
        size_t blob_length=0U;
        if(!xh509_hsm_blob_build(1U,(uint16_t)mechanism,fields,2U,&blob,&blob_length))
        {
            hsecure_zero(compressed,sizeof(compressed));
            return HHSM_ERR_NO_MEMORY;
        }
        hsecure_zero(compressed,sizeof(compressed));
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=mechanism;
        params.curve=curve;
        hhsm_error_t err=xh509_hsm_import_material_common(session,mechanism,&params,blob,blob_length,
                key_template,HHSM_OBJECT_CLASS_PUBLIC_KEY,out_object);
        xh509_hsm_scrub_free(blob,blob_length);
        return err;
    }
    if((object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519)||
            (object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED448))
    {
        bool ed448=(object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED448);
        if(bit_length!=(ed448?HED448_PUBLIC_KEY_SIZE:HED25519_EDSIGN_PUBLIC_KEY_SIZE))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_EDDSA;
        params.algorithm=ed448?HHSM_EDDSA_ED448:HHSM_EDDSA_ED25519;
        params.variant=HHSM_EDDSA_VARIANT_PURE;
        return xh509_hsm_import_material_common(session,HHSM_MECH_EDDSA,&params,bit_value,bit_length,
                key_template,HHSM_OBJECT_CLASS_PUBLIC_KEY,out_object);
    }
    if((object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_X25519)||
            (object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_X448))
    {
        bool x448=(object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_X448);
        if(bit_length!=(x448?HX448_BYTES:HX25519_BYTES))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        hhsm_mechanism_t mechanism=x448?HHSM_MECH_X448:HHSM_MECH_X25519;
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=mechanism;
        return xh509_hsm_import_material_common(session,mechanism,&params,bit_value,bit_length,
                key_template,HHSM_OBJECT_CLASS_PUBLIC_KEY,out_object);
    }
    if(object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_DSA)
    {
        hx509_tlv_t p_tlv,q_tlv,g_tlv;
        if(!hx509_dsa_parameters_get(&object.data.pkey.algorithm,&p_tlv,&q_tlv,&g_tlv))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        const uint8_t *p=NULL; size_t p_length=0U;
        const uint8_t *q=NULL; size_t q_length=0U;
        const uint8_t *g=NULL; size_t g_length=0U;
        const uint8_t *y=NULL; size_t y_length=0U;
        if(!hx509_tlv_integer_bytes(&p_tlv,&p,&p_length)||!hx509_tlv_integer_bytes(&q_tlv,&q,&q_length)||
                !hx509_tlv_integer_bytes(&g_tlv,&g,&g_length)||
                !xh509_hsm_der_uint(bit_value,bit_length,&y,&y_length))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        xh509_hsm_field_t fields[4];
        memset(fields,0,sizeof(fields));
        fields[0].tag=1U; fields[0].data=p; fields[0].length=p_length;
        fields[1].tag=2U; fields[1].data=q; fields[1].length=q_length;
        fields[2].tag=3U; fields[2].data=g; fields[2].length=g_length;
        fields[3].tag=4U; fields[3].data=y; fields[3].length=y_length;
        uint8_t *blob=NULL;
        size_t blob_length=0U;
        if(!xh509_hsm_blob_build(1U,(uint16_t)HHSM_MECH_DSA,fields,4U,&blob,&blob_length))
        {
            return HHSM_ERR_NO_MEMORY;
        }
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_DSA;
        hhsm_error_t err=xh509_hsm_import_material_common(session,HHSM_MECH_DSA,&params,blob,blob_length,
                key_template,HHSM_OBJECT_CLASS_PUBLIC_KEY,out_object);
        xh509_hsm_scrub_free(blob,blob_length);
        return err;
    }
    if((object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_256)||
            (object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512))
    {
        bool is512=(object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512);
        const hgost_curve_t *gc=NULL;
        const uint8_t *pub=NULL;
        if(!hx509_gost_public_key_parse(&object,is512,&gc,&pub)||(gc==NULL)||(pub==NULL))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        hhsm_curve_t curve=xh509_hsm_gost_curve(gc->id,is512);
        hhsm_mechanism_t mechanism=HHSM_MECH_GOST_R3410_2012;
        if((key_template!=NULL)&&((key_template->algorithm==HHSM_MECH_GOST_R3410_2012)||(key_template->algorithm==HHSM_MECH_GOST_VKO)))
        {
            mechanism=key_template->algorithm;
        }
        uint8_t curve_le[4];
        xh509_hsm_put_u32_le(curve_le,(uint32_t)curve);
        xh509_hsm_field_t fields[2];
        memset(fields,0,sizeof(fields));
        fields[0].tag=2U; fields[0].data=pub; fields[0].length=2U*gc->bytes;
        fields[1].tag=3U; fields[1].data=curve_le; fields[1].length=sizeof(curve_le);
        uint8_t *blob=NULL;
        size_t blob_length=0U;
        if(!xh509_hsm_blob_build(1U,(uint16_t)mechanism,fields,2U,&blob,&blob_length))
        {
            return HHSM_ERR_NO_MEMORY;
        }
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=mechanism;
        params.curve=curve;
        hhsm_error_t err=xh509_hsm_import_material_common(session,mechanism,&params,blob,blob_length,
                key_template,HHSM_OBJECT_CLASS_PUBLIC_KEY,out_object);
        xh509_hsm_scrub_free(blob,blob_length);
        return err;
    }
    if((object.data.pkey.algorithm_type>=HASN1_FILE_PEM_PKEY_ALGORITHM_ML_DSA_44)&&
            (object.data.pkey.algorithm_type<=HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHAKE_256F))
    {
        hhsm_mechanism_t mechanism=HHSM_MECH_ML_DSA;
        uint32_t variant=0U;
        if(object.data.pkey.algorithm_type<=HASN1_FILE_PEM_PKEY_ALGORITHM_ML_DSA_87)
        {
            mechanism=HHSM_MECH_ML_DSA;
            variant=(uint32_t)(HHSM_MLDSA_44+(object.data.pkey.algorithm_type-HASN1_FILE_PEM_PKEY_ALGORITHM_ML_DSA_44));
        }
        else
        {
            mechanism=HHSM_MECH_SLH_DSA;
            variant=(uint32_t)(HHSM_SLHDSA_SHA2_128S+(object.data.pkey.algorithm_type-HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHA2_128S));
        }
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=mechanism;
        params.variant=variant;
        return xh509_hsm_import_material_common(session,mechanism,&params,bit_value,bit_length,
                key_template,HHSM_OBJECT_CLASS_PUBLIC_KEY,out_object);
    }
    return HHSM_ERR_NOT_SUPPORTED;
}

hhsm_error_t hx509_hsm_import_public_key_spki(hhsm_session_t *session,const uint8_t *spki,size_t spki_length,const hhsm_object_template_t *key_template,hhsm_object_t **out_object)
{
    if(out_object!=NULL)
    {
        *out_object=NULL;
    }
    if((session==NULL)||(spki==NULL)||(spki_length==0U)||(out_object==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(spki[0]==0x30U)
    {
        return xh509_hsm_import_public_key_spki_der(session,spki,spki_length,key_template,out_object);
    }
    uint8_t *der=NULL;
    size_t der_length=0U;
    hhsm_error_t err=xh509_hsm_decode_pem_or_der(spki,spki_length,&der,&der_length);
    if(err!=HHSM_OK)
    {
        return err;
    }
    err=xh509_hsm_import_public_key_spki_der(session,der,der_length,key_template,out_object);
    hfree(der);
    return err;
}

/* ---- SPKI DER 构造 ---- */

typedef struct
{
    uint8_t *data;
    size_t length;
    size_t capacity;
} xh509_hsm_der_buffer_t;

static bool xh509_hsm_der_reserve(xh509_hsm_der_buffer_t *buffer,size_t extra)
{
    if((buffer==NULL)||(extra>(SIZE_MAX-buffer->length)))
    {
        return false;
    }
    if((buffer->length+extra)<=buffer->capacity)
    {
        return true;
    }
    size_t new_capacity=buffer->capacity;
    if(new_capacity==0U)
    {
        new_capacity=64U;
    }
    while(new_capacity<(buffer->length+extra))
    {
        if(new_capacity>(SIZE_MAX/2U))
        {
            new_capacity=buffer->length+extra;
            break;
        }
        new_capacity*=2U;
    }
    uint8_t *new_data=(uint8_t *)hmalloc(new_capacity);
    if(new_data==NULL)
    {
        return false;
    }
    if(buffer->data!=NULL)
    {
        if(buffer->length>0U)
        {
            memcpy(new_data,buffer->data,buffer->length);
        }
        hfree(buffer->data);
    }
    buffer->data=new_data;
    buffer->capacity=new_capacity;
    return true;
}

static bool xh509_hsm_der_append(xh509_hsm_der_buffer_t *buffer,const uint8_t *data,size_t length)
{
    if((data==NULL)&&(length>0U))
    {
        return false;
    }
    if(!xh509_hsm_der_reserve(buffer,length))
    {
        return false;
    }
    if(length>0U)
    {
        memcpy(buffer->data+buffer->length,data,length);
        buffer->length+=length;
    }
    return true;
}

static bool xh509_hsm_der_append_length(xh509_hsm_der_buffer_t *buffer,size_t length)
{
    if(length<128U)
    {
        uint8_t byte=(uint8_t)length;
        return xh509_hsm_der_append(buffer,&byte,1U);
    }
    uint8_t bytes[sizeof(size_t)+1U];
    size_t count=0U;
    size_t value=length;
    while(value>0U)
    {
        bytes[sizeof(bytes)-1U-count]=(uint8_t)(value&0xFFU);
        count++;
        value>>=8;
    }
    uint8_t header[sizeof(size_t)+2U];
    header[0]=(uint8_t)(0x80U|count);
    memcpy(header+1U,&bytes[sizeof(bytes)-count],count);
    return xh509_hsm_der_append(buffer,header,count+1U);
}

static bool xh509_hsm_der_append_tlv(xh509_hsm_der_buffer_t *buffer,uint8_t tag,const uint8_t *value,size_t value_length)
{
    uint8_t tag_byte=tag;
    return xh509_hsm_der_append(buffer,&tag_byte,1U)
           &&xh509_hsm_der_append_length(buffer,value_length)
           &&xh509_hsm_der_append(buffer,value,value_length);
}

static bool xh509_hsm_der_append_sequence(xh509_hsm_der_buffer_t *buffer,const xh509_hsm_der_buffer_t *content)
{
    return xh509_hsm_der_append_tlv(buffer,0x30U,content->data,content->length);
}

static bool xh509_hsm_der_append_oid(xh509_hsm_der_buffer_t *buffer,const uint8_t *oid,size_t oid_length)
{
    return xh509_hsm_der_append_tlv(buffer,0x06U,oid,oid_length);
}

static bool xh509_hsm_der_append_null(xh509_hsm_der_buffer_t *buffer)
{
    return xh509_hsm_der_append_tlv(buffer,0x05U,NULL,0U);
}

static bool xh509_hsm_der_append_integer(xh509_hsm_der_buffer_t *buffer,const uint8_t *value,size_t value_length)
{
    while((value_length>0U)&&(value!=NULL)&&(value[0]==0U))
    {
        value++;
        value_length--;
    }
    if(value_length==0U)
    {
        static const uint8_t zero=0U;
        return xh509_hsm_der_append_tlv(buffer,0x02U,&zero,1U);
    }
    bool need_pad=(value[0]&0x80U)!=0U;
    if(!need_pad)
    {
        return xh509_hsm_der_append_tlv(buffer,0x02U,value,value_length);
    }
    uint8_t *padded=(uint8_t *)hmalloc(value_length+1U);
    if(padded==NULL)
    {
        return false;
    }
    padded[0]=0U;
    memcpy(padded+1U,value,value_length);
    bool ok=xh509_hsm_der_append_tlv(buffer,0x02U,padded,value_length+1U);
    hfree(padded);
    return ok;
}

static bool xh509_hsm_der_append_bit_string_value(xh509_hsm_der_buffer_t *buffer,const uint8_t *value,size_t value_length)
{
    uint8_t *content=(uint8_t *)hmalloc(value_length+1U);
    if(content==NULL)
    {
        return false;
    }
    content[0]=0U;
    if(value_length>0U)
    {
        memcpy(content+1U,value,value_length);
    }
    bool ok=xh509_hsm_der_append_tlv(buffer,0x03U,content,value_length+1U);
    hfree(content);
    return ok;
}

static void xh509_hsm_der_free(xh509_hsm_der_buffer_t *buffer)
{
    if(buffer==NULL)
    {
        return;
    }
    if(buffer->data!=NULL)
    {
        hfree(buffer->data);
    }
    memset(buffer,0,sizeof(*buffer));
}

static bool xh509_hsm_der_algorithm_ec(xh509_hsm_der_buffer_t *algorithm,hhsm_curve_t curve)
{
    const uint8_t *curve_oid=NULL;
    size_t curve_oid_length=0U;
    if(!xh509_hsm_curve_oid(curve,&curve_oid,&curve_oid_length))
    {
        return false;
    }
    xh509_hsm_der_buffer_t content;
    memset(&content,0,sizeof(content));
    bool ok=xh509_hsm_der_append_oid(&content,xh509_hsm_oid_ec_public_key,sizeof(xh509_hsm_oid_ec_public_key))
            &&xh509_hsm_der_append_oid(&content,curve_oid,curve_oid_length)
            &&xh509_hsm_der_append_sequence(algorithm,&content);
    xh509_hsm_der_free(&content);
    return ok;
}

hhsm_error_t hx509_hsm_export_public_key_spki(hhsm_object_t *key,uint8_t *spki,size_t spki_capacity,size_t *spki_length)
{
    if(spki_length==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *spki_length=0U;
    if((key==NULL)||((spki==NULL)&&(spki_capacity>0U)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_object_attributes_t attributes;
    hhsm_error_t err=hhsm_object_get_attributes(key,&attributes);
    if(err!=HHSM_OK)
    {
        return err;
    }
    uint8_t *public_material=(uint8_t *)hmalloc(XH509_HSM_PUBLIC_MAX_LENGTH);
    if(public_material==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    size_t public_length=0U;
    err=hhsm_object_export_public_key(key,public_material,XH509_HSM_PUBLIC_MAX_LENGTH,&public_length);
    if(err!=HHSM_OK)
    {
        hfree(public_material);
        return err;
    }
    xh509_hsm_blob_t blob;
    bool is_blob=xh509_hsm_blob_parse(public_material,public_length,&blob);
    xh509_hsm_der_buffer_t algorithm;
    xh509_hsm_der_buffer_t bit_string;
    xh509_hsm_der_buffer_t result;
    memset(&algorithm,0,sizeof(algorithm));
    memset(&bit_string,0,sizeof(bit_string));
    memset(&result,0,sizeof(result));
    bool ok=false;
    if(xh509_hsm_mechanism_is_rsa(attributes.algorithm))
    {
        if(!is_blob)
        {
            err=HHSM_ERR_PROVIDER_FAILURE;
        }
        else
        {
            const xh509_hsm_field_t *n=xh509_hsm_blob_find(&blob,1U);
            const xh509_hsm_field_t *e=xh509_hsm_blob_find(&blob,2U);
            xh509_hsm_der_buffer_t alg_content;
            xh509_hsm_der_buffer_t rsa_content;
            xh509_hsm_der_buffer_t rsa_public;
            memset(&alg_content,0,sizeof(alg_content));
            memset(&rsa_content,0,sizeof(rsa_content));
            memset(&rsa_public,0,sizeof(rsa_public));
            static const uint8_t rsa_oid[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x01};
            static const uint8_t rsa_pss_oid[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0A};
            bool pss_key=(attributes.algorithm==HHSM_MECH_RSA_PSS);
            if((n!=NULL)&&(e!=NULL)
                    &&xh509_hsm_der_append_oid(&alg_content,pss_key?rsa_pss_oid:rsa_oid,
                            pss_key?sizeof(rsa_pss_oid):sizeof(rsa_oid))
                    &&(pss_key||xh509_hsm_der_append_null(&alg_content))
                    &&xh509_hsm_der_append_sequence(&algorithm,&alg_content)
                    &&xh509_hsm_der_append_integer(&rsa_content,n->data,n->length)
                    &&xh509_hsm_der_append_integer(&rsa_content,e->data,e->length)
                    &&xh509_hsm_der_append_sequence(&rsa_public,&rsa_content)
                    &&xh509_hsm_der_append_bit_string_value(&bit_string,rsa_public.data,rsa_public.length))
            {
                ok=true;
            }
            xh509_hsm_der_free(&alg_content);
            xh509_hsm_der_free(&rsa_content);
            xh509_hsm_der_free(&rsa_public);
        }
    }
    else if(xh509_hsm_mechanism_is_ecdsa_family(attributes.algorithm))
    {
        if(!is_blob)
        {
            err=HHSM_ERR_PROVIDER_FAILURE;
        }
        else
        {
            const xh509_hsm_field_t *curve_field=xh509_hsm_blob_find(&blob,3U);
            const xh509_hsm_field_t *point=xh509_hsm_blob_find(&blob,2U);
            if((curve_field==NULL)||(curve_field->length!=4U)||(point==NULL))
            {
                err=HHSM_ERR_PROVIDER_FAILURE;
            }
            else
            {
                hhsm_curve_t curve=(hhsm_curve_t)xh509_hsm_get_u32_le(curve_field->data);
                uint8_t uncompressed[160];
                size_t uncompressed_length=0U;
                if(!xh509_hsm_decompress_point(curve,point->data,point->length,
                        uncompressed,sizeof(uncompressed),&uncompressed_length))
                {
                    err=HHSM_ERR_PROVIDER_FAILURE;
                }
                else if(xh509_hsm_der_algorithm_ec(&algorithm,curve)
                        &&xh509_hsm_der_append_bit_string_value(&bit_string,uncompressed,uncompressed_length))
                {
                    ok=true;
                }
                hsecure_zero(uncompressed,sizeof(uncompressed));
            }
        }
    }
    else if((attributes.algorithm==HHSM_MECH_EDDSA)||(attributes.algorithm==HHSM_MECH_X25519)||
            (attributes.algorithm==HHSM_MECH_X448))
    {
        const uint8_t *oid=NULL;
        size_t oid_length=0U;
        if(attributes.algorithm==HHSM_MECH_EDDSA)
        {
            if(public_length==HED25519_EDSIGN_PUBLIC_KEY_SIZE)
            {
                oid=xh509_hsm_oid_ed25519;
                oid_length=sizeof(xh509_hsm_oid_ed25519);
            }
            else if(public_length==HED448_PUBLIC_KEY_SIZE)
            {
                oid=xh509_hsm_oid_ed448;
                oid_length=sizeof(xh509_hsm_oid_ed448);
            }
        }
        else if(attributes.algorithm==HHSM_MECH_X25519)
        {
            oid=xh509_hsm_oid_x25519;
            oid_length=sizeof(xh509_hsm_oid_x25519);
        }
        else
        {
            oid=xh509_hsm_oid_x448;
            oid_length=sizeof(xh509_hsm_oid_x448);
        }
        if(oid!=NULL)
        {
            xh509_hsm_der_buffer_t alg_content;
            memset(&alg_content,0,sizeof(alg_content));
            if(xh509_hsm_der_append_oid(&alg_content,oid,oid_length)
                    &&xh509_hsm_der_append_sequence(&algorithm,&alg_content)
                    &&xh509_hsm_der_append_bit_string_value(&bit_string,public_material,public_length))
            {
                ok=true;
            }
            xh509_hsm_der_free(&alg_content);
        }
        else
        {
            err=HHSM_ERR_PROVIDER_FAILURE;
        }
    }
    else if((attributes.algorithm==HHSM_MECH_SM2)||(attributes.algorithm==HHSM_MECH_SM2_ECDH))
    {
        xh509_hsm_der_buffer_t alg_content;
        memset(&alg_content,0,sizeof(alg_content));
        if(xh509_hsm_der_append_oid(&alg_content,xh509_hsm_oid_ec_public_key,sizeof(xh509_hsm_oid_ec_public_key))
                &&xh509_hsm_der_append_oid(&alg_content,xh509_hsm_oid_sm2_curve,sizeof(xh509_hsm_oid_sm2_curve))
                &&xh509_hsm_der_append_sequence(&algorithm,&alg_content)
                &&xh509_hsm_der_append_bit_string_value(&bit_string,public_material,public_length))
        {
            ok=true;
        }
        xh509_hsm_der_free(&alg_content);
    }
    else if(attributes.algorithm==HHSM_MECH_DSA)
    {
        if(!is_blob)
        {
            err=HHSM_ERR_PROVIDER_FAILURE;
        }
        else
        {
            const xh509_hsm_field_t *p=xh509_hsm_blob_find(&blob,1U);
            const xh509_hsm_field_t *q=xh509_hsm_blob_find(&blob,2U);
            const xh509_hsm_field_t *g=xh509_hsm_blob_find(&blob,3U);
            const xh509_hsm_field_t *y=xh509_hsm_blob_find(&blob,4U);
            static const uint8_t dsa_oid[]={0x2A,0x86,0x48,0xCE,0x38,0x04,0x01};
            xh509_hsm_der_buffer_t alg_content;
            xh509_hsm_der_buffer_t params_content;
            xh509_hsm_der_buffer_t y_tlv;
            memset(&alg_content,0,sizeof(alg_content));
            memset(&params_content,0,sizeof(params_content));
            memset(&y_tlv,0,sizeof(y_tlv));
            if((p!=NULL)&&(q!=NULL)&&(g!=NULL)&&(y!=NULL)
                    &&xh509_hsm_der_append_integer(&params_content,p->data,p->length)
                    &&xh509_hsm_der_append_integer(&params_content,q->data,q->length)
                    &&xh509_hsm_der_append_integer(&params_content,g->data,g->length)
                    &&xh509_hsm_der_append_oid(&alg_content,dsa_oid,sizeof(dsa_oid))
                    &&xh509_hsm_der_append_sequence(&alg_content,&params_content))
            {
                xh509_hsm_der_buffer_t algorithm_full;
                memset(&algorithm_full,0,sizeof(algorithm_full));
                if(xh509_hsm_der_append_tlv(&algorithm_full,0x30U,alg_content.data,alg_content.length)
                        &&xh509_hsm_der_append_integer(&y_tlv,y->data,y->length)
                        &&xh509_hsm_der_append_bit_string_value(&bit_string,y_tlv.data,y_tlv.length))
                {
                    xh509_hsm_der_free(&algorithm);
                    algorithm=algorithm_full;
                    ok=true;
                }
                else
                {
                    xh509_hsm_der_free(&algorithm_full);
                }
            }
            xh509_hsm_der_free(&alg_content);
            xh509_hsm_der_free(&params_content);
            xh509_hsm_der_free(&y_tlv);
        }
    }
    else if((attributes.algorithm==HHSM_MECH_GOST_R3410_2012)||(attributes.algorithm==HHSM_MECH_GOST_VKO))
    {
        if(!is_blob)
        {
            err=HHSM_ERR_PROVIDER_FAILURE;
        }
        else
        {
            const xh509_hsm_field_t *curve_field=xh509_hsm_blob_find(&blob,3U);
            const xh509_hsm_field_t *pub=xh509_hsm_blob_find(&blob,2U);
            if((curve_field==NULL)||(curve_field->length!=4U)||(pub==NULL))
            {
                err=HHSM_ERR_PROVIDER_FAILURE;
            }
            else
            {
                hhsm_curve_t curve=(hhsm_curve_t)xh509_hsm_get_u32_le(curve_field->data);
                bool is512=(pub->length==128U);
                const hgost_curve_t *gc=hgost_curve_get(xh509_hsm_gost_curve_id(curve,is512));
                static const uint8_t gost256_key_oid[]={0x2A,0x85,0x03,0x07,0x01,0x01,0x01,0x01};
                static const uint8_t gost512_key_oid[]={0x2A,0x85,0x03,0x07,0x01,0x01,0x01,0x02};
                static const uint8_t streebog256_oid[]={0x2A,0x85,0x03,0x07,0x01,0x01,0x02,0x02};
                static const uint8_t streebog512_oid[]={0x2A,0x85,0x03,0x07,0x01,0x01,0x02,0x03};
                xh509_hsm_der_buffer_t alg_content;
                xh509_hsm_der_buffer_t params_content;
                memset(&alg_content,0,sizeof(alg_content));
                memset(&params_content,0,sizeof(params_content));
                if((gc!=NULL)
                        &&xh509_hsm_der_append_oid(&params_content,gc->oid,gc->oid_length)
                        &&xh509_hsm_der_append_oid(&params_content,is512?streebog512_oid:streebog256_oid,
                                sizeof(streebog256_oid))
                        &&xh509_hsm_der_append_oid(&alg_content,is512?gost512_key_oid:gost256_key_oid,
                                sizeof(gost256_key_oid))
                        &&xh509_hsm_der_append_tlv(&alg_content,0x30U,params_content.data,params_content.length)
                        &&xh509_hsm_der_append_tlv(&algorithm,0x30U,alg_content.data,alg_content.length)
                        &&xh509_hsm_der_append_bit_string_value(&bit_string,pub->data,pub->length))
                {
                    ok=true;
                }
                xh509_hsm_der_free(&alg_content);
                xh509_hsm_der_free(&params_content);
            }
        }
    }
    else if((attributes.algorithm==HHSM_MECH_ML_DSA)||(attributes.algorithm==HHSM_MECH_SLH_DSA)||
            (attributes.algorithm==HHSM_MECH_HSS))
    {
        if(!is_blob)
        {
            err=HHSM_ERR_PROVIDER_FAILURE;
        }
        else
        {
            const xh509_hsm_field_t *pub=xh509_hsm_blob_find(&blob,2U);
            const xh509_hsm_field_t *params_field=xh509_hsm_blob_find(&blob,3U);
            const uint8_t *oid=NULL;
            size_t oid_length=0U;
            if((pub==NULL)||(params_field==NULL))
            {
                err=HHSM_ERR_PROVIDER_FAILURE;
            }
            else
            {
                if(attributes.algorithm==HHSM_MECH_ML_DSA)
                {
                    if(params_field->length!=4U)
                    {
                        err=HHSM_ERR_PROVIDER_FAILURE;
                    }
                    else
                    {
                        uint32_t variant=xh509_hsm_get_u32_le(params_field->data);
                        if(variant==HHSM_MLDSA_44) { oid=hx509_oid_ml_dsa_44; oid_length=sizeof(hx509_oid_ml_dsa_44); }
                        else if(variant==HHSM_MLDSA_65) { oid=hx509_oid_ml_dsa_65; oid_length=sizeof(hx509_oid_ml_dsa_65); }
                        else if(variant==HHSM_MLDSA_87) { oid=hx509_oid_ml_dsa_87; oid_length=sizeof(hx509_oid_ml_dsa_87); }
                    }
                }
                else if(attributes.algorithm==HHSM_MECH_SLH_DSA)
                {
                    if(params_field->length!=4U)
                    {
                        err=HHSM_ERR_PROVIDER_FAILURE;
                    }
                    else
                    {
                        switch(xh509_hsm_get_u32_le(params_field->data))
                        {
                        case HHSM_SLHDSA_SHA2_128S: oid=hx509_oid_slh_dsa_sha2_128s; oid_length=sizeof(hx509_oid_slh_dsa_sha2_128s); break;
                        case HHSM_SLHDSA_SHA2_128F: oid=hx509_oid_slh_dsa_sha2_128f; oid_length=sizeof(hx509_oid_slh_dsa_sha2_128f); break;
                        case HHSM_SLHDSA_SHA2_192S: oid=hx509_oid_slh_dsa_sha2_192s; oid_length=sizeof(hx509_oid_slh_dsa_sha2_192s); break;
                        case HHSM_SLHDSA_SHA2_192F: oid=hx509_oid_slh_dsa_sha2_192f; oid_length=sizeof(hx509_oid_slh_dsa_sha2_192f); break;
                        case HHSM_SLHDSA_SHA2_256S: oid=hx509_oid_slh_dsa_sha2_256s; oid_length=sizeof(hx509_oid_slh_dsa_sha2_256s); break;
                        case HHSM_SLHDSA_SHA2_256F: oid=hx509_oid_slh_dsa_sha2_256f; oid_length=sizeof(hx509_oid_slh_dsa_sha2_256f); break;
                        case HHSM_SLHDSA_SHAKE_128S: oid=hx509_oid_slh_dsa_shake_128s; oid_length=sizeof(hx509_oid_slh_dsa_shake_128s); break;
                        case HHSM_SLHDSA_SHAKE_128F: oid=hx509_oid_slh_dsa_shake_128f; oid_length=sizeof(hx509_oid_slh_dsa_shake_128f); break;
                        case HHSM_SLHDSA_SHAKE_192S: oid=hx509_oid_slh_dsa_shake_192s; oid_length=sizeof(hx509_oid_slh_dsa_shake_192s); break;
                        case HHSM_SLHDSA_SHAKE_192F: oid=hx509_oid_slh_dsa_shake_192f; oid_length=sizeof(hx509_oid_slh_dsa_shake_192f); break;
                        case HHSM_SLHDSA_SHAKE_256S: oid=hx509_oid_slh_dsa_shake_256s; oid_length=sizeof(hx509_oid_slh_dsa_shake_256s); break;
                        case HHSM_SLHDSA_SHAKE_256F: oid=hx509_oid_slh_dsa_shake_256f; oid_length=sizeof(hx509_oid_slh_dsa_shake_256f); break;
                        default: err=HHSM_ERR_PROVIDER_FAILURE; break;
                        }
                    }
                }
                else
                {
                    oid=hx509_oid_hss_lms;
                    oid_length=sizeof(hx509_oid_hss_lms);
                }
                if(oid!=NULL)
                {
                    xh509_hsm_der_buffer_t alg_content;
                    memset(&alg_content,0,sizeof(alg_content));
                    if(xh509_hsm_der_append_oid(&alg_content,oid,oid_length)
                            &&xh509_hsm_der_append_sequence(&algorithm,&alg_content)
                            &&xh509_hsm_der_append_bit_string_value(&bit_string,pub->data,pub->length))
                    {
                        ok=true;
                    }
                    xh509_hsm_der_free(&alg_content);
                }
                else
                {
                    err=HHSM_ERR_PROVIDER_FAILURE;
                }
            }
        }
    }
    else
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    if(ok)
    {
        xh509_hsm_der_buffer_t content;
        memset(&content,0,sizeof(content));
        if(xh509_hsm_der_append(&content,algorithm.data,algorithm.length)
                &&xh509_hsm_der_append(&content,bit_string.data,bit_string.length)
                &&xh509_hsm_der_append_sequence(&result,&content))
        {
            if((spki==NULL)||(spki_capacity<result.length))
            {
                err=HHSM_ERR_BUFFER_TOO_SMALL;
            }
            else
            {
                memcpy(spki,result.data,result.length);
                *spki_length=result.length;
                err=HHSM_OK;
            }
        }
        else
        {
            err=HHSM_ERR_NO_MEMORY;
        }
        xh509_hsm_der_free(&content);
    }
    else if(err==HHSM_OK)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    xh509_hsm_der_free(&algorithm);
    xh509_hsm_der_free(&bit_string);
    xh509_hsm_der_free(&result);
    hfree(public_material);
    return err;
}

/* ---- PEM编码 ---- */

typedef struct
{
    char *output;
    size_t capacity;
    size_t length;
    bool overflow;
} xh509_hsm_pem_sink_t;

static bool xh509_hsm_pem_sink_callback(void *usr,hasn1_file_pem_event_t event,const char *label,const uint8_t *data,size_t length)
{
    (void)event;
    (void)label;
    xh509_hsm_pem_sink_t *sink=(xh509_hsm_pem_sink_t *)usr;
    if((sink==NULL)||sink->overflow)
    {
        return false;
    }
    if((data==NULL)&&(length>0U))
    {
        return false;
    }
    if((length>sink->capacity-sink->length))
    {
        sink->overflow=true;
        return false;
    }
    if(length>0U)
    {
        memcpy(sink->output+sink->length,data,length);
        sink->length+=length;
    }
    return true;
}

static hhsm_error_t xh509_hsm_pem_encode(const char *label,const uint8_t *der,size_t der_length,char *pem,size_t pem_capacity,size_t *pem_length)
{
    if(pem_length==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *pem_length=0U;
    if((label==NULL)||(der==NULL)||(der_length==0U)||(pem==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    xh509_hsm_pem_sink_t sink;
    memset(&sink,0,sizeof(sink));
    sink.output=pem;
    sink.capacity=(pem_capacity>0U)?(pem_capacity-1U):0U;
    hasn1_file_pem_encode_context_t encoder;
    hasn1_file_pem_encode_init(&encoder,label,NULL,xh509_hsm_pem_sink_callback,&sink);
    bool ok=hasn1_file_pem_encode_update(&encoder,der,der_length)
            &&hasn1_file_pem_encode_finish(&encoder);
    hsecure_zero(&encoder,sizeof(encoder));
    if(!ok||sink.overflow)
    {
        if(pem_capacity>0U)
        {
            hsecure_zero(pem,pem_capacity);
        }
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    pem[sink.length]='\0';
    *pem_length=sink.length;
    return HHSM_OK;
}

hhsm_error_t hx509_hsm_export_public_key_pem(hhsm_object_t *key,char *pem,size_t pem_capacity,size_t *pem_length)
{
    if(pem_length==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *pem_length=0U;
    if((key==NULL)||(pem==NULL)||(pem_capacity==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t *spki=(uint8_t *)hmalloc(XH509_HSM_PUBLIC_MAX_LENGTH);
    if(spki==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    size_t spki_length=0U;
    hhsm_error_t err=hx509_hsm_export_public_key_spki(key,spki,XH509_HSM_PUBLIC_MAX_LENGTH,&spki_length);
    if(err==HHSM_OK)
    {
        err=xh509_hsm_pem_encode("PUBLIC KEY",spki,spki_length,pem,pem_capacity,pem_length);
    }
    hfree(spki);
    return err;
}

hhsm_error_t hx509_hsm_export_certificate_pem(const uint8_t *cert_der,size_t cert_length,char *pem,size_t pem_capacity,size_t *pem_length)
{
    return xh509_hsm_pem_encode("CERTIFICATE",cert_der,cert_length,pem,pem_capacity,pem_length);
}

/* ------------------------------------------------------------------------- */
/* 证书/证书请求导入与校验                                                    */
/* ------------------------------------------------------------------------- */

typedef struct
{
    uint8_t *data;
    size_t length;
    size_t capacity;
} xh509_hsm_decode_sink_t;

static bool xh509_hsm_decoded_appned(xh509_hsm_decode_sink_t *sink,const uint8_t *data,size_t length)
{
    if(sink==NULL)
    {
        return false;
    }
    if((length>sink->capacity-sink->length))
    {
        return false;
    }
    if(length>0U)
    {
        memcpy(sink->data+sink->length,data,length);
        sink->length+=length;
    }
    return true;
}

static bool xh509_hsm_decode_callback(void *usr,hasn1_file_pem_event_t event,const char *label,const uint8_t *data,size_t length)
{
    (void)label;
    xh509_hsm_decode_sink_t *sink=(xh509_hsm_decode_sink_t *)usr;
    if((sink==NULL)||(event!=HASN1_FILE_PEM_EVENT_DATA))
    {
        return true;
    }
    return xh509_hsm_decoded_appned(sink,data,length);
}

static hhsm_error_t xh509_hsm_decode_pem_or_der(const uint8_t *input,size_t input_length,uint8_t **out_der,size_t *out_length)
{
    if((out_der==NULL)||(out_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_der=NULL;
    *out_length=0U;
    if((input==NULL)||(input_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(input[0]==0x30U)
    {
        uint8_t *copy=(uint8_t *)hmalloc(input_length);
        if(copy==NULL)
        {
            return HHSM_ERR_NO_MEMORY;
        }
        memcpy(copy,input,input_length);
        *out_der=copy;
        *out_length=input_length;
        return HHSM_OK;
    }
    xh509_hsm_decode_sink_t sink;
    memset(&sink,0,sizeof(sink));
    sink.capacity=XH509_HSM_PEM_MAX_DER_LENGTH;
    sink.data=(uint8_t *)hmalloc(sink.capacity);
    if(sink.data==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    hasn1_file_pem_decode_context_t decoder;
    hasn1_file_pem_decode_init(&decoder,HASN1_FILE_PEM_MODE_AUTO,xh509_hsm_decode_callback,&sink);
    bool ok=hasn1_file_pem_decode_update(&decoder,input,input_length)
            &&hasn1_file_pem_decode_finish(&decoder);
    if(!ok||(sink.length==0U))
    {
        xh509_hsm_scrub_free(sink.data,sink.capacity);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_der=sink.data;
    *out_length=sink.length;
    return HHSM_OK;
}

hhsm_error_t hx509_hsm_import_certificate(hhsm_session_t *session,const uint8_t *cert,size_t cert_length,const char *label,hhsm_object_t **out_object)
{
    if(out_object==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_object=NULL;
    if((session==NULL)||(cert==NULL)||(cert_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t *der=NULL;
    size_t der_length=0U;
    hhsm_error_t err=xh509_hsm_decode_pem_or_der(cert,cert_length,&der,&der_length);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(der,der_length,"CERTIFICATE",&object,NULL,NULL)||
            (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        hfree(der);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_object_template_t local;
    hhsm_object_template_init(&local);
    local.object_class=HHSM_OBJECT_CLASS_CERTIFICATE;
    local.material=der;
    local.material_length=der_length;
    local.create_flags=HHSM_OBJECT_CREATE_FLAG_IMPORT;
    if((label!=NULL)&&(label[0]!='\0'))
    {
        size_t label_length=strlen(label);
        if(label_length>=sizeof(local.label))
        {
            label_length=sizeof(local.label)-1U;
        }
        memcpy(local.label,label,label_length);
        local.label[label_length]='\0';
    }
    else
    {
        const char *default_label="hx509-hsm-cert";
        memcpy(local.label,default_label,strlen(default_label));
        local.label[strlen(default_label)]='\0';
    }
    err=hhsm_object_import(session,&local,out_object);
    hfree(der);
    return err;
}

bool hx509_certificate_request_verify(const uint8_t *csr_der,size_t csr_length,const uint8_t *issuer_spki,size_t issuer_spki_length)
{
    if((csr_der==NULL)||(csr_length==0U)||(issuer_spki==NULL)||(issuer_spki_length==0U))
    {
        return false;
    }
    hasn1_file_pem_object_t request;
    if(!hasn1_file_pem_parse_object(csr_der,csr_length,"CERTIFICATE REQUEST",&request,NULL,NULL)||
            (request.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE_REQUEST))
    {
        return false;
    }
    const hasn1_file_pem_slice_t *info=&request.data.certificate_request.certification_request_info;
    if((info->data==NULL)||(info->length==0U))
    {
        return false;
    }
    return hx509_verify_raw_signature(&request.data.certificate_request.signature_algorithm,
            &request.data.certificate_request.signature,
            info->data,info->length,issuer_spki,issuer_spki_length);
}

/* ------------------------------------------------------------------------- */
/* 包装导出与解包                                                             */
/* ------------------------------------------------------------------------- */

hhsm_error_t hx509_hsm_export_private_key_wrapped(const hx509_hsm_key_binding_t *binding,hhsm_object_t *wrapping_key,const hhsm_mechanism_params_t *mechanism_params,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *output_length=0U;
    if((output==NULL)&&(output_capacity>0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((!hx509_hsm_key_binding_valid(binding))||(wrapping_key==NULL))
    {
        xh509_hsm_zero_output(output,output_capacity);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mechanism_params_t local;
    const hhsm_mechanism_params_t *params=NULL;
    if(mechanism_params!=NULL)
    {
        if(!xh509_hsm_params_copy(&local,mechanism_params))
        {
            xh509_hsm_zero_output(output,output_capacity);
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        local.struct_size=(uint32_t)sizeof(local);
        params=&local;
    }
    hhsm_error_t err;
    if(params!=NULL)
    {
        err=hhsm_object_wrap_key_ex(wrapping_key,binding->key,params,output,output_capacity,output_length);
    }
    else
    {
        err=hhsm_object_wrap_key(wrapping_key,binding->key,output,output_capacity,output_length);
    }
    if(err!=HHSM_OK)
    {
        xh509_hsm_zero_output(output,output_capacity);
        *output_length=0U;
    }
    return err;
}

hhsm_error_t hx509_hsm_unwrap_private_key(hhsm_object_t *wrapping_key,const hhsm_mechanism_params_t *mechanism_params,const hhsm_object_template_t *key_template,const uint8_t *wrapped,size_t wrapped_length,hhsm_object_t **out_object)
{
    if(out_object==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_object=NULL;
    if((wrapping_key==NULL)||(wrapped==NULL)||(wrapped_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mechanism_params_t local;
    const hhsm_mechanism_params_t *params=NULL;
    if(mechanism_params!=NULL)
    {
        if(!xh509_hsm_params_copy(&local,mechanism_params))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        local.struct_size=(uint32_t)sizeof(local);
        params=&local;
    }
    if(params!=NULL)
    {
        return hhsm_object_unwrap_key_ex(wrapping_key,params,key_template,wrapped,wrapped_length,out_object);
    }
    return hhsm_object_unwrap_key(wrapping_key,key_template,wrapped,wrapped_length,out_object);
}
