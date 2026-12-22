/***************************************************************
 * Name:      hhsm_mech_stateful.c
 * Purpose:   实现LMS/HSS/XMSS有状态签名机制与原子状态辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_mechanism_internal.h"

#define HHSM_STATEFUL_TAG_PRIVATE   (1U)
#define HHSM_STATEFUL_TAG_PUBLIC    (2U)
#define HHSM_STATEFUL_TAG_PARAMS    (3U)

static const uint8_t hhsm_stateful_state_magic[8]={'H','H','S','M','S','S','0','1'};
#define HHSM_STATEFUL_HEADER_BYTES (8U+4U+4U+8U+8U+4U+4U+4U+4U)

#define HHSM_STATEFUL_LMS_DEFAULT   HLMS_LMS_TYPE_SHA256_M32_H5
#define HHSM_STATEFUL_OTS_DEFAULT   HLMS_LMOTS_TYPE_SHA256_N32_W8

static uint32_t hhsm_stateful_get_be32(const uint8_t *in)
{
    return ((uint32_t)in[0]<<24)|((uint32_t)in[1]<<16)|((uint32_t)in[2]<<8)|in[3];
}

static void hhsm_stateful_put_be32(uint8_t *out,uint32_t value)
{
    out[0]=(uint8_t)(value>>24);
    out[1]=(uint8_t)(value>>16);
    out[2]=(uint8_t)(value>>8);
    out[3]=(uint8_t)value;
}

static bool hhsm_stateful_lms_type_info(uint32_t type,size_t *n,uint32_t *h)
{
    switch(type)
    {
    case HLMS_LMS_TYPE_SHA256_M32_H5: *n=32; *h=5; return true;
    case HLMS_LMS_TYPE_SHA256_M32_H10: *n=32; *h=10; return true;
    case HLMS_LMS_TYPE_SHA256_M32_H15: *n=32; *h=15; return true;
    case HLMS_LMS_TYPE_SHA256_M32_H20: *n=32; *h=20; return true;
    case HLMS_LMS_TYPE_SHA256_M32_H25: *n=32; *h=25; return true;
    case HLMS_LMS_TYPE_SHA256_M24_H5: *n=24; *h=5; return true;
    case HLMS_LMS_TYPE_SHA256_M24_H10: *n=24; *h=10; return true;
    case HLMS_LMS_TYPE_SHA256_M24_H15: *n=24; *h=15; return true;
    case HLMS_LMS_TYPE_SHA256_M24_H20: *n=24; *h=20; return true;
    case HLMS_LMS_TYPE_SHA256_M24_H25: *n=24; *h=25; return true;
    case HLMS_LMS_TYPE_SHAKE_M32_H5: *n=32; *h=5; return true;
    case HLMS_LMS_TYPE_SHAKE_M32_H10: *n=32; *h=10; return true;
    case HLMS_LMS_TYPE_SHAKE_M32_H15: *n=32; *h=15; return true;
    case HLMS_LMS_TYPE_SHAKE_M32_H20: *n=32; *h=20; return true;
    case HLMS_LMS_TYPE_SHAKE_M32_H25: *n=32; *h=25; return true;
    case HLMS_LMS_TYPE_SHAKE_M24_H5: *n=24; *h=5; return true;
    case HLMS_LMS_TYPE_SHAKE_M24_H10: *n=24; *h=10; return true;
    case HLMS_LMS_TYPE_SHAKE_M24_H15: *n=24; *h=15; return true;
    case HLMS_LMS_TYPE_SHAKE_M24_H20: *n=24; *h=20; return true;
    case HLMS_LMS_TYPE_SHAKE_M24_H25: *n=24; *h=25; return true;
    default: return false;
    }
}

static bool hhsm_stateful_lms_params(uint32_t lms_type,uint32_t ots_type,hlms_params_t *out)
{
    if(out==NULL) return false;
    if(lms_type==0U) lms_type=HHSM_STATEFUL_LMS_DEFAULT;
    if(ots_type==0U) ots_type=HHSM_STATEFUL_OTS_DEFAULT;
    return hlms_params_init(out,lms_type,ots_type);
}

static bool hhsm_stateful_xmss_oid_normalize(uint32_t oid,uint32_t *out)
{
    if(oid==0U) oid=HXMSS_OID_SHA2_10_256;
    if(!hxmss_oid_is_supported(oid)) return false;
    if(out!=NULL) *out=oid;
    return true;
}

static bool hhsm_stateful_build_params_blob(hhsm_mechanism_t mechanism,
        const hhsm_mechanism_params_t *params,uint8_t *output,size_t capacity,size_t *output_length)
{
    if((output==NULL)||(output_length==NULL)) return false;
    *output_length=0U;
    if(mechanism==HHSM_MECH_LMS)
    {
        if(capacity<8U) return false;
        uint32_t lms_type=(params!=NULL)?params->lms_type:0U;
        uint32_t ots_type=(params!=NULL)?params->ots_type:0U;
        if(lms_type==0U) lms_type=HHSM_STATEFUL_LMS_DEFAULT;
        if(ots_type==0U) ots_type=HHSM_STATEFUL_OTS_DEFAULT;
        hlms_params_t p;
        if(!hlms_params_init(&p,lms_type,ots_type)) return false;
        hhsm_asym_put_u32_le(output,lms_type);
        hhsm_asym_put_u32_le(output+4,ots_type);
        *output_length=8U;
        return true;
    }
    if(mechanism==HHSM_MECH_HSS)
    {
        uint32_t levels=(params!=NULL)?params->hss_levels:0U;
        if(levels==0U) levels=2U;
        if((levels==0U)||(levels>HHSM_HSS_MAX_LEVELS)) return false;
        if(capacity<(4U+8U*levels)) return false;
        hhsm_asym_put_u32_le(output,levels);
        hlms_params_t level_params[HHSM_HSS_MAX_LEVELS];
        memset(level_params,0,sizeof(level_params));
        for(uint32_t i=0;i<levels;i++)
        {
            uint32_t lms_type=0U;
            uint32_t ots_type=0U;
            if(params!=NULL)
            {
                lms_type=params->hss_lms_types[i];
                ots_type=params->hss_ots_types[i];
                if((lms_type==0U)&&(ots_type==0U))
                {
                    lms_type=params->lms_type;
                    ots_type=params->ots_type;
                }
            }
            if(lms_type==0U) lms_type=HHSM_STATEFUL_LMS_DEFAULT;
            if(ots_type==0U) ots_type=HHSM_STATEFUL_OTS_DEFAULT;
            if(!hlms_params_init(&level_params[i],lms_type,ots_type)) return false;
            hhsm_asym_put_u32_le(output+4U+8U*i,lms_type);
            hhsm_asym_put_u32_le(output+8U+8U*i,ots_type);
        }
        hhss_params_t hss;
        if(!hhss_params_init(&hss,levels,level_params)) return false;
        *output_length=4U+8U*levels;
        return true;
    }
    if(mechanism==HHSM_MECH_XMSS)
    {
        if(capacity<4U) return false;
        uint32_t oid=(params!=NULL)?params->variant:0U;
        if(!hhsm_stateful_xmss_oid_normalize(oid,&oid)) return false;
        hhsm_asym_put_u32_le(output,oid);
        *output_length=4U;
        return true;
    }
    return false;
}

typedef struct hhsm_stateful_params
{
    hhsm_mechanism_t mechanism;
    uint32_t variant;
    hlms_params_t lms;
    hhss_params_t hss;
    uint32_t xmss_oid;
    size_t lms_n;
    uint32_t lms_h;
    size_t signature_size;
    size_t private_size;
    size_t public_size;
} hhsm_stateful_params_t;

static bool hhsm_stateful_decode_params(hhsm_mechanism_t mechanism,const uint8_t *blob,size_t length,
        hhsm_stateful_params_t *out)
{
    if((blob==NULL)||(out==NULL)) return false;
    memset(out,0,sizeof(*out));
    out->mechanism=mechanism;
    if(mechanism==HHSM_MECH_LMS)
    {
        if(length!=8U) return false;
        uint32_t lms_type=hhsm_asym_get_u32_le(blob);
        uint32_t ots_type=hhsm_asym_get_u32_le(blob+4);
        if(!hhsm_stateful_lms_params(lms_type,ots_type,&out->lms)) return false;
        if(!hhsm_stateful_lms_type_info(lms_type,&out->lms_n,&out->lms_h)) return false;
        out->variant=lms_type;
        out->signature_size=hlms_signature_size(&out->lms);
        out->private_size=hlms_private_key_size(&out->lms);
        out->public_size=hlms_public_key_size(&out->lms);
        return (out->signature_size>0U)&&(out->private_size>0U)&&(out->public_size>0U);
    }
    if(mechanism==HHSM_MECH_HSS)
    {
        if(length<4U) return false;
        uint32_t levels=hhsm_asym_get_u32_le(blob);
        if((levels==0U)||(levels>HHSM_HSS_MAX_LEVELS)||(length!=4U+8U*levels)) return false;
        hlms_params_t level_params[HHSM_HSS_MAX_LEVELS];
        memset(level_params,0,sizeof(level_params));
        for(uint32_t i=0;i<levels;i++)
        {
            uint32_t lms_type=hhsm_asym_get_u32_le(blob+4U+8U*i);
            uint32_t ots_type=hhsm_asym_get_u32_le(blob+8U+8U*i);
            if(!hhsm_stateful_lms_params(lms_type,ots_type,&level_params[i])) return false;
        }
        if(!hhss_params_init(&out->hss,levels,level_params)) return false;
        if(!hhsm_stateful_lms_type_info(level_params[levels-1U].lms_type,&out->lms_n,&out->lms_h)) return false;
        out->variant=levels;
        out->signature_size=hhss_signature_size(&out->hss);
        out->private_size=hhss_private_key_size(&out->hss);
        out->public_size=hhss_public_key_size(&out->hss);
        return (out->signature_size>0U)&&(out->private_size>0U)&&(out->public_size>0U);
    }
    if(mechanism==HHSM_MECH_XMSS)
    {
        if(length!=4U) return false;
        uint32_t oid=hhsm_asym_get_u32_le(blob);
        if(!hhsm_stateful_xmss_oid_normalize(oid,&oid)) return false;
        out->xmss_oid=oid;
        out->variant=oid;
        out->signature_size=hxmss_signature_size(oid);
        out->private_size=hxmss_private_key_size(oid);
        out->public_size=hxmss_public_key_size(oid);
        return (out->signature_size>0U)&&(out->private_size>0U)&&(out->public_size>0U);
    }
    return false;
}

static bool hhsm_stateful_get_leaf_offset(const hhsm_stateful_params_t *p,const uint8_t *priv,size_t priv_len,
        size_t *offset,uint32_t *leaf,uint32_t *max_leaves)
{
    if((p==NULL)||(priv==NULL)||(offset==NULL)||(leaf==NULL)||(max_leaves==NULL)) return false;
    if(p->mechanism==HHSM_MECH_LMS)
    {
        if(priv_len!=p->private_size) return false;
        size_t off=p->lms_n+16U;
        *offset=off;
        *leaf=hhsm_stateful_get_be32(priv+off);
        *max_leaves=(uint32_t)1U<<p->lms_h;
        return true;
    }
    if(p->mechanism==HHSM_MECH_HSS)
    {
        if(priv_len<4U) return false;
        uint32_t levels=hhsm_stateful_get_be32(priv);
        if((levels==0U)||(levels>HHSM_HSS_MAX_LEVELS)||(levels!=p->hss.levels)) return false;
        size_t pos=4U;
        size_t bottom_off=0U;
        size_t bottom_n=0U;
        uint32_t bottom_h=0U;
        for(uint32_t i=0;i<levels;i++)
        {
            if((pos+8U)>priv_len) return false;
            uint32_t lms_type=hhsm_stateful_get_be32(priv+pos);
            uint32_t ots_type=hhsm_stateful_get_be32(priv+pos+4U);
            if((lms_type!=p->hss.level[i].lms_type)||(ots_type!=p->hss.level[i].ots_type)) return false;
            size_t n=0U;
            uint32_t h=0U;
            if(!hhsm_stateful_lms_type_info(lms_type,&n,&h)) return false;
            if((pos+8U+n+16U+4U)>priv_len) return false;
            bottom_off=pos+8U+n+16U;
            bottom_n=n;
            bottom_h=h;
            pos+=8U+n+16U+4U;
        }
        (void)bottom_n;
        *offset=bottom_off;
        *leaf=hhsm_stateful_get_be32(priv+bottom_off);
        *max_leaves=(uint32_t)1U<<bottom_h;
        return true;
    }
    if(p->mechanism==HHSM_MECH_XMSS)
    {
        if(priv_len!=p->private_size) return false;
        if(hhsm_stateful_get_be32(priv)!=p->xmss_oid) return false;
        *offset=4U;
        *leaf=hhsm_stateful_get_be32(priv+4U);
        uint32_t h=0U;
        switch(p->xmss_oid)
        {
        case HXMSS_OID_SHA2_10_256:
        case HXMSS_OID_SHA2_10_512:
        case HXMSS_OID_SHAKE_10_256:
        case HXMSS_OID_SHAKE_10_512: h=10; break;
        case HXMSS_OID_SHA2_16_256:
        case HXMSS_OID_SHA2_16_512:
        case HXMSS_OID_SHAKE_16_256:
        case HXMSS_OID_SHAKE_16_512: h=16; break;
        case HXMSS_OID_SHA2_20_256:
        case HXMSS_OID_SHA2_20_512:
        case HXMSS_OID_SHAKE_20_256:
        case HXMSS_OID_SHAKE_20_512: h=20; break;
        default: return false;
        }
        *max_leaves=(uint32_t)1U<<h;
        return true;
    }
    return false;
}

static bool hhsm_stateful_derive_public(const hhsm_stateful_params_t *p,const uint8_t *priv,size_t priv_len,
        uint8_t *pub,size_t pub_cap,size_t *pub_len)
{
    if((p==NULL)||(priv==NULL)||(pub==NULL)||(pub_len==NULL)) return false;
    *pub_len=0U;
    if(pub_cap<p->public_size) return false;
    if(p->mechanism==HHSM_MECH_LMS)
    {
        if(priv_len!=p->private_size) return false;
        uint8_t tmp_priv[HLMS_MAX_HASH_BYTES+16U+4U];
        memset(tmp_priv,0,sizeof(tmp_priv));
        if(p->private_size>sizeof(tmp_priv)) return false;
        bool ok=hlms_keypair_derand(&p->lms,pub,p->public_size,tmp_priv,p->private_size,priv,priv+p->lms_n);
        hsecure_zero(tmp_priv,sizeof(tmp_priv));
        if(!ok) return false;
        *pub_len=p->public_size;
        return true;
    }
    if(p->mechanism==HHSM_MECH_HSS)
    {
        if((priv_len!=p->private_size)||(p->hss.levels==0U)) return false;
        size_t root_offset=4U;
        if((root_offset+8U+p->hss.level[0].lms_type)>priv_len) return false;
        uint32_t lms_type=hhsm_stateful_get_be32(priv+root_offset);
        uint32_t ots_type=hhsm_stateful_get_be32(priv+root_offset+4U);
        if((lms_type!=p->hss.level[0].lms_type)||(ots_type!=p->hss.level[0].ots_type)) return false;
        size_t n=0U;
        uint32_t h=0U;
        if(!hhsm_stateful_lms_type_info(lms_type,&n,&h)) return false;
        (void)h;
        const uint8_t *seed=priv+root_offset+8U;
        const uint8_t *identifier=seed+n;
        size_t root_pub_size=hlms_public_key_size(&p->hss.level[0]);
        if((root_pub_size==0U)||(p->public_size!=(4U+root_pub_size))) return false;
        uint8_t tmp_priv[HLMS_MAX_HASH_BYTES+16U+4U];
        memset(tmp_priv,0,sizeof(tmp_priv));
        if((n+16U+4U)>sizeof(tmp_priv)) return false;
        bool ok=hlms_keypair_derand(&p->hss.level[0],pub+4U,root_pub_size,
                tmp_priv,n+16U+4U,seed,identifier);
        hsecure_zero(tmp_priv,sizeof(tmp_priv));
        if(!ok) return false;
        hhsm_stateful_put_be32(pub,p->hss.levels);
        *pub_len=p->public_size;
        return true;
    }
    if(p->mechanism==HHSM_MECH_XMSS)
    {
        if(priv_len!=p->private_size) return false;
        size_t n=(p->public_size-4U)/2U;
        if(priv_len!=(8U+4U*n)) return false;
        memcpy(pub,priv,4U);
        memcpy(pub+4U,priv+8U+2U*n,2U*n);
        *pub_len=p->public_size;
        return true;
    }
    return false;
}

static bool hhsm_stateful_parse_blob(const uint8_t *data,size_t length,bool require_private,
        hhsm_mechanism_t mechanism,hhsm_asym_blob_t *blob,hhsm_stateful_params_t *params,
        const uint8_t **priv,size_t *priv_len,const uint8_t **pub,size_t *pub_len)
{
    if((data==NULL)||(blob==NULL)||(params==NULL)) return false;
    if((length<8U)||(data[0]!='H')||(data[1]!='H')||(data[2]!='S')||(data[3]!='K')||(data[4]!=1U)) return false;
    if(!hhsm_asym_blob_parse(data,length,blob)) return false;
    if(blob->algorithm!=(uint16_t)mechanism) return false;
    if(require_private)
    {
        if(blob->kind!=HHSM_ASYM_KIND_PRIVATE) return false;
    }
    else
    {
        if((blob->kind!=HHSM_ASYM_KIND_PUBLIC)&&(blob->kind!=HHSM_ASYM_KIND_PRIVATE)) return false;
    }
    const hhsm_asym_field_t *pf=hhsm_asym_field_find(blob,HHSM_STATEFUL_TAG_PARAMS);
    if((pf==NULL)||(pf->length==0U)) return false;
    if(!hhsm_stateful_decode_params(mechanism,pf->data,pf->length,params)) return false;
    const hhsm_asym_field_t *skf=hhsm_asym_field_find(blob,HHSM_STATEFUL_TAG_PRIVATE);
    const hhsm_asym_field_t *pkf=hhsm_asym_field_find(blob,HHSM_STATEFUL_TAG_PUBLIC);
    if(require_private&&(skf==NULL)) return false;
    if((blob->kind==HHSM_ASYM_KIND_PUBLIC)&&(pkf==NULL)) return false;
    if((blob->kind==HHSM_ASYM_KIND_PRIVATE)&&(skf==NULL)) return false;
    if((skf!=NULL)&&(skf->length!=params->private_size)) return false;
    if((pkf!=NULL)&&(pkf->length!=params->public_size)) return false;
    if(priv!=NULL) *priv=(skf!=NULL)?skf->data:NULL;
    if(priv_len!=NULL) *priv_len=(skf!=NULL)?skf->length:0U;
    if(pub!=NULL) *pub=(pkf!=NULL)?pkf->data:NULL;
    if(pub_len!=NULL) *pub_len=(pkf!=NULL)?pkf->length:0U;
    return true;
}

static bool hhsm_stateful_public_matches(const hhsm_stateful_params_t *p,const uint8_t *pub,size_t pub_len)
{
    if((p==NULL)||(pub==NULL)||(pub_len!=p->public_size)) return false;
    if(p->mechanism==HHSM_MECH_LMS)
    {
        if(pub_len<8U) return false;
        uint32_t lms_type=hhsm_stateful_get_be32(pub);
        uint32_t ots_type=hhsm_stateful_get_be32(pub+4U);
        return (lms_type==p->lms.lms_type)&&(ots_type==p->lms.ots_type);
    }
    if(p->mechanism==HHSM_MECH_HSS)
    {
        if(pub_len<12U) return false;
        if(hhsm_stateful_get_be32(pub)!=p->hss.levels) return false;
        uint32_t lms_type=hhsm_stateful_get_be32(pub+4U);
        uint32_t ots_type=hhsm_stateful_get_be32(pub+8U);
        return (lms_type==p->hss.level[0].lms_type)&&(ots_type==p->hss.level[0].ots_type);
    }
    if(p->mechanism==HHSM_MECH_XMSS)
    {
        if(pub_len<4U) return false;
        return hhsm_stateful_get_be32(pub)==p->xmss_oid;
    }
    return false;
}

static bool hhsm_stateful_private_embedded_params_match(const hhsm_stateful_params_t *p,
        const uint8_t *priv,size_t priv_len)
{
    if((p==NULL)||(priv==NULL)||(priv_len!=p->private_size)) return false;
    if(p->mechanism==HHSM_MECH_LMS)
    {
        return true;
    }
    if(p->mechanism==HHSM_MECH_HSS)
    {
        if(priv_len<4U) return false;
        uint32_t levels=hhsm_stateful_get_be32(priv);
        if((levels==0U)||(levels>HHSM_HSS_MAX_LEVELS)||(levels!=p->hss.levels)) return false;
        size_t pos=4U;
        for(uint32_t i=0;i<levels;i++)
        {
            if((pos+8U)>priv_len) return false;
            uint32_t lms_type=hhsm_stateful_get_be32(priv+pos);
            uint32_t ots_type=hhsm_stateful_get_be32(priv+pos+4U);
            if((lms_type!=p->hss.level[i].lms_type)||(ots_type!=p->hss.level[i].ots_type)) return false;
            size_t n=0U;
            uint32_t h=0U;
            if(!hhsm_stateful_lms_type_info(lms_type,&n,&h)) return false;
            (void)h;
            if((pos+8U+n+16U+4U)>priv_len) return false;
            pos+=8U+n+16U+4U;
        }
        return true;
    }
    if(p->mechanism==HHSM_MECH_XMSS)
    {
        if(priv_len<4U) return false;
        return (hhsm_stateful_get_be32(priv)==p->xmss_oid)&&
               (priv_len==hxmss_private_key_size(p->xmss_oid));
    }
    return false;
}

static bool hhsm_stateful_first_leaf(const hhsm_stateful_params_t *p,const uint8_t *priv,size_t priv_len,
        uint32_t *leaf,uint32_t *max_leaves)
{
    size_t offset=0U;
    return hhsm_stateful_get_leaf_offset(p,priv,priv_len,&offset,leaf,max_leaves);
}

static bool hhsm_stateful_inspect_record(const hhsm_object_record_t *record,bool require_private,
        hhsm_asym_blob_t *blob,hhsm_stateful_params_t *params,
        const uint8_t **params_blob,size_t *params_blob_length,
        const uint8_t **priv,size_t *priv_len,const uint8_t **pub,size_t *pub_len,
        uint32_t *leaf,uint32_t *max_leaves)
{
    if((record==NULL)||(params==NULL)) return false;
    if(!hhsm_stateful_parse_blob(record->material,record->material_length,require_private,
            record->algorithm,blob,params,priv,priv_len,pub,pub_len))
    {
        return false;
    }
    const hhsm_asym_field_t *pf=hhsm_asym_field_find(blob,HHSM_STATEFUL_TAG_PARAMS);
    if(pf==NULL) return false;
    if(params_blob!=NULL) *params_blob=pf->data;
    if(params_blob_length!=NULL) *params_blob_length=pf->length;
    const uint8_t *private_key=(priv!=NULL)?*priv:NULL;
    size_t private_length=(priv_len!=NULL)?*priv_len:0U;
    if(require_private)
    {
        if((private_key==NULL)||(!hhsm_stateful_private_embedded_params_match(params,private_key,private_length))) return false;
        if(!hhsm_stateful_first_leaf(params,private_key,private_length,leaf,max_leaves)) return false;
    }
    else
    {
        const uint8_t *public_key=(pub!=NULL)?*pub:NULL;
        size_t public_length=(pub_len!=NULL)?*pub_len:0U;
        if(public_key==NULL)
        {
            if((private_key==NULL)||(!hhsm_stateful_private_embedded_params_match(params,private_key,private_length))) return false;
        }
        else if(!hhsm_stateful_public_matches(params,public_key,public_length))
        {
            return false;
        }
        if(leaf!=NULL) *leaf=0U;
        if(max_leaves!=NULL) *max_leaves=0U;
    }
    return true;
}

static bool hhsm_stateful_params_from_raw_public(hhsm_mechanism_t mechanism,const uint8_t *material,size_t length,
        uint8_t *output,size_t capacity,size_t *output_length)
{
    if((material==NULL)||(output==NULL)||(output_length==NULL)) return false;
    *output_length=0U;
    if(mechanism==HHSM_MECH_LMS)
    {
        if(length<8U) return false;
        uint32_t lms_type=hhsm_stateful_get_be32(material);
        uint32_t ots_type=hhsm_stateful_get_be32(material+4U);
        hlms_params_t p;
        if(!hlms_params_init(&p,lms_type,ots_type)) return false;
        if(capacity<8U) return false;
        hhsm_asym_put_u32_le(output,lms_type);
        hhsm_asym_put_u32_le(output+4,ots_type);
        *output_length=8U;
        return true;
    }
    if(mechanism==HHSM_MECH_HSS)
    {
        if(length<12U) return false;
        uint32_t levels=hhsm_stateful_get_be32(material);
        if((levels==0U)||(levels>HHSM_HSS_MAX_LEVELS)) return false;
        uint32_t lms_type=hhsm_stateful_get_be32(material+4U);
        uint32_t ots_type=hhsm_stateful_get_be32(material+8U);
        hlms_params_t lp;
        if(!hlms_params_init(&lp,lms_type,ots_type)) return false;
        if(capacity<(4U+8U*levels)) return false;
        hhsm_asym_put_u32_le(output,levels);
        for(uint32_t i=0;i<levels;i++)
        {
            hhsm_asym_put_u32_le(output+4U+8U*i,lms_type);
            hhsm_asym_put_u32_le(output+8U+8U*i,ots_type);
        }
        *output_length=4U+8U*levels;
        return true;
    }
    if(mechanism==HHSM_MECH_XMSS)
    {
        if(length<4U) return false;
        uint32_t oid=hhsm_stateful_get_be32(material);
        if(!hxmss_oid_is_supported(oid)) return false;
        if(capacity<4U) return false;
        hhsm_asym_put_u32_le(output,oid);
        *output_length=4U;
        return true;
    }
    return false;
}

static bool hhsm_stateful_params_from_raw_private(hhsm_mechanism_t mechanism,
        const uint8_t *material,size_t length,const hhsm_mechanism_params_t *params,
        uint8_t *output,size_t capacity,size_t *output_length)
{
    if((material==NULL)||(output==NULL)||(output_length==NULL)) return false;
    *output_length=0U;
    if(mechanism==HHSM_MECH_LMS)
    {
        return hhsm_stateful_build_params_blob(mechanism,params,output,capacity,output_length);
    }
    if(mechanism==HHSM_MECH_HSS)
    {
        if((params!=NULL)&&((params->hss_levels!=0U)||(params->lms_type!=0U)||(params->ots_type!=0U)))
        {
            return hhsm_stateful_build_params_blob(mechanism,params,output,capacity,output_length);
        }
        if(length<4U) return false;
        uint32_t levels=hhsm_stateful_get_be32(material);
        if((levels==0U)||(levels>HHSM_HSS_MAX_LEVELS)) return false;
        if(capacity<(4U+8U*levels)) return false;
        hhsm_asym_put_u32_le(output,levels);
        size_t pos=4U;
        for(uint32_t i=0;i<levels;i++)
        {
            if((pos+8U)>length) return false;
            uint32_t lms_type=hhsm_stateful_get_be32(material+pos);
            uint32_t ots_type=hhsm_stateful_get_be32(material+pos+4U);
            hlms_params_t lp;
            if(!hlms_params_init(&lp,lms_type,ots_type)) return false;
            size_t n=0U;
            uint32_t h=0U;
            if(!hhsm_stateful_lms_type_info(lms_type,&n,&h)) return false;
            (void)h;
            if((pos+8U+n+16U+4U)>length) return false;
            hhsm_asym_put_u32_le(output+4U+8U*i,lms_type);
            hhsm_asym_put_u32_le(output+8U+8U*i,ots_type);
            pos+=8U+n+16U+4U;
        }
        *output_length=4U+8U*levels;
        return true;
    }
    if(mechanism==HHSM_MECH_XMSS)
    {
        uint32_t oid=(params!=NULL)?params->variant:0U;
        if(oid==0U)
        {
            if(length<4U) return false;
            oid=hhsm_stateful_get_be32(material);
        }
        if(!hxmss_oid_is_supported(oid)) return false;
        if((length<4U)||(hhsm_stateful_get_be32(material)!=oid)) return false;
        if(capacity<4U) return false;
        hhsm_asym_put_u32_le(output,oid);
        *output_length=4U;
        return true;
    }
    return false;
}

hhsm_error_t hhsm_mech_stateful_prepare_import(hhsm_object_class_t object_class,hhsm_mechanism_t algorithm,
        const uint8_t *material,size_t material_length,const hhsm_mechanism_params_t *params,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((material==NULL)||(output==NULL)||(output_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=0U;
    bool is_private=(object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY);
    bool is_public=(object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY);
    if((!is_private)&&(!is_public)) return HHSM_ERR_INVALID_ARGUMENT;
    if(!hhsm_mech_stateful_handles(algorithm)) return HHSM_ERR_NOT_SUPPORTED;
    uint8_t param_blob[4U+8U*HHSM_HSS_MAX_LEVELS];
    size_t param_len=0U;
    memset(param_blob,0,sizeof(param_blob));
    if(is_private && hhsm_asym_is_blob(material,material_length))
    {
        hhsm_asym_blob_t in_blob;
        hhsm_stateful_params_t in_params;
        const uint8_t *in_priv=NULL;
        const uint8_t *in_pub=NULL;
        const uint8_t *in_params_data=NULL;
        size_t in_priv_len=0U;
        size_t in_pub_len=0U;
        size_t in_params_len=0U;
        if(!hhsm_stateful_parse_blob(material,material_length,true,algorithm,&in_blob,&in_params,
                &in_priv,&in_priv_len,&in_pub,&in_pub_len))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        const hhsm_asym_field_t *in_params_field=hhsm_asym_field_find(&in_blob,HHSM_STATEFUL_TAG_PARAMS);
        if((in_params_field==NULL)||(in_priv==NULL)||(in_priv_len!=in_params.private_size))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        in_params_data=in_params_field->data;
        in_params_len=in_params_field->length;
        if(!hhsm_stateful_private_embedded_params_match(&in_params,in_priv,in_priv_len))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(params!=NULL)
        {
            if((algorithm==HHSM_MECH_XMSS)&&(params->variant!=0U)&&(params->variant!=in_params.variant))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if((algorithm==HHSM_MECH_LMS)&&
                    (((params->lms_type!=0U)&&(params->lms_type!=in_params.lms.lms_type))||
                     ((params->ots_type!=0U)&&(params->ots_type!=in_params.lms.ots_type))))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if((algorithm==HHSM_MECH_HSS)&&(params->hss_levels!=0U)&&(params->hss_levels!=in_params.hss.levels))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
        }
        uint8_t *derived_pub=(uint8_t *)hhsm_mech_alloc(NULL,in_params.public_size);
        if(derived_pub==NULL) return HHSM_ERR_NO_MEMORY;
        size_t derived_len=0U;
        bool ok=hhsm_stateful_derive_public(&in_params,in_priv,in_priv_len,derived_pub,
                in_params.public_size,&derived_len);
        if(ok&&(derived_len!=in_params.public_size)) ok=false;
        if(ok&&(in_pub!=NULL))
        {
            ok=(in_pub_len==in_params.public_size)&&
               hhsm_stateful_public_matches(&in_params,in_pub,in_pub_len)&&
               hhsm_constant_time_equal(derived_pub,in_pub,in_params.public_size);
        }
        hhsm_error_t blob_err=HHSM_OK;
        if(!ok)
        {
            blob_err=HHSM_ERR_INVALID_ARGUMENT;
        }
        else
        {
            hhsm_asym_field_t fields[3];
            memset(fields,0,sizeof(fields));
            fields[0].tag=HHSM_STATEFUL_TAG_PRIVATE;
            fields[0].data=in_priv;
            fields[0].length=in_priv_len;
            fields[1].tag=HHSM_STATEFUL_TAG_PUBLIC;
            fields[1].data=derived_pub;
            fields[1].length=derived_len;
            fields[2].tag=HHSM_STATEFUL_TAG_PARAMS;
            fields[2].data=in_params_data;
            fields[2].length=in_params_len;
            if(!hhsm_asym_blob_build(HHSM_ASYM_KIND_PRIVATE,(uint16_t)algorithm,fields,3U,
                    output,output_capacity,output_length))
            {
                blob_err=HHSM_ERR_BUFFER_TOO_SMALL;
            }
        }
        hsecure_zero(derived_pub,in_params.public_size);
        hhsm_mech_free(NULL,derived_pub,in_params.public_size);
        return blob_err;
    }
    if(is_private)
    {
        if(!hhsm_stateful_params_from_raw_private(algorithm,material,material_length,params,
                param_blob,sizeof(param_blob),&param_len))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
    }
    else
    {
        if(!hhsm_stateful_params_from_raw_public(algorithm,material,material_length,
                param_blob,sizeof(param_blob),&param_len))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(params!=NULL)
        {
            if((algorithm==HHSM_MECH_XMSS)&&(params->variant!=0U)&&
                    (params->variant!=hhsm_asym_get_u32_le(param_blob)))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if(algorithm==HHSM_MECH_LMS)
            {
                if(((params->lms_type!=0U)&&(params->lms_type!=hhsm_asym_get_u32_le(param_blob)))||
                   ((params->ots_type!=0U)&&(params->ots_type!=hhsm_asym_get_u32_le(param_blob+4U))))
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
            }
            if(algorithm==HHSM_MECH_HSS)
            {
                uint32_t levels=hhsm_asym_get_u32_le(param_blob);
                if((params->hss_levels!=0U)&&(params->hss_levels!=levels))
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
                uint32_t plms=0U;
                uint32_t poms=0U;
                if(params->hss_levels!=0U) { plms=params->hss_lms_types[0]; poms=params->hss_ots_types[0]; }
                else { plms=params->lms_type; poms=params->ots_type; }
                if(((plms!=0U)&&(plms!=hhsm_asym_get_u32_le(param_blob+4U)))||
                   ((poms!=0U)&&(poms!=hhsm_asym_get_u32_le(param_blob+8U))))
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
            }
        }
    }
    hhsm_stateful_params_t p;
    if(!hhsm_stateful_decode_params(algorithm,param_blob,param_len,&p)) return HHSM_ERR_INVALID_ARGUMENT;
    if(is_private)
    {
        if(material_length!=p.private_size) return HHSM_ERR_INVALID_ARGUMENT;
        if(!hhsm_stateful_private_embedded_params_match(&p,material,material_length)) return HHSM_ERR_INVALID_ARGUMENT;
        uint8_t *pub=(uint8_t *)hhsm_mech_alloc(NULL,p.public_size);
        if(pub==NULL) return HHSM_ERR_NO_MEMORY;
        size_t pub_len=0U;
        hhsm_error_t err=HHSM_OK;
        if(!hhsm_stateful_derive_public(&p,material,material_length,pub,p.public_size,&pub_len))
        {
            err=HHSM_ERR_INVALID_ARGUMENT;
        }
        if(err==HHSM_OK)
        {
            hhsm_asym_field_t fields[3];
            memset(fields,0,sizeof(fields));
            fields[0].tag=HHSM_STATEFUL_TAG_PRIVATE; fields[0].data=material; fields[0].length=material_length;
            fields[1].tag=HHSM_STATEFUL_TAG_PUBLIC; fields[1].data=pub; fields[1].length=pub_len;
            fields[2].tag=HHSM_STATEFUL_TAG_PARAMS; fields[2].data=param_blob; fields[2].length=param_len;
            if(!hhsm_asym_blob_build(HHSM_ASYM_KIND_PRIVATE,(uint16_t)algorithm,fields,3U,
                    output,output_capacity,output_length))
            {
                err=HHSM_ERR_BUFFER_TOO_SMALL;
            }
        }
        hsecure_zero(pub,p.public_size);
        hhsm_mech_free(NULL,pub,p.public_size);
        return err;
    }
    if(material_length!=p.public_size) return HHSM_ERR_INVALID_ARGUMENT;
    if(!hhsm_stateful_public_matches(&p,material,material_length)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_asym_field_t fields[2];
    memset(fields,0,sizeof(fields));
    fields[0].tag=HHSM_STATEFUL_TAG_PUBLIC; fields[0].data=material; fields[0].length=material_length;
    fields[1].tag=HHSM_STATEFUL_TAG_PARAMS; fields[1].data=param_blob; fields[1].length=param_len;
    if(!hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)algorithm,fields,2U,
            output,output_capacity,output_length))
    {
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_stateful_build_private_blob(hhsm_object_record_t *record,hhsm_mechanism_t mechanism,
        const uint8_t *param_blob,size_t param_len,const uint8_t *priv,size_t priv_len,
        const uint8_t *pub,size_t pub_len)
{
    hhsm_asym_field_t fields[3];
    memset(fields,0,sizeof(fields));
    fields[0].tag=HHSM_STATEFUL_TAG_PRIVATE; fields[0].data=priv; fields[0].length=priv_len;
    fields[1].tag=HHSM_STATEFUL_TAG_PUBLIC; fields[1].data=pub; fields[1].length=pub_len;
    fields[2].tag=HHSM_STATEFUL_TAG_PARAMS; fields[2].data=param_blob; fields[2].length=param_len;
    size_t built=0U;
    if(!hhsm_asym_blob_build(HHSM_ASYM_KIND_PRIVATE,(uint16_t)mechanism,fields,3U,
            record->material,sizeof(record->material),&built))
    {
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    record->material_length=built;
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_stateful_generate_key(hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const hhsm_services_t *services)
{
    if((record==NULL)||(record->object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t param_blob[4U+8U*HHSM_HSS_MAX_LEVELS];
    size_t param_len=0U;
    memset(param_blob,0,sizeof(param_blob));
    if(!hhsm_stateful_build_params_blob(record->algorithm,params,param_blob,sizeof(param_blob),&param_len))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_stateful_params_t p;
    if(!hhsm_stateful_decode_params(record->algorithm,param_blob,param_len,&p)) return HHSM_ERR_INVALID_ARGUMENT;
    if((p.private_size>HHSM_SOFT_MAX_OBJECT_BYTES)||(p.public_size>HHSM_SOFT_MAX_OBJECT_BYTES))
    {
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    uint8_t *priv=(uint8_t *)hhsm_mech_alloc(services,p.private_size);
    uint8_t *pub=(uint8_t *)hhsm_mech_alloc(services,p.public_size);
    if((priv==NULL)||(pub==NULL))
    {
        hhsm_mech_free(services,priv,p.private_size);
        hhsm_mech_free(services,pub,p.public_size);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(priv,0,p.private_size);
    memset(pub,0,p.public_size);
    hhsm_error_t err=HHSM_OK;
    bool deterministic=(params!=NULL)&&
        (((params->flags&HHSM_PARAM_FLAG_DETERMINISTIC)!=0U)||(params->seed!=NULL)||(params->seed_length>0U));
    if(p.mechanism==HHSM_MECH_LMS)
    {
        if(deterministic)
        {
            size_t seed_len=p.lms_n+16U;
            if((params==NULL)||(params->seed==NULL)||(params->seed_length!=seed_len))
            {
                err=HHSM_ERR_INVALID_ARGUMENT;
            }
            else if(!hlms_keypair_derand(&p.lms,pub,p.public_size,priv,p.private_size,
                    params->seed,params->seed+seed_len-16U))
            {
                err=HHSM_ERR_INTERNAL;
            }
        }
        else if(!hlms_keypair(&p.lms,pub,p.public_size,priv,p.private_size))
        {
            err=HHSM_ERR_INTERNAL;
        }
    }
    else if(p.mechanism==HHSM_MECH_HSS)
    {
        if(deterministic)
        {
            err=HHSM_ERR_NOT_SUPPORTED;
        }
        else if(!hhss_keypair(&p.hss,pub,p.public_size,priv,p.private_size))
        {
            err=HHSM_ERR_INTERNAL;
        }
    }
    else if(p.mechanism==HHSM_MECH_XMSS)
    {
        if(deterministic)
        {
            size_t n=(p.public_size-4U)/2U;
            if((params==NULL)||(params->seed==NULL)||(params->seed_length!=3U*n))
            {
                err=HHSM_ERR_INVALID_ARGUMENT;
            }
            else if(!hxmss_keypair_derand(p.xmss_oid,pub,p.public_size,priv,p.private_size,params->seed))
            {
                err=HHSM_ERR_INTERNAL;
            }
        }
        else if(!hxmss_keypair(p.xmss_oid,pub,p.public_size,priv,p.private_size))
        {
            err=HHSM_ERR_INTERNAL;
        }
    }
    else
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    if(err==HHSM_OK)
    {
        err=hhsm_stateful_build_private_blob(record,p.mechanism,param_blob,param_len,
                priv,p.private_size,pub,p.public_size);
    }
    hsecure_zero(priv,p.private_size);
    hsecure_zero(pub,p.public_size);
    hhsm_mech_free(services,priv,p.private_size);
    hhsm_mech_free(services,pub,p.public_size);
    if(err!=HHSM_OK)
    {
        hsecure_zero(record->material,sizeof(record->material));
        record->material_length=0U;
    }
    return err;
}

hhsm_error_t hhsm_mech_stateful_validate_key(const hhsm_object_record_t *record)
{
    if(record==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    bool is_private=(record->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY);
    bool is_public=(record->object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY);
    if((!is_private)&&(!is_public)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_asym_blob_t blob;
    hhsm_stateful_params_t params;
    const uint8_t *priv=NULL;
    const uint8_t *pub=NULL;
    size_t priv_len=0U,pub_len=0U;
    uint32_t leaf=0U,max_leaves=0U;
    if(!hhsm_stateful_inspect_record(record,is_private,&blob,&params,NULL,NULL,
            &priv,&priv_len,&pub,&pub_len,&leaf,&max_leaves))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(is_private)
    {
        if((blob.kind!=HHSM_ASYM_KIND_PRIVATE)||(priv==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
        if(!hhsm_stateful_private_embedded_params_match(&params,priv,priv_len)) return HHSM_ERR_INVALID_ARGUMENT;
        if(leaf>=max_leaves) return HHSM_ERR_INVALID_STATE;
        if((pub!=NULL)&&(!hhsm_stateful_public_matches(&params,pub,pub_len)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        uint8_t *derived=(uint8_t *)hhsm_mech_alloc(NULL,params.public_size);
        if(derived==NULL) return HHSM_ERR_NO_MEMORY;
        size_t derived_len=0U;
        bool ok=hhsm_stateful_derive_public(&params,priv,priv_len,derived,params.public_size,&derived_len);
        if(ok&&(derived_len!=params.public_size))
        {
            ok=false;
        }
        if(ok&&(pub!=NULL))
        {
            ok=(pub_len==params.public_size)&&
               hhsm_constant_time_equal(derived,pub,params.public_size);
        }
        hsecure_zero(derived,params.public_size);
        hhsm_mech_free(NULL,derived,params.public_size);
        if(!ok) return HHSM_ERR_INVALID_ARGUMENT;
        return HHSM_OK;
    }
    if((blob.kind!=HHSM_ASYM_KIND_PUBLIC)||(pub==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    if(!hhsm_stateful_public_matches(&params,pub,pub_len)) return HHSM_ERR_INVALID_ARGUMENT;
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_stateful_export_public_key(const hhsm_object_record_t *record,
        uint8_t *output,size_t output_capacity,size_t *output_length,const hhsm_services_t *services)
{
    if((record==NULL)||(output_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=0U;
    if(record->object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY) return HHSM_ERR_POLICY;
    hhsm_asym_blob_t blob;
    hhsm_stateful_params_t params;
    const uint8_t *param_blob=NULL;
    size_t param_len=0U;
    const uint8_t *priv=NULL;
    const uint8_t *pub=NULL;
    size_t priv_len=0U,pub_len=0U;
    uint32_t leaf=0U,max_leaves=0U;
    if(!hhsm_stateful_inspect_record(record,true,&blob,&params,&param_blob,&param_len,
            &priv,&priv_len,&pub,&pub_len,&leaf,&max_leaves))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    (void)leaf;
    (void)max_leaves;
    (void)pub;
    (void)pub_len;
    uint8_t *derived=(uint8_t *)hhsm_mech_alloc(services,params.public_size);
    if(derived==NULL) return HHSM_ERR_NO_MEMORY;
    size_t pub_size=0U;
    if(!hhsm_stateful_derive_public(&params,priv,priv_len,derived,params.public_size,&pub_size) ||
            pub_size!=params.public_size)
    {
        hsecure_zero(derived,params.public_size);
        hhsm_mech_free(services,derived,params.public_size);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    const uint8_t *pub_data=derived;
    hhsm_asym_field_t fields[2];
    memset(fields,0,sizeof(fields));
    fields[0].tag=HHSM_STATEFUL_TAG_PUBLIC; fields[0].data=pub_data; fields[0].length=pub_size;
    fields[1].tag=HHSM_STATEFUL_TAG_PARAMS; fields[1].data=param_blob; fields[1].length=param_len;
    size_t needed=hhsm_asym_blob_size(fields,2U);
    hhsm_error_t err=HHSM_OK;
    if((output==NULL)||(output_capacity<needed))
    {
        *output_length=needed;
        err=HHSM_ERR_BUFFER_TOO_SMALL;
    }
    else if(!hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)record->algorithm,fields,2U,
            output,output_capacity,output_length))
    {
        err=HHSM_ERR_BUFFER_TOO_SMALL;
    }
    if(derived!=NULL)
    {
        hsecure_zero(derived,params.public_size);
        hhsm_mech_free(services,derived,params.public_size);
    }
    return err;
}

bool hhsm_mech_stateful_handles(hhsm_mechanism_t mechanism)
{
    return (mechanism==HHSM_MECH_LMS)||(mechanism==HHSM_MECH_HSS)||(mechanism==HHSM_MECH_XMSS);
}

bool hhsm_mech_is_stateful(hhsm_mechanism_t mechanism)
{
    return hhsm_mech_stateful_handles(mechanism);
}

bool hhsm_mech_is_post_quantum(hhsm_mechanism_t mechanism)
{
    switch(mechanism)
    {
    case HHSM_MECH_ML_KEM:
    case HHSM_MECH_FRODO_KEM:
    case HHSM_MECH_SNTRUP_KEM:
    case HHSM_MECH_HYBRID_KEM:
    case HHSM_MECH_ML_DSA:
    case HHSM_MECH_SLH_DSA:
    case HHSM_MECH_FALCON:
    case HHSM_MECH_LMS:
    case HHSM_MECH_HSS:
    case HHSM_MECH_XMSS:
        return true;
    default:
        return false;
    }
}

/* ---- stateful verify operation (stateless verification path) ---- */
hhsm_error_t hhsm_mech_stateful_init(hhsm_mech_context_t *ctx)
{
    if((ctx==NULL)||(ctx->mechanism==HHSM_MECH_NONE)) return HHSM_ERR_INVALID_ARGUMENT;
    if(!hhsm_mech_stateful_handles(ctx->mechanism)) return HHSM_ERR_NOT_SUPPORTED;
    if(ctx->kind==HHSM_OPERATION_KIND_SIGN)
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    if(ctx->kind!=HHSM_OPERATION_KIND_VERIFY)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_asym_blob_t blob;
    hhsm_stateful_params_t params;
    const uint8_t *pub=NULL;
    size_t pub_len=0U;
    if(!hhsm_stateful_parse_blob(ctx->key,ctx->key_length,false,ctx->mechanism,
            &blob,&params,NULL,NULL,&pub,&pub_len))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((ctx->params.variant!=0U)&&(ctx->params.variant!=params.variant))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((pub==NULL)||(!hhsm_stateful_public_matches(&params,pub,pub_len)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_stateful_update(hhsm_mech_context_t *ctx,const uint8_t *input,size_t input_length,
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

hhsm_error_t hhsm_mech_stateful_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t output_capacity,size_t *outlen)
{
    (void)output;
    (void)output_capacity;
    if((ctx==NULL)||(outlen==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *outlen=0U;
    if(ctx->kind!=HHSM_OPERATION_KIND_VERIFY) return HHSM_ERR_NOT_SUPPORTED;
    hhsm_asym_blob_t blob;
    hhsm_stateful_params_t params;
    const uint8_t *pub=NULL;
    size_t pub_len=0U;
    if(!hhsm_stateful_parse_blob(ctx->key,ctx->key_length,false,ctx->mechanism,
            &blob,&params,NULL,NULL,&pub,&pub_len))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((pub==NULL)||(!hhsm_stateful_public_matches(&params,pub,pub_len))) return HHSM_ERR_INVALID_ARGUMENT;
    if((ctx->params.tag==NULL)||(ctx->params.tag_length!=params.signature_size))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    const uint8_t *message=(ctx->input!=NULL)?ctx->input:(const uint8_t *)"";
    bool ok=false;
    if(ctx->mechanism==HHSM_MECH_LMS)
    {
        ok=hlms_verify(ctx->params.tag,ctx->params.tag_length,message,ctx->input_length,pub,pub_len);
    }
    else if(ctx->mechanism==HHSM_MECH_HSS)
    {
        ok=hhss_verify(ctx->params.tag,ctx->params.tag_length,message,ctx->input_length,pub,pub_len);
    }
    else if(ctx->mechanism==HHSM_MECH_XMSS)
    {
        ok=hxmss_verify(ctx->params.tag,ctx->params.tag_length,message,ctx->input_length,pub,pub_len);
    }
    return ok?HHSM_OK:HHSM_ERR_AUTHENTICATION;
}

/* ---- stateful signature state helpers ---- */
static void hhsm_stateful_put_u64_le(uint8_t *out,uint64_t value)
{
    hhsm_put_u64_le(out,value);
}

static bool hhsm_stateful_parse_header(const uint8_t *data,size_t length,
        hhsm_mechanism_t *mechanism,uint64_t *object_id,uint64_t *count,
        uint32_t *leaf,uint32_t *max_leaves,const uint8_t **params_blob,size_t *params_len,
        const uint8_t **key,size_t *key_len)
{
    if((data==NULL)||(length<HHSM_STATEFUL_HEADER_BYTES)) return false;
    if(memcmp(data,hhsm_stateful_state_magic,8U)!=0) return false;
    size_t offset=8U;
    uint32_t mech=hhsm_asym_get_u32_le(data+offset); offset+=4U;
    uint32_t variant=hhsm_asym_get_u32_le(data+offset); offset+=4U;
    (void)variant;
    uint64_t oid=hhsm_get_u64_le(data+offset); offset+=8U;
    uint64_t sig_count=hhsm_get_u64_le(data+offset); offset+=8U;
    uint32_t leaf_value=hhsm_asym_get_u32_le(data+offset); offset+=4U;
    uint32_t max_value=hhsm_asym_get_u32_le(data+offset); offset+=4U;
    uint32_t p_len=hhsm_asym_get_u32_le(data+offset); offset+=4U;
    uint32_t k_len=hhsm_asym_get_u32_le(data+offset); offset+=4U;
    if((p_len>(length-offset))||(k_len>(length-offset-p_len))) return false;
    if((offset+p_len+k_len)!=length) return false;
    if((p_len==0U)||(k_len==0U)||(max_value==0U)||(leaf_value>max_value)) return false;
    if(mechanism!=NULL) *mechanism=(hhsm_mechanism_t)mech;
    if(object_id!=NULL) *object_id=oid;
    if(count!=NULL) *count=sig_count;
    if(leaf!=NULL) *leaf=leaf_value;
    if(max_leaves!=NULL) *max_leaves=max_value;
    if(params_blob!=NULL) *params_blob=data+offset;
    if(params_len!=NULL) *params_len=p_len;
    if(key!=NULL) *key=data+offset+p_len;
    if(key_len!=NULL) *key_len=k_len;
    return true;
}

static bool hhsm_stateful_keys_match(const uint8_t *a,const uint8_t *b,size_t length,
        size_t leaf_offset)
{
    for(size_t i=0;i<length;i++)
    {
        if((i>=leaf_offset)&&(i<(leaf_offset+4U))) continue;
        if(a[i]!=b[i]) return false;
    }
    return true;
}

static hhsm_error_t hhsm_stateful_resolve_state_internal(const hhsm_object_record_t *record,
        uint64_t object_id,uint64_t state_generation,const uint8_t *state_data,size_t state_length,
        hhsm_stateful_params_t *params,const uint8_t **params_blob,size_t *params_len,
        const uint8_t *record_priv,size_t record_priv_len,
        const uint8_t **active_priv,size_t *active_priv_len,
        uint32_t *leaf,uint32_t *max_leaves,
        const uint8_t **state_key_ptr,uint64_t *state_count)
{
    if((record==NULL)||(params==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    size_t leaf_offset=0U;
    uint32_t record_leaf=0U,record_max=0U;
    if(!hhsm_stateful_get_leaf_offset(params,record_priv,record_priv_len,
            &leaf_offset,&record_leaf,&record_max))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(state_length==0U)
    {
        if(state_generation!=0U) return HHSM_ERR_ROLLBACK;
        *active_priv=record_priv;
        *active_priv_len=record_priv_len;
        *leaf=record_leaf;
        *max_leaves=record_max;
        if(state_key_ptr!=NULL) *state_key_ptr=NULL;
        if(state_count!=NULL) *state_count=0U;
        return HHSM_OK;
    }
    if(state_generation==0U) return HHSM_ERR_INTEGRITY;
    if(state_data==NULL) return HHSM_ERR_INTEGRITY;
    hhsm_mechanism_t hmech=HHSM_MECH_NONE;
    uint64_t hid=0U,hcount=0U;
    uint32_t hleaf=0U,hmax=0U;
    const uint8_t *hp=NULL;
    size_t hp_len=0U,hk_len=0U;
    const uint8_t *hk=NULL;
    if(!hhsm_stateful_parse_header(state_data,state_length,&hmech,&hid,&hcount,
            &hleaf,&hmax,&hp,&hp_len,&hk,&hk_len))
    {
        return HHSM_ERR_INTEGRITY;
    }
    if((hmech!=record->algorithm)||(hid!=object_id)) return HHSM_ERR_INTEGRITY;
    if((params_blob!=NULL)&&((hp==NULL)||(hp_len!=*params_len)||(memcmp(hp,*params_blob,hp_len)!=0)))
    {
        return HHSM_ERR_INTEGRITY;
    }
    if((hk_len!=record_priv_len)||(hmax!=record_max)) return HHSM_ERR_INTEGRITY;
    if(hcount!=state_generation)
    {
        return (hcount<state_generation)?HHSM_ERR_ROLLBACK:HHSM_ERR_INTEGRITY;
    }
    size_t state_leaf_offset=0U;
    uint32_t state_leaf=0U,state_max=0U;
    if(!hhsm_stateful_get_leaf_offset(params,hk,hk_len,&state_leaf_offset,&state_leaf,&state_max))
    {
        return HHSM_ERR_INTEGRITY;
    }
    if((state_leaf!=hleaf)||(state_max!=hmax)) return HHSM_ERR_INTEGRITY;
    /* 叶节点耗尽后hcrypto可能已清零私钥秘密字段，此时仅校验头与索引 */
    if((state_leaf<state_max)&&(!hhsm_stateful_keys_match(record_priv,hk,record_priv_len,leaf_offset)))
    {
        return HHSM_ERR_INTEGRITY;
    }
    *active_priv=hk;
    *active_priv_len=hk_len;
    *leaf=state_leaf;
    *max_leaves=state_max;
    if(state_key_ptr!=NULL) *state_key_ptr=hk;
    if(state_count!=NULL) *state_count=hcount;
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_stateful_check_state(const hhsm_object_record_t *record,
        uint64_t object_id,uint64_t state_generation,const uint8_t *state_data,size_t state_length,
        hhsm_stateful_signature_info_t *info)
{
    if((record==NULL)||(info==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_asym_blob_t blob;
    hhsm_stateful_params_t params;
    const uint8_t *param_blob=NULL;
    size_t param_len=0U;
    const uint8_t *priv=NULL;
    const uint8_t *pub=NULL;
    size_t priv_len=0U,pub_len=0U;
    uint32_t rec_leaf=0U,rec_max=0U;
    if(!hhsm_stateful_inspect_record(record,true,&blob,&params,&param_blob,&param_len,
            &priv,&priv_len,&pub,&pub_len,&rec_leaf,&rec_max))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    (void)pub;
    (void)pub_len;
    const uint8_t *active=NULL;
    size_t active_len=0U;
    uint32_t leaf=0U,max_leaves=0U;
    uint64_t count=0U;
    hhsm_error_t err=hhsm_stateful_resolve_state_internal(record,object_id,state_generation,
            state_data,state_length,&params,&param_blob,&param_len,priv,priv_len,
            &active,&active_len,&leaf,&max_leaves,NULL,&count);
    if(err!=HHSM_OK) return err;
    (void)active;
    (void)active_len;
    (void)rec_leaf;
    (void)rec_max;
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    info->mechanism=record->algorithm;
    info->variant=params.variant;
    info->leaf_index=leaf;
    info->max_leaves=max_leaves;
    info->state_generation=count;
    info->exhausted=(leaf>=max_leaves);
    info->failed=record->stateful_failed;
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_stateful_sign_core(const hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const uint8_t *message,size_t message_length,
        uint64_t state_generation,const uint8_t *state_data,size_t state_length,
        uint8_t *signature,size_t signature_capacity,size_t *signature_length,
        uint8_t *new_state,size_t new_state_capacity,size_t *new_state_length)
{
    if((record==NULL)||(signature_length==NULL)||(new_state_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *signature_length=0U;
    *new_state_length=0U;
    if(record->stateful_failed) return HHSM_ERR_INVALID_STATE;
    if(record->object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY) return HHSM_ERR_POLICY;
    hhsm_asym_blob_t blob;
    hhsm_stateful_params_t p;
    const uint8_t *param_blob=NULL;
    size_t param_len=0U;
    const uint8_t *record_priv=NULL;
    const uint8_t *pub=NULL;
    size_t record_priv_len=0U,pub_len=0U;
    uint32_t rec_leaf=0U,rec_max=0U;
    if(!hhsm_stateful_inspect_record(record,true,&blob,&p,&param_blob,&param_len,
            &record_priv,&record_priv_len,&pub,&pub_len,&rec_leaf,&rec_max))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    (void)pub;
    (void)pub_len;
    (void)rec_leaf;
    (void)rec_max;
    if(params!=NULL)
    {
        uint8_t requested[4U+8U*HHSM_HSS_MAX_LEVELS];
        size_t requested_len=0U;
        memset(requested,0,sizeof(requested));
        if((params->variant!=0U)&&(p.mechanism==HHSM_MECH_XMSS))
        {
            if(params->variant!=p.variant) return HHSM_ERR_INVALID_ARGUMENT;
        }
        if((p.mechanism==HHSM_MECH_LMS)||(p.mechanism==HHSM_MECH_HSS))
        {
            const hhsm_mechanism_params_t *pp=params;
            bool any=(params->lms_type!=0U)||(params->ots_type!=0U)||(params->hss_levels!=0U);
            if(!any)
            {
                for(size_t i=0;i<HHSM_HSS_MAX_LEVELS;i++)
                {
                    if((params->hss_lms_types[i]!=0U)||(params->hss_ots_types[i]!=0U)) any=true;
                }
            }
            if(any)
            {
                if(!hhsm_stateful_build_params_blob(p.mechanism,pp,requested,sizeof(requested),&requested_len) ||
                   (requested_len!=param_len) || (memcmp(requested,param_blob,param_len)!=0))
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
            }
        }
    }
    const uint8_t *active=NULL;
    size_t active_len=0U;
    uint32_t leaf=0U,max_leaves=0U;
    uint64_t count=0U;
    hhsm_error_t err=hhsm_stateful_resolve_state_internal(record,record->object_id,state_generation,
            state_data,state_length,&p,&param_blob,&param_len,record_priv,record_priv_len,
            &active,&active_len,&leaf,&max_leaves,NULL,&count);
    if(err!=HHSM_OK) return err;
    if(leaf>=max_leaves) return HHSM_ERR_INVALID_STATE;
    if(state_generation==UINT64_MAX) return HHSM_ERR_INTERNAL;
    if((signature==NULL)||(signature_capacity<p.signature_size))
    {
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    if((new_state==NULL)||(new_state_capacity<(HHSM_STATEFUL_HEADER_BYTES+param_len+active_len)))
    {
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    uint8_t *key_copy=(uint8_t *)hhsm_mech_alloc(NULL,active_len);
    if(key_copy==NULL) return HHSM_ERR_NO_MEMORY;
    memcpy(key_copy,active,active_len);
    const uint8_t *msg=(message!=NULL)?message:(const uint8_t *)"";
    bool ok=false;
    if(p.mechanism==HHSM_MECH_LMS)
    {
        bool deterministic=(params!=NULL)&&
            (((params->flags&HHSM_PARAM_FLAG_DETERMINISTIC)!=0U)||
             (params->randomizer!=NULL)||(params->randomizer_length>0U));
        if(deterministic)
        {
            if((params->randomizer==NULL)||(params->randomizer_length!=p.lms_n))
            {
                hsecure_zero(key_copy,active_len);
                hhsm_mech_free(NULL,key_copy,active_len);
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            ok=hlms_sign_derand(&p.lms,signature,p.signature_size,msg,message_length,
                    key_copy,active_len,params->randomizer);
        }
        else
        {
            ok=hlms_sign(&p.lms,signature,p.signature_size,msg,message_length,key_copy,active_len);
        }
    }
    else if(p.mechanism==HHSM_MECH_HSS)
    {
        bool deterministic=(params!=NULL)&&
            (((params->flags&HHSM_PARAM_FLAG_DETERMINISTIC)!=0U)||
             (params->randomizer!=NULL)||(params->randomizer_length>0U));
        if(deterministic)
        {
            hsecure_zero(key_copy,active_len);
            hhsm_mech_free(NULL,key_copy,active_len);
            return HHSM_ERR_NOT_SUPPORTED;
        }
        ok=hhss_sign(signature,p.signature_size,msg,message_length,key_copy,active_len);
    }
    else if(p.mechanism==HHSM_MECH_XMSS)
    {
        ok=hxmss_sign(signature,p.signature_size,msg,message_length,key_copy,active_len);
    }
    if(!ok)
    {
        if(signature!=NULL) hsecure_zero(signature,signature_capacity);
        hsecure_zero(key_copy,active_len);
        hhsm_mech_free(NULL,key_copy,active_len);
        return HHSM_ERR_INTERNAL;
    }
    size_t new_leaf_offset=0U;
    uint32_t new_leaf=0U,new_max=0U;
    if(!hhsm_stateful_get_leaf_offset(&p,key_copy,active_len,&new_leaf_offset,&new_leaf,&new_max) ||
       (new_leaf!=leaf+1U) || (new_max!=max_leaves))
    {
        hsecure_zero(signature,signature_capacity);
        hsecure_zero(key_copy,active_len);
        hhsm_mech_free(NULL,key_copy,active_len);
        return HHSM_ERR_INTERNAL;
    }
    (void)new_leaf_offset;
    size_t offset=0U;
    memcpy(new_state+offset,hhsm_stateful_state_magic,8U); offset+=8U;
    hhsm_asym_put_u32_le(new_state+offset,(uint32_t)p.mechanism); offset+=4U;
    hhsm_asym_put_u32_le(new_state+offset,p.variant); offset+=4U;
    hhsm_stateful_put_u64_le(new_state+offset,record->object_id); offset+=8U;
    hhsm_stateful_put_u64_le(new_state+offset,state_generation+1U); offset+=8U;
    hhsm_asym_put_u32_le(new_state+offset,new_leaf); offset+=4U;
    hhsm_asym_put_u32_le(new_state+offset,new_max); offset+=4U;
    hhsm_asym_put_u32_le(new_state+offset,(uint32_t)param_len); offset+=4U;
    hhsm_asym_put_u32_le(new_state+offset,(uint32_t)active_len); offset+=4U;
    memcpy(new_state+offset,param_blob,param_len); offset+=param_len;
    memcpy(new_state+offset,key_copy,active_len); offset+=active_len;
    *new_state_length=offset;
    *signature_length=p.signature_size;
    hsecure_zero(key_copy,active_len);
    hhsm_mech_free(NULL,key_copy,active_len);
    return HHSM_OK;
}


bool hhsm_mechanism_is_stateful(hhsm_mechanism_t mechanism)
{
    return hhsm_mech_is_stateful(mechanism);
}

bool hhsm_mechanism_is_post_quantum(hhsm_mechanism_t mechanism)
{
    return hhsm_mech_is_post_quantum(mechanism);
}
