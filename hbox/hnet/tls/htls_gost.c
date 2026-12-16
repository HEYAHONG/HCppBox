/***************************************************************
 * Name:      htls_gost.c
 * Purpose:   实现htls GOST算法辅助功能（由htls.c包含,不单独编译）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-16
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "htls_internal.h"

static const uint8_t htls_gost_oid_pubkey_256[]={0x2A,0x85,0x03,0x07,0x01,0x01,0x01,0x01};
static const uint8_t htls_gost_oid_pubkey_512[]={0x2A,0x85,0x03,0x07,0x01,0x01,0x01,0x02};
static const uint8_t htls_gost_oid_digest_256[]={0x2A,0x85,0x03,0x07,0x01,0x01,0x02,0x02};
static const uint8_t htls_gost_oid_digest_512[]={0x2A,0x85,0x03,0x07,0x01,0x01,0x02,0x03};
static const uint8_t htls_gost_oid_param_z[]={0x2A,0x85,0x03,0x07,0x01,0x02,0x05,0x01,0x01};

static const hgost_curve_t *htls_gost_curve_from_index(uint8_t curve_index)
{
    if(curve_index>(uint8_t)HGOST_CURVE_GC512_TEST)
    {
        return NULL;
    }
    return hgost_curve_get((hgost_curve_id_t)curve_index);
}

static bool htls_gost_curve_from_group(uint16_t group,uint8_t *curve_index)
{
    if((group<HTLS_NAMED_CURVE_GC256A) || (group>HTLS_NAMED_CURVE_GC512C))
    {
        return false;
    }
    if(curve_index==NULL)
    {
        return false;
    }
    *curve_index=(uint8_t)(group-HTLS_NAMED_CURVE_GC256A);
    return true;
}

static bool htls_tls13_is_gost_sig_scheme(uint16_t scheme)
{
    return (scheme>=HTLS_SIGNATURE_SCHEME_GOST_2012_256A) && (scheme<=HTLS_SIGNATURE_SCHEME_GOST_2012_512C);
}

static bool htls_tls13_is_gost_group(uint16_t group)
{
    return (group>=HTLS_NAMED_CURVE_GC256A) && (group<=HTLS_NAMED_CURVE_GC512C);
}

static const hgost_curve_t *htls_gost_curve_from_tls13_group(uint16_t group)
{
    uint8_t curve_index=0;
    if(!htls_gost_curve_from_group(group,&curve_index))
    {
        return NULL;
    }
    return htls_gost_curve_from_index(curve_index);
}

static bool htls_gost_suite_is(uint16_t suite)
{
    return (suite>=HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC)
           && (suite<=HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_MGM_S);
}

static bool htls_gost_suite_is_tls12(uint16_t suite)
{
    return (suite==HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC)
           || (suite==HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_CTR_OMAC)
           || (suite==HTLS_CIPHER_GOSTR341112_256_WITH_28147_CNT_IMIT);
}

static bool htls_gost_suite_is_tls13(uint16_t suite)
{
    return (suite==HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_L)
           || (suite==HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_MGM_L)
           || (suite==HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_S)
           || (suite==HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_MGM_S);
}

static bool htls_gost_context_offers_tls12_suite(const htls_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    if(htls_gost_suite_is_tls12(context->cipher_suite))
    {
        return true;
    }
    if((context->htls_tls_config.cipher_suites!=NULL) && (context->htls_tls_config.cipher_suite_count>0))
    {
        for(size_t i=0; i<context->htls_tls_config.cipher_suite_count; i++)
        {
            if(htls_gost_suite_is_tls12(context->htls_tls_config.cipher_suites[i]))
            {
                return true;
            }
        }
    }
    return false;
}

static bool htls_gost_context_offers_tls13_suite(const htls_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    if(htls_gost_suite_is_tls13(context->cipher_suite))
    {
        return true;
    }
    if((context->htls_tls_config.cipher_suites!=NULL) && (context->htls_tls_config.cipher_suite_count>0))
    {
        for(size_t i=0; i<context->htls_tls_config.cipher_suite_count; i++)
        {
            if(htls_gost_suite_is_tls13(context->htls_tls_config.cipher_suites[i]))
            {
                return true;
            }
        }
    }
    return false;
}

static bool htls_gost_context_offers_suite(const htls_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    if((context->suite_info!=NULL) && htls_gost_suite_is(context->suite_info->htls_tls_identifier))
    {
        return true;
    }
    if((context->htls_tls_config.cipher_suites!=NULL) && (context->htls_tls_config.cipher_suite_count>0))
    {
        for(size_t i=0; i<context->htls_tls_config.cipher_suite_count; i++)
        {
            if(htls_gost_suite_is(context->htls_tls_config.cipher_suites[i]))
            {
                return true;
            }
        }
    }
    return htls_gost_suite_is(context->cipher_suite);
}

/* 按实际协商套件判定GOST profile；尚未协商时回退到已配置套件集。 */
static bool htls_gost_context_selected_suite(const htls_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    if(context->suite_info!=NULL)
    {
        return htls_gost_suite_is(context->suite_info->htls_tls_identifier);
    }
    if(context->cipher_suite!=0)
    {
        return htls_gost_suite_is(context->cipher_suite);
    }
    return htls_gost_context_offers_suite(context);
}

static bool htls_gost_config_private_le(const htls_tls_config_t *config,const hgost_curve_t *curve,uint8_t private_key_le[64])
{
    if((config==NULL) || (curve==NULL) || (private_key_le==NULL)
            || (config->gost_private_key==NULL)
            || (config->gost_private_key_length!=curve->bytes))
    {
        return false;
    }
    for(size_t i=0; i<curve->bytes; i++)
    {
        private_key_le[i]=config->gost_private_key[curve->bytes-1-i];
    }
    return true;
}

/* 最小DER解析/写入辅助（GOST公钥与密钥传输结构最大约300字节）。 */
typedef struct
{
    const uint8_t *data;
    size_t length;
} htls_gost_der_cursor_t;

static bool htls_gost_der_next(htls_gost_der_cursor_t *cursor,uint8_t *tag,const uint8_t **value,size_t *value_length)
{
    if((cursor==NULL) || (tag==NULL) || (value==NULL) || (value_length==NULL) || (cursor->length<2))
    {
        return false;
    }
    *tag=cursor->data[0];
    size_t offset=1;
    size_t length=cursor->data[offset++];
    if((length&0x80)!=0)
    {
        size_t count=length&0x7f;
        if((count==0) || (count>3) || ((offset+count)>cursor->length))
        {
            return false;
        }
        length=0;
        for(size_t i=0; i<count; i++)
        {
            length=(length<<8)|cursor->data[offset++];
        }
    }
    if((offset+length)>cursor->length)
    {
        return false;
    }
    *value=cursor->data+offset;
    *value_length=length;
    cursor->data+=offset+length;
    cursor->length-=offset+length;
    return true;
}

typedef struct
{
    uint8_t *data;
    size_t capacity;
    size_t length;
    bool ok;
} htls_gost_der_writer_t;

static void htls_gost_der_init(htls_gost_der_writer_t *writer,uint8_t *data,size_t capacity)
{
    writer->data=data;
    writer->capacity=capacity;
    writer->length=0;
    writer->ok=(data!=NULL);
}

static void htls_gost_der_write(htls_gost_der_writer_t *writer,uint8_t tag,const uint8_t *value,size_t length)
{
    if(!writer->ok)
    {
        return;
    }
    size_t header_length=1;
    if(length<128)
    {
        header_length+=1;
    }
    else if(length<=0xFF)
    {
        header_length+=2;
    }
    else if(length<=0xFFFF)
    {
        header_length+=3;
    }
    else
    {
        writer->ok=false;
        return;
    }
    if((writer->length+header_length+length)>writer->capacity)
    {
        writer->ok=false;
        return;
    }
    uint8_t *out=writer->data+writer->length;
    *out++=tag;
    if(length<128)
    {
        *out++=(uint8_t)length;
    }
    else if(length<=0xFF)
    {
        *out++=0x81;
        *out++=(uint8_t)length;
    }
    else
    {
        *out++=0x82;
        *out++=(uint8_t)(length>>8);
        *out++=(uint8_t)length;
    }
    if(length>0)
    {
        memcpy(out,value,length);
    }
    writer->length+=header_length+length;
}

static bool htls_gost_build_spki(const hgost_curve_t *curve,const uint8_t *public_key,uint8_t *spki,size_t capacity,size_t *spki_length)
{
    if((curve==NULL) || (public_key==NULL) || (spki==NULL) || (spki_length==NULL))
    {
        return false;
    }
    size_t point_length=2*curve->bytes;
    uint8_t algorithm_oid[16];
    htls_gost_der_writer_t oid_writer;
    htls_gost_der_init(&oid_writer,algorithm_oid,sizeof(algorithm_oid));
    htls_gost_der_write(&oid_writer,0x06,curve->bytes==32?htls_gost_oid_pubkey_256:htls_gost_oid_pubkey_512,8);
    uint8_t curve_oid[32];
    htls_gost_der_writer_t curve_writer;
    htls_gost_der_init(&curve_writer,curve_oid,sizeof(curve_oid));
    htls_gost_der_write(&curve_writer,0x06,curve->oid,curve->oid_length);
    htls_gost_der_write(&curve_writer,0x06,curve->bytes==64?htls_gost_oid_digest_512:htls_gost_oid_digest_256,8);
    uint8_t parameters[40];
    htls_gost_der_writer_t param_writer;
    htls_gost_der_init(&param_writer,parameters,sizeof(parameters));
    htls_gost_der_write(&param_writer,0x30,curve_oid,curve_writer.length);
    uint8_t algorithm_content[64];
    htls_gost_der_writer_t alg_content_writer;
    htls_gost_der_init(&alg_content_writer,algorithm_content,sizeof(algorithm_content));
    memcpy(algorithm_content,algorithm_oid,oid_writer.length);
    alg_content_writer.length=oid_writer.length;
    memcpy(algorithm_content+alg_content_writer.length,parameters,param_writer.length);
    alg_content_writer.length+=param_writer.length;
    uint8_t algorithm[80];
    htls_gost_der_writer_t alg_writer;
    htls_gost_der_init(&alg_writer,algorithm,sizeof(algorithm));
    htls_gost_der_write(&alg_writer,0x30,algorithm_content,alg_content_writer.length);
    uint8_t point_octet[160];
    htls_gost_der_writer_t point_writer;
    htls_gost_der_init(&point_writer,point_octet,sizeof(point_octet));
    htls_gost_der_write(&point_writer,0x04,public_key,point_length);
    uint8_t bit_content[180];
    htls_gost_der_writer_t bit_writer;
    htls_gost_der_init(&bit_writer,bit_content,sizeof(bit_content));
    bit_content[0]=0;
    bit_writer.length=1;
    memcpy(bit_content+bit_writer.length,point_octet,point_writer.length);
    bit_writer.length+=point_writer.length;
    uint8_t bit_string[200];
    htls_gost_der_writer_t bit_string_writer;
    htls_gost_der_init(&bit_string_writer,bit_string,sizeof(bit_string));
    htls_gost_der_write(&bit_string_writer,0x03,bit_content,bit_writer.length);
    uint8_t content[300];
    if((alg_writer.length+bit_string_writer.length)>sizeof(content))
    {
        return false;
    }
    memcpy(content,algorithm,alg_writer.length);
    memcpy(content+alg_writer.length,bit_string,bit_string_writer.length);
    htls_gost_der_writer_t spki_writer;
    htls_gost_der_init(&spki_writer,spki,capacity);
    htls_gost_der_write(&spki_writer,0x30,content,alg_writer.length+bit_string_writer.length);
    if(!spki_writer.ok)
    {
        return false;
    }
    *spki_length=spki_writer.length;
    return true;
}

static bool htls_gost_parse_spki(const uint8_t *spki,size_t spki_length,uint8_t *curve_index,uint8_t *public_key,size_t *public_key_length)
{
    if((spki==NULL) || (curve_index==NULL) || (public_key==NULL) || (public_key_length==NULL))
    {
        return false;
    }
    htls_gost_der_cursor_t cursor={spki,spki_length};
    uint8_t tag=0;
    const uint8_t *value=NULL;
    size_t value_length=0;
    if(!htls_gost_der_next(&cursor,&tag,&value,&value_length) || (tag!=0x30) || (cursor.length!=0))
    {
        return false;
    }
    htls_gost_der_cursor_t spki_cursor={value,value_length};
    const uint8_t *algorithm=NULL;
    size_t algorithm_length=0;
    if(!htls_gost_der_next(&spki_cursor,&tag,&algorithm,&algorithm_length) || (tag!=0x30))
    {
        return false;
    }
    htls_gost_der_cursor_t alg_cursor={algorithm,algorithm_length};
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    if(!htls_gost_der_next(&alg_cursor,&tag,&oid,&oid_length) || (tag!=0x06))
    {
        return false;
    }
    bool is512=false;
    if((oid_length==sizeof(htls_gost_oid_pubkey_256)) && (memcmp(oid,htls_gost_oid_pubkey_256,sizeof(htls_gost_oid_pubkey_256))==0))
    {
        is512=false;
    }
    else if((oid_length==sizeof(htls_gost_oid_pubkey_512)) && (memcmp(oid,htls_gost_oid_pubkey_512,sizeof(htls_gost_oid_pubkey_512))==0))
    {
        is512=true;
    }
    else
    {
        return false;
    }
    const uint8_t *params=NULL;
    size_t params_length=0;
    if(!htls_gost_der_next(&alg_cursor,&tag,&params,&params_length) || (alg_cursor.length!=0))
    {
        return false;
    }
    const uint8_t *curve_oid=NULL;
    size_t curve_oid_length=0;
    if(tag==0x30)
    {
        htls_gost_der_cursor_t param_cursor={params,params_length};
        if(!htls_gost_der_next(&param_cursor,&tag,&curve_oid,&curve_oid_length) || (tag!=0x06))
        {
            return false;
        }
        if(param_cursor.length!=0)
        {
            const uint8_t *digest_oid=NULL;
            size_t digest_oid_length=0;
            if(!htls_gost_der_next(&param_cursor,&tag,&digest_oid,&digest_oid_length) || (tag!=0x06) || (param_cursor.length!=0))
            {
                return false;
            }
            const uint8_t *expected_digest=is512?htls_gost_oid_digest_512:htls_gost_oid_digest_256;
            if((digest_oid_length!=8) || (memcmp(digest_oid,expected_digest,8)!=0))
            {
                return false;
            }
        }
    }
    else if(tag==0x06)
    {
        curve_oid=params;
        curve_oid_length=params_length;
    }
    else
    {
        return false;
    }
    hgost_curve_id_t curve_id=HGOST_CURVE_UNKNOWN;
    if(!hgost_curve_id_from_oid(curve_oid,curve_oid_length,&curve_id))
    {
        return false;
    }
    const hgost_curve_t *curve=hgost_curve_get(curve_id);
    if((curve==NULL) || (curve->bytes!=(is512?64u:32u)))
    {
        return false;
    }
    const uint8_t *bit_string=NULL;
    size_t bit_string_length=0;
    if(!htls_gost_der_next(&spki_cursor,&tag,&bit_string,&bit_string_length) || (tag!=0x03) || (spki_cursor.length!=0))
    {
        return false;
    }
    if((bit_string_length<2) || (bit_string[0]!=0))
    {
        return false;
    }
    htls_gost_der_cursor_t point_cursor={bit_string+1,bit_string_length-1};
    const uint8_t *point_value=NULL;
    size_t point_value_length=0;
    if(!htls_gost_der_next(&point_cursor,&tag,&point_value,&point_value_length)
            || (tag!=0x04) || (point_cursor.length!=0)
            || (point_value_length!=(2*curve->bytes))
            || !hgost_public_key_check(curve,point_value))
    {
        return false;
    }
    *curve_index=(uint8_t)curve_id;
    memcpy(public_key,point_value,point_value_length);
    *public_key_length=point_value_length;
    return true;
}

static bool htls_gost_hash_randoms(const htls_context_t *context,uint8_t hash[32])
{
    uint8_t data[64];
    memcpy(data,context->client_random,32);
    memcpy(data+32,context->server_random,32);
    return hstreebog256(data,sizeof(data),hash)==0;
}

static void htls_gost_keg_ukm(const uint8_t hash[32],uint8_t ukm_le[16])
{
    bool all_zero=true;
    for(size_t i=0; i<16; i++)
    {
        if(hash[i]!=0)
        {
            all_zero=false;
            break;
        }
    }
    if(all_zero)
    {
        memset(ukm_le,0,16);
        ukm_le[0]=1;
        return;
    }
    for(size_t i=0; i<16; i++)
    {
        ukm_le[i]=hash[15-i];
    }
}

static bool htls_gost_keg(const hgost_curve_t *curve,const uint8_t *private_key_le,const uint8_t *peer_public_key,const uint8_t hash[32],uint8_t output[64])
{
    if((curve==NULL) || (private_key_le==NULL) || (peer_public_key==NULL) || (hash==NULL) || (output==NULL))
    {
        return false;
    }
    uint8_t ukm[16];
    htls_gost_keg_ukm(hash,ukm);
    if(curve->bytes==32)
    {
        uint8_t vko[32];
        if(!hgost_vko_gost3410_2012_256(curve,private_key_le,peer_public_key,ukm,sizeof(ukm),vko))
        {
            htls_secure_zero(ukm,sizeof(ukm));
            return false;
        }
        bool ok=hgost_kdf_tree_gost3411_2012_256(vko,(const uint8_t *)"kdf tree",8,hash+16,8,1,output,64);
        htls_secure_zero(vko,sizeof(vko));
        htls_secure_zero(ukm,sizeof(ukm));
        return ok;
    }
    bool ok=hgost_vko_gost3410_2012_512(curve,private_key_le,peer_public_key,ukm,sizeof(ukm),output);
    htls_secure_zero(ukm,sizeof(ukm));
    return ok;
}

static bool htls_gost_keg_28147(const hgost_curve_t *curve,const uint8_t *private_key_le,const uint8_t *peer_public_key,const uint8_t hash[32],uint8_t key[32])
{
    if((curve==NULL) || (private_key_le==NULL) || (peer_public_key==NULL) || (hash==NULL) || (key==NULL))
    {
        return false;
    }
    uint8_t vko[32];
    if(!hgost_vko_gost3410_2012_256(curve,private_key_le,peer_public_key,hash,8,vko))
    {
        return false;
    }
    bool ok=hgost28147_cp_diversify(vko,hash,key);
    htls_secure_zero(vko,sizeof(vko));
    return ok;
}

static bool htls_gost_kexp15(hgost_cipher_t cipher,const uint8_t secret[32],const uint8_t mac_key[32],const uint8_t enc_key[32],const uint8_t *iv,size_t iv_length,uint8_t *output,size_t *output_length)
{
    if((cipher!=HGOST_CIPHER_MAGMA) && (cipher!=HGOST_CIPHER_KUZNYECHIK))
    {
        return false;
    }
    size_t block_size=hgost_block_size(cipher);
    if((iv==NULL) || (iv_length!=(block_size/2)) || (output==NULL) || (output_length==NULL) || (*output_length<(32+block_size)))
    {
        return false;
    }
    uint8_t omac_input[48];
    memcpy(omac_input,iv,iv_length);
    memcpy(omac_input+iv_length,secret,32);
    uint8_t mac[16];
    if(!hgost_omac(cipher,mac_key,omac_input,iv_length+32,mac))
    {
        htls_secure_zero(omac_input,sizeof(omac_input));
        htls_secure_zero(mac,sizeof(mac));
        return false;
    }
    uint8_t plain[48];
    memcpy(plain,secret,32);
    memcpy(plain+32,mac,block_size);
    hgost_block_context_t block;
    bool ok=hgost_block_set_key(&block,cipher,enc_key)
            && hgost_ctr_crypt(&block,iv,iv_length,plain,output,32+block_size);
    if(ok)
    {
        *output_length=32+block_size;
    }
    htls_secure_zero(omac_input,sizeof(omac_input));
    htls_secure_zero(mac,sizeof(mac));
    htls_secure_zero(plain,sizeof(plain));
    return ok;
}

static bool htls_gost_kimp15(hgost_cipher_t cipher,const uint8_t *exported,size_t exported_length,const uint8_t mac_key[32],const uint8_t enc_key[32],const uint8_t *iv,size_t iv_length,uint8_t secret[32])
{
    if((cipher!=HGOST_CIPHER_MAGMA) && (cipher!=HGOST_CIPHER_KUZNYECHIK))
    {
        return false;
    }
    size_t block_size=hgost_block_size(cipher);
    if((exported==NULL) || (exported_length!=(32+block_size)) || (iv==NULL) || (iv_length!=(block_size/2)) || (secret==NULL))
    {
        return false;
    }
    uint8_t decrypted[48];
    hgost_block_context_t block;
    if(!hgost_block_set_key(&block,cipher,enc_key)
            || !hgost_ctr_crypt(&block,iv,iv_length,exported,decrypted,exported_length))
    {
        htls_secure_zero(decrypted,sizeof(decrypted));
        return false;
    }
    uint8_t omac_input[48];
    memcpy(omac_input,iv,iv_length);
    memcpy(omac_input+iv_length,decrypted,32);
    uint8_t mac[16];
    bool ok=hgost_omac(cipher,mac_key,omac_input,iv_length+32,mac);
    uint8_t diff=0;
    for(size_t i=0; i<block_size; i++)
    {
        diff|=(uint8_t)(mac[i]^decrypted[32+i]);
    }
    if(ok && (diff==0))
    {
        memcpy(secret,decrypted,32);
    }
    else
    {
        ok=false;
    }
    htls_secure_zero(decrypted,sizeof(decrypted));
    htls_secure_zero(omac_input,sizeof(omac_input));
    htls_secure_zero(mac,sizeof(mac));
    return ok;
}

static bool htls_gost_kexp28147(const uint8_t secret[32],const uint8_t key[32],const uint8_t iv[8],uint8_t output[44])
{
    if((secret==NULL) || (key==NULL) || (iv==NULL) || (output==NULL))
    {
        return false;
    }
    uint8_t mac[4];
    hgost28147_context_t cipher;
    if(!hgost28147_set_key(&cipher,key))
    {
        return false;
    }
    hgost28147_imit_context_t imit;
    if(!hgost28147_imit_init(&imit,key,iv)
            || !hgost28147_imit_update(&imit,secret,32)
            || !hgost28147_imit_final(&imit,mac))
    {
        return false;
    }
    uint8_t encrypted[32];
    if(!hgost28147_ecb_crypt(&cipher,secret,encrypted,32,true))
    {
        return false;
    }
    memcpy(output,iv,8);
    memcpy(output+8,encrypted,32);
    memcpy(output+40,mac,4);
    htls_secure_zero(encrypted,sizeof(encrypted));
    htls_secure_zero(mac,sizeof(mac));
    return true;
}

static bool htls_gost_kimp28147(const uint8_t exported[44],const uint8_t key[32],const uint8_t iv[8],uint8_t secret[32])
{
    if((exported==NULL) || (key==NULL) || (iv==NULL) || (secret==NULL))
    {
        return false;
    }
    if(!htls_secure_equal(exported,iv,8))
    {
        return false;
    }
    hgost28147_context_t cipher;
    if(!hgost28147_set_key(&cipher,key))
    {
        return false;
    }
    uint8_t decrypted[32];
    if(!hgost28147_ecb_crypt(&cipher,exported+8,decrypted,32,false))
    {
        return false;
    }
    hgost28147_imit_context_t imit;
    uint8_t mac[4];
    bool ok=hgost28147_imit_init(&imit,key,iv)
            && hgost28147_imit_update(&imit,decrypted,32)
            && hgost28147_imit_final(&imit,mac)
            && htls_secure_equal(mac,exported+40,4);
    if(ok)
    {
        memcpy(secret,decrypted,32);
    }
    htls_secure_zero(decrypted,sizeof(decrypted));
    htls_secure_zero(mac,sizeof(mac));
    return ok;
}

static bool htls_gost_build_key_transport_omac(const hgost_curve_t *curve,const uint8_t *ephemeral_public_key,const uint8_t *key_exp,size_t key_exp_length,uint8_t *body,size_t capacity,size_t *body_length)
{
    uint8_t spki[320];
    size_t spki_length=0;
    if(!htls_gost_build_spki(curve,ephemeral_public_key,spki,sizeof(spki),&spki_length))
    {
        return false;
    }
    uint8_t key_writer_buf[64];
    htls_gost_der_writer_t key_writer;
    htls_gost_der_init(&key_writer,key_writer_buf,sizeof(key_writer_buf));
    htls_gost_der_write(&key_writer,0x04,key_exp,key_exp_length);
    if(!key_writer.ok || ((key_writer.length+spki_length)>320))
    {
        return false;
    }
    uint8_t content[384];
    memcpy(content,key_writer_buf,key_writer.length);
    memcpy(content+key_writer.length,spki,spki_length);
    htls_gost_der_writer_t writer;
    htls_gost_der_init(&writer,body,capacity);
    htls_gost_der_write(&writer,0x30,content,key_writer.length+spki_length);
    if(!writer.ok)
    {
        return false;
    }
    *body_length=writer.length;
    return true;
}

static bool htls_gost_parse_key_transport_omac(const uint8_t *body,size_t body_length,const uint8_t **key_exp,size_t *key_exp_length,uint8_t *curve_index,uint8_t *peer_public_key,size_t *peer_public_key_length)
{
    if((body==NULL) || (key_exp==NULL) || (key_exp_length==NULL) || (curve_index==NULL)
            || (peer_public_key==NULL) || (peer_public_key_length==NULL))
    {
        return false;
    }
    htls_gost_der_cursor_t cursor={body,body_length};
    uint8_t tag=0;
    const uint8_t *value=NULL;
    size_t value_length=0;
    if(!htls_gost_der_next(&cursor,&tag,&value,&value_length) || (tag!=0x30) || (cursor.length!=0))
    {
        return false;
    }
    htls_gost_der_cursor_t seq={value,value_length};
    const uint8_t *exp=NULL;
    size_t exp_length=0;
    if(!htls_gost_der_next(&seq,&tag,&exp,&exp_length) || (tag!=0x04))
    {
        return false;
    }
    const uint8_t *spki=seq.data;
    const uint8_t *spki_value=NULL;
    size_t spki_value_length=0;
    if(!htls_gost_der_next(&seq,&tag,&spki_value,&spki_value_length) || (tag!=0x30))
    {
        return false;
    }
    size_t spki_length=(size_t)(spki_value-spki)+spki_value_length;
    if(!htls_gost_parse_spki(spki,spki_length,curve_index,peer_public_key,peer_public_key_length))
    {
        return false;
    }
    if(seq.length!=0)
    {
        const uint8_t *ukm=NULL;
        size_t ukm_length=0;
        if(!htls_gost_der_next(&seq,&tag,&ukm,&ukm_length) || (tag!=0x04) || (seq.length!=0))
        {
            return false;
        }
        (void)ukm;
        (void)ukm_length;
    }
    *key_exp=exp;
    *key_exp_length=exp_length;
    return true;
}

static bool htls_gost_der_split_tlv(const uint8_t *der,size_t der_length,uint8_t *tag,const uint8_t **value,size_t *value_length)
{
    htls_gost_der_cursor_t cursor={der,der_length};
    if(!htls_gost_der_next(&cursor,tag,value,value_length) || (cursor.length!=0))
    {
        return false;
    }
    return true;
}

static bool htls_gost_build_key_transport_28147(const hgost_curve_t *curve,const uint8_t *ephemeral_public_key,const uint8_t *exported,uint8_t *body,size_t capacity,size_t *body_length)
{
    if((exported==NULL) || (body==NULL) || (body_length==NULL))
    {
        return false;
    }
    uint8_t encrypted_key[48];
    htls_gost_der_writer_t enc_writer;
    htls_gost_der_init(&enc_writer,encrypted_key,sizeof(encrypted_key));
    htls_gost_der_write(&enc_writer,0x04,exported+8,32);
    htls_gost_der_write(&enc_writer,0x04,exported+40,4);
    uint8_t encrypted_seq[64];
    htls_gost_der_writer_t seq_writer;
    htls_gost_der_init(&seq_writer,encrypted_seq,sizeof(encrypted_seq));
    htls_gost_der_write(&seq_writer,0x30,encrypted_key,enc_writer.length);
    if(!seq_writer.ok)
    {
        return false;
    }
    uint8_t spki[320];
    size_t spki_length=0;
    if(!htls_gost_build_spki(curve,ephemeral_public_key,spki,sizeof(spki),&spki_length))
    {
        return false;
    }
    uint8_t spki_tag=0;
    const uint8_t *spki_value=NULL;
    size_t spki_value_length=0;
    if(!htls_gost_der_split_tlv(spki,spki_length,&spki_tag,&spki_value,&spki_value_length) || (spki_tag!=0x30))
    {
        return false;
    }
    uint8_t param_content[512];
    htls_gost_der_writer_t param;
    htls_gost_der_init(&param,param_content,sizeof(param_content));
    htls_gost_der_write(&param,0x06,htls_gost_oid_param_z,sizeof(htls_gost_oid_param_z));
    htls_gost_der_write(&param,0xA0,spki_value,spki_value_length);
    htls_gost_der_write(&param,0x04,exported,8);
    if(!param.ok)
    {
        return false;
    }
    uint8_t transport[540];
    htls_gost_der_writer_t transport_writer;
    htls_gost_der_init(&transport_writer,transport,sizeof(transport));
    htls_gost_der_write(&transport_writer,0xA0,param_content,param.length);
    if(!transport_writer.ok)
    {
        return false;
    }
    uint8_t key_transport_content[600];
    if((seq_writer.length+transport_writer.length)>sizeof(key_transport_content))
    {
        return false;
    }
    memcpy(key_transport_content,encrypted_seq,seq_writer.length);
    memcpy(key_transport_content+seq_writer.length,transport,transport_writer.length);
    uint8_t key_transport[620];
    htls_gost_der_writer_t kt_writer;
    htls_gost_der_init(&kt_writer,key_transport,sizeof(key_transport));
    htls_gost_der_write(&kt_writer,0x30,key_transport_content,seq_writer.length+transport_writer.length);
    if(!kt_writer.ok)
    {
        return false;
    }
    htls_gost_der_writer_t body_writer;
    htls_gost_der_init(&body_writer,body,capacity);
    htls_gost_der_write(&body_writer,0x30,key_transport,kt_writer.length);
    if(!body_writer.ok)
    {
        return false;
    }
    *body_length=body_writer.length;
    return true;
}

static bool htls_gost_parse_key_transport_28147(const uint8_t *body,size_t body_length,uint8_t *exported,uint8_t *curve_index,uint8_t *peer_public_key,size_t *peer_public_key_length)
{
    if((body==NULL) || (exported==NULL) || (curve_index==NULL) || (peer_public_key==NULL) || (peer_public_key_length==NULL))
    {
        return false;
    }
    htls_gost_der_cursor_t cursor={body,body_length};
    uint8_t tag=0;
    const uint8_t *value=NULL;
    size_t value_length=0;
    if(!htls_gost_der_next(&cursor,&tag,&value,&value_length) || (tag!=0x30) || (cursor.length!=0))
    {
        return false;
    }
    htls_gost_der_cursor_t blob={value,value_length};
    if(!htls_gost_der_next(&blob,&tag,&value,&value_length) || (tag!=0x30) || (blob.length!=0))
    {
        return false;
    }
    htls_gost_der_cursor_t kt={value,value_length};
    if(!htls_gost_der_next(&kt,&tag,&value,&value_length) || (tag!=0x30))
    {
        return false;
    }
    htls_gost_der_cursor_t enc={value,value_length};
    const uint8_t *enc_key=NULL;
    size_t enc_key_length=0;
    const uint8_t *mac_key=NULL;
    size_t mac_key_length=0;
    if(!htls_gost_der_next(&enc,&tag,&enc_key,&enc_key_length) || (tag!=0x04) || (enc_key_length!=32))
    {
        return false;
    }
    if(!htls_gost_der_next(&enc,&tag,&mac_key,&mac_key_length) || (tag!=0x04) || (mac_key_length!=4) || (enc.length!=0))
    {
        return false;
    }
    if(!htls_gost_der_next(&kt,&tag,&value,&value_length) || (tag!=0xA0) || (kt.length!=0))
    {
        return false;
    }
    htls_gost_der_cursor_t params={value,value_length};
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    if(!htls_gost_der_next(&params,&tag,&oid,&oid_length) || (tag!=0x06)
            || (oid_length!=sizeof(htls_gost_oid_param_z))
            || (memcmp(oid,htls_gost_oid_param_z,sizeof(htls_gost_oid_param_z))!=0))
    {
        return false;
    }
    if(!htls_gost_der_next(&params,&tag,&value,&value_length) || (tag!=0xA0))
    {
        return false;
    }
    /* [0] IMPLICIT SubjectPublicKeyInfo：构造临时SEQUENCE后解析。 */
    uint8_t spki[340];
    htls_gost_der_writer_t spki_writer;
    htls_gost_der_init(&spki_writer,spki,sizeof(spki));
    htls_gost_der_write(&spki_writer,0x30,value,value_length);
    if(!spki_writer.ok || !htls_gost_parse_spki(spki,spki_writer.length,curve_index,peer_public_key,peer_public_key_length))
    {
        return false;
    }
    const uint8_t *ukm=NULL;
    size_t ukm_length=0;
    if(!htls_gost_der_next(&params,&tag,&ukm,&ukm_length) || (tag!=0x04) || (ukm_length!=8) || (params.length!=0))
    {
        return false;
    }
    memcpy(exported,ukm,8);
    memcpy(exported+8,enc_key,32);
    memcpy(exported+40,mac_key,4);
    return true;
}

static void htls_gost_record_iv_seq(const uint8_t *write_iv,size_t iv_length,uint64_t sequence,uint8_t *iv_seq)
{
    memcpy(iv_seq,write_iv,iv_length);
    uint64_t add=sequence;
    uint32_t carry=0;
    for(size_t i=iv_length; i>0; i--)
    {
        uint32_t value=(uint32_t)iv_seq[i-1]+(uint32_t)(uint8_t)add+carry;
        iv_seq[i-1]=(uint8_t)value;
        carry=value>>8;
        add>>=8;
    }
}

static void htls_gost_mac_header(const uint8_t *fragment,size_t fragment_length,uint8_t type,uint16_t version,uint64_t sequence,uint8_t header[13])
{
    header[0]=(uint8_t)(sequence>>56);
    header[1]=(uint8_t)(sequence>>48);
    header[2]=(uint8_t)(sequence>>40);
    header[3]=(uint8_t)(sequence>>32);
    header[4]=(uint8_t)(sequence>>24);
    header[5]=(uint8_t)(sequence>>16);
    header[6]=(uint8_t)(sequence>>8);
    header[7]=(uint8_t)sequence;
    header[8]=type;
    header[9]=(uint8_t)(version>>8);
    header[10]=(uint8_t)version;
    header[11]=(uint8_t)(fragment_length>>8);
    header[12]=(uint8_t)fragment_length;
    (void)fragment;
}

static bool htls_gost_ctr_omac_protect(htls_context_t *context,bool write,uint64_t sequence,uint8_t type,uint16_t version,const uint8_t *fragment,size_t fragment_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((context==NULL) || (context->suite_info==NULL) || (output==NULL) || (output_length==NULL))
    {
        return false;
    }
    /* CTR_OMAC套件中只有Kuznyechik与Magma两种。 */
    bool kuz=(context->cipher_suite==HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC);
    hgost_cipher_t cipher=kuz?HGOST_CIPHER_KUZNYECHIK:HGOST_CIPHER_MAGMA;
    size_t block_size=hgost_block_size(cipher);
    size_t mac_length=(size_t)context->tag_length;
    size_t mac_key_length=(size_t)context->mac_key_length;
    const uint8_t *mac_key=write?context->write_mac_key:context->read_mac_key;
    const uint8_t *enc_key=write?context->write_enc_key:context->read_enc_key;
    const uint8_t *write_iv=write?context->write_iv:context->read_iv;
    size_t iv_length=(size_t)context->fixed_iv_length;
    if((mac_length!=block_size) || (mac_key_length!=32) || (output_capacity<(fragment_length+mac_length)))
    {
        return false;
    }
    uint8_t record_mac_key[32];
    uint8_t record_enc_key[32];
    if(!hgost_tlstree(mac_key,sequence,cipher,HGOST_TLSTREE_MODE_CTR_OMAC,record_mac_key)
            || !hgost_tlstree(enc_key,sequence,cipher,HGOST_TLSTREE_MODE_CTR_OMAC,record_enc_key))
    {
        return false;
    }
    uint8_t header[13];
    htls_gost_mac_header(fragment,fragment_length,type,version,sequence,header);
    hgost_omac_context_t omac;
    uint8_t mac[16];
    bool ok=hgost_omac_init(&omac,cipher,record_mac_key)
            && (hgost_omac_update(&omac,header,sizeof(header)),true)
            && (hgost_omac_update(&omac,fragment,fragment_length),true);
    hgost_omac_final(&omac,mac);
    if(ok)
    {
        if(fragment_length>0)
        {
            memmove(output,fragment,fragment_length);
        }
        memcpy(output+fragment_length,mac,mac_length);
        uint8_t iv_seq[8];
        htls_gost_record_iv_seq(write_iv,iv_length,sequence,iv_seq);
        size_t section_size=kuz?4096:1024;
        ok=hgost_ctr_acpkm_crypt(record_enc_key,cipher,section_size,iv_seq,iv_length,output,output,fragment_length+mac_length);
        if(ok)
        {
            *output_length=fragment_length+mac_length;
        }
    }
    htls_secure_zero(record_mac_key,sizeof(record_mac_key));
    htls_secure_zero(record_enc_key,sizeof(record_enc_key));
    htls_secure_zero(mac,sizeof(mac));
    return ok;
}

static bool htls_gost_ctr_omac_unprotect(htls_context_t *context,bool write,uint64_t sequence,uint8_t type,uint16_t version,const uint8_t *input,size_t input_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((context==NULL) || (context->suite_info==NULL) || (input==NULL) || (output==NULL) || (output_length==NULL))
    {
        return false;
    }
    size_t mac_length=(size_t)context->tag_length;
    if(input_length<=mac_length)
    {
        return false;
    }
    size_t fragment_length=input_length-mac_length;
    if(output_capacity<fragment_length)
    {
        return false;
    }
    bool kuz=(context->cipher_suite==HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC);
    hgost_cipher_t cipher=kuz?HGOST_CIPHER_KUZNYECHIK:HGOST_CIPHER_MAGMA;
    const uint8_t *mac_key=write?context->write_mac_key:context->read_mac_key;
    const uint8_t *enc_key=write?context->write_enc_key:context->read_enc_key;
    const uint8_t *write_iv=write?context->write_iv:context->read_iv;
    size_t iv_length=(size_t)context->fixed_iv_length;
    uint8_t record_mac_key[32];
    uint8_t record_enc_key[32];
    if(!hgost_tlstree(mac_key,sequence,cipher,HGOST_TLSTREE_MODE_CTR_OMAC,record_mac_key)
            || !hgost_tlstree(enc_key,sequence,cipher,HGOST_TLSTREE_MODE_CTR_OMAC,record_enc_key))
    {
        return false;
    }
    uint8_t iv_seq[8];
    htls_gost_record_iv_seq(write_iv,iv_length,sequence,iv_seq);
    size_t section_size=kuz?4096:1024;
    bool ok=hgost_ctr_acpkm_crypt(record_enc_key,cipher,section_size,iv_seq,iv_length,input,output,input_length);
    if(ok)
    {
        /* MAC计算需明文，先将输出移到调用方缓冲并校验。 */
        uint8_t header[13];
        htls_gost_mac_header(output,fragment_length,type,version,sequence,header);
        hgost_omac_context_t omac;
        uint8_t mac[16];
        ok=hgost_omac_init(&omac,cipher,record_mac_key);
        if(ok)
        {
            hgost_omac_update(&omac,header,sizeof(header));
            hgost_omac_update(&omac,output,fragment_length);
            hgost_omac_final(&omac,mac);
            ok=htls_secure_equal(mac,output+fragment_length,mac_length);
        }
        htls_secure_zero(mac,sizeof(mac));
    }
    if(ok)
    {
        *output_length=fragment_length;
    }
    htls_secure_zero(record_mac_key,sizeof(record_mac_key));
    htls_secure_zero(record_enc_key,sizeof(record_enc_key));
    return ok;
}

static bool htls_gost_cnt_imit_protect(htls_context_t *context,bool write,uint64_t sequence,uint8_t type,uint16_t version,const uint8_t *fragment,size_t fragment_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((context==NULL) || (context->suite_info==NULL) || (output==NULL) || (output_length==NULL) || (output_capacity<(fragment_length+4)))
    {
        return false;
    }
    hgost28147_imit_context_t *imit=write?&context->gost_write_imit:&context->gost_read_imit;
    hgost28147_cnt_context_t *cnt=write?&context->gost_write_cnt:&context->gost_read_cnt;
    if((context->gost_record_state_flags&1)==0)
    {
        return false;
    }
    uint8_t header[13];
    htls_gost_mac_header(fragment,fragment_length,type,version,sequence,header);
    if(!hgost28147_imit_update(imit,header,sizeof(header))
            || !hgost28147_imit_update(imit,fragment,fragment_length))
    {
        return false;
    }
    uint8_t mac[4];
    if(!hgost28147_imit_final(imit,mac))
    {
        return false;
    }
    if(fragment_length>0)
    {
        memmove(output,fragment,fragment_length);
    }
    memcpy(output+fragment_length,mac,4);
    bool ok=hgost28147_cnt_crypt(cnt,output,output,fragment_length+4);
    if(ok)
    {
        *output_length=fragment_length+4;
    }
    htls_secure_zero(mac,sizeof(mac));
    return ok;
}

static bool htls_gost_cnt_imit_unprotect(htls_context_t *context,bool write,uint64_t sequence,uint8_t type,uint16_t version,const uint8_t *input,size_t input_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((context==NULL) || (context->suite_info==NULL) || (input==NULL) || (output==NULL) || (output_length==NULL) || (input_length<=4)
            || (output_capacity<(input_length-4)))
    {
        return false;
    }
    hgost28147_imit_context_t *imit=write?&context->gost_write_imit:&context->gost_read_imit;
    hgost28147_cnt_context_t *cnt=write?&context->gost_write_cnt:&context->gost_read_cnt;
    if((context->gost_record_state_flags&1)==0)
    {
        return false;
    }
    size_t fragment_length=input_length-4;
    if(!hgost28147_cnt_crypt(cnt,input,output,input_length))
    {
        return false;
    }
    uint8_t header[13];
    htls_gost_mac_header(output,fragment_length,type,version,sequence,header);
    bool ok=hgost28147_imit_update(imit,header,sizeof(header))
            && hgost28147_imit_update(imit,output,fragment_length);
    uint8_t mac[4];
    if(ok && !hgost28147_imit_final(imit,mac))
    {
        ok=false;
    }
    if(ok)
    {
        ok=htls_secure_equal(mac,output+fragment_length,4);
    }
    htls_secure_zero(mac,sizeof(mac));
    if(ok)
    {
        *output_length=fragment_length;
    }
    return ok;
}

static bool htls_gost_mgm_suite_cipher(uint16_t suite,hgost_cipher_t *cipher)
{
    if(cipher==NULL)
    {
        return false;
    }
    if((suite==HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_L)
            || (suite==HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_S))
    {
        *cipher=HGOST_CIPHER_KUZNYECHIK;
        return true;
    }
    if((suite==HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_MGM_L)
            || (suite==HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_MGM_S))
    {
        *cipher=HGOST_CIPHER_MAGMA;
        return true;
    }
    return false;
}

static bool htls_gost_mgm_key_and_nonce(const htls_context_t *context,uint16_t suite,const uint8_t *key,const uint8_t *iv,uint64_t sequence,uint8_t cipher_key[32],uint8_t nonce[16])
{
    if((context==NULL) || (context->suite_info==NULL) || (key==NULL) || (iv==NULL) || (cipher_key==NULL) || (nonce==NULL))
    {
        return false;
    }
    hgost_cipher_t cipher=HGOST_CIPHER_KUZNYECHIK;
    if(!htls_gost_mgm_suite_cipher(suite,&cipher))
    {
        return false;
    }
    int mode=HGOST_TLSTREE_MODE_MGM_S;
    if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_MGM_L)
    {
        mode=HGOST_TLSTREE_MODE_MGM_L;
    }
    else if(context->suite_info->htls_tls_protection!=HTLS_PROTECTION_GOST_MGM_S)
    {
        return false;
    }
    if(!hgost_tlstree(key,sequence,cipher,mode,cipher_key))
    {
        return false;
    }
    size_t nonce_length=(size_t)context->fixed_iv_length;
    if((nonce_length!=hgost_block_size(cipher)) || (nonce_length>16))
    {
        return false;
    }
    memcpy(nonce,iv,nonce_length);
    for(size_t i=0; i<8; i++)
    {
        nonce[nonce_length-1-i]^=(uint8_t)(sequence>>(8*i));
    }
    return true;
}

static bool htls_gost_mgm_protect_key(const htls_context_t *context,uint16_t suite,const uint8_t *key,const uint8_t *iv,uint64_t sequence,const uint8_t *aad,size_t aad_length,const uint8_t *plaintext,size_t plaintext_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((context==NULL) || (context->suite_info==NULL) || (output==NULL) || (output_length==NULL))
    {
        return false;
    }
    size_t tag_length=(size_t)context->tag_length;
    if(output_capacity<(plaintext_length+tag_length))
    {
        return false;
    }
    uint8_t cipher_key[32];
    uint8_t nonce[16];
    if(!htls_gost_mgm_key_and_nonce(context,suite,key,iv,sequence,cipher_key,nonce))
    {
        return false;
    }
    hgost_cipher_t cipher=HGOST_CIPHER_KUZNYECHIK;
    if(!htls_gost_mgm_suite_cipher(suite,&cipher))
    {
        htls_secure_zero(cipher_key,sizeof(cipher_key));
        return false;
    }
    hgost_block_context_t block;
    bool ok=hgost_block_set_key(&block,cipher,cipher_key)
            && hgost_mgm_encrypt(&block,nonce,(size_t)context->fixed_iv_length,aad,aad_length,plaintext,plaintext_length,output,output+plaintext_length);
    if(ok)
    {
        *output_length=plaintext_length+tag_length;
    }
    htls_secure_zero(cipher_key,sizeof(cipher_key));
    return ok;
}

static bool htls_gost_mgm_unprotect_key(const htls_context_t *context,uint16_t suite,const uint8_t *key,const uint8_t *iv,uint64_t sequence,const uint8_t *aad,size_t aad_length,const uint8_t *input,size_t input_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((context==NULL) || (context->suite_info==NULL) || (input==NULL) || (output==NULL) || (output_length==NULL))
    {
        return false;
    }
    size_t tag_length=(size_t)context->tag_length;
    if((input_length<tag_length) || (output_capacity<(input_length-tag_length)))
    {
        return false;
    }
    size_t plaintext_length=input_length-tag_length;
    uint8_t cipher_key[32];
    uint8_t nonce[16];
    if(!htls_gost_mgm_key_and_nonce(context,suite,key,iv,sequence,cipher_key,nonce))
    {
        return false;
    }
    hgost_cipher_t cipher=HGOST_CIPHER_KUZNYECHIK;
    if(!htls_gost_mgm_suite_cipher(suite,&cipher))
    {
        htls_secure_zero(cipher_key,sizeof(cipher_key));
        return false;
    }
    hgost_block_context_t block;
    bool ok=hgost_block_set_key(&block,cipher,cipher_key)
            && hgost_mgm_decrypt(&block,nonce,(size_t)context->fixed_iv_length,aad,aad_length,input,plaintext_length,input+plaintext_length,output);
    if(ok)
    {
        *output_length=plaintext_length;
    }
    htls_secure_zero(cipher_key,sizeof(cipher_key));
    return ok;
}

static bool htls_gost_mgm_protect(htls_context_t *context,bool write,uint64_t sequence,const uint8_t *aad,size_t aad_length,const uint8_t *plaintext,size_t plaintext_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((context==NULL) || (context->suite_info==NULL))
    {
        return false;
    }
    const uint8_t *key=write?context->write_enc_key:context->read_enc_key;
    const uint8_t *iv=write?context->write_iv:context->read_iv;
    return htls_gost_mgm_protect_key(context,context->suite_info->htls_tls_identifier,key,iv,sequence,
                                     aad,aad_length,plaintext,plaintext_length,output,output_capacity,output_length);
}

static bool htls_gost_mgm_unprotect(htls_context_t *context,bool write,uint64_t sequence,const uint8_t *aad,size_t aad_length,const uint8_t *input,size_t input_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((context==NULL) || (context->suite_info==NULL))
    {
        return false;
    }
    const uint8_t *key=write?context->write_enc_key:context->read_enc_key;
    const uint8_t *iv=write?context->write_iv:context->read_iv;
    return htls_gost_mgm_unprotect_key(context,context->suite_info->htls_tls_identifier,key,iv,sequence,
                                       aad,aad_length,input,input_length,output,output_capacity,output_length);
}

static size_t htls_tls12_finished_length(const htls_context_t *context)
{
    if((context!=NULL) && (context->suite_info!=NULL)
            && (context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_CTR_OMAC))
    {
        return 32;
    }
    return 12;
}

static bool htls_gost_sign_message(const hgost_curve_t *curve,const uint8_t *private_key_le,const uint8_t *message,size_t message_length,uint8_t *signature)
{
    if((curve==NULL) || (private_key_le==NULL) || ((message==NULL)&&(message_length>0)) || (signature==NULL))
    {
        return false;
    }
    uint8_t digest[64];
    bool ok=false;
    if((curve->bytes==64?hstreebog512(message,message_length,digest):hstreebog256(message,message_length,digest))==0)
    {
        ok=hgost_sign_digest(curve,private_key_le,digest,curve->bytes,NULL,signature);
    }
    htls_secure_zero(digest,sizeof(digest));
    return ok;
}

static bool htls_gost_verify_message(const hgost_curve_t *curve,const uint8_t *public_key,const uint8_t *message,size_t message_length,const uint8_t *signature,size_t signature_length)
{
    if((curve==NULL) || (public_key==NULL) || ((message==NULL)&&(message_length>0)) || (signature==NULL)
            || (signature_length!=(2*curve->bytes)))
    {
        return false;
    }
    uint8_t digest[64];
    bool ok=false;
    if((curve->bytes==64?hstreebog512(message,message_length,digest):hstreebog256(message,message_length,digest))==0)
    {
        ok=hgost_verify_digest(curve,public_key,digest,curve->bytes,signature);
    }
    htls_secure_zero(digest,sizeof(digest));
    return ok;
}
