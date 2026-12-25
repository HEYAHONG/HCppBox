/***************************************************************
 * Name:      hhsm_mech_agree.c
 * Purpose:   实现密钥协商/KEM/HPKE机制引擎与相关密钥管理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_mechanism_internal.h"

/* ------------------------------------------------------------------------- */
/* 通用辅助                                                                   */
/* ------------------------------------------------------------------------- */

static bool hhsm_agree_is_zero(const uint8_t *data,size_t length)
{
    uint8_t acc=0U;
    for(size_t i=0;i<length;i++)
    {
        acc=(uint8_t)(acc|data[i]);
    }
    return acc==0U;
}

static hhsm_curve_t hhsm_agree_curve_from_hpke_kem(uint32_t kem_id)
{
    switch(kem_id)
    {
    case HHPKE_KEM_P256: return HHSM_CURVE_P256;
    case HHPKE_KEM_P384: return HHSM_CURVE_SECP384R1;
    case HHPKE_KEM_P521: return HHSM_CURVE_P521;
    case HHPKE_KEM_X25519: return HHSM_CURVE_X25519;
    case HHPKE_KEM_X448: return HHSM_CURVE_X448;
    default: return HHSM_CURVE_NONE;
    }
}

static uint32_t hhsm_agree_hpke_kem_from_curve(hhsm_curve_t curve)
{
    switch(curve)
    {
    case HHSM_CURVE_P256: return HHPKE_KEM_P256;
    case HHSM_CURVE_SECP384R1: return HHPKE_KEM_P384;
    case HHSM_CURVE_P521: return HHPKE_KEM_P521;
    case HHSM_CURVE_X25519: return HHPKE_KEM_X25519;
    case HHSM_CURVE_X448: return HHPKE_KEM_X448;
    default: return 0U;
    }
}

static uint32_t hhsm_agree_effective_hpke_kem(const hhsm_mechanism_params_t *params)
{
    if((params!=NULL)&&(params->hpke_kem!=0U))
    {
        return params->hpke_kem;
    }
    if((params!=NULL)&&(params->curve!=HHSM_CURVE_NONE))
    {
        return hhsm_agree_hpke_kem_from_curve(params->curve);
    }
    return 0U;
}

static bool hhsm_agree_curve_field(hhsm_curve_t curve,uint8_t out[4])
{
    if(out==NULL) return false;
    hhsm_asym_put_u32_le(out,(uint32_t)curve);
    return true;
}

static bool hhsm_agree_put_key_blob(hhsm_object_record_t *record,uint8_t kind,hhsm_mechanism_t algorithm,
        const hhsm_asym_field_t *fields,size_t field_count)
{
    if(record==NULL) return false;
    size_t length=0U;
    if(!hhsm_asym_blob_build(kind,(uint16_t)algorithm,fields,field_count,
            record->material,sizeof(record->material),&length))
    {
        return false;
    }
    record->material_length=length;
    return true;
}

static bool hhsm_agree_parse_key_blob(const uint8_t *data,size_t length,uint8_t expected_kind,
        uint16_t algorithm1,uint16_t algorithm2,hhsm_asym_blob_t *blob)
{
    if(!hhsm_asym_is_blob(data,length)||!hhsm_asym_blob_parse(data,length,blob))
    {
        return false;
    }
    if(blob->kind!=expected_kind) return false;
    if((blob->algorithm!=algorithm1)&&(blob->algorithm!=algorithm2)) return false;
    return true;
}

static const uint8_t *hhsm_agree_field_bytes(const hhsm_asym_blob_t *blob,uint8_t tag,size_t *length)
{
    const hhsm_asym_field_t *field=hhsm_asym_field_find(blob,tag);
    if(field==NULL) return NULL;
    if(length!=NULL) *length=field->length;
    return field->data;
}

static bool hhsm_agree_validate_ec_public(hhsm_curve_t curve,const uint8_t *pub,size_t pub_len)
{
    size_t bytes=hhsm_ec_curve_bytes(curve);
    if((bytes==0U)||(pub==NULL)||(pub_len!=bytes+1U)) return false;
    if((pub[0]!=0x02U)&&(pub[0]!=0x03U)) return false;
    if((curve>=HHSM_CURVE_SECP112R1)&&(curve<=HHSM_CURVE_P521))
    {
        uint8_t uncompressed[160];
        size_t uncompressed_length=0U;
        bool ok=hhsm_ec_uncompress_public(curve,pub,pub_len,uncompressed,sizeof(uncompressed),&uncompressed_length);
        hsecure_zero(uncompressed,sizeof(uncompressed));
        return ok;
    }
    const void *raw=hhsm_ec_bin_curve_raw(curve);
    if(raw==NULL) return false;
    uint8_t decompressed[HECDSA_BIN_MAX_PUBLIC_DECOMPRESS_KEY_SIZE];
    bool ok=hecdsa_bin_public_key_decompress((const hecdsa_bin_curve_t *)raw,decompressed,pub);
    hsecure_zero(decompressed,sizeof(decompressed));
    return ok;
}

static bool hhsm_agree_validate_hpke_public(hhsm_curve_t curve,const uint8_t *pub,size_t pub_len)
{
    uint32_t kem_id=hhsm_agree_hpke_kem_from_curve(curve);
    if(kem_id==0U) return false;
    size_t bytes=hhpke_kem_enc_length(kem_id);
    if((pub==NULL)||(pub_len!=bytes)) return false;
    if((curve==HHSM_CURVE_X25519)||(curve==HHSM_CURVE_X448))
    {
        return !hhsm_agree_is_zero(pub,pub_len);
    }
    uint16_t field_bytes=(uint16_t)((pub_len-1U)/2U);
    if((pub[0]!=0x04U)||(1U+2U*field_bytes!=pub_len)) return false;
    uint8_t compressed[136];
    compressed[0]=(uint8_t)(0x02U|(pub[pub_len-1U]&0x01U));
    memcpy(compressed+1U,pub+1U,field_bytes);
    uint8_t uncompressed[160];
    size_t uncompressed_length=0U;
    bool ok=hhsm_ec_uncompress_public(curve,compressed,1U+field_bytes,uncompressed,sizeof(uncompressed),&uncompressed_length);
    if(ok) ok=(uncompressed_length==pub_len)&&(memcmp(uncompressed,pub,pub_len)==0);
    hsecure_zero(compressed,sizeof(compressed));
    hsecure_zero(uncompressed,sizeof(uncompressed));
    return ok;
}

static bool hhsm_agree_x_public_from_private(bool x448,const uint8_t *priv,size_t priv_len,
        uint8_t *pub,size_t *pub_len)
{
    if(x448)
    {
        if(priv_len!=HX448_BYTES) return false;
        uint8_t base[HX448_BYTES];
        memset(base,0,sizeof(base));
        base[0]=5U;
        hx448_scalarmult(pub,priv,base);
        hsecure_zero(base,sizeof(base));
        *pub_len=HX448_BYTES;
        return true;
    }
    if(priv_len!=HX25519_BYTES) return false;
    uint8_t base[HX25519_BYTES];
    memset(base,0,sizeof(base));
    base[0]=9U;
    hx25519_scalarmult(pub,priv,base);
    hsecure_zero(base,sizeof(base));
    *pub_len=HX25519_BYTES;
    return true;
}

/* ------------------------------------------------------------------------- */
/* ECDH（素域/二进制域）                                                      */
/* ------------------------------------------------------------------------- */

static hhsm_error_t hhsm_agree_ec_generate(hhsm_object_record_t *record,const hhsm_mechanism_params_t *params)
{
    hhsm_curve_t curve=(params!=NULL&&params->curve!=HHSM_CURVE_NONE)?params->curve:HHSM_CURVE_P256;
    size_t bytes=hhsm_ec_curve_bytes(curve);
    if(bytes==0U) return HHSM_ERR_INVALID_ARGUMENT;
    uint8_t pub[160];
    uint8_t priv[HECDSA_BIN_MAX_PRIVATE_KEY_SIZE];
    size_t pub_len=0U,priv_len=0U;
    memset(pub,0,sizeof(pub));
    memset(priv,0,sizeof(priv));
    if(!hhsm_ec_prime_keygen(curve,pub,sizeof(pub),&pub_len,priv,sizeof(priv),&priv_len))
    {
        hsecure_zero(pub,sizeof(pub));
        hsecure_zero(priv,sizeof(priv));
        return HHSM_ERR_INTERNAL;
    }
    uint8_t curve_bytes[4];
    hhsm_agree_curve_field(curve,curve_bytes);
    hhsm_asym_field_t fields[2];
    memset(fields,0,sizeof(fields));
    fields[0].tag=1; fields[0].data=priv; fields[0].length=priv_len;
    fields[1].tag=3; fields[1].data=curve_bytes; fields[1].length=sizeof(curve_bytes);
    bool ok=hhsm_agree_put_key_blob(record,HHSM_ASYM_KIND_PRIVATE,record->algorithm,fields,2U);
    hsecure_zero(pub,sizeof(pub));
    hsecure_zero(priv,sizeof(priv));
    return ok?HHSM_OK:HHSM_ERR_INTERNAL;
}

static bool hhsm_agree_parse_ec_key(const uint8_t *data,size_t length,bool private_key,
        hhsm_asym_blob_t *blob,hhsm_curve_t *out_curve,const uint8_t **out_key,size_t *out_key_length)
{
    if(!hhsm_agree_parse_key_blob(data,length,private_key?HHSM_ASYM_KIND_PRIVATE:HHSM_ASYM_KIND_PUBLIC,
            (uint16_t)HHSM_MECH_ECDH,(uint16_t)HHSM_MECH_ECDSA,blob))
    {
        return false;
    }
    hhsm_curve_t curve=hhsm_asym_curve_from_key_blob(blob);
    size_t bytes=hhsm_ec_curve_bytes(curve);
    if(bytes==0U) return false;
    const hhsm_asym_field_t *f=hhsm_asym_field_find(blob,private_key?1:2);
    if(f==NULL) return false;
    if(private_key)
    {
        if(f->length!=bytes) return false;
        if(hhsm_agree_is_zero(f->data,f->length)) return false;
        uint8_t pub[160];
        size_t pub_len=0U;
        if(!hhsm_ec_prime_pub_from_priv(curve,pub,sizeof(pub),&pub_len,f->data,f->length))
        {
            hsecure_zero(pub,sizeof(pub));
            return false;
        }
        hsecure_zero(pub,sizeof(pub));
    }
    else
    {
        if(!hhsm_agree_validate_ec_public(curve,f->data,f->length)) return false;
    }
    if(out_curve!=NULL) *out_curve=curve;
    if(out_key!=NULL) *out_key=f->data;
    if(out_key_length!=NULL) *out_key_length=f->length;
    return true;
}

static hhsm_error_t hhsm_agree_ec_export_public(const hhsm_object_record_t *record,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    hhsm_asym_blob_t blob;
    hhsm_curve_t curve=HHSM_CURVE_NONE;
    const uint8_t *priv=NULL;
    size_t priv_len=0U;
    if(!hhsm_agree_parse_ec_key(record->material,record->material_length,true,&blob,&curve,&priv,&priv_len))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t pub[160];
    size_t pub_len=0U;
    if(!hhsm_ec_prime_pub_from_priv(curve,pub,sizeof(pub),&pub_len,priv,priv_len))
    {
        hsecure_zero(pub,sizeof(pub));
        return HHSM_ERR_INTERNAL;
    }
    uint8_t curve_bytes[4];
    hhsm_agree_curve_field(curve,curve_bytes);
    hhsm_asym_field_t fields[2];
    memset(fields,0,sizeof(fields));
    fields[0].tag=2; fields[0].data=pub; fields[0].length=pub_len;
    fields[1].tag=3; fields[1].data=curve_bytes; fields[1].length=sizeof(curve_bytes);
    size_t needed=hhsm_asym_blob_size(fields,2U);
    *output_length=needed;
    if((output==NULL)||(output_capacity<needed))
    {
        hsecure_zero(pub,sizeof(pub));
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    size_t built=0U;
    bool ok=hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)record->algorithm,fields,2U,
            output,output_capacity,&built);
    hsecure_zero(pub,sizeof(pub));
    if(!ok) return HHSM_ERR_BUFFER_TOO_SMALL;
    *output_length=built;
    return HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* X25519/X448                                                                */
/* ------------------------------------------------------------------------- */

static hhsm_error_t hhsm_agree_x_generate(hhsm_object_record_t *record,bool x448)
{
    size_t length=x448?HX448_BYTES:HX25519_BYTES;
    uint8_t priv[HX448_BYTES];
    uint8_t pub[HX448_BYTES];
    memset(priv,0,sizeof(priv));
    memset(pub,0,sizeof(pub));
    bool ok=x448?hx448_keygen(pub,priv):hx25519_keygen(pub,priv);
    if(ok)
    {
        memcpy(record->material,priv,length);
        record->material_length=length;
    }
    hsecure_zero(priv,sizeof(priv));
    hsecure_zero(pub,sizeof(pub));
    return ok?HHSM_OK:HHSM_ERR_INTERNAL;
}

static hhsm_error_t hhsm_agree_x_export_public(const hhsm_object_record_t *record,bool x448,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    size_t length=x448?HX448_BYTES:HX25519_BYTES;
    if(record->material_length!=length) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=length;
    if((output==NULL)||(output_capacity<length)) return HHSM_ERR_BUFFER_TOO_SMALL;
    uint8_t pub[HX448_BYTES];
    size_t pub_len=0U;
    if(!hhsm_agree_x_public_from_private(x448,record->material,length,pub,&pub_len))
    {
        hsecure_zero(pub,sizeof(pub));
        return HHSM_ERR_INTERNAL;
    }
    memcpy(output,pub,pub_len);
    hsecure_zero(pub,sizeof(pub));
    return HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* SM2 ECDH                                                                   */
/* ------------------------------------------------------------------------- */

static hhsm_error_t hhsm_agree_sm2_generate(hhsm_object_record_t *record)
{
    uint8_t pub[HSM2_PUBLIC_KEY_SIZE];
    uint8_t priv[HSM2_PRIVATE_KEY_SIZE];
    memset(pub,0,sizeof(pub));
    memset(priv,0,sizeof(priv));
    bool ok=hsm2_keygen(&hsm2_curve_sm2,pub,priv)!=0;
    if(ok)
    {
        memcpy(record->material,priv,sizeof(priv));
        record->material_length=sizeof(priv);
    }
    hsecure_zero(pub,sizeof(pub));
    hsecure_zero(priv,sizeof(priv));
    return ok?HHSM_OK:HHSM_ERR_INTERNAL;
}

static bool hhsm_agree_sm2_validate(const hhsm_object_record_t *record)
{
    bool is_private=(record->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY);
    if(is_private)
    {
        return (record->material_length==HSM2_PRIVATE_KEY_SIZE)&&
               !hhsm_agree_is_zero(record->material,record->material_length);
    }
    size_t length=record->material_length;
    if(length==HSM2_PUBLIC_KEY_SIZE) return record->material[0]==0x04U;
    if(length==33U) return (record->material[0]==0x02U)||(record->material[0]==0x03U);
    if(length==HSM2_PUBLIC_DECOMPRESS_KEY_SIZE)
    {
        return !hhsm_agree_is_zero(record->material,record->material_length);
    }
    return false;
}

static hhsm_error_t hhsm_agree_sm2_export_public(const hhsm_object_record_t *record,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(record->material_length!=HSM2_PRIVATE_KEY_SIZE) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=HSM2_PUBLIC_KEY_SIZE;
    if((output==NULL)||(output_capacity<HSM2_PUBLIC_KEY_SIZE)) return HHSM_ERR_BUFFER_TOO_SMALL;
    if(!hsm2_public_key_from_private(&hsm2_curve_sm2,output,record->material)) return HHSM_ERR_INTERNAL;
    return HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* GOST VKO                                                                   */
/* ------------------------------------------------------------------------- */

static hhsm_error_t hhsm_agree_gost_generate(hhsm_object_record_t *record,const hhsm_mechanism_params_t *params)
{
    hhsm_curve_t curve=(params!=NULL&&params->curve!=HHSM_CURVE_NONE)?params->curve:HHSM_CURVE_GC256B;
    const hgost_curve_t *gc=NULL;
    if(!hhsm_gost_curve_from_enum(curve,&gc)||gc==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    uint8_t pub[HGOST_CURVE_BYTES_MAX*2U];
    uint8_t priv[HGOST_CURVE_BYTES_MAX];
    memset(pub,0,sizeof(pub));
    memset(priv,0,sizeof(priv));
    bool ok=hgost_keygen(gc,pub,priv);
    uint8_t curve_bytes[4];
    hhsm_agree_curve_field(curve,curve_bytes);
    hhsm_asym_field_t fields[2];
    memset(fields,0,sizeof(fields));
    fields[0].tag=1; fields[0].data=priv; fields[0].length=gc->bytes;
    fields[1].tag=3; fields[1].data=curve_bytes; fields[1].length=sizeof(curve_bytes);
    if(ok) ok=hhsm_agree_put_key_blob(record,HHSM_ASYM_KIND_PRIVATE,record->algorithm,fields,2U);
    hsecure_zero(pub,sizeof(pub));
    hsecure_zero(priv,sizeof(priv));
    return ok?HHSM_OK:HHSM_ERR_INTERNAL;
}

static bool hhsm_agree_parse_gost_key(const uint8_t *data,size_t length,bool private_key,
        hhsm_asym_blob_t *blob,hhsm_curve_t *out_curve,const hgost_curve_t **out_gc,
        const uint8_t **out_key,size_t *out_key_length)
{
    hhsm_curve_t curve=HHSM_CURVE_NONE;
    const uint8_t *key=NULL;
    size_t key_length=0U;
    if(hhsm_asym_is_blob(data,length))
    {
        if(!hhsm_agree_parse_key_blob(data,length,private_key?HHSM_ASYM_KIND_PRIVATE:HHSM_ASYM_KIND_PUBLIC,
                (uint16_t)HHSM_MECH_GOST_VKO,(uint16_t)HHSM_MECH_GOST_R3410_2012,blob))
        {
            return false;
        }
        curve=hhsm_asym_curve_from_key_blob(blob);
        const hhsm_asym_field_t *f=hhsm_asym_field_find(blob,private_key?1:2);
        if(f==NULL) return false;
        key=f->data;
        key_length=f->length;
    }
    else
    {
        key=data;
        key_length=length;
        if(private_key)
        {
            if(key_length==32U) curve=HHSM_CURVE_GC256B;
            else if(key_length==64U) curve=HHSM_CURVE_GC512B;
            else return false;
        }
        else
        {
            if(key_length==64U) curve=HHSM_CURVE_GC256B;
            else if(key_length==128U) curve=HHSM_CURVE_GC512B;
            else return false;
        }
    }
    const hgost_curve_t *gc=NULL;
    if(!hhsm_gost_curve_from_enum(curve,&gc)||gc==NULL) return false;
    if(private_key)
    {
        if(key_length!=gc->bytes) return false;
        uint8_t pub[HGOST_CURVE_BYTES_MAX*2U];
        if(!hgost_public_key_from_private(gc,key,pub))
        {
            hsecure_zero(pub,sizeof(pub));
            return false;
        }
        hsecure_zero(pub,sizeof(pub));
    }
    else
    {
        if(key_length!=2U*gc->bytes) return false;
        if(!hgost_public_key_check(gc,key)) return false;
    }
    if(out_curve!=NULL) *out_curve=curve;
    if(out_gc!=NULL) *out_gc=gc;
    if(out_key!=NULL) *out_key=key;
    if(out_key_length!=NULL) *out_key_length=key_length;
    return true;
}

static hhsm_error_t hhsm_agree_gost_export_public(const hhsm_object_record_t *record,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    hhsm_asym_blob_t blob;
    hhsm_curve_t curve=HHSM_CURVE_NONE;
    const hgost_curve_t *gc=NULL;
    const uint8_t *priv=NULL;
    size_t priv_len=0U;
    if(!hhsm_agree_parse_gost_key(record->material,record->material_length,true,&blob,&curve,&gc,&priv,&priv_len))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t pub[HGOST_CURVE_BYTES_MAX*2U];
    if(!hgost_public_key_from_private(gc,priv,pub))
    {
        hsecure_zero(pub,sizeof(pub));
        return HHSM_ERR_INTERNAL;
    }
    uint8_t curve_bytes[4];
    hhsm_agree_curve_field(curve,curve_bytes);
    hhsm_asym_field_t fields[2];
    memset(fields,0,sizeof(fields));
    fields[0].tag=2; fields[0].data=pub; fields[0].length=2U*gc->bytes;
    fields[1].tag=3; fields[1].data=curve_bytes; fields[1].length=sizeof(curve_bytes);
    size_t needed=hhsm_asym_blob_size(fields,2U);
    *output_length=needed;
    if((output==NULL)||(output_capacity<needed))
    {
        hsecure_zero(pub,sizeof(pub));
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    size_t built=0U;
    bool ok=hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)record->algorithm,fields,2U,
            output,output_capacity,&built);
    hsecure_zero(pub,sizeof(pub));
    if(!ok) return HHSM_ERR_BUFFER_TOO_SMALL;
    *output_length=built;
    return HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* 静态DH/FFDHE                                                               */
/* ------------------------------------------------------------------------- */

static bool hhsm_agree_dh_fill_params(const hhsm_mechanism_params_t *params,hdh_params_t *out)
{
    memset(out,0,sizeof(*out));
    if((params!=NULL)&&(params->dh_p!=NULL)&&(params->dh_p_length>0U))
    {
        if(((params->dh_q_length>0U)&&(params->dh_q==NULL))||
                (params->dh_p_length>HDH_MAX_KEY_BYTES)||(params->dh_g==NULL)||(params->dh_g_length==0U)||
                (params->dh_g_length>HDH_MAX_KEY_BYTES)||(params->dh_q_length>HDH_MAX_KEY_BYTES))
        {
            return false;
        }
        memcpy(out->p,params->dh_p,params->dh_p_length);
        out->p_length=params->dh_p_length;
        memcpy(out->g,params->dh_g,params->dh_g_length);
        out->g_length=params->dh_g_length;
        if((params->dh_q!=NULL)&&(params->dh_q_length>0U))
        {
            memcpy(out->q,params->dh_q,params->dh_q_length);
            out->q_length=params->dh_q_length;
        }
        return hdh_params_is_ok_ex(out,true);
    }
    hdh_group_t group=HDH_GROUP_FFDHE2048;
    if((params!=NULL)&&(params->curve!=HHSM_CURVE_NONE))
    {
        switch(params->curve)
        {
        case HHSM_CURVE_FFDHE2048: group=HDH_GROUP_FFDHE2048; break;
        case HHSM_CURVE_FFDHE3072: group=HDH_GROUP_FFDHE3072; break;
        case HHSM_CURVE_FFDHE4096: group=HDH_GROUP_FFDHE4096; break;
        case HHSM_CURVE_FFDHE6144: group=HDH_GROUP_FFDHE6144; break;
        case HHSM_CURVE_FFDHE8192: group=HDH_GROUP_FFDHE8192; break;
        default: return false;
        }
    }
    return hdh_get_group_params(group,out);
}

static uint32_t hhsm_agree_dh_group_curve_from_index(size_t index)
{
    switch(index)
    {
    case 0: return HHSM_CURVE_FFDHE2048;
    case 1: return HHSM_CURVE_FFDHE3072;
    case 2: return HHSM_CURVE_FFDHE4096;
    case 3: return HHSM_CURVE_FFDHE6144;
    case 4: return HHSM_CURVE_FFDHE8192;
    default: return HHSM_CURVE_NONE;
    }
}

static hhsm_curve_t hhsm_agree_dh_match_group(const hdh_params_t *params)
{
    for(size_t i=0;i<5U;i++)
    {
        hdh_group_t group=(hdh_group_t)(i+1U);
        hdh_params_t known;
        if(!hdh_get_group_params(group,&known)) continue;
        if((known.p_length==params->p_length)&&(known.g_length==params->g_length)&&
                (memcmp(known.p,params->p,known.p_length)==0)&&
                (memcmp(known.g,params->g,known.g_length)==0))
        {
            return (hhsm_curve_t)hhsm_agree_dh_group_curve_from_index(i);
        }
    }
    return HHSM_CURVE_NONE;
}

static hhsm_error_t hhsm_agree_dh_generate(hhsm_object_record_t *record,const hhsm_mechanism_params_t *params)
{
    hdh_params_t dh_params;
    if(!hhsm_agree_dh_fill_params(params,&dh_params)) return HHSM_ERR_INVALID_ARGUMENT;
    hdh_key_t *key=(hdh_key_t *)hhsm_mech_alloc(NULL,sizeof(hdh_key_t));
    if(key==NULL) return HHSM_ERR_NO_MEMORY;
    memset(key,0,sizeof(*key));
    bool ok=hdh_keygen(&dh_params,key);
    hhsm_error_t err=HHSM_ERR_INTERNAL;
    if(ok)
    {
        const uint8_t *x=key->x; size_t x_len=key->x_length;
        const uint8_t *y=key->y; size_t y_len=key->y_length;
        hhsm_asym_normalize_field(&x,&x_len);
        hhsm_asym_normalize_field(&y,&y_len);
        const uint8_t *p=dh_params.p; size_t p_len=dh_params.p_length;
        const uint8_t *g=dh_params.g; size_t g_len=dh_params.g_length;
        const uint8_t *q=dh_params.q; size_t q_len=dh_params.q_length;
        hhsm_asym_normalize_field(&p,&p_len);
        hhsm_asym_normalize_field(&g,&g_len);
        hhsm_asym_normalize_field(&q,&q_len);
        uint8_t group_bytes[4];
        uint32_t group_curve=(uint32_t)hhsm_agree_dh_match_group(&dh_params);
        hhsm_agree_curve_field((hhsm_curve_t)group_curve,group_bytes);
        hhsm_asym_field_t fields[6];
        memset(fields,0,sizeof(fields));
        size_t count=0U;
        fields[count].tag=1; fields[count].data=x; fields[count].length=x_len; count++;
        fields[count].tag=2; fields[count].data=y; fields[count].length=y_len; count++;
        fields[count].tag=3; fields[count].data=group_bytes; fields[count].length=sizeof(group_bytes); count++;
        fields[count].tag=4; fields[count].data=p; fields[count].length=p_len; count++;
        fields[count].tag=5; fields[count].data=g; fields[count].length=g_len; count++;
        if(q_len>0U)
        {
            fields[count].tag=6; fields[count].data=q; fields[count].length=q_len; count++;
        }
        if(hhsm_agree_put_key_blob(record,HHSM_ASYM_KIND_PRIVATE,record->algorithm,fields,count))
        {
            err=HHSM_OK;
        }
    }
    hhsm_mech_free(NULL,key,sizeof(hdh_key_t));
    return err;
}

static bool hhsm_agree_dh_load(const uint8_t *data,size_t length,bool private_key,
        hhsm_asym_blob_t *blob,hdh_params_t *params,hdh_key_t *key,uint32_t *out_group)
{
    if(!hhsm_agree_parse_key_blob(data,length,private_key?HHSM_ASYM_KIND_PRIVATE:HHSM_ASYM_KIND_PUBLIC,
            (uint16_t)HHSM_MECH_DH,(uint16_t)HHSM_MECH_DH,blob))
    {
        return false;
    }
    memset(params,0,sizeof(*params));
    memset(key,0,sizeof(*key));
    const uint8_t *p=hhsm_agree_field_bytes(blob,4,&params->p_length);
    const uint8_t *g=hhsm_agree_field_bytes(blob,5,&params->g_length);
    const uint8_t *q=hhsm_agree_field_bytes(blob,6,&params->q_length);
    if((p==NULL)||(g==NULL)||(params->p_length==0U)||(params->g_length==0U)||
            (params->p_length>HDH_MAX_KEY_BYTES)||(params->g_length>HDH_MAX_KEY_BYTES)||
            (params->q_length>HDH_MAX_KEY_BYTES))
    {
        return false;
    }
    hhsm_asym_normalize_field(&p,&params->p_length);
    hhsm_asym_normalize_field(&g,&params->g_length);
    if(q!=NULL) hhsm_asym_normalize_field(&q,&params->q_length);
    if((params->p_length==0U)||(params->g_length==0U)) return false;
    memcpy(params->p,p,params->p_length);
    memcpy(params->g,g,params->g_length);
    if((q!=NULL)&&(params->q_length>0U)) memcpy(params->q,q,params->q_length);
    if(!hdh_params_is_ok_ex(params,true)) return false;
    if(out_group!=NULL)
    {
        const uint8_t *group_bytes=hhsm_agree_field_bytes(blob,3,NULL);
        uint32_t group=HHSM_CURVE_NONE;
        if((group_bytes!=NULL)&&(blob->field_count>=3U))
        {
            const hhsm_asym_field_t *gf=hhsm_asym_field_find(blob,3);
            if((gf!=NULL)&&(gf->length==4U))
            {
                group=hhsm_asym_get_u32_le(gf->data);
            }
        }
        *out_group=group;
    }
    if(private_key)
    {
        size_t x_len=0U,y_len=0U;
        const uint8_t *x=hhsm_agree_field_bytes(blob,1,&x_len);
        const uint8_t *y=hhsm_agree_field_bytes(blob,2,&y_len);
        if((x==NULL)||(x_len==0U)||(x_len>HDH_MAX_KEY_BYTES)) return false;
        hhsm_asym_normalize_field(&x,&x_len);
        if((x_len==0U)||(x_len>params->p_length)) return false;
        memcpy(key->x,x,x_len);
        key->x_length=x_len;
        if((y!=NULL)&&(y_len>0U))
        {
            hhsm_asym_normalize_field(&y,&y_len);
            if((y_len==0U)||(y_len>HDH_MAX_KEY_BYTES)) return false;
            memcpy(key->y,y,y_len);
            key->y_length=y_len;
        }
        uint8_t pub[HDH_MAX_KEY_BYTES];
        size_t pub_len=sizeof(pub);
        if(!hdh_compute_public_key(params,key->x,key->x_length,pub,&pub_len))
        {
            hsecure_zero(pub,sizeof(pub));
            return false;
        }
        if(key->y_length>0U)
        {
            uint8_t expected[HDH_MAX_KEY_BYTES];
            memset(expected,0,sizeof(expected));
            memcpy(expected+params->p_length-key->y_length,key->y,key->y_length);
            bool match=(pub_len==params->p_length)&&(memcmp(expected,pub,pub_len)==0);
            hsecure_zero(expected,sizeof(expected));
            if(!match)
            {
                hsecure_zero(pub,sizeof(pub));
                return false;
            }
        }
        else
        {
            const uint8_t *yp=pub; size_t ylen=pub_len;
            hhsm_asym_normalize_field(&yp,&ylen);
            if((ylen==0U)||(ylen>sizeof(key->y)))
            {
                hsecure_zero(pub,sizeof(pub));
                return false;
            }
            memcpy(key->y,yp,ylen);
            key->y_length=ylen;
        }
        hsecure_zero(pub,sizeof(pub));
    }
    else
    {
        size_t y_len=0U;
        const uint8_t *y=hhsm_agree_field_bytes(blob,2,&y_len);
        if((y==NULL)||(y_len==0U)||(y_len>HDH_MAX_KEY_BYTES)) return false;
        hhsm_asym_normalize_field(&y,&y_len);
        if((y_len==0U)||(y_len>params->p_length)) return false;
        memcpy(key->y,y,y_len);
        key->y_length=y_len;
    }
    return true;
}

static hhsm_error_t hhsm_agree_dh_export_public(const hhsm_object_record_t *record,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    hhsm_asym_blob_t blob;
    hdh_params_t params;
    hdh_key_t *key=(hdh_key_t *)hhsm_mech_alloc(NULL,sizeof(hdh_key_t));
    if(key==NULL) return HHSM_ERR_NO_MEMORY;
    uint32_t group=HHSM_CURVE_NONE;
    bool ok=hhsm_agree_dh_load(record->material,record->material_length,true,&blob,&params,key,&group);
    hhsm_error_t err=HHSM_ERR_INVALID_ARGUMENT;
    if(ok)
    {
        uint8_t pub[HDH_MAX_KEY_BYTES];
        size_t pub_len=0U;
        const uint8_t *y=key->y; size_t y_len=key->y_length;
        if(y_len>0U)
        {
            const uint8_t *p=params.p; size_t p_len=params.p_length;
            hhsm_asym_normalize_field(&p,&p_len);
            hhsm_asym_normalize_field(&y,&y_len);
            if(y_len>p_len) ok=false;
            else
            {
                memset(pub,0,params.p_length);
                memcpy(pub+params.p_length-y_len,y,y_len);
                pub_len=params.p_length;
            }
        }
        else
        {
            pub_len=sizeof(pub);
            ok=hdh_compute_public_key(&params,key->x,key->x_length,pub,&pub_len);
        }
        if(ok)
        {
            const uint8_t *p=params.p; size_t p_len=params.p_length;
            const uint8_t *g=params.g; size_t g_len=params.g_length;
            const uint8_t *q=params.q; size_t q_len=params.q_length;
            const uint8_t *yp=pub; size_t yp_len=pub_len;
            hhsm_asym_normalize_field(&p,&p_len);
            hhsm_asym_normalize_field(&g,&g_len);
            hhsm_asym_normalize_field(&q,&q_len);
            hhsm_asym_normalize_field(&yp,&yp_len);
            uint8_t group_bytes[4];
            hhsm_agree_curve_field((hhsm_curve_t)group,group_bytes);
            hhsm_asym_field_t fields[6];
            memset(fields,0,sizeof(fields));
            size_t count=0U;
            fields[count].tag=2; fields[count].data=yp; fields[count].length=yp_len; count++;
            fields[count].tag=3; fields[count].data=group_bytes; fields[count].length=sizeof(group_bytes); count++;
            fields[count].tag=4; fields[count].data=p; fields[count].length=p_len; count++;
            fields[count].tag=5; fields[count].data=g; fields[count].length=g_len; count++;
            if(q_len>0U)
            {
                fields[count].tag=6; fields[count].data=q; fields[count].length=q_len; count++;
            }
            size_t needed=hhsm_asym_blob_size(fields,count);
            *output_length=needed;
            if((output==NULL)||(output_capacity<needed))
            {
                err=HHSM_ERR_BUFFER_TOO_SMALL;
            }
            else
            {
                size_t built=0U;
                if(hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)record->algorithm,fields,count,
                        output,output_capacity,&built))
                {
                    *output_length=built;
                    err=HHSM_OK;
                }
                else
                {
                    err=HHSM_ERR_BUFFER_TOO_SMALL;
                }
            }
        }
        hsecure_zero(pub,sizeof(pub));
    }
    hhsm_mech_free(NULL,key,sizeof(hdh_key_t));
    return err;
}

/* ------------------------------------------------------------------------- */
/* KEM/HPKE密钥                                                               */
/* ------------------------------------------------------------------------- */

static hhsm_error_t hhsm_agree_kem_generate(hhsm_object_record_t *record,const hhsm_mechanism_params_t *params)
{
    uint32_t kem_id=hhsm_agree_effective_hpke_kem(params);
    if(kem_id==0U) kem_id=HHPKE_KEM_X25519;
    hhsm_curve_t curve=hhsm_agree_curve_from_hpke_kem(kem_id);
    if(curve==HHSM_CURVE_NONE) return HHSM_ERR_INVALID_ARGUMENT;
    size_t priv_len=hhpke_kem_private_key_length(kem_id);
    size_t pub_len=hhpke_kem_enc_length(kem_id);
    if((priv_len==0U)||(pub_len==0U)||(priv_len>HHPKE_MAX_KEM_PRIVATE_KEY_LENGTH)||(pub_len>HHPKE_MAX_KEM_ENC_LENGTH))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t pub[HHPKE_MAX_KEM_ENC_LENGTH];
    uint8_t priv[HHPKE_MAX_KEM_PRIVATE_KEY_LENGTH];
    memset(pub,0,sizeof(pub));
    memset(priv,0,sizeof(priv));
    bool ok=hhpke_kem_keygen((uint16_t)kem_id,pub,pub_len,priv,priv_len);
    uint8_t curve_bytes[4];
    hhsm_agree_curve_field(curve,curve_bytes);
    hhsm_asym_field_t fields[2];
    memset(fields,0,sizeof(fields));
    fields[0].tag=1; fields[0].data=priv; fields[0].length=priv_len;
    fields[1].tag=3; fields[1].data=curve_bytes; fields[1].length=sizeof(curve_bytes);
    if(ok) ok=hhsm_agree_put_key_blob(record,HHSM_ASYM_KIND_PRIVATE,record->algorithm,fields,2U);
    hsecure_zero(pub,sizeof(pub));
    hsecure_zero(priv,sizeof(priv));
    return ok?HHSM_OK:HHSM_ERR_INTERNAL;
}

static bool hhsm_agree_parse_hpke_key(const uint8_t *data,size_t length,bool private_key,
        uint16_t algorithm,hhsm_asym_blob_t *blob,hhsm_curve_t *out_curve,uint32_t *out_kem,
        const uint8_t **out_key,size_t *out_key_length)
{
    if(!hhsm_agree_parse_key_blob(data,length,private_key?HHSM_ASYM_KIND_PRIVATE:HHSM_ASYM_KIND_PUBLIC,
            algorithm,algorithm,blob))
    {
        return false;
    }
    hhsm_curve_t curve=hhsm_asym_curve_from_key_blob(blob);
    uint32_t kem_id=hhsm_agree_hpke_kem_from_curve(curve);
    if(kem_id==0U) return false;
    const hhsm_asym_field_t *f=hhsm_asym_field_find(blob,private_key?1:2);
    if(f==NULL) return false;
    size_t expected=private_key?hhpke_kem_private_key_length((uint16_t)kem_id):hhpke_kem_enc_length((uint16_t)kem_id);
    if((expected==0U)||(f->length!=expected)) return false;
    if(private_key)
    {
        if((curve==HHSM_CURVE_X25519)||(curve==HHSM_CURVE_X448))
        {
            /* X25519/X448接受任意固定长度私钥。 */
        }
        else if(hhsm_agree_is_zero(f->data,f->length))
        {
            return false;
        }
    }
    else
    {
        if(!hhsm_agree_validate_hpke_public(curve,f->data,f->length)) return false;
    }
    if(out_curve!=NULL) *out_curve=curve;
    if(out_kem!=NULL) *out_kem=kem_id;
    if(out_key!=NULL) *out_key=f->data;
    if(out_key_length!=NULL) *out_key_length=f->length;
    return true;
}

static hhsm_error_t hhsm_agree_hpke_export_public(const hhsm_object_record_t *record,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    hhsm_asym_blob_t blob;
    hhsm_curve_t curve=HHSM_CURVE_NONE;
    uint32_t kem_id=0U;
    const uint8_t *priv=NULL;
    size_t priv_len=0U;
    if(!hhsm_agree_parse_hpke_key(record->material,record->material_length,true,
            (uint16_t)record->algorithm,&blob,&curve,&kem_id,&priv,&priv_len))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t pub_len=hhpke_kem_enc_length((uint16_t)kem_id);
    if((pub_len==0U)||(pub_len>HHPKE_MAX_KEM_ENC_LENGTH)) return HHSM_ERR_INTERNAL;
    uint8_t pub[HHPKE_MAX_KEM_ENC_LENGTH];
    if(!hhpke_kem_public_key_from_private((uint16_t)kem_id,priv,priv_len,pub,pub_len))
    {
        hsecure_zero(pub,sizeof(pub));
        return HHSM_ERR_INTERNAL;
    }
    uint8_t curve_bytes[4];
    hhsm_agree_curve_field(curve,curve_bytes);
    hhsm_asym_field_t fields[2];
    memset(fields,0,sizeof(fields));
    fields[0].tag=2; fields[0].data=pub; fields[0].length=pub_len;
    fields[1].tag=3; fields[1].data=curve_bytes; fields[1].length=sizeof(curve_bytes);
    size_t needed=hhsm_asym_blob_size(fields,2U);
    *output_length=needed;
    if((output==NULL)||(output_capacity<needed))
    {
        hsecure_zero(pub,sizeof(pub));
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    size_t built=0U;
    bool ok=hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)record->algorithm,fields,2U,
            output,output_capacity,&built);
    hsecure_zero(pub,sizeof(pub));
    if(!ok) return HHSM_ERR_BUFFER_TOO_SMALL;
    *output_length=built;
    return HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* 密钥生成/校验/导出入口                                                     */
/* ------------------------------------------------------------------------- */

bool hhsm_mech_agree_handles(hhsm_mechanism_t mechanism)
{
    switch(mechanism)
    {
    case HHSM_MECH_ECDH:
    case HHSM_MECH_DH:
    case HHSM_MECH_X25519:
    case HHSM_MECH_X448:
    case HHSM_MECH_SM2_ECDH:
    case HHSM_MECH_GOST_VKO:
    case HHSM_MECH_KEM:
    case HHSM_MECH_HPKE:
        return true;
    default:
        return false;
    }
}

hhsm_error_t hhsm_mech_agree_generate_key(hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const hhsm_services_t *services)
{
    (void)services;
    if((record==NULL)||(record->object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=HHSM_ERR_NOT_SUPPORTED;
    switch(record->algorithm)
    {
    case HHSM_MECH_ECDH:
        err=hhsm_agree_ec_generate(record,params);
        break;
    case HHSM_MECH_X25519:
        err=hhsm_agree_x_generate(record,false);
        break;
    case HHSM_MECH_X448:
        err=hhsm_agree_x_generate(record,true);
        break;
    case HHSM_MECH_SM2_ECDH:
        err=hhsm_agree_sm2_generate(record);
        break;
    case HHSM_MECH_GOST_VKO:
        err=hhsm_agree_gost_generate(record,params);
        break;
    case HHSM_MECH_DH:
        err=hhsm_agree_dh_generate(record,params);
        break;
    case HHSM_MECH_KEM:
    case HHSM_MECH_HPKE:
        err=hhsm_agree_kem_generate(record,params);
        break;
    default:
        err=HHSM_ERR_NOT_SUPPORTED;
        break;
    }
    if(err!=HHSM_OK)
    {
        hsecure_zero(record->material,sizeof(record->material));
        record->material_length=0U;
    }
    return err;
}

hhsm_error_t hhsm_mech_agree_validate_key(const hhsm_object_record_t *record)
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
    case HHSM_MECH_ECDH:
    {
        hhsm_asym_blob_t blob;
        hhsm_curve_t curve=HHSM_CURVE_NONE;
        if(!hhsm_agree_parse_ec_key(material,length,is_private,&blob,&curve,NULL,NULL))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_OK;
    }
    case HHSM_MECH_X25519:
    case HHSM_MECH_X448:
    {
        size_t expected=(record->algorithm==HHSM_MECH_X448)?HX448_BYTES:HX25519_BYTES;
        if(length!=expected) return HHSM_ERR_INVALID_ARGUMENT;
        if(is_public && hhsm_agree_is_zero(material,length)) return HHSM_ERR_INVALID_ARGUMENT;
        return HHSM_OK;
    }
    case HHSM_MECH_SM2:
    case HHSM_MECH_SM2_ECDH:
        return hhsm_agree_sm2_validate(record)?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
    case HHSM_MECH_GOST_R3410_2012:
    case HHSM_MECH_GOST_VKO:
    {
        hhsm_asym_blob_t blob;
        if(!hhsm_agree_parse_gost_key(material,length,is_private,&blob,NULL,NULL,NULL,NULL))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_OK;
    }
    case HHSM_MECH_DH:
    {
        hhsm_asym_blob_t blob;
        hdh_params_t *params=(hdh_params_t *)hhsm_mech_alloc(NULL,sizeof(hdh_params_t));
        hdh_key_t *key=(hdh_key_t *)hhsm_mech_alloc(NULL,sizeof(hdh_key_t));
        if((params==NULL)||(key==NULL))
        {
            hhsm_mech_free(NULL,params,sizeof(hdh_params_t));
            hhsm_mech_free(NULL,key,sizeof(hdh_key_t));
            return HHSM_ERR_NO_MEMORY;
        }
        bool ok=hhsm_agree_dh_load(material,length,is_private,&blob,params,key,NULL);
        hhsm_mech_free(NULL,params,sizeof(hdh_params_t));
        hhsm_mech_free(NULL,key,sizeof(hdh_key_t));
        return ok?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
    }
    case HHSM_MECH_KEM:
    case HHSM_MECH_HPKE:
    {
        hhsm_asym_blob_t blob;
        if(!hhsm_agree_parse_hpke_key(material,length,is_private,(uint16_t)record->algorithm,
                &blob,NULL,NULL,NULL,NULL))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_OK;
    }
    default:
        return HHSM_ERR_INVALID_ARGUMENT;
    }
}

hhsm_error_t hhsm_mech_agree_export_public_key(const hhsm_object_record_t *record,
        uint8_t *output,size_t output_capacity,size_t *output_length,const hhsm_services_t *services)
{
    (void)services;
    if((record==NULL)||(output_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=0U;
    if(record->object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY) return HHSM_ERR_POLICY;
    switch(record->algorithm)
    {
    case HHSM_MECH_ECDH:
        return hhsm_agree_ec_export_public(record,output,output_capacity,output_length);
    case HHSM_MECH_ECDSA:
        return hhsm_agree_ec_export_public(record,output,output_capacity,output_length);
    case HHSM_MECH_X25519:
        return hhsm_agree_x_export_public(record,false,output,output_capacity,output_length);
    case HHSM_MECH_X448:
        return hhsm_agree_x_export_public(record,true,output,output_capacity,output_length);
    case HHSM_MECH_SM2:
    case HHSM_MECH_SM2_ECDH:
        return hhsm_agree_sm2_export_public(record,output,output_capacity,output_length);
    case HHSM_MECH_GOST_R3410_2012:
    case HHSM_MECH_GOST_VKO:
        return hhsm_agree_gost_export_public(record,output,output_capacity,output_length);
    case HHSM_MECH_DH:
        return hhsm_agree_dh_export_public(record,output,output_capacity,output_length);
    case HHSM_MECH_KEM:
    case HHSM_MECH_HPKE:
        return hhsm_agree_hpke_export_public(record,output,output_capacity,output_length);
    default:
        return HHSM_ERR_NOT_SUPPORTED;
    }
}

/* ------------------------------------------------------------------------- */
/* 协商/KEM/HPKE一次性操作引擎                                                */
/* ------------------------------------------------------------------------- */

static hhsm_error_t hhsm_agree_ec_derive(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    hhsm_asym_blob_t blob;
    hhsm_curve_t curve=HHSM_CURVE_NONE;
    const uint8_t *priv=NULL;
    size_t priv_len=0U;
    if(!hhsm_agree_parse_ec_key(ctx->key,ctx->key_length,true,&blob,&curve,&priv,&priv_len))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((ctx->params.curve!=HHSM_CURVE_NONE)&&(ctx->params.curve!=curve))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    const uint8_t *peer=ctx->input;
    size_t peer_len=ctx->input_length;
    if(hhsm_asym_is_blob(peer,peer_len))
    {
        hhsm_asym_blob_t pblob;
        if(!hhsm_asym_blob_parse(peer,peer_len,&pblob)||pblob.kind!=HHSM_ASYM_KIND_PUBLIC)
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        const hhsm_asym_field_t *pf=hhsm_asym_field_find(&pblob,2);
        if(pf==NULL) return HHSM_ERR_INVALID_ARGUMENT;
        hhsm_curve_t pcurve=hhsm_asym_curve_from_key_blob(&pblob);
        if((pcurve!=HHSM_CURVE_NONE)&&(pcurve!=curve)) return HHSM_ERR_INVALID_ARGUMENT;
        peer=pf->data;
        peer_len=pf->length;
    }
    if((ctx->input==NULL)||(ctx->input_length==0U)) return HHSM_ERR_INVALID_ARGUMENT;
    uint8_t shared[HECDSA_BIN_MAX_SHARED_KEY_SIZE];
    size_t shared_len=0U;
    if(!hhsm_ec_agree(curve,priv,priv_len,peer,peer_len,shared,sizeof(shared),&shared_len))
    {
        hsecure_zero(shared,sizeof(shared));
        return HHSM_ERR_AUTHENTICATION;
    }
    if((output==NULL)||(capacity<shared_len))
    {
        hsecure_zero(shared,sizeof(shared));
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    memcpy(output,shared,shared_len);
    *outlen=shared_len;
    hsecure_zero(shared,sizeof(shared));
    return HHSM_OK;
}

static hhsm_error_t hhsm_agree_x_derive(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen,bool x448)
{
    size_t length=x448?HX448_BYTES:HX25519_BYTES;
    if(ctx->key_length!=length) return HHSM_ERR_INVALID_ARGUMENT;
    if((ctx->input==NULL)||(ctx->input_length!=length)) return HHSM_ERR_INVALID_ARGUMENT;
    if(capacity<length) return HHSM_ERR_BUFFER_TOO_SMALL;
    uint8_t shared[HX448_BYTES];
    memset(shared,0,sizeof(shared));
    if(x448) hx448_scalarmult(shared,ctx->key,ctx->input);
    else hx25519_scalarmult(shared,ctx->key,ctx->input);
    if(hhsm_agree_is_zero(shared,length))
    {
        hsecure_zero(shared,sizeof(shared));
        return HHSM_ERR_AUTHENTICATION;
    }
    memcpy(output,shared,length);
    *outlen=length;
    hsecure_zero(shared,sizeof(shared));
    return HHSM_OK;
}

static hhsm_error_t hhsm_agree_sm2_derive(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    if(ctx->key_length!=HSM2_PRIVATE_KEY_SIZE) return HHSM_ERR_INVALID_ARGUMENT;
    if((ctx->input==NULL)||(ctx->input_length==0U)) return HHSM_ERR_INVALID_ARGUMENT;
    if(capacity<HSM2_BYTES) return HHSM_ERR_BUFFER_TOO_SMALL;
    hsm2_public_key_t peer;
    if((ctx->input_length!=HSM2_PUBLIC_KEY_SIZE)&&(ctx->input_length!=HSM2_PUBLIC_DECOMPRESS_KEY_SIZE)&&
            (ctx->input_length!=33U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(peer,0,sizeof(peer));
    if(ctx->input_length==HSM2_PUBLIC_DECOMPRESS_KEY_SIZE)
    {
        peer[0]=0x04U;
        memcpy(peer+1U,ctx->input,HSM2_PUBLIC_DECOMPRESS_KEY_SIZE);
    }
    else
    {
        memcpy(peer,ctx->input,ctx->input_length);
    }
    uint8_t shared[HSM2_BYTES];
    if(!hsm2_ecdh_keygen(&hsm2_curve_sm2,peer,ctx->key,shared))
    {
        hsecure_zero(shared,sizeof(shared));
        hsecure_zero(peer,sizeof(peer));
        return HHSM_ERR_AUTHENTICATION;
    }
    memcpy(output,shared,sizeof(shared));
    *outlen=sizeof(shared);
    hsecure_zero(shared,sizeof(shared));
    hsecure_zero(peer,sizeof(peer));
    return HHSM_OK;
}

static hhsm_error_t hhsm_agree_gost_derive(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    hhsm_asym_blob_t blob;
    hhsm_curve_t curve=HHSM_CURVE_NONE;
    const hgost_curve_t *gc=NULL;
    const uint8_t *priv=NULL;
    size_t priv_len=0U;
    if(!hhsm_agree_parse_gost_key(ctx->key,ctx->key_length,true,&blob,&curve,&gc,&priv,&priv_len))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((ctx->params.curve!=HHSM_CURVE_NONE)&&(ctx->params.curve!=curve))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    const uint8_t *peer=ctx->input;
    size_t peer_len=ctx->input_length;
    if(hhsm_asym_is_blob(peer,peer_len))
    {
        hhsm_asym_blob_t pblob;
        if(!hhsm_asym_blob_parse(peer,peer_len,&pblob)||pblob.kind!=HHSM_ASYM_KIND_PUBLIC)
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        const hhsm_asym_field_t *pf=hhsm_asym_field_find(&pblob,2);
        if(pf==NULL) return HHSM_ERR_INVALID_ARGUMENT;
        hhsm_curve_t pcurve=hhsm_asym_curve_from_key_blob(&pblob);
        if((pcurve!=HHSM_CURVE_NONE)&&(pcurve!=curve)) return HHSM_ERR_INVALID_ARGUMENT;
        peer=pf->data;
        peer_len=pf->length;
    }
    if((peer==NULL)||(peer_len!=2U*gc->bytes)) return HHSM_ERR_INVALID_ARGUMENT;
    if((ctx->params.ukm==NULL)||(ctx->params.ukm_length==0U)||(ctx->params.ukm_length>HGOST_CURVE_BYTES_MAX))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t needed=(gc->bytes==32U)?32U:64U;
    if(capacity<needed) return HHSM_ERR_BUFFER_TOO_SMALL;
    uint8_t shared[64];
    memset(shared,0,sizeof(shared));
    bool ok=(gc->bytes==32U)
        ?hgost_vko_gost3410_2012_256(gc,priv,peer,ctx->params.ukm,ctx->params.ukm_length,shared)
        :hgost_vko_gost3410_2012_512(gc,priv,peer,ctx->params.ukm,ctx->params.ukm_length,shared);
    if(!ok)
    {
        hsecure_zero(shared,sizeof(shared));
        return HHSM_ERR_AUTHENTICATION;
    }
    memcpy(output,shared,needed);
    *outlen=needed;
    hsecure_zero(shared,sizeof(shared));
    return HHSM_OK;
}

static hhsm_error_t hhsm_agree_dh_derive(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    hhsm_asym_blob_t blob;
    hdh_params_t *params=(hdh_params_t *)hhsm_mech_alloc(&ctx->services,sizeof(hdh_params_t));
    hdh_key_t *key=(hdh_key_t *)hhsm_mech_alloc(&ctx->services,sizeof(hdh_key_t));
    if((params==NULL)||(key==NULL))
    {
        hhsm_mech_free(&ctx->services,params,sizeof(hdh_params_t));
        hhsm_mech_free(&ctx->services,key,sizeof(hdh_key_t));
        return HHSM_ERR_NO_MEMORY;
    }
    uint32_t group=HHSM_CURVE_NONE;
    hhsm_error_t err=HHSM_ERR_INVALID_ARGUMENT;
    bool ok=hhsm_agree_dh_load(ctx->key,ctx->key_length,true,&blob,params,key,&group);
    if(ok&&(ctx->params.curve!=HHSM_CURVE_NONE)&&(group!=HHSM_CURVE_NONE)&&(ctx->params.curve!=group))
    {
        ok=false;
    }
    if(ok)
    {
        const uint8_t *peer=ctx->input;
        size_t peer_len=ctx->input_length;
        if(hhsm_asym_is_blob(peer,peer_len))
        {
            hhsm_asym_blob_t pblob;
            if(!hhsm_asym_blob_parse(peer,peer_len,&pblob)||pblob.kind!=HHSM_ASYM_KIND_PUBLIC)
            {
                ok=false;
            }
            else
            {
                const hhsm_asym_field_t *pf=hhsm_asym_field_find(&pblob,2);
                if(pf==NULL) ok=false;
                else
                {
                    peer=pf->data;
                    peer_len=pf->length;
                }
            }
        }
        if(ok&&((peer==NULL)||(peer_len==0U)||(peer_len>params->p_length))) ok=false;
        if(ok)
        {
            uint8_t padded[HDH_MAX_KEY_BYTES];
            memset(padded,0,sizeof(padded));
            memcpy(padded+params->p_length-peer_len,peer,peer_len);
            size_t secret_capacity=capacity;
            if(!hdh_shared_secret_ex(params,key,padded,params->p_length,output,&secret_capacity,true))
            {
                err=HHSM_ERR_AUTHENTICATION;
            }
            else if(secret_capacity>capacity)
            {
                err=HHSM_ERR_BUFFER_TOO_SMALL;
            }
            else
            {
                *outlen=secret_capacity;
                err=HHSM_OK;
            }
            hsecure_zero(padded,sizeof(padded));
        }
    }
    hhsm_mech_free(&ctx->services,params,sizeof(hdh_params_t));
    hhsm_mech_free(&ctx->services,key,sizeof(hdh_key_t));
    return err;
}

static hhsm_error_t hhsm_agree_kem_operation(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    bool encapsulate=(ctx->kind==HHSM_OPERATION_KIND_ENCRYPT);
    hhsm_asym_blob_t blob;
    hhsm_curve_t curve=HHSM_CURVE_NONE;
    uint32_t kem_id=0U;
    const uint8_t *key_data=NULL;
    size_t key_length=0U;
    if(!hhsm_agree_parse_hpke_key(ctx->key,ctx->key_length,!encapsulate,(uint16_t)HHSM_MECH_KEM,
            &blob,&curve,&kem_id,&key_data,&key_length))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((ctx->params.curve!=HHSM_CURVE_NONE)&&(ctx->params.curve!=curve))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((ctx->params.shared_secret==NULL)||(ctx->params.shared_secret_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t ct_len=hhpke_kem_enc_length((uint16_t)kem_id);
    size_t secret_len=(curve==HHSM_CURVE_P521)?66U:hhpke_kem_enc_length((uint16_t)kem_id);
    if((curve==HHSM_CURVE_X25519)||(curve==HHSM_CURVE_X448)||(curve==HHSM_CURVE_P256)||
            (curve==HHSM_CURVE_SECP384R1))
    {
        secret_len=(curve==HHSM_CURVE_X448)?56U:((curve==HHSM_CURVE_SECP384R1)?48U:32U);
    }
    else if(curve==HHSM_CURVE_P521)
    {
        secret_len=66U;
    }
    if((ctx->params.shared_secret_capacity<secret_len)||(ctx->params.shared_secret==NULL))
    {
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    bool ok=false;
    if(encapsulate)
    {
        if((output==NULL)||(capacity<ct_len)) return HHSM_ERR_BUFFER_TOO_SMALL;
        size_t out_ct=ct_len;
        size_t out_secret=secret_len;
        if(curve==HHSM_CURVE_P256)
        {
            ok=hecdh_kem_encapsulate(HECDH_KEM_SECP256R1,key_data,key_length,output,&out_ct,
                    ctx->params.shared_secret,&out_secret);
        }
        else if(curve==HHSM_CURVE_SECP384R1)
        {
            ok=hecdh_kem_encapsulate(HECDH_KEM_SECP384R1,key_data,key_length,output,&out_ct,
                    ctx->params.shared_secret,&out_secret);
        }
        else if(curve==HHSM_CURVE_P521)
        {
            ok=hecdh_kem_encapsulate(HECDH_KEM_SECP521R1,key_data,key_length,output,&out_ct,
                    ctx->params.shared_secret,&out_secret);
        }
        else if(curve==HHSM_CURVE_X25519)
        {
            ok=hx25519_kem_encapsulate(key_data,output,ctx->params.shared_secret);
            out_ct=32U; out_secret=32U;
        }
        else if(curve==HHSM_CURVE_X448)
        {
            ok=hx448_kem_encapsulate(key_data,output,ctx->params.shared_secret);
            out_ct=56U; out_secret=56U;
        }
        if(!ok)
        {
            if(output!=NULL) hsecure_zero(output,capacity);
            hsecure_zero(ctx->params.shared_secret,ctx->params.shared_secret_capacity);
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        *outlen=out_ct;
        *ctx->params.shared_secret_length=out_secret;
    }
    else
    {
        if((ctx->input==NULL)||(ctx->input_length!=ct_len)) return HHSM_ERR_INVALID_ARGUMENT;
        size_t out_secret=secret_len;
        if(curve==HHSM_CURVE_P256)
        {
            ok=hecdh_kem_decapsulate(HECDH_KEM_SECP256R1,key_data,key_length,ctx->input,ctx->input_length,
                    ctx->params.shared_secret,&out_secret);
        }
        else if(curve==HHSM_CURVE_SECP384R1)
        {
            ok=hecdh_kem_decapsulate(HECDH_KEM_SECP384R1,key_data,key_length,ctx->input,ctx->input_length,
                    ctx->params.shared_secret,&out_secret);
        }
        else if(curve==HHSM_CURVE_P521)
        {
            ok=hecdh_kem_decapsulate(HECDH_KEM_SECP521R1,key_data,key_length,ctx->input,ctx->input_length,
                    ctx->params.shared_secret,&out_secret);
        }
        else if(curve==HHSM_CURVE_X25519)
        {
            ok=hx25519_kem_decapsulate(key_data,ctx->input,ctx->params.shared_secret);
            out_secret=32U;
        }
        else if(curve==HHSM_CURVE_X448)
        {
            ok=hx448_kem_decapsulate(key_data,ctx->input,ctx->params.shared_secret);
            out_secret=56U;
        }
        if(!ok)
        {
            hsecure_zero(ctx->params.shared_secret,ctx->params.shared_secret_capacity);
            return HHSM_ERR_AUTHENTICATION;
        }
        *outlen=0U;
        *ctx->params.shared_secret_length=out_secret;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_agree_hpke_oneshot(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    bool encrypt=(ctx->kind==HHSM_OPERATION_KIND_ENCRYPT);
    hhsm_asym_blob_t blob;
    hhsm_curve_t curve=HHSM_CURVE_NONE;
    uint32_t kem_id=0U;
    const uint8_t *key_data=NULL;
    size_t key_length=0U;
    if(!hhsm_agree_parse_hpke_key(ctx->key,ctx->key_length,!encrypt,(uint16_t)HHSM_MECH_HPKE,
            &blob,&curve,&kem_id,&key_data,&key_length))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint32_t req_kem=hhsm_agree_effective_hpke_kem(&ctx->params);
    if((req_kem!=0U)&&(req_kem!=kem_id)) return HHSM_ERR_INVALID_ARGUMENT;
    uint16_t kdf_id=(ctx->params.hpke_kdf!=0U)?(uint16_t)ctx->params.hpke_kdf:HHPKE_KDF_SHA256;
    uint16_t aead_id=(uint16_t)ctx->params.hpke_aead;
    uint8_t mode=(uint8_t)ctx->params.hpke_mode;
    if((mode==HHPKE_MODE_AUTH)||(mode==HHPKE_MODE_AUTH_PSK))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(aead_id==HHPKE_AEAD_EXPORT_ONLY)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    const uint8_t empty[1]={0};
    const uint8_t *info=(ctx->params.info!=NULL)?ctx->params.info:empty;
    const uint8_t *psk=ctx->params.secret;
    const uint8_t *psk_id=ctx->params.id;
    size_t enc_len=hhpke_kem_enc_length((uint16_t)kem_id);
    if(enc_len==0U) return HHSM_ERR_INVALID_ARGUMENT;
    hhpke_context_ex_t hp_ctx;
    memset(&hp_ctx,0,sizeof(hp_ctx));
#define HHSM_HPKE_RETURN(expr) do { hhpke_cleanup_ex(&hp_ctx); return (expr); } while(0)
    hhsm_error_t err=HHSM_ERR_INVALID_ARGUMENT;
    if(encrypt)
    {
        size_t tag_length=hhpke_aead_tag_length(aead_id);
        if(tag_length==0U) HHSM_HPKE_RETURN(HHSM_ERR_INVALID_ARGUMENT);
        if((ctx->input==NULL)&&(ctx->input_length>0U)) HHSM_HPKE_RETURN(HHSM_ERR_INVALID_ARGUMENT);
        if(ctx->input_length>(SIZE_MAX-enc_len-tag_length)) HHSM_HPKE_RETURN(HHSM_ERR_INVALID_ARGUMENT);
        size_t needed=enc_len+ctx->input_length+tag_length;
        if((output==NULL)||(capacity<needed)) HHSM_HPKE_RETURN(HHSM_ERR_BUFFER_TOO_SMALL);
        uint8_t enc[HHPKE_MAX_KEM_ENC_LENGTH];
        if(!hhpke_setup_sender_kem_ex(&hp_ctx,enc,enc_len,key_data,key_length,
                (uint16_t)kem_id,mode,kdf_id,aead_id,psk,ctx->params.secret_length,
                psk_id,ctx->params.id_length,info,ctx->params.info_length,NULL,0U))
        {
            hsecure_zero(enc,sizeof(enc));
            HHSM_HPKE_RETURN(HHSM_ERR_INVALID_ARGUMENT);
        }
        bool ok=hhpke_seal_ex(&hp_ctx,ctx->params.aad,ctx->params.aad_length,
                ctx->input,ctx->input_length,output+enc_len);
        if(ok)
        {
            memcpy(output,enc,enc_len);
            *outlen=needed;
            err=HHSM_OK;
        }
        hsecure_zero(enc,sizeof(enc));
    }
    else
    {
        size_t tag_length=hhpke_aead_tag_length(aead_id);
        if(tag_length==0U) HHSM_HPKE_RETURN(HHSM_ERR_INVALID_ARGUMENT);
        if((ctx->input==NULL)||(ctx->input_length<(enc_len+tag_length)))
        {
            HHSM_HPKE_RETURN(HHSM_ERR_INVALID_ARGUMENT);
        }
        size_t ct_length=ctx->input_length-enc_len;
        size_t pt_length=ct_length-tag_length;
        if((output==NULL)||(capacity<pt_length)) HHSM_HPKE_RETURN(HHSM_ERR_BUFFER_TOO_SMALL);
        if(!hhpke_setup_receiver_kem_ex(&hp_ctx,ctx->input,enc_len,key_data,key_length,
                (uint16_t)kem_id,mode,kdf_id,aead_id,psk,ctx->params.secret_length,
                psk_id,ctx->params.id_length,info,ctx->params.info_length,NULL,0U))
        {
            HHSM_HPKE_RETURN(HHSM_ERR_AUTHENTICATION);
        }
        if(!hhpke_open_ex(&hp_ctx,ctx->params.aad,ctx->params.aad_length,
                ctx->input+enc_len,ct_length,output))
        {
            err=HHSM_ERR_AUTHENTICATION;
        }
        else
        {
            *outlen=pt_length;
            err=HHSM_OK;
        }
    }
    HHSM_HPKE_RETURN(err);
}
#undef HHSM_HPKE_RETURN


/* ------------------------------------------------------------------------- */
/* 引擎入口                                                                   */
/* ------------------------------------------------------------------------- */

hhsm_error_t hhsm_mech_agree_init(hhsm_mech_context_t *ctx)
{
    if((ctx==NULL)||(ctx->mechanism==HHSM_MECH_NONE)) return HHSM_ERR_INVALID_ARGUMENT;
    switch(ctx->mechanism)
    {
    case HHSM_MECH_ECDH:
    case HHSM_MECH_DH:
    case HHSM_MECH_X25519:
    case HHSM_MECH_X448:
    case HHSM_MECH_SM2_ECDH:
    case HHSM_MECH_GOST_VKO:
        if(ctx->kind!=HHSM_OPERATION_KIND_DERIVE) return HHSM_ERR_INVALID_ARGUMENT;
        return HHSM_OK;
    case HHSM_MECH_KEM:
        if((ctx->kind!=HHSM_OPERATION_KIND_ENCRYPT)&&(ctx->kind!=HHSM_OPERATION_KIND_DECRYPT))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_OK;
    case HHSM_MECH_HPKE:
        if((ctx->kind!=HHSM_OPERATION_KIND_ENCRYPT)&&(ctx->kind!=HHSM_OPERATION_KIND_DECRYPT))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_OK;
    default:
        return HHSM_ERR_NOT_SUPPORTED;
    }
}

hhsm_error_t hhsm_mech_agree_update(hhsm_mech_context_t *ctx,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    (void)output;
    (void)output_capacity;
    if(output_length!=NULL) *output_length=0U;
    if(ctx==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    if(!hhsm_mech_buffer_append(ctx,input,input_length,HHSM_MECHANISM_MAX_INPUT_LENGTH))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_agree_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t output_capacity,size_t *outlen)
{
    if((ctx==NULL)||(outlen==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *outlen=0U;
    hhsm_error_t err=HHSM_ERR_NOT_SUPPORTED;
    switch(ctx->mechanism)
    {
    case HHSM_MECH_ECDH:
        err=hhsm_agree_ec_derive(ctx,output,output_capacity,outlen);
        break;
    case HHSM_MECH_X25519:
        err=hhsm_agree_x_derive(ctx,output,output_capacity,outlen,false);
        break;
    case HHSM_MECH_X448:
        err=hhsm_agree_x_derive(ctx,output,output_capacity,outlen,true);
        break;
    case HHSM_MECH_SM2_ECDH:
        err=hhsm_agree_sm2_derive(ctx,output,output_capacity,outlen);
        break;
    case HHSM_MECH_GOST_VKO:
        err=hhsm_agree_gost_derive(ctx,output,output_capacity,outlen);
        break;
    case HHSM_MECH_DH:
        err=hhsm_agree_dh_derive(ctx,output,output_capacity,outlen);
        break;
    case HHSM_MECH_KEM:
        err=hhsm_agree_kem_operation(ctx,output,output_capacity,outlen);
        break;
    case HHSM_MECH_HPKE:
        err=hhsm_agree_hpke_oneshot(ctx,output,output_capacity,outlen);
        break;
    default:
        err=HHSM_ERR_NOT_SUPPORTED;
        break;
    }
    if(err!=HHSM_OK)
    {
        if((output!=NULL)&&(output_capacity>0U)) hsecure_zero(output,output_capacity);
        *outlen=0U;
    }
    return err;
}

/* ------------------------------------------------------------------------- */
/* HPKE共享引擎                                                               */
/* ------------------------------------------------------------------------- */

void hhsm_hpke_params_init(hhsm_hpke_params_t *params)
{
    if(params==NULL) return;
    memset(params,0,sizeof(*params));
    params->struct_size=(uint32_t)sizeof(*params);
}

void hhsm_mech_hpke_params_from_public(hhsm_mechanism_params_t *out,const hhsm_hpke_params_t *params)
{
    if(out==NULL) return;
    hhsm_mechanism_params_init(out);
    if(params==NULL) return;
    out->mechanism=HHSM_MECH_HPKE;
    out->hpke_aead=params->aead_id;
    out->hpke_kdf=params->kdf_id;
    out->hpke_kem=params->kem_id;
    out->hpke_mode=params->mode;
    out->info=params->info;
    out->info_length=params->info_length;
    out->secret=params->psk;
    out->secret_length=params->psk_length;
    out->id=params->psk_id;
    out->id_length=params->psk_id_length;
    out->curve=hhsm_agree_curve_from_hpke_kem(params->kem_id);
}

hhsm_error_t hhsm_mech_hpke_extract_key(const hhsm_object_record_t *record,bool need_private,
        uint32_t kem_id,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((record==NULL)||(output==NULL)||(output_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=0U;
    hhsm_curve_t curve=HHSM_CURVE_NONE;
    const uint8_t *key_data=NULL;
    size_t key_length=0U;
    bool is_private=(record->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY);
    if(need_private && !is_private) return HHSM_ERR_POLICY;
    if((record->algorithm==HHSM_MECH_HPKE)||(record->algorithm==HHSM_MECH_KEM))
    {
        hhsm_asym_blob_t blob;
        uint32_t blob_kem=0U;
        bool private_field=is_private;
        if(!hhsm_agree_parse_hpke_key(record->material,record->material_length,private_field,
                (uint16_t)record->algorithm,&blob,&curve,&blob_kem,&key_data,&key_length))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(blob_kem!=kem_id) return HHSM_ERR_INVALID_ARGUMENT;
        if(is_private&&!need_private)
        {
            size_t pub_len=hhpke_kem_enc_length((uint16_t)kem_id);
            if(pub_len>output_capacity) return HHSM_ERR_BUFFER_TOO_SMALL;
            if(!hhpke_kem_public_key_from_private((uint16_t)kem_id,key_data,key_length,output,pub_len))
            {
                hsecure_zero(output,pub_len);
                return HHSM_ERR_INTERNAL;
            }
            *output_length=pub_len;
            return HHSM_OK;
        }
        if(key_length>output_capacity) return HHSM_ERR_BUFFER_TOO_SMALL;
        memcpy(output,key_data,key_length);
        *output_length=key_length;
        return HHSM_OK;
    }
    if((record->algorithm==HHSM_MECH_X25519)||(record->algorithm==HHSM_MECH_X448))
    {
        bool x448=(record->algorithm==HHSM_MECH_X448);
        uint32_t expect_kem=x448?HHPKE_KEM_X448:HHPKE_KEM_X25519;
        if(kem_id!=expect_kem) return HHSM_ERR_INVALID_ARGUMENT;
        size_t expected=x448?HX448_BYTES:HX25519_BYTES;
        if(record->material_length!=expected) return HHSM_ERR_INVALID_ARGUMENT;
        if(need_private)
        {
            if(!is_private) return HHSM_ERR_POLICY;
            if(expected>output_capacity) return HHSM_ERR_BUFFER_TOO_SMALL;
            memcpy(output,record->material,expected);
            *output_length=expected;
            return HHSM_OK;
        }
        if(is_private)
        {
            if(expected>output_capacity) return HHSM_ERR_BUFFER_TOO_SMALL;
            size_t pub_len=0U;
            if(!hhsm_agree_x_public_from_private(x448,record->material,expected,output,&pub_len))
            {
                return HHSM_ERR_INTERNAL;
            }
            *output_length=pub_len;
            return HHSM_OK;
        }
        if(expected>output_capacity) return HHSM_ERR_BUFFER_TOO_SMALL;
        memcpy(output,record->material,expected);
        *output_length=expected;
        return HHSM_OK;
    }
    if((record->algorithm==HHSM_MECH_ECDH)||(record->algorithm==HHSM_MECH_ECDSA))
    {
        hhsm_asym_blob_t blob;
        hhsm_curve_t key_curve=HHSM_CURVE_NONE;
        const uint8_t *key=NULL;
        size_t key_len=0U;
        if(!hhsm_agree_parse_ec_key(record->material,record->material_length,is_private,
                &blob,&key_curve,&key,&key_len))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(hhsm_agree_hpke_kem_from_curve(key_curve)!=kem_id) return HHSM_ERR_INVALID_ARGUMENT;
        if(need_private)
        {
            if(!is_private) return HHSM_ERR_POLICY;
            if(key_len>output_capacity) return HHSM_ERR_BUFFER_TOO_SMALL;
            memcpy(output,key,key_len);
            *output_length=key_len;
            return HHSM_OK;
        }
        const uint8_t *compressed=key;
        size_t compressed_len=key_len;
        uint8_t derived[160];
        if(is_private)
        {
            size_t pub_len=0U;
            if(!hhsm_ec_prime_pub_from_priv(key_curve,derived,sizeof(derived),&pub_len,key,key_len))
            {
                hsecure_zero(derived,sizeof(derived));
                return HHSM_ERR_INTERNAL;
            }
            compressed=derived;
            compressed_len=pub_len;
        }
        size_t uncompressed_len=0U;
        bool ok=hhsm_ec_uncompress_public(key_curve,compressed,compressed_len,output,output_capacity,
                &uncompressed_len);
        hsecure_zero(derived,sizeof(derived));
        if(!ok) return HHSM_ERR_BUFFER_TOO_SMALL;
        *output_length=uncompressed_len;
        return HHSM_OK;
    }
    return HHSM_ERR_NOT_SUPPORTED;
}

static bool hhsm_agree_hpke_check_params(const hhsm_hpke_params_t *params)
{
    if(params==NULL) return false;
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_hpke_params_t))) return false;
    if(hhsm_agree_curve_from_hpke_kem(params->kem_id)==HHSM_CURVE_NONE) return false;
    if((params->kdf_id!=HHPKE_KDF_SHA256)&&(params->kdf_id!=HHPKE_KDF_SHA384)&&
            (params->kdf_id!=HHPKE_KDF_SHA512)) return false;
    if((params->aead_id!=HHPKE_AEAD_AES128_GCM)&&(params->aead_id!=HHPKE_AEAD_AES256_GCM)&&
            (params->aead_id!=HHPKE_AEAD_CHACHA20_POLY1305)&&(params->aead_id!=HHPKE_AEAD_EXPORT_ONLY))
    {
        return false;
    }
    if(params->mode>HHSM_HPKE_MODE_AUTH_PSK) return false;
    if((params->info==NULL)&&(params->info_length>0U)) return false;
    if((params->psk==NULL)&&(params->psk_length>0U)) return false;
    if((params->psk_id==NULL)&&(params->psk_id_length>0U)) return false;
    bool got_psk=(params->psk!=NULL)&&(params->psk_length>0U);
    bool got_psk_id=(params->psk_id!=NULL)&&(params->psk_id_length>0U);
    if(got_psk!=got_psk_id) return false;
    bool need_psk=(params->mode==HHSM_HPKE_MODE_PSK)||(params->mode==HHSM_HPKE_MODE_AUTH_PSK);
    if(need_psk!=got_psk) return false;
    return true;
}

hhsm_error_t hhsm_mech_hpke_sender_setup(hhpke_context_ex_t *ctx,const hhsm_object_record_t *recipient,
        const hhsm_object_record_t *sender,const hhsm_hpke_params_t *params,
        uint8_t *enc,size_t enc_capacity,size_t *enc_length)
{
    if((ctx==NULL)||(recipient==NULL)||(params==NULL)||(enc==NULL)||(enc_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *enc_length=0U;
    if(!hhsm_agree_hpke_check_params(params)) return HHSM_ERR_INVALID_ARGUMENT;
    size_t needed=hhpke_kem_enc_length((uint16_t)params->kem_id);
    if((needed==0U)||(enc_capacity<needed)) return HHSM_ERR_BUFFER_TOO_SMALL;
    const uint8_t empty[1]={0};
    const uint8_t *info=(params->info!=NULL)?params->info:empty;
    const uint8_t *psk=(params->psk!=NULL)?params->psk:NULL;
    const uint8_t *psk_id=(params->psk_id!=NULL)?params->psk_id:NULL;
    bool auth=(params->mode==HHSM_HPKE_MODE_AUTH)||(params->mode==HHSM_HPKE_MODE_AUTH_PSK);
    if(auth!=(sender!=NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t pkR[HHPKE_MAX_KEM_ENC_LENGTH];
    uint8_t skS[HHPKE_MAX_KEM_PRIVATE_KEY_LENGTH];
    memset(pkR,0,sizeof(pkR));
    memset(skS,0,sizeof(skS));
    size_t pkR_len=0U;
    hhsm_error_t err=hhsm_mech_hpke_extract_key(recipient,false,params->kem_id,
            pkR,sizeof(pkR),&pkR_len);
    if(err!=HHSM_OK)
    {
        hsecure_zero(pkR,sizeof(pkR));
        return err;
    }
    if(pkR_len!=needed)
    {
        hsecure_zero(pkR,sizeof(pkR));
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t skS_len=0U;
    if(auth)
    {
        err=hhsm_mech_hpke_extract_key(sender,true,params->kem_id,skS,sizeof(skS),&skS_len);
        if(err!=HHSM_OK)
        {
            hsecure_zero(pkR,sizeof(pkR));
            hsecure_zero(skS,sizeof(skS));
            return err;
        }
    }
    bool ok=hhpke_setup_sender_kem_ex(ctx,enc,needed,pkR,pkR_len,
            (uint16_t)params->kem_id,(uint8_t)params->mode,(uint16_t)params->kdf_id,
            (uint16_t)params->aead_id,psk,params->psk_length,psk_id,params->psk_id_length,
            info,params->info_length,auth?skS:NULL,auth?skS_len:0U);
    hsecure_zero(pkR,sizeof(pkR));
    hsecure_zero(skS,sizeof(skS));
    if(!ok) return HHSM_ERR_INVALID_ARGUMENT;
    *enc_length=needed;
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_hpke_receiver_setup(hhpke_context_ex_t *ctx,const hhsm_object_record_t *recipient,
        const hhsm_object_record_t *sender,const hhsm_hpke_params_t *params,
        const uint8_t *enc,size_t enc_length)
{
    if((ctx==NULL)||(recipient==NULL)||(params==NULL)||(enc==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    if(!hhsm_agree_hpke_check_params(params)) return HHSM_ERR_INVALID_ARGUMENT;
    size_t needed=hhpke_kem_enc_length((uint16_t)params->kem_id);
    if((needed==0U)||(enc_length!=needed)) return HHSM_ERR_INVALID_ARGUMENT;
    const uint8_t empty[1]={0};
    const uint8_t *info=(params->info!=NULL)?params->info:empty;
    const uint8_t *psk=(params->psk!=NULL)?params->psk:NULL;
    const uint8_t *psk_id=(params->psk_id!=NULL)?params->psk_id:NULL;
    bool auth=(params->mode==HHSM_HPKE_MODE_AUTH)||(params->mode==HHSM_HPKE_MODE_AUTH_PSK);
    if(auth!=(sender!=NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    uint8_t skR[HHPKE_MAX_KEM_PRIVATE_KEY_LENGTH];
    uint8_t pkS[HHPKE_MAX_KEM_ENC_LENGTH];
    memset(skR,0,sizeof(skR));
    memset(pkS,0,sizeof(pkS));
    size_t skR_len=0U;
    hhsm_error_t err=hhsm_mech_hpke_extract_key(recipient,true,params->kem_id,skR,sizeof(skR),&skR_len);
    if(err!=HHSM_OK)
    {
        hsecure_zero(skR,sizeof(skR));
        return err;
    }
    size_t pkS_len=0U;
    if(auth)
    {
        err=hhsm_mech_hpke_extract_key(sender,false,params->kem_id,pkS,sizeof(pkS),&pkS_len);
        if(err!=HHSM_OK)
        {
            hsecure_zero(skR,sizeof(skR));
            hsecure_zero(pkS,sizeof(pkS));
            return err;
        }
        if(pkS_len!=needed)
        {
            hsecure_zero(skR,sizeof(skR));
            hsecure_zero(pkS,sizeof(pkS));
            return HHSM_ERR_INVALID_ARGUMENT;
        }
    }
    bool ok=hhpke_setup_receiver_kem_ex(ctx,enc,enc_length,skR,skR_len,
            (uint16_t)params->kem_id,(uint8_t)params->mode,(uint16_t)params->kdf_id,
            (uint16_t)params->aead_id,psk,params->psk_length,psk_id,params->psk_id_length,
            info,params->info_length,auth?pkS:NULL,auth?pkS_len:0U);
    hsecure_zero(skR,sizeof(skR));
    hsecure_zero(pkS,sizeof(pkS));
    if(!ok) return HHSM_ERR_AUTHENTICATION;
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_hpke_seal(hhpke_context_ex_t *ctx,const uint8_t *aad,size_t aad_length,
        const uint8_t *plaintext,size_t plaintext_length,
        uint8_t *ciphertext,size_t ciphertext_capacity,size_t *ciphertext_length)
{
    if((ctx==NULL)||(ciphertext_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *ciphertext_length=0U;
    if((plaintext==NULL)&&(plaintext_length>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    if((aad==NULL)&&(aad_length>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    if((ciphertext==NULL)&&(ciphertext_capacity>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    if(ctx->aead_id==HHPKE_AEAD_EXPORT_ONLY) return HHSM_ERR_INVALID_ARGUMENT;
    size_t tag_length=hhpke_aead_tag_length(ctx->aead_id);
    if(tag_length==0U) return HHSM_ERR_INVALID_ARGUMENT;
    if(plaintext_length>(SIZE_MAX-tag_length)) return HHSM_ERR_INVALID_ARGUMENT;
    size_t needed=plaintext_length+tag_length;
    if((ciphertext==NULL)||(ciphertext_capacity<needed)) return HHSM_ERR_BUFFER_TOO_SMALL;
    if(!hhpke_seal_ex(ctx,aad,aad_length,plaintext,plaintext_length,ciphertext))
    {
        hsecure_zero(ciphertext,ciphertext_capacity);
        return HHSM_ERR_INTERNAL;
    }
    *ciphertext_length=needed;
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_hpke_open(hhpke_context_ex_t *ctx,const uint8_t *aad,size_t aad_length,
        const uint8_t *ciphertext,size_t ciphertext_length,
        uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length)
{
    if((ctx==NULL)||(plaintext_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *plaintext_length=0U;
    if(ctx->aead_id==HHPKE_AEAD_EXPORT_ONLY) return HHSM_ERR_INVALID_ARGUMENT;
    size_t tag_length=hhpke_aead_tag_length(ctx->aead_id);
    if((tag_length==0U)||(ciphertext==NULL)||(ciphertext_length<tag_length)) return HHSM_ERR_AUTHENTICATION;
    if((aad==NULL)&&(aad_length>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    if((plaintext==NULL)&&(plaintext_capacity>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    size_t needed=ciphertext_length-tag_length;
    if((plaintext==NULL)||(plaintext_capacity<needed)) return HHSM_ERR_BUFFER_TOO_SMALL;
    if(!hhpke_open_ex(ctx,aad,aad_length,ciphertext,ciphertext_length,plaintext))
    {
        if((plaintext!=NULL)&&(plaintext_capacity>0U)) hsecure_zero(plaintext,plaintext_capacity);
        return HHSM_ERR_AUTHENTICATION;
    }
    *plaintext_length=needed;
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_hpke_export(const hhpke_context_ex_t *ctx,
        const uint8_t *exporter_context,size_t exporter_context_length,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((ctx==NULL)||(output_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    size_t requested=*output_length;
    if(requested==0U) requested=output_capacity;
    *output_length=0U;
    if(requested==0U) return HHSM_ERR_INVALID_ARGUMENT;
    if((output==NULL)||(output_capacity<requested)) return HHSM_ERR_BUFFER_TOO_SMALL;
    if((exporter_context==NULL)&&(exporter_context_length>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    if(!hhpke_export_ex(ctx,exporter_context,exporter_context_length,output,requested))
    {
        hsecure_zero(output,output_capacity);
        return HHSM_ERR_INTERNAL;
    }
    *output_length=requested;
    return HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* 派生到新密钥对象                                                            */
/* ------------------------------------------------------------------------- */

hhsm_error_t hhsm_mech_derive_to_record(const hhsm_object_record_t *base_key,
        const hhsm_object_operation_request_t *request,
        const hhsm_object_template_t *derived_template,
        hhsm_object_record_t *out_record,uint64_t now_ms,
        const hhsm_services_t *services)
{
    if((base_key==NULL)||(request==NULL)||(derived_template==NULL)||(out_record==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(out_record,0,sizeof(*out_record));
    if(request->kind!=HHSM_OPERATION_KIND_DERIVE)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    bool has_parameters_field=(request->struct_size==0U)||
            ((size_t)request->struct_size>=offsetof(hhsm_object_operation_request_t,parameters)+sizeof(request->parameters));
    const hhsm_mechanism_params_t *provided=has_parameters_field?request->parameters:NULL;
    hhsm_mechanism_t mechanism=request->mechanism;
    if(mechanism==HHSM_MECH_NONE) mechanism=(provided!=NULL)?provided->mechanism:HHSM_MECH_NONE;
    if((mechanism==HHSM_MECH_NONE)||(!hhsm_mech_lookup_info(mechanism,NULL)))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    hhsm_error_t err=hhsm_object_check_usage(base_key,HHSM_OPERATION_KIND_DERIVE,mechanism);
    if(err!=HHSM_OK) return err;
    if(!hhsm_struct_size_ok(derived_template->struct_size,sizeof(hhsm_object_template_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((derived_template->object_class!=HHSM_OBJECT_CLASS_NONE)&&
            (derived_template->object_class!=HHSM_OBJECT_CLASS_SECRET_KEY))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((provided!=NULL)&&(!hhsm_struct_size_ok(provided->struct_size,sizeof(hhsm_mechanism_params_t))))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mechanism_info_t info;
    if(!hhsm_mech_lookup_info(mechanism,&info)) return HHSM_ERR_NOT_SUPPORTED;
    if((info.flags&HHSM_MECH_FLAG_KDF)!=0U)
    {
        if((provided==NULL)||(provided->output_length==0U))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
    }
    size_t max_material=HHSM_SOFT_MAX_OBJECT_BYTES;
    uint8_t *material=(uint8_t *)hhsm_mech_alloc(services,max_material);
    if(material==NULL) return HHSM_ERR_NO_MEMORY;
    memset(material,0,max_material);
    hhsm_object_operation_request_t local_request;
    memset(&local_request,0,sizeof(local_request));
    size_t request_copy_size=sizeof(local_request);
    if((request->struct_size!=0U)&&((size_t)request->struct_size<request_copy_size))
    {
        request_copy_size=(size_t)request->struct_size;
    }
    memcpy(&local_request,request,request_copy_size);
    local_request.struct_size=request->struct_size;
    local_request.output=material;
    local_request.output_capacity=max_material;
    size_t produced=0U;
    local_request.output_length=&produced;
    err=hhsm_mech_execute_once(base_key,&local_request,services);
    if(err!=HHSM_OK)
    {
        hhsm_mech_free(services,material,max_material);
        return err;
    }
    hhsm_object_record_t record;
    memset(&record,0,sizeof(record));
    record.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    record.flags=derived_template->flags;
    record.usage=derived_template->usage;
    record.algorithm=derived_template->algorithm;
    record.allowed_mechanism_count=derived_template->allowed_mechanism_count;
    memcpy(record.allowed_mechanisms,derived_template->allowed_mechanisms,sizeof(record.allowed_mechanisms));
    record.id_length=derived_template->id_length;
    if(record.id_length<=HHSM_OBJECT_ID_MAX) memcpy(record.id,derived_template->id,record.id_length);
    memcpy(record.label,derived_template->label,sizeof(record.label));
    if((produced==0U)||(produced>max_material))
    {
        err=HHSM_ERR_INVALID_ARGUMENT;
    }
    else
    {
        err=hhsm_object_normalize_record(&record,material,produced,false,now_ms);
        if(err==HHSM_OK)
        {
            err=hhsm_mech_validate_key(&record);
        }
        if(err==HHSM_OK)
        {
            *out_record=record;
        }
    }
    hsecure_zero(&record,sizeof(record));
    hhsm_mech_free(services,material,max_material);
    return err;
}
