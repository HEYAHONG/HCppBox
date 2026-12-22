/*
 * hbox 单元测试
 * X.509 RFC 3779 critical扩展白名单与
 * AuthorityKeyIdentifier原始keyIdentifier解析/路径构建。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "hbox.h"
#include "../pki_vectors.h"

static bool xp2_decode_hex(const char *hex,std::vector<uint8_t> &output)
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

static bool xp2_expect(bool condition,const char *name)
{
    if(!condition)
    {
        printf("x509_pki_extra_test: FAIL %s\r\n",name);
    }
    return condition;
}

static bool xp2_path(const std::vector<uint8_t> &leaf,const std::vector<uint8_t> &anchor,
        hx509_path_validation_result_t expected,const char *name)
{
    hx509_certificate_der_t trust={anchor.data(),anchor.size()};
    hx509_path_validation_params_t params;
    memset(&params,0,sizeof(params));
    params.trust_anchors=&trust;
    params.trust_anchor_count=1U;
    params.validation_time=(int64_t)1798761600;
    hx509_path_validation_result_t result=hx509_path_validate(leaf.data(),leaf.size(),NULL,0U,&params);
    bool ok=(result==expected);
    if(!ok)
    {
        printf("x509_pki_extra_test: FAIL %s (got %d expected %d)\r\n",name,(int)result,(int)expected);
    }
    return ok;
}

static bool xp2_test_aki_parse(void)
{
    bool ok=true;
    const uint8_t *key_identifier=NULL;
    size_t key_identifier_length=0U;
    {
        static const uint8_t aki_raw[]={0x30,0x08,0x80,0x06,0x04,0x04,0x11,0x22,0x33,0x44};
        ok=xp2_expect(hasn1_x509_authority_key_identifier_parse(aki_raw,sizeof(aki_raw),
                &key_identifier,&key_identifier_length),"aki raw 0404 parse") && ok;
        ok=xp2_expect((key_identifier_length==6U)
                      && (memcmp(key_identifier,aki_raw+4,6U)==0),"aki raw 0404 bytes") && ok;
    }
    {
        static const uint8_t aki_raw[]={0x30,0x04,0x80,0x02,0x04,0x00};
        ok=xp2_expect(hasn1_x509_authority_key_identifier_parse(aki_raw,sizeof(aki_raw),
                &key_identifier,&key_identifier_length),"aki raw 0400 parse") && ok;
        ok=xp2_expect((key_identifier_length==2U)
                      && (key_identifier[0]==0x04U) && (key_identifier[1]==0x00U),
                      "aki raw 0400 bytes") && ok;
    }
    {
        static const uint8_t aki_wrapped[]={0x30,0x0A,0xA0,0x08,0x04,0x06,0x04,0x04,0x11,0x22,0x33,0x44};
        ok=xp2_expect(hasn1_x509_authority_key_identifier_parse(aki_wrapped,sizeof(aki_wrapped),
                &key_identifier,&key_identifier_length),"aki wrapped parse") && ok;
        ok=xp2_expect((key_identifier_length==6U)
                      && (memcmp(key_identifier,aki_wrapped+6,6U)==0),"aki wrapped bytes") && ok;
    }
    {
        static const uint8_t aki_wrapped[]={0x30,0x06,0xA0,0x04,0x04,0x02,0x04,0x00};
        ok=xp2_expect(hasn1_x509_authority_key_identifier_parse(aki_wrapped,sizeof(aki_wrapped),
                &key_identifier,&key_identifier_length),"aki wrapped 0400 parse") && ok;
        ok=xp2_expect((key_identifier_length==2U)
                      && (key_identifier[0]==0x04U) && (key_identifier[1]==0x00U),
                      "aki wrapped 0400 bytes") && ok;
    }
    {
        static const uint8_t aki_constructed_trailing[]={0x30,0x07,0xA0,0x05,0x04,0x02,0x04,0x00,0x00};
        ok=xp2_expect(hasn1_x509_authority_key_identifier_parse(aki_constructed_trailing,
                sizeof(aki_constructed_trailing),&key_identifier,&key_identifier_length),
                "aki constructed trailing parse") && ok;
        ok=xp2_expect((key_identifier_length==5U)
                      && (memcmp(key_identifier,aki_constructed_trailing+4,5U)==0),
                      "aki constructed trailing raw") && ok;
    }
    {
        static const uint8_t aki_issuer_serial[]={
            0x30,0x0E,0x80,0x02,0x04,0x00,
            0xA1,0x05,0x86,0x03,0x61,0x62,0x63,
            0x82,0x01,0x05
        };
        ok=xp2_expect(hasn1_x509_authority_key_identifier_parse(aki_issuer_serial,
                sizeof(aki_issuer_serial),&key_identifier,&key_identifier_length),
                "aki issuer serial parse") && ok;
        ok=xp2_expect((key_identifier_length==2U)
                      && (key_identifier[0]==0x04U) && (key_identifier[1]==0x00U),
                      "aki issuer serial keyid") && ok;
    }
    {
        static const uint8_t aki_out_of_order[]={
            0x30,0x0E,0x80,0x02,0x04,0x00,
            0x82,0x01,0x05,
            0xA1,0x05,0x86,0x03,0x61,0x62,0x63
        };
        ok=xp2_expect(!hasn1_x509_authority_key_identifier_parse(aki_out_of_order,
                sizeof(aki_out_of_order),&key_identifier,&key_identifier_length),
                "aki out of order reject") && ok;
    }
    {
        static const uint8_t aki_duplicate[]={
            0x30,0x08,0x80,0x02,0x04,0x00,0x80,0x02,0x04,0x00
        };
        ok=xp2_expect(!hasn1_x509_authority_key_identifier_parse(aki_duplicate,
                sizeof(aki_duplicate),&key_identifier,&key_identifier_length),
                "aki duplicate reject") && ok;
    }
    {
        static const uint8_t aki_trailing[]={0x30,0x06,0x80,0x02,0x04,0x00,0x00,0x00};
        ok=xp2_expect(!hasn1_x509_authority_key_identifier_parse(aki_trailing,
                sizeof(aki_trailing),&key_identifier,&key_identifier_length),
                "aki trailing reject") && ok;
    }
    {
        static const uint8_t aki_bad_issuer[]={
            0x30,0x07,0x80,0x02,0x04,0x00,0x81,0x01,0xFF
        };
        ok=xp2_expect(!hasn1_x509_authority_key_identifier_parse(aki_bad_issuer,
                sizeof(aki_bad_issuer),&key_identifier,&key_identifier_length),
                "aki bad issuer reject") && ok;
    }
    return ok;
}

static bool xp2_test_paths(void)
{
    bool ok=true;
    std::vector<uint8_t> root1;
    std::vector<uint8_t> root2;
    std::vector<uint8_t> leaf_aki_raw;
    std::vector<uint8_t> leaf_aki_0400;
    std::vector<uint8_t> leaf_aki_wrapped;
    std::vector<uint8_t> leaf_rfc_crit;
    std::vector<uint8_t> leaf_rfc_noncrit;
    if(!xp2_decode_hex(p2_vec_root1,root1)
            || !xp2_decode_hex(p2_vec_root2,root2)
            || !xp2_decode_hex(p2_vec_leaf_aki_raw,leaf_aki_raw)
            || !xp2_decode_hex(p2_vec_leaf_aki_0400,leaf_aki_0400)
            || !xp2_decode_hex(p2_vec_leaf_aki_wrapped,leaf_aki_wrapped)
            || !xp2_decode_hex(p2_vec_leaf_rfc_crit,leaf_rfc_crit)
            || !xp2_decode_hex(p2_vec_leaf_rfc_noncrit,leaf_rfc_noncrit))
    {
        printf("x509_pki_extra_test: vector decode failed\r\n");
        return false;
    }
    ok=xp2_path(leaf_aki_raw,root1,HX509_PATH_VALIDATION_OK,"aki raw path") && ok;
    ok=xp2_path(leaf_aki_0400,root2,HX509_PATH_VALIDATION_OK,"aki 0400 path") && ok;
    ok=xp2_path(leaf_aki_wrapped,root2,HX509_PATH_VALIDATION_OK,"aki wrapped path") && ok;
    ok=xp2_path(leaf_aki_raw,root2,HX509_PATH_VALIDATION_ERROR_ISSUER_NOT_FOUND,"aki mismatch path") && ok;
    ok=xp2_path(leaf_rfc_crit,root1,HX509_PATH_VALIDATION_OK,"rfc3779 critical path") && ok;
    ok=xp2_path(leaf_rfc_noncrit,root1,HX509_PATH_VALIDATION_OK,"rfc3779 noncritical path") && ok;
    return ok;
}

int x509_pki_extra_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=xp2_test_aki_parse() && ok;
    ok=xp2_test_paths() && ok;
    printf("x509_pki_extra_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return x509_pki_extra_test(argc,argv);
}
