/*
 * hbox 单元测试
 * PKCS#7/CMS KeyAgree originator证书私钥匹配、rKeyId可选字段、
 * RecipientIdentifier上下文API与SignedData版本计算。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"
#include "hpkcs7_enveloped_test_vectors.h"
#include "hpkcs7_signed_test_vectors.h"
#include "../pki_vectors.h"

static bool p2_decode_hex(const char *hex,std::vector<uint8_t> &output)
{
    if(hex==NULL)
    {
        return false;
    }
    size_t length=strlen(hex);
    if((length%2U)!=0U)
    {
        return false;
    }
    output.assign(length/2U,0U);
    for(size_t i=0; i<output.size(); i++)
    {
        unsigned int value=0;
        if(sscanf(&hex[i*2U],"%2x",&value)!=1)
        {
            output.clear();
            return false;
        }
        output[i]=(uint8_t)value;
    }
    return true;
}

static std::vector<uint8_t> p2_bytes(const char *hex)
{
    std::vector<uint8_t> output;
    if(!p2_decode_hex(hex,output))
    {
        output.clear();
    }
    return output;
}

static bool p2_expect(bool condition,const char *name)
{
    if(!condition)
    {
        printf("hpkcs7_pki_extra_test: FAIL %s\r\n",name);
    }
    return condition;
}

static bool p2_expect_status(hpkcs7_status_t actual,hpkcs7_status_t expected,const char *name)
{
    if(actual!=expected)
    {
        printf("hpkcs7_pki_extra_test: FAIL %s (got %d:%s expected %d:%s)\r\n",
               name,(int)actual,hpkcs7_status_string(actual),(int)expected,hpkcs7_status_string(expected));
        return false;
    }
    return true;
}

static std::vector<uint8_t> p2_tlv(uint8_t tag,const std::vector<uint8_t> &content)
{
    std::vector<uint8_t> out;
    out.push_back(tag);
    size_t length=content.size();
    if(length<128U)
    {
        out.push_back((uint8_t)length);
    }
    else if(length<256U)
    {
        out.push_back(0x81U);
        out.push_back((uint8_t)length);
    }
    else
    {
        out.push_back(0x82U);
        out.push_back((uint8_t)(length>>8));
        out.push_back((uint8_t)length);
    }
    out.insert(out.end(),content.begin(),content.end());
    return out;
}

static std::vector<uint8_t> p2_cat(const std::vector<uint8_t> &left,const std::vector<uint8_t> &right)
{
    std::vector<uint8_t> out=left;
    out.insert(out.end(),right.begin(),right.end());
    return out;
}

struct p2_rsa_material
{
    std::vector<uint8_t> n,e,d,p,q,dp,dq,qinv;
    hx509_private_key_t key;
    bool init()
    {
        if(!p2_decode_hex(hpkcs7_vec_rsa_n,n) || !p2_decode_hex(hpkcs7_vec_rsa_e,e)
                || !p2_decode_hex(hpkcs7_vec_rsa_d,d) || !p2_decode_hex(hpkcs7_vec_rsa_p,p)
                || !p2_decode_hex(hpkcs7_vec_rsa_q,q) || !p2_decode_hex(hpkcs7_vec_rsa_dp,dp)
                || !p2_decode_hex(hpkcs7_vec_rsa_dq,dq) || !p2_decode_hex(hpkcs7_vec_rsa_qinv,qinv))
        {
            return false;
        }
        memset(&key,0,sizeof(key));
        key.rsa_n=n.data(); key.rsa_n_length=n.size();
        key.rsa_e=e.data(); key.rsa_e_length=e.size();
        key.rsa_d=d.data(); key.rsa_d_length=d.size();
        key.rsa_p=p.data(); key.rsa_p_length=p.size();
        key.rsa_q=q.data(); key.rsa_q_length=q.size();
        key.rsa_dp=dp.data(); key.rsa_dp_length=dp.size();
        key.rsa_dq=dq.data(); key.rsa_dq_length=dq.size();
        key.rsa_qinv=qinv.data(); key.rsa_qinv_length=qinv.size();
        return true;
    }
};

struct p2_ec_material
{
    std::vector<uint8_t> priv;
    hx509_private_key_t key;
    bool init()
    {
        if(!p2_decode_hex(hpkcs7_env_vec_ec_priv,priv))
        {
            return false;
        }
        memset(&key,0,sizeof(key));
        key.ec_curve=HX509_EC_CURVE_P256;
        key.ec_private_key=priv.data();
        key.ec_private_key_length=priv.size();
        return true;
    }
};

static hpkcs7_status_t p2_encrypt_enveloped_status(const hpkcs7_recipient_encrypt_params_t *recipient,
        const uint8_t *content,size_t content_length,std::vector<uint8_t> &der)
{
    hpkcs7_enveloped_encrypt_params_t params;
    memset(&params,0,sizeof(params));
    params.cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
    params.content=content;
    params.content_length=content_length;
    params.recipients=recipient;
    params.recipient_count=1U;
    params.allow_weak_algorithms=recipient->agreement_algorithm==HPKCS7_KEY_AGREEMENT_DH;
    size_t length=0U;
    hpkcs7_status_t status=hpkcs7_enveloped_data_encrypt(&params,NULL,0U,&length,NULL);
    if(status!=HPKCS7_OK)
    {
        der.clear();
        return status;
    }
    der.assign(length,0U);
    size_t actual=length;
    status=hpkcs7_enveloped_data_encrypt(&params,der.data(),der.size(),&actual,NULL);
    if(status!=HPKCS7_OK)
    {
        der.clear();
        return status;
    }
    der.resize(actual);
    return HPKCS7_OK;
}

static bool p2_decrypt_plaintext(const std::vector<uint8_t> &der,const hpkcs7_recipient_decrypt_options_t *options,
        const uint8_t *expected,size_t expected_length)
{
    std::vector<uint8_t> plaintext(expected_length+8U,0xA5U);
    size_t plaintext_length=0U;
    hpkcs7_status_t status=hpkcs7_enveloped_data_decrypt(der.data(),der.size(),options,
                            plaintext.data(),plaintext.size(),&plaintext_length,NULL);
    return (status==HPKCS7_OK) && (plaintext_length==expected_length)
           && ((expected_length==0U) || (memcmp(plaintext.data(),expected,expected_length)==0));
}

static bool p2_originator_case(const char *name,
        const std::vector<uint8_t> &recipient_cert,
        const hx509_private_key_t *recipient_key,
        const uint8_t *recipient_raw,size_t recipient_raw_length,
        hpkcs7_key_agreement_algorithm_t agreement,hdh_group_t dh_group,
        const hx509_private_key_t *originator_key,
        const uint8_t *originator_material,size_t originator_material_length,
        const std::vector<uint8_t> &originator_cert,
        const uint8_t *mismatch_material,size_t mismatch_material_length)
{
    bool ok=true;
    static const uint8_t message[]="originator certificate key match";
    size_t message_length=sizeof(message)-1U;
    hpkcs7_recipient_encrypt_params_t recipient;
    memset(&recipient,0,sizeof(recipient));
    recipient.type=HPKCS7_RECIPIENT_INFO_KEY_AGREE;
    recipient.certificate=recipient_cert.data();
    recipient.certificate_length=recipient_cert.size();
    recipient.agreement_algorithm=agreement;
    recipient.dh_group=dh_group;
    recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
    recipient.use_originator_certificate=true;
    recipient.originator_certificate=originator_cert.data();
    recipient.originator_certificate_length=originator_cert.size();
    recipient.originator_private_key=originator_key;
    recipient.originator_private_key_material=originator_material;
    recipient.originator_private_key_material_length=originator_material_length;
    std::vector<uint8_t> der;
    hpkcs7_status_t status=p2_encrypt_enveloped_status(&recipient,message,message_length,der);
    ok=p2_expect_status(status,HPKCS7_OK,name) && ok;
    if(status==HPKCS7_OK)
    {
        hpkcs7_enveloped_data_t data;
        status=hpkcs7_enveloped_data_parse(der.data(),der.size(),NULL,&data);
        ok=p2_expect_status(status,HPKCS7_OK,"originator cert parse") && ok;
        if(status==HPKCS7_OK)
        {
            ok=p2_expect(data.recipient_infos.count==1U
                         && data.recipient_infos.items[0].type==HPKCS7_RECIPIENT_INFO_KEY_AGREE
                         && data.recipient_infos.items[0].content.key_agree.originator.type==HPKCS7_ORIGINATOR_IDENTIFIER_ISSUER_AND_SERIAL,
                         "originator cert identifier") && ok;
            hpkcs7_enveloped_data_free(&data);
        }
        hpkcs7_slice_t extra_cert={originator_cert.data(),originator_cert.size()};
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        options.private_key=recipient_key;
        options.raw_private_key=recipient_raw;
        options.raw_private_key_length=recipient_raw_length;
        options.agreement_algorithm=agreement;
        options.dh_group=dh_group;
        options.allow_weak_algorithms=(agreement==HPKCS7_KEY_AGREEMENT_DH);
        options.extra_certificates=&extra_cert;
        options.extra_certificate_count=1U;
        ok=p2_expect(p2_decrypt_plaintext(der,&options,message,message_length),"originator cert decrypt") && ok;
    }
    hpkcs7_recipient_encrypt_params_t missing=recipient;
    missing.originator_private_key=NULL;
    missing.originator_private_key_material=NULL;
    missing.originator_private_key_material_length=0U;
    std::vector<uint8_t> unused;
    status=p2_encrypt_enveloped_status(&missing,message,message_length,unused);
    ok=p2_expect_status(status,HPKCS7_ERROR_INVALID_PARAMETERS,"originator missing key reject") && ok;
    hpkcs7_recipient_encrypt_params_t mismatch=recipient;
    mismatch.originator_private_key=NULL;
    mismatch.originator_private_key_material=mismatch_material;
    mismatch.originator_private_key_material_length=mismatch_material_length;
    status=p2_encrypt_enveloped_status(&mismatch,message,message_length,unused);
    ok=p2_expect_status(status,HPKCS7_ERROR_INVALID_PARAMETERS,"originator mismatch key reject") && ok;
    return ok;
}

static bool p2_test_originator_certificate(void)
{
    bool ok=true;
    p2_ec_material ec;
    ok=p2_expect(ec.init(),"originator ec material") && ok;
    if(!ok)
    {
        return false;
    }
    std::vector<uint8_t> ec_cert=p2_bytes(hpkcs7_env_vec_ec_cert);
    std::vector<uint8_t> sm2_cert=p2_bytes(hpkcs7_vec_sm2_cert);
    std::vector<uint8_t> sm2_priv=p2_bytes(hpkcs7_vec_sm2_priv);
    hx509_private_key_t sm2_key;
    memset(&sm2_key,0,sizeof(sm2_key));
    sm2_key.sm2_private_key=sm2_priv.data();
    sm2_key.sm2_private_key_length=sm2_priv.size();
    std::vector<uint8_t> gost_cert=p2_bytes(hpkcs7_vec_gost256_cert);
    std::vector<uint8_t> gost_priv=p2_bytes(hpkcs7_vec_gost256_priv);
    hx509_private_key_t gost_key;
    memset(&gost_key,0,sizeof(gost_key));
    gost_key.gost_curve=HGOST_CURVE_GC256B;
    gost_key.gost_private_key=gost_priv.data();
    gost_key.gost_private_key_length=gost_priv.size();
    std::vector<uint8_t> x25519_priv=p2_bytes(p2_vec_x25519_priv);
    std::vector<uint8_t> x25519_cert=p2_bytes(p2_vec_x25519_cert);
    std::vector<uint8_t> x448_priv=p2_bytes(p2_vec_x448_priv);
    std::vector<uint8_t> x448_cert=p2_bytes(p2_vec_x448_cert);
    std::vector<uint8_t> dh_priv=p2_bytes(p2_vec_dh_priv);
    std::vector<uint8_t> dh_cert=p2_bytes(p2_vec_dh_cert);

    uint8_t ec_mismatch[32];
    memset(ec_mismatch,0,sizeof(ec_mismatch));
    ec_mismatch[31]=1U;
    uint8_t sm2_mismatch[32];
    memset(sm2_mismatch,0,sizeof(sm2_mismatch));
    sm2_mismatch[31]=1U;
    uint8_t gost_mismatch[32];
    memset(gost_mismatch,0,sizeof(gost_mismatch));
    gost_mismatch[31]=1U;
    uint8_t x25519_mismatch[32];
    memset(x25519_mismatch,0x11U,sizeof(x25519_mismatch));
    uint8_t x448_mismatch[56];
    memset(x448_mismatch,0x22U,sizeof(x448_mismatch));
    uint8_t dh_mismatch[32];
    memset(dh_mismatch,0x33U,sizeof(dh_mismatch));

    ok=p2_originator_case("ecdh originator cert",ec_cert,&ec.key,NULL,0U,
            HPKCS7_KEY_AGREEMENT_ECDH,(hdh_group_t)0,&ec.key,NULL,0U,ec_cert,
            ec_mismatch,sizeof(ec_mismatch)) && ok;
    ok=p2_originator_case("sm2 originator cert",sm2_cert,&sm2_key,NULL,0U,
            HPKCS7_KEY_AGREEMENT_SM2,(hdh_group_t)0,&sm2_key,NULL,0U,sm2_cert,
            sm2_mismatch,sizeof(sm2_mismatch)) && ok;
    ok=p2_originator_case("gost originator cert",gost_cert,&gost_key,NULL,0U,
            HPKCS7_KEY_AGREEMENT_GOST,(hdh_group_t)0,&gost_key,NULL,0U,gost_cert,
            gost_mismatch,sizeof(gost_mismatch)) && ok;
    ok=p2_originator_case("x25519 originator cert",x25519_cert,NULL,x25519_priv.data(),x25519_priv.size(),
            HPKCS7_KEY_AGREEMENT_X25519,(hdh_group_t)0,NULL,x25519_priv.data(),x25519_priv.size(),x25519_cert,
            x25519_mismatch,sizeof(x25519_mismatch)) && ok;
    ok=p2_originator_case("x448 originator cert",x448_cert,NULL,x448_priv.data(),x448_priv.size(),
            HPKCS7_KEY_AGREEMENT_X448,(hdh_group_t)0,NULL,x448_priv.data(),x448_priv.size(),x448_cert,
            x448_mismatch,sizeof(x448_mismatch)) && ok;
    ok=p2_originator_case("dh originator cert",dh_cert,NULL,dh_priv.data(),dh_priv.size(),
            HPKCS7_KEY_AGREEMENT_DH,HDH_GROUP_FFDHE2048,NULL,dh_priv.data(),dh_priv.size(),dh_cert,
            dh_mismatch,sizeof(dh_mismatch)) && ok;
    {
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_AGREE;
        recipient.certificate=ec_cert.data();
        recipient.certificate_length=ec_cert.size();
        recipient.agreement_algorithm=HPKCS7_KEY_AGREEMENT_HPKE;
        recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        recipient.use_originator_certificate=true;
        recipient.originator_certificate=ec_cert.data();
        recipient.originator_certificate_length=ec_cert.size();
        recipient.originator_private_key=&ec.key;
        static const uint8_t message[]="hpke originator";
        std::vector<uint8_t> der;
        hpkcs7_status_t status=p2_encrypt_enveloped_status(&recipient,message,sizeof(message)-1U,der);
        ok=p2_expect_status(status,HPKCS7_ERROR_INVALID_PARAMETERS,"hpke originator cert reject") && ok;
        recipient.agreement_algorithm=HPKCS7_KEY_AGREEMENT_KEM;
        status=p2_encrypt_enveloped_status(&recipient,message,sizeof(message)-1U,der);
        ok=p2_expect_status(status,HPKCS7_ERROR_INVALID_PARAMETERS,"kem originator cert reject") && ok;
    }
    return ok;
}

struct p2_rkeyid_material
{
    std::vector<uint8_t> ski;
    std::vector<uint8_t> date;
    std::vector<uint8_t> other;
    std::vector<uint8_t> ski_tlv;
    std::vector<uint8_t> date_tlv;
    std::vector<uint8_t> other_tlv;
    bool init()
    {
        ski={0x01,0x02,0x03,0x04};
        ski_tlv=p2_tlv(0x04,ski);
        std::vector<uint8_t> date_text;
        const char *time_text="20270101000000Z";
        date_text.assign(time_text,time_text+strlen(time_text));
        date_tlv=p2_tlv(0x18,date_text);
        date=date_tlv;
        std::vector<uint8_t> oid=p2_tlv(0x06,{0x2A,0x03,0x04});
        std::vector<uint8_t> value=p2_tlv(0x02,{0x01});
        other=p2_tlv(0x30,p2_cat(oid,value));
        other_tlv=other;
        return true;
    }
};

static bool p2_test_rkeyid(void)
{
    bool ok=true;
    p2_rkeyid_material material;
    ok=p2_expect(material.init(),"rkeyid material") && ok;
    struct combo_t
    {
        bool with_date;
        bool with_other;
        const char *name;
    };
    const combo_t combos[]=
    {
        {false,false,"rkeyid ski only"},
        {true,false,"rkeyid ski date"},
        {false,true,"rkeyid ski other"},
        {true,true,"rkeyid ski date other"}
    };
    for(size_t i=0; i<sizeof(combos)/sizeof(combos[0]); i++)
    {
        std::vector<uint8_t> content=material.ski_tlv;
        if(combos[i].with_date)
        {
            content=p2_cat(content,material.date_tlv);
        }
        if(combos[i].with_other)
        {
            content=p2_cat(content,material.other_tlv);
        }
        std::vector<uint8_t> der=p2_tlv(0xA0,content);
        hpkcs7_recipient_identifier_t identifier;
        hpkcs7_status_t status=hpkcs7_recipient_identifier_parse_ex(der.data(),der.size(),NULL,true,&identifier);
        ok=p2_expect_status(status,HPKCS7_OK,combos[i].name) && ok;
        if(status==HPKCS7_OK)
        {
            ok=p2_expect(identifier.type==HPKCS7_RECIPIENT_IDENTIFIER_SUBJECT_KEY_IDENTIFIER,
                         "rkeyid type") && ok;
            ok=p2_expect((identifier.subject_key_identifier_length==material.ski.size())
                         && (memcmp(identifier.subject_key_identifier,material.ski.data(),material.ski.size())==0),
                         "rkeyid ski bytes") && ok;
            ok=p2_expect(identifier.has_date==combos[i].with_date,"rkeyid date flag") && ok;
            if(combos[i].with_date)
            {
                ok=p2_expect((identifier.date_length==material.date.size())
                             && (memcmp(identifier.date,material.date.data(),material.date.size())==0),
                             "rkeyid date bytes") && ok;
            }
            ok=p2_expect(identifier.has_other==combos[i].with_other,"rkeyid other flag") && ok;
            if(combos[i].with_other)
            {
                ok=p2_expect((identifier.other_length==material.other.size())
                             && (memcmp(identifier.other,material.other.data(),material.other.size())==0),
                             "rkeyid other bytes") && ok;
            }
            size_t length=0U;
            status=hpkcs7_recipient_identifier_encode_ex(&identifier,true,NULL,0U,&length,NULL);
            ok=p2_expect_status(status,HPKCS7_OK,"rkeyid encode length") && ok;
            if(status==HPKCS7_OK)
            {
                std::vector<uint8_t> encoded(length,0U);
                size_t actual=length;
                status=hpkcs7_recipient_identifier_encode_ex(&identifier,true,encoded.data(),encoded.size(),&actual,NULL);
                ok=p2_expect_status(status,HPKCS7_OK,"rkeyid encode") && ok;
                ok=p2_expect((actual==der.size()) && (memcmp(encoded.data(),der.data(),der.size())==0),
                             "rkeyid roundtrip") && ok;
            }
            hpkcs7_recipient_identifier_free(&identifier);
        }
        hpkcs7_recipient_identifier_t legacy;
        status=hpkcs7_recipient_identifier_parse(der.data(),der.size(),NULL,&legacy);
        ok=p2_expect(status!=HPKCS7_OK,"rkeyid legacy parse reject") && ok;
        hpkcs7_recipient_identifier_free(&legacy);
    }
    {
        std::vector<std::vector<uint8_t>> invalid;
        invalid.push_back(p2_tlv(0xA0,p2_cat(material.ski_tlv,material.ski_tlv)));
        invalid.push_back(p2_tlv(0xA0,material.date_tlv));
        invalid.push_back(p2_tlv(0xA0,p2_cat(material.ski_tlv,p2_cat(material.date_tlv,material.date_tlv))));
        invalid.push_back(p2_tlv(0xA0,p2_cat(material.ski_tlv,p2_cat(material.other_tlv,material.other_tlv))));
        invalid.push_back(p2_tlv(0xA0,p2_cat(material.ski_tlv,p2_cat(material.other_tlv,material.date_tlv))));
        invalid.push_back(p2_tlv(0xA0,p2_cat(material.ski_tlv,p2_cat(material.date_tlv,p2_cat(material.other_tlv,p2_tlv(0x02,{0}))))));
        std::vector<uint8_t> bad_date_text;
        const char *bad_time="20270230000000Z";
        bad_date_text.assign(bad_time,bad_time+strlen(bad_time));
        invalid.push_back(p2_tlv(0xA0,p2_cat(material.ski_tlv,p2_tlv(0x18,bad_date_text))));
        invalid.push_back(p2_tlv(0xA0,p2_cat(material.ski_tlv,p2_tlv(0x02,{1}))));
        for(size_t i=0; i<invalid.size(); i++)
        {
            hpkcs7_recipient_identifier_t identifier;
            hpkcs7_status_t status=hpkcs7_recipient_identifier_parse_ex(invalid[i].data(),invalid[i].size(),NULL,true,&identifier);
            ok=p2_expect(status!=HPKCS7_OK,"rkeyid invalid reject") && ok;
            hpkcs7_recipient_identifier_free(&identifier);
        }
    }
    return ok;
}

static bool p2_test_recipient_identifier_api(void)
{
    bool ok=true;
    static const uint8_t issuer_serial[]={
        0x30,0x11,0x30,0x0C,0x31,0x0A,0x30,0x08,0x06,0x03,0x55,0x04,0x03,0x0C,0x01,0x41,
        0x02,0x01,0x02
    };
    static const uint8_t primitive_ski[]={0x80,0x04,0x01,0x02,0x03,0x04};
    {
        hpkcs7_recipient_identifier_t identifier;
        hpkcs7_status_t status=hpkcs7_recipient_identifier_parse(issuer_serial,sizeof(issuer_serial),NULL,&identifier);
        ok=p2_expect_status(status,HPKCS7_OK,"legacy issuer parse") && ok;
        if(status==HPKCS7_OK)
        {
            size_t length=0U;
            status=hpkcs7_recipient_identifier_encode(&identifier,NULL,0U,&length,NULL);
            ok=p2_expect_status(status,HPKCS7_OK,"legacy issuer encode length") && ok;
            if(status==HPKCS7_OK)
            {
                std::vector<uint8_t> encoded(length,0U);
                size_t actual=length;
                status=hpkcs7_recipient_identifier_encode(&identifier,encoded.data(),encoded.size(),&actual,NULL);
                ok=p2_expect_status(status,HPKCS7_OK,"legacy issuer encode") && ok;
                ok=p2_expect((actual==sizeof(issuer_serial))
                             && (memcmp(encoded.data(),issuer_serial,sizeof(issuer_serial))==0),
                             "legacy issuer roundtrip") && ok;
            }
        }
        hpkcs7_recipient_identifier_free(&identifier);
    }
    {
        hpkcs7_recipient_identifier_t identifier;
        hpkcs7_status_t status=hpkcs7_recipient_identifier_parse(primitive_ski,sizeof(primitive_ski),NULL,&identifier);
        ok=p2_expect_status(status,HPKCS7_OK,"primitive ski parse") && ok;
        if(status==HPKCS7_OK)
        {
            ok=p2_expect(identifier.type==HPKCS7_RECIPIENT_IDENTIFIER_SUBJECT_KEY_IDENTIFIER
                         && identifier.subject_key_identifier_length==4U
                         && memcmp(identifier.subject_key_identifier,primitive_ski+2,4U)==0,
                         "primitive ski bytes") && ok;
            size_t length=0U;
            status=hpkcs7_recipient_identifier_encode_ex(&identifier,false,NULL,0U,&length,NULL);
            ok=p2_expect_status(status,HPKCS7_OK,"primitive ski encode length") && ok;
            if(status==HPKCS7_OK)
            {
                ok=p2_expect(length==sizeof(primitive_ski),"primitive ski length") && ok;
                std::vector<uint8_t> encoded(length,0xA5U);
                size_t actual=length;
                status=hpkcs7_recipient_identifier_encode_ex(&identifier,false,encoded.data(),encoded.size()-1U,&actual,NULL);
                ok=p2_expect_status(status,HPKCS7_ERROR_BUFFER_TOO_SMALL,"primitive ski short buffer") && ok;
                bool untouched=true;
                for(size_t i=0; i<encoded.size(); i++)
                {
                    if(encoded[i]!=0xA5U)
                    {
                        untouched=false;
                    }
                }
                ok=p2_expect(untouched,"primitive ski short untouched") && ok;
                actual=length;
                status=hpkcs7_recipient_identifier_encode_ex(&identifier,false,encoded.data(),encoded.size(),&actual,NULL);
                ok=p2_expect_status(status,HPKCS7_OK,"primitive ski encode") && ok;
                ok=p2_expect((actual==sizeof(primitive_ski))
                             && (memcmp(encoded.data(),primitive_ski,sizeof(primitive_ski))==0),
                             "primitive ski roundtrip") && ok;
            }
            identifier.has_date=true;
            identifier.date=NULL;
            identifier.date_length=0U;
            status=hpkcs7_recipient_identifier_encode(&identifier,NULL,0U,&length,NULL);
            ok=p2_expect(status!=HPKCS7_OK,"legacy ski date reject") && ok;
            identifier.has_date=false;
        }
        hpkcs7_recipient_identifier_free(&identifier);
    }
    {
        static const uint8_t truncated_primitive[]={0x80,0x04,0x01,0x02};
        hpkcs7_recipient_identifier_t identifier;
        hpkcs7_status_t status=hpkcs7_recipient_identifier_parse(truncated_primitive,sizeof(truncated_primitive),NULL,&identifier);
        ok=p2_expect(status!=HPKCS7_OK,"primitive ski truncated") && ok;
        hpkcs7_recipient_identifier_free(&identifier);
    }
    return ok;
}

static bool p2_der_tlv_info(const std::vector<uint8_t> &der,size_t offset,uint8_t *tag,size_t *header_length,size_t *value_length)
{
    if((offset+2U)>der.size())
    {
        return false;
    }
    *tag=der[offset];
    size_t pos=offset+1U;
    size_t length=der[pos++];
    if((length&0x80U)!=0U)
    {
        size_t count=length&0x7FU;
        if((count==0U) || (count>sizeof(size_t)) || ((pos+count)>der.size()))
        {
            return false;
        }
        length=0U;
        for(size_t i=0; i<count; i++)
        {
            length=(length<<8)|der[pos+i];
        }
        pos+=count;
    }
    if((pos+length)>der.size())
    {
        return false;
    }
    *header_length=pos-offset;
    *value_length=length;
    return true;
}

static bool p2_signed_data_version_offset(const std::vector<uint8_t> &der,size_t *version_offset)
{
    uint8_t tag=0;
    size_t header=0U,value=0U;
    if(!p2_der_tlv_info(der,0U,&tag,&header,&value) || (tag!=0x30U) || ((header+value)!=der.size()))
    {
        return false;
    }
    size_t pos=header;
    size_t end=header+value;
    if(!p2_der_tlv_info(der,pos,&tag,&header,&value) || (tag!=0x06U))
    {
        return false;
    }
    pos+=header+value;
    if(!p2_der_tlv_info(der,pos,&tag,&header,&value) || (tag!=0xA0U))
    {
        return false;
    }
    size_t inner=pos+header;
    size_t inner_end=inner+value;
    if(!p2_der_tlv_info(der,inner,&tag,&header,&value) || (tag!=0x30U))
    {
        return false;
    }
    size_t fields=inner+header;
    size_t fields_end=fields+value;
    if(fields_end>inner_end || fields_end>end)
    {
        return false;
    }
    if(!p2_der_tlv_info(der,fields,&tag,&header,&value) || (tag!=0x02U) || (value!=1U))
    {
        return false;
    }
    *version_offset=fields+header;
    return true;
}

static bool p2_signed_data_sign_case(const char *name,const uint8_t *content_type,size_t content_type_length,
        hpkcs7_signer_identifier_type_t identifier_type,
        bool has_extra_cert,hpkcs7_certificate_choice_type_t extra_cert_type,const std::vector<uint8_t> *extra_cert_der,
        bool has_extra_crl,hpkcs7_revocation_choice_type_t extra_crl_type,const std::vector<uint8_t> *extra_crl_der,
        uint32_t expected_version)
{
    bool ok=true;
    p2_rsa_material rsa;
    ok=p2_expect(rsa.init(),"signed rsa material") && ok;
    if(!ok)
    {
        return false;
    }
    std::vector<uint8_t> rsa_cert=p2_bytes(hpkcs7_vec_rsa_cert);
    static const uint8_t message[]="hello cms\n";
    size_t message_length=sizeof(message)-1U;
    hpkcs7_signer_params_t signer;
    memset(&signer,0,sizeof(signer));
    signer.certificate=rsa_cert.data();
    signer.certificate_length=rsa_cert.size();
    signer.private_key=&rsa.key;
    signer.signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
    signer.digest_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
    signer.identifier_type=identifier_type;
    hpkcs7_certificate_choice_t certificate_choice;
    memset(&certificate_choice,0,sizeof(certificate_choice));
    if(has_extra_cert && (extra_cert_der!=NULL))
    {
        certificate_choice.type=extra_cert_type;
        certificate_choice.der=(uint8_t *)extra_cert_der->data();
        certificate_choice.der_length=extra_cert_der->size();
    }
    hpkcs7_revocation_choice_t crl_choice;
    memset(&crl_choice,0,sizeof(crl_choice));
    if(has_extra_crl && (extra_crl_der!=NULL))
    {
        crl_choice.type=extra_crl_type;
        crl_choice.der=(uint8_t *)extra_crl_der->data();
        crl_choice.der_length=extra_crl_der->size();
    }
    hpkcs7_signed_data_sign_params_t params;
    memset(&params,0,sizeof(params));
    params.content_type=content_type;
    params.content_type_length=content_type_length;
    params.content=message;
    params.content_length=message_length;
    params.signers=&signer;
    params.signer_count=1U;
    if(has_extra_cert)
    {
        params.certificates=&certificate_choice;
        params.certificate_count=1U;
    }
    if(has_extra_crl)
    {
        params.crls=&crl_choice;
        params.crl_count=1U;
    }
    hpkcs7_signed_data_t signed_data;
    hpkcs7_status_t status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
    ok=p2_expect_status(status,HPKCS7_OK,name) && ok;
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signed_data_free(&signed_data);
        return ok;
    }
    ok=p2_expect(signed_data.version==expected_version,"signed exact version") && ok;
    size_t encoded_length=0U;
    status=hpkcs7_signed_data_encode(&signed_data,NULL,0U,&encoded_length,NULL);
    ok=p2_expect_status(status,HPKCS7_OK,"signed encode length") && ok;
    std::vector<uint8_t> encoded;
    if(status==HPKCS7_OK)
    {
        encoded.assign(encoded_length,0U);
        size_t actual=encoded_length;
        status=hpkcs7_signed_data_encode(&signed_data,encoded.data(),encoded.size(),&actual,NULL);
        ok=p2_expect_status(status,HPKCS7_OK,"signed encode") && ok;
        if(status==HPKCS7_OK)
        {
            encoded.resize(actual);
        }
    }
    if(!encoded.empty())
    {
        hpkcs7_signed_data_t parsed;
        status=hpkcs7_signed_data_parse(encoded.data(),encoded.size(),NULL,&parsed);
        ok=p2_expect_status(status,HPKCS7_OK,"signed parse") && ok;
        if(status==HPKCS7_OK)
        {
            ok=p2_expect(parsed.version==expected_version,"signed parse version") && ok;
            hpkcs7_signed_data_verify_options_t options;
            memset(&options,0,sizeof(options));
            status=hpkcs7_signed_data_verify(&parsed,&options,NULL);
            ok=p2_expect_status(status,HPKCS7_OK,"signed verify") && ok;
            hpkcs7_signed_data_free(&parsed);
        }
        if(expected_version>1U)
        {
            size_t version_offset=0U;
            bool located=p2_signed_data_version_offset(encoded,&version_offset);
            ok=p2_expect(located,"signed version offset") && ok;
            if(located)
            {
                std::vector<uint8_t> lowered=encoded;
                lowered[version_offset]=1U;
                hpkcs7_signed_data_t lowered_data;
                status=hpkcs7_signed_data_parse(lowered.data(),lowered.size(),NULL,&lowered_data);
                ok=p2_expect_status(status,HPKCS7_ERROR_MALFORMED,"signed parse lower version reject") && ok;
                hpkcs7_signed_data_free(&lowered_data);
            }
        }
    }
    if(expected_version>1U)
    {
        signed_data.version=1U;
        size_t length=0U;
        status=hpkcs7_signed_data_encode(&signed_data,NULL,0U,&length,NULL);
        ok=p2_expect_status(status,HPKCS7_ERROR_MALFORMED,"signed encode lower version reject") && ok;
        signed_data.version=expected_version;
    }
    hpkcs7_signed_data_free(&signed_data);
    return ok;
}

static bool p2_test_signed_versions(void)
{
    bool ok=true;
    size_t non_data_oid_length=0U;
    const uint8_t *non_data_oid=hpkcs7_content_type_oid(HPKCS7_CONTENT_TYPE_DIGESTED_DATA,&non_data_oid_length);
    std::vector<uint8_t> extended=p2_bytes("a003020101");
    std::vector<uint8_t> v1_attr=p2_bytes("a103020101");
    std::vector<uint8_t> v2_attr=p2_bytes("a203020101");
    std::vector<uint8_t> other_cert=p2_bytes("a303020101");
    std::vector<uint8_t> other_crl=p2_bytes("a103020101");
    ok=p2_signed_data_sign_case("signed data v1",NULL,0U,HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL,
            false,HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE,NULL,false,HPKCS7_REVOCATION_CHOICE_CRL,NULL,1U) && ok;
    ok=p2_signed_data_sign_case("signed data non-data v3",non_data_oid,non_data_oid_length,HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL,
            false,HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE,NULL,false,HPKCS7_REVOCATION_CHOICE_CRL,NULL,3U) && ok;
    ok=p2_signed_data_sign_case("signed data ski signer v3",NULL,0U,HPKCS7_SIGNER_IDENTIFIER_SUBJECT_KEY_IDENTIFIER,
            false,HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE,NULL,false,HPKCS7_REVOCATION_CHOICE_CRL,NULL,3U) && ok;
    ok=p2_signed_data_sign_case("signed data extended v3",NULL,0U,HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL,
            true,HPKCS7_CERTIFICATE_CHOICE_EXTENDED,&extended,false,HPKCS7_REVOCATION_CHOICE_CRL,NULL,3U) && ok;
    ok=p2_signed_data_sign_case("signed data attr v1 v3",NULL,0U,HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL,
            true,HPKCS7_CERTIFICATE_CHOICE_ATTRIBUTE_V1,&v1_attr,false,HPKCS7_REVOCATION_CHOICE_CRL,NULL,3U) && ok;
    ok=p2_signed_data_sign_case("signed data attr v2 v4",NULL,0U,HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL,
            true,HPKCS7_CERTIFICATE_CHOICE_ATTRIBUTE_V2,&v2_attr,false,HPKCS7_REVOCATION_CHOICE_CRL,NULL,4U) && ok;
    ok=p2_signed_data_sign_case("signed data other cert v5",NULL,0U,HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL,
            true,HPKCS7_CERTIFICATE_CHOICE_OTHER,&other_cert,false,HPKCS7_REVOCATION_CHOICE_CRL,NULL,5U) && ok;
    ok=p2_signed_data_sign_case("signed data other crl v5",NULL,0U,HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL,
            false,HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE,NULL,true,HPKCS7_REVOCATION_CHOICE_OTHER,&other_crl,5U) && ok;
    ok=p2_signed_data_sign_case("signed data attr v2 other v5",NULL,0U,HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL,
            true,HPKCS7_CERTIFICATE_CHOICE_ATTRIBUTE_V2,&v2_attr,true,HPKCS7_REVOCATION_CHOICE_OTHER,&other_crl,5U) && ok;
    return ok;
}

int hpkcs7_pki_extra_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=p2_test_originator_certificate() && ok;
    ok=p2_test_rkeyid() && ok;
    ok=p2_test_recipient_identifier_api() && ok;
    ok=p2_test_signed_versions() && ok;
    printf("hpkcs7_pki_extra_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpkcs7_pki_extra_test(argc,argv);
}
