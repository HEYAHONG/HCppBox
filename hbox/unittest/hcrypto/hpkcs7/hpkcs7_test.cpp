/*
 * hbox 单元测试
 * PKCS#7/CMS核心结构与DER/BER/PEM严格编解码测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <string>
#include "hbox.h"

static bool hp_test_decode_hex(const char *hex,std::vector<uint8_t> &output)
{
    size_t length=strlen(hex);
    if((length%2)!=0)
    {
        return false;
    }
    output.resize(length/2);
    for(size_t i=0; i<output.size(); i++)
    {
        unsigned int value=0;
        if(sscanf(&hex[i*2],"%2x",&value)!=1)
        {
            return false;
        }
        output[i]=(uint8_t)value;
    }
    return true;
}

static std::vector<uint8_t> hp_test_bytes(const char *hex)
{
    std::vector<uint8_t> output;
    if(!hp_test_decode_hex(hex,output))
    {
        output.clear();
    }
    return output;
}

static std::vector<uint8_t> hp_test_tlv(uint8_t tag,const std::vector<uint8_t> &content)
{
    std::vector<uint8_t> output;
    output.push_back(tag);
    size_t length=content.size();
    if(length<0x80)
    {
        output.push_back((uint8_t)length);
    }
    else
    {
        std::vector<uint8_t> bytes;
        size_t value=length;
        while(value>0)
        {
            bytes.insert(bytes.begin(),(uint8_t)(value&0xFF));
            value>>=8;
        }
        output.push_back((uint8_t)(0x80|bytes.size()));
        output.insert(output.end(),bytes.begin(),bytes.end());
    }
    output.insert(output.end(),content.begin(),content.end());
    return output;
}

static std::vector<uint8_t> hp_test_sequence(const std::vector<uint8_t> &content)
{
    return hp_test_tlv(0x30,content);
}

static std::vector<uint8_t> hp_test_set(const std::vector<uint8_t> &content)
{
    return hp_test_tlv(0x31,content);
}

static std::vector<uint8_t> hp_test_concat(std::initializer_list<std::vector<uint8_t>> parts)
{
    std::vector<uint8_t> output;
    for(const std::vector<uint8_t> &part: parts)
    {
        output.insert(output.end(),part.begin(),part.end());
    }
    return output;
}

static bool hp_test_same(const std::vector<uint8_t> &left,const std::vector<uint8_t> &right)
{
    return (left.size()==right.size()) && (memcmp(left.data(),right.data(),left.size())==0);
}

static bool hp_test_bytes_equal(const uint8_t *data,size_t length,const std::vector<uint8_t> &expected)
{
    return (data!=NULL) && (length==expected.size()) && ((length==0) || (memcmp(data,expected.data(),length)==0));
}

static bool hp_test_expect(bool condition,const char *name)
{
    if(!condition)
    {
        printf("hpkcs7_test: FAIL %s\r\n",name);
    }
    return condition;
}

static bool hp_test_expect_status(hpkcs7_status_t actual,hpkcs7_status_t expected,const char *name)
{
    if(actual!=expected)
    {
        printf("hpkcs7_test: FAIL %s (got %d:%s expected %d:%s)\r\n",name,(int)actual,hpkcs7_status_string(actual),(int)expected,hpkcs7_status_string(expected));
        return false;
    }
    return true;
}

static const uint8_t hp_test_oid_data[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x01};
static const uint8_t hp_test_oid_signed[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x02};

int hpkcs7_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    /* 限制与状态 */
    {
        hpkcs7_limits_t limits;
        memset(&limits,0xFF,sizeof(limits));
        hpkcs7_limits_init(&limits);
        ok=hp_test_expect(limits.max_input_length==HPKCS7_MAX_INPUT_LENGTH,"limits input") && ok;
        ok=hp_test_expect(limits.max_depth==HPKCS7_MAX_DEPTH,"limits depth") && ok;
        ok=hp_test_expect(limits.max_elements==HPKCS7_MAX_ELEMENTS,"limits elements") && ok;
        ok=hp_test_expect(limits.max_content_length==HPKCS7_MAX_CONTENT_LENGTH,"limits content") && ok;
        ok=hp_test_expect(limits.max_oid_length==HPKCS7_MAX_OID_LENGTH,"limits oid") && ok;
        ok=hp_test_expect(limits.max_attributes==HPKCS7_MAX_ATTRIBUTES,"limits attributes") && ok;
        ok=hp_test_expect(limits.max_certificates==HPKCS7_MAX_CERTIFICATES,"limits certs") && ok;
        ok=hp_test_expect(hpkcs7_status_string(HPKCS7_OK)!=NULL,"status ok string") && ok;
        ok=hp_test_expect(strcmp(hpkcs7_status_string((hpkcs7_status_t)-999),"unknown status")==0,"status unknown string") && ok;
    }

    /* OID与内容类型 */
    {
        hpkcs7_oid_t oid;
        hpkcs7_oid_init(&oid);
        std::vector<uint8_t> encoded=hp_test_bytes("06092a864886f70d010701");
        hpkcs7_status_t status=hpkcs7_oid_decode(encoded.data(),encoded.size(),&oid,NULL);
        ok=hp_test_expect_status(status,HPKCS7_OK,"oid decode data") && ok;
        ok=hp_test_expect(hp_test_bytes_equal(oid.data,oid.length,std::vector<uint8_t>(hp_test_oid_data,hp_test_oid_data+sizeof(hp_test_oid_data))),"oid data content") && ok;
        ok=hp_test_expect(hpkcs7_oid_equal(&oid,hp_test_oid_data,sizeof(hp_test_oid_data)),"oid equal") && ok;
        ok=hp_test_expect(hpkcs7_content_type_from_oid(oid.data,oid.length)==HPKCS7_CONTENT_TYPE_DATA,"content type data from oid") && ok;
        std::vector<uint8_t> output;
        size_t required=0;
        status=hpkcs7_oid_encode(&oid,NULL,0,&required,NULL);
        ok=hp_test_expect_status(status,HPKCS7_OK,"oid encode length") && ok;
        ok=hp_test_expect(required==encoded.size(),"oid encode length value") && ok;
        output.resize(required);
        status=hpkcs7_oid_encode(&oid,output.data(),output.size()-1,&required,NULL);
        ok=hp_test_expect_status(status,HPKCS7_ERROR_BUFFER_TOO_SMALL,"oid encode short") && ok;
        status=hpkcs7_oid_encode(&oid,output.data(),output.size(),&required,NULL);
        ok=hp_test_expect_status(status,HPKCS7_OK,"oid encode") && ok;
        ok=hp_test_expect(hp_test_same(output,encoded),"oid encode roundtrip") && ok;
        hpkcs7_oid_free(&oid);
        ok=hp_test_expect(oid.data==NULL && oid.length==0,"oid free zero") && ok;
        for(size_t i=0; i<encoded.size(); i++)
        {
            std::vector<uint8_t> truncated(encoded.begin(),encoded.begin()+i);
            hpkcs7_oid_t temp;
            hpkcs7_oid_init(&temp);
            hpkcs7_status_t st=hpkcs7_oid_decode(truncated.data(),truncated.size(),&temp,NULL);
            ok=hp_test_expect(st!=HPKCS7_OK,"oid truncated reject") && ok;
            hpkcs7_oid_free(&temp);
        }
        std::vector<uint8_t> trailing=hp_test_concat({encoded,{0x00}});
        hpkcs7_oid_t temp;
        hpkcs7_oid_init(&temp);
        ok=hp_test_expect_status(hpkcs7_oid_decode(trailing.data(),trailing.size(),&temp,NULL),HPKCS7_ERROR_TRAILING_DATA,"oid trailing reject") && ok;
        hpkcs7_oid_free(&temp);
        const char *invalid_oids[]=
        {
            "0600",
            "06022a80",
            "060180",
            "06022a86",
            "0500"
        };
        for(size_t i=0; i<sizeof(invalid_oids)/sizeof(invalid_oids[0]); i++)
        {
            std::vector<uint8_t> bad=hp_test_bytes(invalid_oids[i]);
            hpkcs7_oid_t bad_oid;
            hpkcs7_oid_init(&bad_oid);
            hpkcs7_status_t st=hpkcs7_oid_decode(bad.data(),bad.size(),&bad_oid,NULL);
            ok=hp_test_expect(st!=HPKCS7_OK,"oid invalid reject") && ok;
            hpkcs7_oid_free(&bad_oid);
        }
        size_t length=0;
        const uint8_t *content_oid=hpkcs7_content_type_oid(HPKCS7_CONTENT_TYPE_SIGNED_DATA,&length);
        ok=hp_test_expect(content_oid!=NULL && length==sizeof(hp_test_oid_signed) && memcmp(content_oid,hp_test_oid_signed,length)==0,"content oid signed") && ok;
        ok=hp_test_expect(hpkcs7_content_type_oid(HPKCS7_CONTENT_TYPE_UNKNOWN,&length)==NULL && length==0,"content oid unknown") && ok;
        for(int i=(int)HPKCS7_CONTENT_TYPE_DATA; i<=(int)HPKCS7_CONTENT_TYPE_AUTH_ENVELOPED_DATA; i++)
        {
            size_t oid_length=0;
            const uint8_t *oid_bytes=hpkcs7_content_type_oid((hpkcs7_content_type_t)i,&oid_length);
            ok=hp_test_expect(oid_bytes!=NULL && oid_length>0,"content oid mapping") && ok;
            ok=hp_test_expect(hpkcs7_content_type_from_oid(oid_bytes,oid_length)==(hpkcs7_content_type_t)i,"content type roundtrip") && ok;
        }
        hpkcs7_limits_t short_limits;
        hpkcs7_limits_init(&short_limits);
        short_limits.max_oid_length=4;
        status=hpkcs7_oid_decode(encoded.data(),encoded.size(),&temp,&short_limits);
        ok=hp_test_expect_status(status,HPKCS7_ERROR_TOO_LARGE,"oid max length") && ok;
        hpkcs7_oid_free(&temp);
    }

    /* DER/BER校验 */
    {
        std::vector<uint8_t> valid=hp_test_sequence(hp_test_concat({
            hp_test_bytes("020101"),
            hp_test_bytes("0403616263"),
            hp_test_bytes("0101ff"),
            hp_test_bytes("0500")
        }));
        ok=hp_test_expect_status(hpkcs7_der_validate(valid.data(),valid.size(),NULL),HPKCS7_OK,"der valid sequence") && ok;
        ok=hp_test_expect_status(hpkcs7_ber_validate(valid.data(),valid.size(),NULL),HPKCS7_OK,"ber valid sequence") && ok;

        std::vector<uint8_t> nonminimal=hp_test_bytes("308103020101");
        ok=hp_test_expect_status(hpkcs7_der_validate(nonminimal.data(),nonminimal.size(),NULL),HPKCS7_ERROR_NONCANONICAL,"der nonminimal length reject") && ok;
        ok=hp_test_expect_status(hpkcs7_ber_validate(nonminimal.data(),nonminimal.size(),NULL),HPKCS7_OK,"ber nonminimal length accept") && ok;

        std::vector<uint8_t> indefinite=hp_test_bytes("30800201010000");
        ok=hp_test_expect_status(hpkcs7_der_validate(indefinite.data(),indefinite.size(),NULL),HPKCS7_ERROR_NONCANONICAL,"der indefinite reject") && ok;
        ok=hp_test_expect_status(hpkcs7_ber_validate(indefinite.data(),indefinite.size(),NULL),HPKCS7_OK,"ber indefinite accept") && ok;
        std::vector<uint8_t> indefinite_truncated=hp_test_bytes("3080020101");
        ok=hp_test_expect(hpkcs7_ber_validate(indefinite_truncated.data(),indefinite_truncated.size(),NULL)!=HPKCS7_OK,"ber indefinite truncated reject") && ok;
        std::vector<uint8_t> bad_eoc=hp_test_bytes("30800201010001");
        ok=hp_test_expect(hpkcs7_ber_validate(bad_eoc.data(),bad_eoc.size(),NULL)!=HPKCS7_OK,"ber bad eoc reject") && ok;
        std::vector<uint8_t> primitive_indefinite=hp_test_bytes("04800000");
        ok=hp_test_expect(hpkcs7_ber_validate(primitive_indefinite.data(),primitive_indefinite.size(),NULL)!=HPKCS7_OK,"ber primitive indefinite reject") && ok;

        std::vector<uint8_t> noncanonical_bool=hp_test_bytes("010101");
        ok=hp_test_expect_status(hpkcs7_der_validate(noncanonical_bool.data(),noncanonical_bool.size(),NULL),HPKCS7_ERROR_NONCANONICAL,"der boolean noncanonical reject") && ok;
        ok=hp_test_expect_status(hpkcs7_ber_validate(noncanonical_bool.data(),noncanonical_bool.size(),NULL),HPKCS7_OK,"ber boolean noncanonical accept") && ok;
        const char *bad_bools[]={"0100","01020000"};
        for(size_t i=0; i<sizeof(bad_bools)/sizeof(bad_bools[0]); i++)
        {
            std::vector<uint8_t> bad=hp_test_bytes(bad_bools[i]);
            ok=hp_test_expect(hpkcs7_der_validate(bad.data(),bad.size(),NULL)!=HPKCS7_OK,"der bad boolean reject") && ok;
            ok=hp_test_expect(hpkcs7_ber_validate(bad.data(),bad.size(),NULL)!=HPKCS7_OK,"ber bad boolean reject") && ok;
        }

        std::vector<uint8_t> nonminimal_integer=hp_test_bytes("02020001");
        ok=hp_test_expect_status(hpkcs7_der_validate(nonminimal_integer.data(),nonminimal_integer.size(),NULL),HPKCS7_ERROR_NONCANONICAL,"der integer nonminimal reject") && ok;
        std::vector<uint8_t> negative_integer=hp_test_bytes("0201ff");
        ok=hp_test_expect_status(hpkcs7_der_validate(negative_integer.data(),negative_integer.size(),NULL),HPKCS7_OK,"der integer negative generic") && ok;
        std::vector<uint8_t> empty_integer=hp_test_bytes("0200");
        ok=hp_test_expect(hpkcs7_der_validate(empty_integer.data(),empty_integer.size(),NULL)!=HPKCS7_OK,"der integer empty reject") && ok;

        std::vector<uint8_t> constructed_octets=hp_test_bytes("2406040141040142");
        ok=hp_test_expect_status(hpkcs7_der_validate(constructed_octets.data(),constructed_octets.size(),NULL),HPKCS7_ERROR_NONCANONICAL,"der constructed octets reject") && ok;
        ok=hp_test_expect_status(hpkcs7_ber_validate(constructed_octets.data(),constructed_octets.size(),NULL),HPKCS7_OK,"ber constructed octets accept") && ok;
        std::vector<uint8_t> primitive_sequence=hp_test_bytes("1000");
        ok=hp_test_expect(hpkcs7_der_validate(primitive_sequence.data(),primitive_sequence.size(),NULL)!=HPKCS7_OK,"der primitive sequence reject") && ok;
        ok=hp_test_expect(hpkcs7_ber_validate(primitive_sequence.data(),primitive_sequence.size(),NULL)!=HPKCS7_OK,"ber primitive sequence reject") && ok;

        const char *bad_bit_strings[]={"03020101","03020401","030208ff","0300","030204f1"};
        for(size_t i=0; i<sizeof(bad_bit_strings)/sizeof(bad_bit_strings[0]); i++)
        {
            std::vector<uint8_t> bad=hp_test_bytes(bad_bit_strings[i]);
            ok=hp_test_expect(hpkcs7_der_validate(bad.data(),bad.size(),NULL)!=HPKCS7_OK,"der bad bitstring reject") && ok;
        }
        std::vector<uint8_t> valid_bit_string=hp_test_bytes("030204f0");
        ok=hp_test_expect_status(hpkcs7_der_validate(valid_bit_string.data(),valid_bit_string.size(),NULL),HPKCS7_OK,"der valid bitstring") && ok;

        std::vector<uint8_t> null_nonempty=hp_test_bytes("050100");
        ok=hp_test_expect(hpkcs7_der_validate(null_nonempty.data(),null_nonempty.size(),NULL)!=HPKCS7_OK,"der null nonempty reject") && ok;

        std::vector<uint8_t> unsorted_set=hp_test_bytes("3106020102020101");
        ok=hp_test_expect_status(hpkcs7_der_validate(unsorted_set.data(),unsorted_set.size(),NULL),HPKCS7_ERROR_NONCANONICAL,"der set unsorted reject") && ok;
        ok=hp_test_expect_status(hpkcs7_ber_validate(unsorted_set.data(),unsorted_set.size(),NULL),HPKCS7_OK,"ber set unsorted accept") && ok;
        std::vector<uint8_t> sorted_set=hp_test_bytes("3106020101020102");
        ok=hp_test_expect_status(hpkcs7_der_validate(sorted_set.data(),sorted_set.size(),NULL),HPKCS7_OK,"der set sorted accept") && ok;

        std::vector<uint8_t> bad_high_tag=hp_test_bytes("1f8000");
        ok=hp_test_expect(hpkcs7_der_validate(bad_high_tag.data(),bad_high_tag.size(),NULL)!=HPKCS7_OK,"der high tag leading zero reject") && ok;
        std::vector<uint8_t> bad_short_high_tag=hp_test_bytes("1f0500");
        ok=hp_test_expect(hpkcs7_der_validate(bad_short_high_tag.data(),bad_short_high_tag.size(),NULL)!=HPKCS7_OK,"der high tag short reject") && ok;

        std::vector<uint8_t> trailing=hp_test_concat({valid,{0x00}});
        ok=hp_test_expect_status(hpkcs7_der_validate(trailing.data(),trailing.size(),NULL),HPKCS7_ERROR_TRAILING_DATA,"der trailing reject") && ok;
        hpkcs7_tlv_t tlv;
        size_t consumed=0;
        ok=hp_test_expect_status(hpkcs7_tlv_parse(trailing.data(),trailing.size(),HPKCS7_ASN1_DER,NULL,&tlv,&consumed),HPKCS7_OK,"tlv parse prefix") && ok;
        ok=hp_test_expect(consumed==valid.size() && hpkcs7_tlv_is_universal(&tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true),"tlv parse prefix result") && ok;

        const char *bad_der_inputs[]=
        {
            "",
            "30",
            "3001",
            "308101",
            "04820100",
            "3084ffffffff",
            "3089000000000000000000",
            "1f80",
            "3003020101ffff"
        };
        for(size_t i=0; i<sizeof(bad_der_inputs)/sizeof(bad_der_inputs[0]); i++)
        {
            std::vector<uint8_t> bad=hp_test_bytes(bad_der_inputs[i]);
            hpkcs7_status_t st=hpkcs7_der_validate(bad.empty()?NULL:bad.data(),bad.size(),NULL);
            ok=hp_test_expect(st!=HPKCS7_OK,"der malformed reject") && ok;
        }

        hpkcs7_tlv_t good_tlv;
        size_t good_consumed=0;
        ok=hp_test_expect_status(hpkcs7_tlv_parse(valid.data(),valid.size(),HPKCS7_ASN1_DER,NULL,&good_tlv,&good_consumed),HPKCS7_OK,"tlv good") && ok;
        ok=hp_test_expect(hpkcs7_tlv_is_universal(&good_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true) && !hpkcs7_tlv_is_context(&good_tlv,0,true),"tlv predicates") && ok;
    }

    /* 深度、元素数、总长度限制 */
    {
        std::vector<uint8_t> nested=hp_test_bytes("020101");
        for(size_t i=0; i<HPKCS7_MAX_DEPTH+2; i++)
        {
            nested=hp_test_sequence(nested);
        }
        hpkcs7_status_t status=hpkcs7_der_validate(nested.data(),nested.size(),NULL);
        ok=hp_test_expect_status(status,HPKCS7_ERROR_DEPTH_EXCEEDED,"der max depth") && ok;
        hpkcs7_limits_t limits;
        hpkcs7_limits_init(&limits);
        limits.max_depth=2;
        std::vector<uint8_t> level2=hp_test_sequence(hp_test_sequence(hp_test_bytes("020101")));
        ok=hp_test_expect_status(hpkcs7_der_validate(level2.data(),level2.size(),&limits),HPKCS7_OK,"der depth within") && ok;
        std::vector<uint8_t> level3=hp_test_sequence(level2);
        ok=hp_test_expect_status(hpkcs7_der_validate(level3.data(),level3.size(),&limits),HPKCS7_ERROR_DEPTH_EXCEEDED,"der depth exceeded custom") && ok;

        std::vector<uint8_t> many=hp_test_sequence(hp_test_concat({
            hp_test_bytes("020101"),hp_test_bytes("020102"),hp_test_bytes("020103")
        }));
        hpkcs7_limits_init(&limits);
        limits.max_elements=3;
        ok=hp_test_expect_status(hpkcs7_der_validate(many.data(),many.size(),&limits),HPKCS7_ERROR_TOO_MANY_ELEMENTS,"der max elements") && ok;
        limits.max_elements=4;
        ok=hp_test_expect_status(hpkcs7_der_validate(many.data(),many.size(),&limits),HPKCS7_OK,"der elements within") && ok;

        hpkcs7_limits_init(&limits);
        limits.max_input_length=4;
        ok=hp_test_expect_status(hpkcs7_der_validate(many.data(),many.size(),&limits),HPKCS7_ERROR_TOO_LARGE,"der max input") && ok;
    }

    /* 版本与整数 */
    {
        const struct
        {
            const char *hex;
            uint32_t value;
        } cases[]=
        {
            {"020100",0},
            {"020101",1},
            {"02017f",127},
            {"02020080",128},
            {"020200ff",255},
            {"02020100",256},
            {"020500ffffffff",0xFFFFFFFFu}
        };
        for(size_t i=0; i<sizeof(cases)/sizeof(cases[0]); i++)
        {
            std::vector<uint8_t> der=hp_test_bytes(cases[i].hex);
            uint32_t value=0;
            ok=hp_test_expect_status(hpkcs7_version_parse(der.data(),der.size(),&value,NULL),HPKCS7_OK,"version parse") && ok;
            ok=hp_test_expect(value==cases[i].value,"version parse value") && ok;
            std::vector<uint8_t> encoded;
            size_t required=0;
            ok=hp_test_expect_status(hpkcs7_version_encode(cases[i].value,NULL,0,&required),HPKCS7_OK,"version encode length") && ok;
            ok=hp_test_expect(required==der.size(),"version encode length value") && ok;
            encoded.resize(required);
            ok=hp_test_expect_status(hpkcs7_version_encode(cases[i].value,encoded.data(),encoded.size(),&required),HPKCS7_OK,"version encode") && ok;
            ok=hp_test_expect(hp_test_same(encoded,der),"version encode roundtrip") && ok;
        }
        const char *bad_versions[]=
        {
            "0201ff",
            "02020001",
            "0200",
            "02050100000000",
            "0400",
            "02010100"
        };
        for(size_t i=0; i<sizeof(bad_versions)/sizeof(bad_versions[0]); i++)
        {
            std::vector<uint8_t> bad=hp_test_bytes(bad_versions[i]);
            uint32_t value=0;
            ok=hp_test_expect(hpkcs7_version_parse(bad.data(),bad.size(),&value,NULL)!=HPKCS7_OK,"version invalid reject") && ok;
        }
        std::vector<uint8_t> out;
        size_t required=0;
        ok=hp_test_expect_status(hpkcs7_version_encode(1,NULL,0,&required),HPKCS7_OK,"version encode query") && ok;
        out.assign(required,0xAA);
        ok=hp_test_expect_status(hpkcs7_version_encode(1,out.data(),required-1,&required),HPKCS7_ERROR_BUFFER_TOO_SMALL,"version encode short") && ok;
        ok=hp_test_expect(out[0]==0xAA,"version encode short untouched") && ok;
    }

    /* AlgorithmIdentifier */
    {
        std::vector<uint8_t> with_null=hp_test_bytes("300d06092a864886f70d0101010500");
        hpkcs7_algorithm_identifier_t alg;
        hpkcs7_algorithm_identifier_init(&alg);
        hpkcs7_status_t status=hpkcs7_algorithm_identifier_parse(with_null.data(),with_null.size(),&alg,NULL);
        ok=hp_test_expect_status(status,HPKCS7_OK,"algorithm parse") && ok;
        ok=hp_test_expect(hp_test_bytes_equal(alg.algorithm.data,alg.algorithm.length,std::vector<uint8_t>(hp_test_bytes("2a864886f70d010101"))),"algorithm oid") && ok;
        ok=hp_test_expect(alg.has_parameters && alg.parameters_length==2 && alg.parameters[0]==0x05 && alg.parameters[1]==0x00,"algorithm params") && ok;
        std::vector<uint8_t> encoded;
        size_t required=0;
        ok=hp_test_expect_status(hpkcs7_algorithm_identifier_encode(&alg,NULL,0,&required,NULL),HPKCS7_OK,"algorithm encode length") && ok;
        ok=hp_test_expect(required==with_null.size(),"algorithm encode length value") && ok;
        encoded.resize(required);
        ok=hp_test_expect_status(hpkcs7_algorithm_identifier_encode(&alg,encoded.data(),encoded.size(),&required,NULL),HPKCS7_OK,"algorithm encode") && ok;
        ok=hp_test_expect(hp_test_same(encoded,with_null),"algorithm encode roundtrip") && ok;
        hpkcs7_algorithm_identifier_free(&alg);
        ok=hp_test_expect(alg.algorithm.data==NULL && alg.parameters==NULL && !alg.has_parameters,"algorithm free") && ok;

        std::vector<uint8_t> no_params=hp_test_bytes("300b06092a864886f70d010105");
        status=hpkcs7_algorithm_identifier_parse(no_params.data(),no_params.size(),&alg,NULL);
        ok=hp_test_expect_status(status,HPKCS7_OK,"algorithm parse absent params") && ok;
        ok=hp_test_expect(!alg.has_parameters && alg.parameters==NULL,"algorithm absent params") && ok;
        hpkcs7_algorithm_identifier_free(&alg);

        std::vector<uint8_t> seq_params=hp_test_concat({hp_test_bytes("06092a864886f70d010101"),hp_test_bytes("3003020105")});
        std::vector<uint8_t> seq_params_der=hp_test_sequence(seq_params);
        status=hpkcs7_algorithm_identifier_parse(seq_params_der.data(),seq_params_der.size(),&alg,NULL);
        ok=hp_test_expect_status(status,HPKCS7_OK,"algorithm parse sequence params") && ok;
        ok=hp_test_expect(alg.has_parameters && alg.parameters_length==5,"algorithm sequence params") && ok;
        hpkcs7_algorithm_identifier_free(&alg);

        status=hpkcs7_algorithm_identifier_set(&alg,hp_test_oid_data,sizeof(hp_test_oid_data),NULL,0,NULL);
        ok=hp_test_expect_status(status,HPKCS7_OK,"algorithm set") && ok;
        ok=hp_test_expect(alg.algorithm.length==sizeof(hp_test_oid_data) && !alg.has_parameters,"algorithm set fields") && ok;
        hpkcs7_algorithm_identifier_free(&alg);

        const char *bad_algorithms[]=
        {
            "3000",
            "30020600",
            "300306010203",
            "300806092a864886f70d01010105",
            "300c06092a864886f70d010101050000",
            "300f06092a864886f70d010101050100",
            "300d06092a864886f70d010101020101"
        };
        for(size_t i=0; i<sizeof(bad_algorithms)/sizeof(bad_algorithms[0]); i++)
        {
            std::vector<uint8_t> bad=hp_test_bytes(bad_algorithms[i]);
            hpkcs7_algorithm_identifier_init(&alg);
            status=hpkcs7_algorithm_identifier_parse(bad.data(),bad.size(),&alg,NULL);
            ok=hp_test_expect(status!=HPKCS7_OK,"algorithm invalid reject") && ok;
            hpkcs7_algorithm_identifier_free(&alg);
        }
        hpkcs7_limits_t limits;
        hpkcs7_limits_init(&limits);
        limits.max_algorithm_parameters_length=4;
        hpkcs7_algorithm_identifier_init(&alg);
        status=hpkcs7_algorithm_identifier_parse(seq_params_der.data(),seq_params_der.size(),&alg,&limits);
        ok=hp_test_expect_status(status,HPKCS7_ERROR_TOO_LARGE,"algorithm params max length") && ok;
        hpkcs7_algorithm_identifier_free(&alg);
    }

    /* Attribute与属性集合 */
    {
        std::vector<uint8_t> attr1=hp_test_bytes("301806092a864886f70d010903310b06092a864886f70d010701");
        std::vector<uint8_t> attr2=hp_test_bytes("301106092a864886f70d01090431040402aabb");
        std::vector<uint8_t> set_der=hp_test_set(hp_test_concat({attr2,attr1}));
        hpkcs7_attributes_t attributes;
        hpkcs7_attributes_init(&attributes);
        hpkcs7_status_t status=hpkcs7_attributes_parse(set_der.data(),set_der.size(),NULL,&attributes);
        ok=hp_test_expect_status(status,HPKCS7_OK,"attributes parse") && ok;
        ok=hp_test_expect(attributes.count==2,"attributes count") && ok;
        const hpkcs7_attribute_t *found=NULL;
        const uint8_t attr_type_content_type[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x03};
        ok=hp_test_expect_status(hpkcs7_attributes_get(&attributes,attr_type_content_type,sizeof(attr_type_content_type),&found),HPKCS7_OK,"attributes get") && ok;
        ok=hp_test_expect(found!=NULL && found->value_count==1 && found->value_lengths[0]==11,"attributes get value") && ok;
        std::vector<uint8_t> missing_oid=hp_test_bytes("2a0304");
        ok=hp_test_expect_status(hpkcs7_attributes_get(&attributes,missing_oid.data(),missing_oid.size(),&found),HPKCS7_ERROR_MISSING,"attributes get missing") && ok;
        std::vector<uint8_t> encoded;
        size_t required=0;
        ok=hp_test_expect_status(hpkcs7_attributes_encode(&attributes,NULL,0,&required,NULL),HPKCS7_OK,"attributes encode length") && ok;
        ok=hp_test_expect(required==set_der.size(),"attributes encode length value") && ok;
        encoded.resize(required);
        ok=hp_test_expect_status(hpkcs7_attributes_encode(&attributes,encoded.data(),encoded.size(),&required,NULL),HPKCS7_OK,"attributes encode") && ok;
        ok=hp_test_expect(hp_test_same(encoded,set_der),"attributes encode roundtrip") && ok;
        hpkcs7_attributes_free(&attributes);
        ok=hp_test_expect(attributes.items==NULL && attributes.count==0,"attributes free") && ok;

        hpkcs7_attribute_t single;
        hpkcs7_attribute_init(&single);
        status=hpkcs7_attribute_parse(attr1.data(),attr1.size(),NULL,&single);
        ok=hp_test_expect_status(status,HPKCS7_OK,"attribute parse") && ok;
        ok=hp_test_expect(single.value_count==1 && single.value_lengths[0]==11,"attribute parse value") && ok;
        required=0;
        ok=hp_test_expect_status(hpkcs7_attribute_encode(&single,NULL,0,&required,NULL),HPKCS7_OK,"attribute encode length") && ok;
        ok=hp_test_expect(required==attr1.size(),"attribute encode length value") && ok;
        encoded.resize(required);
        ok=hp_test_expect_status(hpkcs7_attribute_encode(&single,encoded.data(),encoded.size(),&required,NULL),HPKCS7_OK,"attribute encode") && ok;
        ok=hp_test_expect(hp_test_same(encoded,attr1),"attribute encode roundtrip") && ok;
        hpkcs7_attribute_free(&single);
        ok=hp_test_expect(single.type.data==NULL && single.values==NULL && single.value_count==0,"attribute free") && ok;

        std::vector<uint8_t> reverse_set=hp_test_set(hp_test_concat({attr1,attr2}));
        hpkcs7_attributes_init(&attributes);
        status=hpkcs7_attributes_parse(reverse_set.data(),reverse_set.size(),NULL,&attributes);
        ok=hp_test_expect_status(status,HPKCS7_ERROR_NONCANONICAL,"attributes unsorted reject") && ok;
        hpkcs7_attributes_free(&attributes);

        std::vector<uint8_t> duplicate_set=hp_test_set(hp_test_concat({attr1,attr1}));
        hpkcs7_attributes_init(&attributes);
        status=hpkcs7_attributes_parse(duplicate_set.data(),duplicate_set.size(),NULL,&attributes);
        ok=hp_test_expect_status(status,HPKCS7_ERROR_DUPLICATE,"attributes duplicate reject") && ok;
        hpkcs7_attributes_free(&attributes);

        std::vector<uint8_t> empty_values=hp_test_bytes("300d06092a864886f70d0109043100");
        hpkcs7_attributes_init(&attributes);
        status=hpkcs7_attributes_parse(hp_test_set(empty_values).data(),hp_test_set(empty_values).size(),NULL,&attributes);
        ok=hp_test_expect(status!=HPKCS7_OK,"attributes empty values reject") && ok;
        hpkcs7_attributes_free(&attributes);

        hpkcs7_limits_t limits;
        hpkcs7_limits_init(&limits);
        limits.max_attributes=1;
        hpkcs7_attributes_init(&attributes);
        status=hpkcs7_attributes_parse(set_der.data(),set_der.size(),&limits,&attributes);
        ok=hp_test_expect_status(status,HPKCS7_ERROR_TOO_MANY_ELEMENTS,"attributes count limit") && ok;
        hpkcs7_attributes_free(&attributes);

        std::vector<uint8_t> two_values=hp_test_bytes("301306092a864886f70d0109043106040101040102");
        std::vector<uint8_t> two_values_set=hp_test_set(two_values);
        hpkcs7_limits_init(&limits);
        limits.max_attribute_values=1;
        hpkcs7_attributes_init(&attributes);
        status=hpkcs7_attributes_parse(two_values_set.data(),two_values_set.size(),&limits,&attributes);
        ok=hp_test_expect_status(status,HPKCS7_ERROR_TOO_MANY_ELEMENTS,"attribute values limit") && ok;
        hpkcs7_attributes_free(&attributes);

        /* 编码时自动按SET OF规则排序两个属性 */
        hpkcs7_attributes_t constructed;
        hpkcs7_attributes_init(&constructed);
        constructed.items=(hpkcs7_attribute_t *)hmalloc(2*sizeof(hpkcs7_attribute_t));
        memset(constructed.items,0,2*sizeof(hpkcs7_attribute_t));
        constructed.count=2;
        std::vector<uint8_t> value_null=hp_test_bytes("0500");
        std::vector<uint8_t> value_octet=hp_test_bytes("0401aa");
        ok=hp_test_expect_status(hpkcs7_oid_copy(&constructed.items[0].type,hp_test_oid_data,sizeof(hp_test_oid_data),NULL),HPKCS7_OK,"attr0 oid") && ok;
        constructed.items[0].value_count=1;
        constructed.items[0].values=(uint8_t **)hmalloc(sizeof(uint8_t *));
        constructed.items[0].value_lengths=(size_t *)hmalloc(sizeof(size_t));
        constructed.items[0].values[0]=(uint8_t *)hmalloc(value_null.size());
        memcpy(constructed.items[0].values[0],value_null.data(),value_null.size());
        constructed.items[0].value_lengths[0]=value_null.size();
        const uint8_t oid_signed[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x02};
        ok=hp_test_expect_status(hpkcs7_oid_copy(&constructed.items[1].type,oid_signed,sizeof(oid_signed),NULL),HPKCS7_OK,"attr1 oid") && ok;
        constructed.items[1].value_count=1;
        constructed.items[1].values=(uint8_t **)hmalloc(sizeof(uint8_t *));
        constructed.items[1].value_lengths=(size_t *)hmalloc(sizeof(size_t));
        constructed.items[1].values[0]=(uint8_t *)hmalloc(value_octet.size());
        memcpy(constructed.items[1].values[0],value_octet.data(),value_octet.size());
        constructed.items[1].value_lengths[0]=value_octet.size();
        required=0;
        status=hpkcs7_attributes_encode(&constructed,NULL,0,&required,NULL);
        ok=hp_test_expect_status(status,HPKCS7_OK,"attributes encode constructed length") && ok;
        std::vector<uint8_t> constructed_der(required);
        status=hpkcs7_attributes_encode(&constructed,constructed_der.data(),constructed_der.size(),&required,NULL);
        ok=hp_test_expect_status(status,HPKCS7_OK,"attributes encode constructed") && ok;
        hpkcs7_attributes_t parsed;
        hpkcs7_attributes_init(&parsed);
        status=hpkcs7_attributes_parse(constructed_der.data(),constructed_der.size(),NULL,&parsed);
        ok=hp_test_expect_status(status,HPKCS7_OK,"attributes encode constructed parse") && ok;
        ok=hp_test_expect(parsed.count==2,"attributes encode constructed count") && ok;
        hpkcs7_attributes_free(&parsed);
        hpkcs7_attributes_t duplicate_attributes;
        hpkcs7_attributes_init(&duplicate_attributes);
        duplicate_attributes.items=(hpkcs7_attribute_t *)hmalloc(2*sizeof(hpkcs7_attribute_t));
        memset(duplicate_attributes.items,0,2*sizeof(hpkcs7_attribute_t));
        duplicate_attributes.count=2;
        for(size_t i=0; i<2; i++)
        {
            hpkcs7_oid_copy(&duplicate_attributes.items[i].type,hp_test_oid_data,sizeof(hp_test_oid_data),NULL);
            duplicate_attributes.items[i].value_count=1;
            duplicate_attributes.items[i].values=(uint8_t **)hmalloc(sizeof(uint8_t *));
            duplicate_attributes.items[i].value_lengths=(size_t *)hmalloc(sizeof(size_t));
            duplicate_attributes.items[i].values[0]=(uint8_t *)hmalloc(value_null.size());
            memcpy(duplicate_attributes.items[i].values[0],value_null.data(),value_null.size());
            duplicate_attributes.items[i].value_lengths[0]=value_null.size();
        }
        status=hpkcs7_attributes_encode(&duplicate_attributes,NULL,0,&required,NULL);
        ok=hp_test_expect_status(status,HPKCS7_ERROR_DUPLICATE,"attributes encode duplicate reject") && ok;
        hpkcs7_attributes_free(&duplicate_attributes);
        hpkcs7_attributes_free(&constructed);
    }

    /* ContentInfo与PEM */
    {
        std::vector<uint8_t> data_der=hp_test_bytes("301406092a864886f70d010701a007040568656c6c6f");
        hpkcs7_content_info_t info;
        hpkcs7_content_info_init(&info);
        hpkcs7_status_t status=hpkcs7_content_info_parse(data_der.data(),data_der.size(),NULL,&info);
        ok=hp_test_expect_status(status,HPKCS7_OK,"content info parse data") && ok;
        ok=hp_test_expect(info.known_type==HPKCS7_CONTENT_TYPE_DATA && info.has_content,"content info data type") && ok;
        ok=hp_test_expect(hp_test_bytes_equal(info.data,info.data_length,std::vector<uint8_t>{'h','e','l','l','o'}),"content info data value") && ok;
        ok=hp_test_expect(hpkcs7_oid_equal(&info.content_type,hp_test_oid_data,sizeof(hp_test_oid_data)),"content info oid") && ok;
        std::vector<uint8_t> encoded;
        size_t required=0;
        ok=hp_test_expect_status(hpkcs7_content_info_encode(&info,NULL,0,&required,NULL),HPKCS7_OK,"content info encode length") && ok;
        ok=hp_test_expect(required==data_der.size(),"content info encode length value") && ok;
        encoded.resize(required);
        ok=hp_test_expect_status(hpkcs7_content_info_encode(&info,encoded.data(),encoded.size(),&required,NULL),HPKCS7_OK,"content info encode") && ok;
        ok=hp_test_expect(hp_test_same(encoded,data_der),"content info encode roundtrip") && ok;
        hpkcs7_content_info_free(&info);
        ok=hp_test_expect(info.content_type.data==NULL && info.content==NULL && info.data==NULL,"content info free") && ok;

        hpkcs7_content_info_init(&info);
        ok=hp_test_expect_status(hpkcs7_content_info_set_data(&info,(const uint8_t *)"hello",5,NULL),HPKCS7_OK,"content info set data") && ok;
        required=0;
        encoded.assign(data_der.size()+4,0xAA);
        ok=hp_test_expect_status(hpkcs7_content_info_encode(&info,encoded.data(),data_der.size()-1,&required,NULL),HPKCS7_ERROR_BUFFER_TOO_SMALL,"content info encode short") && ok;
        ok=hp_test_expect(encoded[0]==0xAA,"content info encode short untouched") && ok;
        ok=hp_test_expect_status(hpkcs7_content_info_encode(&info,encoded.data(),encoded.size(),&required,NULL),HPKCS7_OK,"content info encode set data") && ok;
        ok=hp_test_expect(required==data_der.size() && hp_test_same(std::vector<uint8_t>(encoded.begin(),encoded.begin()+required),data_der),"content info set data roundtrip") && ok;
        hpkcs7_content_info_free(&info);

        std::vector<uint8_t> empty_data=hp_test_bytes("300f06092a864886f70d010701a0020400");
        hpkcs7_content_info_init(&info);
        ok=hp_test_expect_status(hpkcs7_content_info_set_data(&info,NULL,0,NULL),HPKCS7_OK,"content info empty data set") && ok;
        required=0;
        ok=hp_test_expect_status(hpkcs7_content_info_encode(&info,NULL,0,&required,NULL),HPKCS7_OK,"content info empty data length") && ok;
        encoded.resize(required);
        ok=hp_test_expect_status(hpkcs7_content_info_encode(&info,encoded.data(),encoded.size(),&required,NULL),HPKCS7_OK,"content info empty data encode") && ok;
        ok=hp_test_expect(hp_test_same(encoded,empty_data),"content info empty data der") && ok;
        hpkcs7_content_info_free(&info);

        std::vector<uint8_t> signed_der=hp_test_bytes("302306092a864886f70d010702a01630140201013100300b06092a864886f70d0107013100");
        hpkcs7_content_info_init(&info);
        status=hpkcs7_content_info_parse(signed_der.data(),signed_der.size(),NULL,&info);
        ok=hp_test_expect_status(status,HPKCS7_OK,"content info signed parse") && ok;
        ok=hp_test_expect(info.known_type==HPKCS7_CONTENT_TYPE_SIGNED_DATA && info.data==NULL && info.data_length==0,"content info signed opaque") && ok;
        ok=hp_test_expect(info.content_length==22 && info.content[0]==0x30 && info.content[1]==0x14,"content info signed raw content") && ok;
        required=0;
        ok=hp_test_expect_status(hpkcs7_content_info_encode(&info,NULL,0,&required,NULL),HPKCS7_OK,"content info signed encode length") && ok;
        encoded.resize(required);
        ok=hp_test_expect_status(hpkcs7_content_info_encode(&info,encoded.data(),encoded.size(),&required,NULL),HPKCS7_OK,"content info signed encode") && ok;
        ok=hp_test_expect(hp_test_same(encoded,signed_der),"content info signed roundtrip") && ok;
        hpkcs7_content_info_free(&info);

        /* 其余内容类型容器 */
        for(int i=(int)HPKCS7_CONTENT_TYPE_SIGNED_DATA; i<=(int)HPKCS7_CONTENT_TYPE_AUTH_ENVELOPED_DATA; i++)
        {
            size_t oid_length=0;
            const uint8_t *oid_bytes=hpkcs7_content_type_oid((hpkcs7_content_type_t)i,&oid_length);
            std::vector<uint8_t> oid_tlv=hp_test_tlv(0x06,std::vector<uint8_t>(oid_bytes,oid_bytes+oid_length));
            std::vector<uint8_t> wrapper=hp_test_tlv(0xA0,hp_test_bytes("0400"));
            std::vector<uint8_t> der=hp_test_sequence(hp_test_concat({oid_tlv,wrapper}));
            hpkcs7_content_info_init(&info);
            status=hpkcs7_content_info_parse(der.data(),der.size(),NULL,&info);
            ok=hp_test_expect(status==HPKCS7_OK && info.known_type==(hpkcs7_content_type_t)i,"content info all container parse") && ok;
            hpkcs7_content_info_free(&info);
        }

        const char *bad_content_infos[]=
        {
            "300b06092a864886f70d010701",
            "301206092a864886f70d010701a0050400",
            "300f06022a03a009040700000000000000",
            "301406092a864886f70d010701a007040568656c6c6f00",
            "301606092a864886f70d010701a009040568656c6c6f0000",
            "301306092a864886f70d0107018102040500",
            "301306092a864886f70d010701a20204050000",
            "301606092a864886f70d010701a009020101040568656c",
            "30811406092a864886f70d010701a007040568656c6c6f"
        };
        for(size_t i=0; i<sizeof(bad_content_infos)/sizeof(bad_content_infos[0]); i++)
        {
            std::vector<uint8_t> bad=hp_test_bytes(bad_content_infos[i]);
            hpkcs7_content_info_init(&info);
            status=hpkcs7_content_info_parse(bad.data(),bad.size(),NULL,&info);
            ok=hp_test_expect(status!=HPKCS7_OK,"content info invalid reject") && ok;
            hpkcs7_content_info_free(&info);
        }
        /* 显式[0]内两个TLV应拒绝 */
        std::vector<uint8_t> two_inner=hp_test_sequence(hp_test_concat({
            hp_test_bytes("06092a864886f70d010701"),
            hp_test_tlv(0xA0,hp_test_concat({hp_test_bytes("0400"),hp_test_bytes("0400")}))
        }));
        hpkcs7_content_info_init(&info);
        ok=hp_test_expect_status(hpkcs7_content_info_parse(two_inner.data(),two_inner.size(),NULL,&info),HPKCS7_ERROR_TRAILING_DATA,"content info explicit trailing") && ok;
        hpkcs7_content_info_free(&info);

        std::vector<uint8_t> unknown_oid_content=hp_test_sequence(hp_test_concat({
            hp_test_bytes("06022a03"),
            hp_test_tlv(0xA0,hp_test_bytes("0400"))
        }));
        hpkcs7_content_info_init(&info);
        ok=hp_test_expect_status(hpkcs7_content_info_parse(unknown_oid_content.data(),unknown_oid_content.size(),NULL,&info),HPKCS7_ERROR_UNKNOWN_OID,"content info unknown oid") && ok;
        hpkcs7_content_info_free(&info);

        std::vector<uint8_t> wrong_data_content=hp_test_sequence(hp_test_concat({
            hp_test_bytes("06092a864886f70d010701"),
            hp_test_tlv(0xA0,hp_test_bytes("020101"))
        }));
        hpkcs7_content_info_init(&info);
        ok=hp_test_expect_status(hpkcs7_content_info_parse(wrong_data_content.data(),wrong_data_content.size(),NULL,&info),HPKCS7_ERROR_UNEXPECTED_TAG,"content info data wrong inner tag") && ok;
        hpkcs7_content_info_free(&info);

        /* PEM */
        std::string data_pem="-----BEGIN CMS-----\nMBQGCSqGSIb3DQEHAaAHBAVoZWxsbw==\n-----END CMS-----\n";
        uint8_t buffer[64];
        size_t der_length=0;
        status=hpkcs7_pem_decode((const uint8_t *)data_pem.data(),data_pem.size(),"CMS",NULL,0,&der_length,NULL);
        ok=hp_test_expect_status(status,HPKCS7_OK,"pem decode length") && ok;
        ok=hp_test_expect(der_length==data_der.size(),"pem decode length value") && ok;
        status=hpkcs7_pem_decode((const uint8_t *)data_pem.data(),data_pem.size(),"CMS",buffer,data_der.size()-1,&der_length,NULL);
        ok=hp_test_expect_status(status,HPKCS7_ERROR_BUFFER_TOO_SMALL,"pem decode short") && ok;
        status=hpkcs7_pem_decode((const uint8_t *)data_pem.data(),data_pem.size(),"CMS",buffer,sizeof(buffer),&der_length,NULL);
        ok=hp_test_expect_status(status,HPKCS7_OK,"pem decode") && ok;
        ok=hp_test_expect(der_length==data_der.size() && memcmp(buffer,data_der.data(),der_length)==0,"pem decode value") && ok;
        status=hpkcs7_pem_decode((const uint8_t *)data_pem.data(),data_pem.size(),"PKCS7",buffer,sizeof(buffer),&der_length,NULL);
        ok=hp_test_expect(status!=HPKCS7_OK,"pem wrong label reject") && ok;

        std::string crlf_pem="  \r\n-----BEGIN CMS-----\r\nMBQGCSqGSIb3DQEHAaAHBAVoZWxsbw==\r\n-----END CMS-----\r\n\t ";
        status=hpkcs7_pem_decode((const uint8_t *)crlf_pem.data(),crlf_pem.size(),"CMS",buffer,sizeof(buffer),&der_length,NULL);
        ok=hp_test_expect_status(status,HPKCS7_OK,"pem crlf whitespace") && ok;

        const char *bad_pems[]=
        {
            "",
            "-----BEGIN CMS-----\n",
            "-----BEGIN CMS-----\nMBQGCSqGSIb3DQEHAaAHBAVoZWxsbw==\n",
            "-----BEGIN CMS-----\nMBQGCSqGSIb3DQEHAaAHBAVoZWxsbw==\n-----END PKCS7-----\n",
            "hello-----BEGIN CMS-----\nMBQGCSqGSIb3DQEHAaAHBAVoZWxsbw==\n-----END CMS-----\n",
            "-----BEGIN CMS-----\nMBQGCSqGSIb3DQEHAaAHBAVoZWxsbw==\n-----END CMS-----\nextra\n",
            "-----BEGIN CMS-----\nMBQGCSqGSIb3DQEHAaAHBAVoZWxsbw==\n-----END CMS-----\n-----BEGIN CMS-----\nMBQGCSqGSIb3DQEHAaAHBAVoZWxsbw==\n-----END CMS-----\n",
            "-----BEGIN CMS-----\n!!!!\n-----END CMS-----\n",
            "-----BEGIN CMS-----\n\n-----END CMS-----\n",
            "-----BEGIN -----\nAAAA\n-----END -----\n",
            "-----BEGIN CMS-----\nMBQGCSqGSIb3DQEHAaAHBAVoZWxsbw==\n-----END CMS-----   \n"
        };
        for(size_t i=0; i<sizeof(bad_pems)/sizeof(bad_pems[0]); i++)
        {
            size_t length=0;
            status=hpkcs7_pem_decode((const uint8_t *)bad_pems[i],strlen(bad_pems[i]),NULL,buffer,sizeof(buffer),&length,NULL);
            ok=hp_test_expect(status!=HPKCS7_OK,"pem invalid reject") && ok;
        }
        size_t pem_required=0;
        status=hpkcs7_pem_encode(data_der.data(),data_der.size(),"CMS",NULL,0,&pem_required);
        ok=hp_test_expect_status(status,HPKCS7_OK,"pem encode length") && ok;
        ok=hp_test_expect(pem_required==data_pem.size(),"pem encode length value") && ok;
        std::vector<uint8_t> pem_output(pem_required);
        status=hpkcs7_pem_encode(data_der.data(),data_der.size(),"CMS",pem_output.data(),pem_output.size(),&pem_required);
        ok=hp_test_expect_status(status,HPKCS7_OK,"pem encode") && ok;
        ok=hp_test_expect(pem_required==data_pem.size() && memcmp(pem_output.data(),data_pem.data(),data_pem.size())==0,"pem encode value") && ok;
        status=hpkcs7_pem_encode(data_der.data(),data_der.size(),"BAD-LABEL",pem_output.data(),pem_output.size(),&pem_required);
        ok=hp_test_expect(status!=HPKCS7_OK,"pem encode bad label") && ok;
        status=hpkcs7_pem_encode(data_der.data(),data_der.size(),"CMS",pem_output.data(),pem_output.size()-1,&pem_required);
        ok=hp_test_expect_status(status,HPKCS7_ERROR_BUFFER_TOO_SMALL,"pem encode short") && ok;

        hpkcs7_content_info_init(&info);
        status=hpkcs7_content_info_parse_pem((const uint8_t *)data_pem.data(),data_pem.size(),"CMS",NULL,&info);
        ok=hp_test_expect_status(status,HPKCS7_OK,"content info parse pem") && ok;
        ok=hp_test_expect(hp_test_bytes_equal(info.data,info.data_length,std::vector<uint8_t>{'h','e','l','l','o'}),"content info parse pem data") && ok;
        hpkcs7_content_info_free(&info);

        std::string signed_pem="-----BEGIN PKCS7-----\nMCMGCSqGSIb3DQEHAqAWMBQCAQExADALBgkqhkiG9w0BBwExAA==\n-----END PKCS7-----\n";
        hpkcs7_content_info_init(&info);
        status=hpkcs7_content_info_parse_pem((const uint8_t *)signed_pem.data(),signed_pem.size(),"PKCS7",NULL,&info);
        ok=hp_test_expect_status(status,HPKCS7_OK,"content info parse pkcs7 pem") && ok;
        ok=hp_test_expect(info.known_type==HPKCS7_CONTENT_TYPE_SIGNED_DATA,"content info parse pkcs7 pem type") && ok;
        hpkcs7_content_info_free(&info);
        status=hpkcs7_content_info_parse_pem((const uint8_t *)signed_pem.data(),signed_pem.size(),"CMS",NULL,&info);
        ok=hp_test_expect(status!=HPKCS7_OK,"content info parse pem wrong label") && ok;
        hpkcs7_content_info_free(&info);

        hpkcs7_limits_t limits;
        hpkcs7_limits_init(&limits);
        limits.max_content_length=4;
        ok=hp_test_expect_status(hpkcs7_content_info_parse(data_der.data(),data_der.size(),&limits,&info),HPKCS7_ERROR_TOO_LARGE,"content info content limit") && ok;
        hpkcs7_content_info_free(&info);
    }

    /* 证书与CRL引用 */
    {
        hpkcs7_certificate_choice_t choice;
        memset(&choice,0,sizeof(choice));
        const struct
        {
            const char *hex;
            hpkcs7_certificate_choice_type_t type;
        } cert_cases[]=
        {
            {"3003020101",HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE},
            {"a003020101",HPKCS7_CERTIFICATE_CHOICE_EXTENDED},
            {"a103020101",HPKCS7_CERTIFICATE_CHOICE_ATTRIBUTE_V1},
            {"a203020101",HPKCS7_CERTIFICATE_CHOICE_ATTRIBUTE_V2},
            {"a303020101",HPKCS7_CERTIFICATE_CHOICE_OTHER}
        };
        for(size_t i=0; i<sizeof(cert_cases)/sizeof(cert_cases[0]); i++)
        {
            std::vector<uint8_t> der=hp_test_bytes(cert_cases[i].hex);
            hpkcs7_status_t status=hpkcs7_certificate_choice_parse(der.data(),der.size(),NULL,&choice);
            ok=hp_test_expect_status(status,HPKCS7_OK,"certificate choice parse") && ok;
            ok=hp_test_expect(choice.type==cert_cases[i].type,"certificate choice type") && ok;
            std::vector<uint8_t> encoded(der.size());
            size_t encoded_length=0;
            ok=hp_test_expect_status(hpkcs7_certificate_choice_encode(&choice,encoded.data(),encoded.size(),&encoded_length,NULL),HPKCS7_OK,"certificate choice encode") && ok;
            ok=hp_test_expect(encoded_length==der.size() && hp_test_same(encoded,der),"certificate choice roundtrip") && ok;
            hpkcs7_certificate_choice_free(&choice);
        }
        std::vector<uint8_t> bad_choice=hp_test_bytes("a403020101");
        hpkcs7_status_t bad_status=hpkcs7_certificate_choice_parse(bad_choice.data(),bad_choice.size(),NULL,&choice);
        ok=hp_test_expect(bad_status!=HPKCS7_OK,"certificate choice invalid") && ok;
        hpkcs7_certificate_choice_free(&choice);

        std::vector<uint8_t> cert_set_der=hp_test_tlv(0xA0,hp_test_concat({hp_test_bytes("3003020101"),hp_test_bytes("a003020101")}));
        hpkcs7_certificate_set_t cert_set;
        hpkcs7_certificate_set_init(&cert_set);
        hpkcs7_status_t status=hpkcs7_certificate_set_parse(cert_set_der.data(),cert_set_der.size(),NULL,&cert_set);
        ok=hp_test_expect_status(status,HPKCS7_OK,"certificate set parse") && ok;
        ok=hp_test_expect(cert_set.count==2 && cert_set.items[0].type==HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE && cert_set.items[1].type==HPKCS7_CERTIFICATE_CHOICE_EXTENDED,"certificate set items") && ok;
        std::vector<uint8_t> encoded;
        size_t required=0;
        ok=hp_test_expect_status(hpkcs7_certificate_set_encode(&cert_set,NULL,0,&required,NULL),HPKCS7_OK,"certificate set encode length") && ok;
        ok=hp_test_expect(required==cert_set_der.size(),"certificate set encode length value") && ok;
        encoded.resize(required);
        ok=hp_test_expect_status(hpkcs7_certificate_set_encode(&cert_set,encoded.data(),encoded.size(),&required,NULL),HPKCS7_OK,"certificate set encode") && ok;
        ok=hp_test_expect(hp_test_same(encoded,cert_set_der),"certificate set roundtrip") && ok;
        hpkcs7_certificate_set_free(&cert_set);

        std::vector<uint8_t> cert_set_unsorted=hp_test_tlv(0xA0,hp_test_concat({hp_test_bytes("a003020101"),hp_test_bytes("3003020101")}));
        hpkcs7_certificate_set_init(&cert_set);
        status=hpkcs7_certificate_set_parse(cert_set_unsorted.data(),cert_set_unsorted.size(),NULL,&cert_set);
        ok=hp_test_expect_status(status,HPKCS7_ERROR_NONCANONICAL,"certificate set unsorted reject") && ok;
        hpkcs7_certificate_set_free(&cert_set);

        hpkcs7_limits_t limits;
        hpkcs7_limits_init(&limits);
        limits.max_certificates=1;
        hpkcs7_certificate_set_init(&cert_set);
        status=hpkcs7_certificate_set_parse(cert_set_der.data(),cert_set_der.size(),&limits,&cert_set);
        ok=hp_test_expect_status(status,HPKCS7_ERROR_TOO_MANY_ELEMENTS,"certificate set limit") && ok;
        hpkcs7_certificate_set_free(&cert_set);

        hpkcs7_revocation_choice_t rev_choice;
        memset(&rev_choice,0,sizeof(rev_choice));
        std::vector<uint8_t> crl_der=hp_test_bytes("3003020101");
        status=hpkcs7_revocation_choice_parse(crl_der.data(),crl_der.size(),NULL,&rev_choice);
        ok=hp_test_expect_status(status,HPKCS7_OK,"revocation choice parse crl") && ok;
        ok=hp_test_expect(rev_choice.type==HPKCS7_REVOCATION_CHOICE_CRL,"revocation choice crl type") && ok;
        hpkcs7_revocation_choice_free(&rev_choice);
        std::vector<uint8_t> other_crl=hp_test_bytes("a103020101");
        status=hpkcs7_revocation_choice_parse(other_crl.data(),other_crl.size(),NULL,&rev_choice);
        ok=hp_test_expect_status(status,HPKCS7_OK,"revocation choice parse other") && ok;
        ok=hp_test_expect(rev_choice.type==HPKCS7_REVOCATION_CHOICE_OTHER,"revocation choice other type") && ok;
        hpkcs7_revocation_choice_free(&rev_choice);
        std::vector<uint8_t> bad_rev=hp_test_bytes("a003020101");
        ok=hp_test_expect(hpkcs7_revocation_choice_parse(bad_rev.data(),bad_rev.size(),NULL,&rev_choice)!=HPKCS7_OK,"revocation choice invalid") && ok;
        hpkcs7_revocation_choice_free(&rev_choice);

        std::vector<uint8_t> rev_set_der=hp_test_tlv(0xA1,hp_test_concat({hp_test_bytes("3003020101"),hp_test_bytes("a103020101")}));
        hpkcs7_revocation_set_t rev_set;
        hpkcs7_revocation_set_init(&rev_set);
        status=hpkcs7_revocation_set_parse(rev_set_der.data(),rev_set_der.size(),NULL,&rev_set);
        ok=hp_test_expect_status(status,HPKCS7_OK,"revocation set parse") && ok;
        ok=hp_test_expect(rev_set.count==2 && rev_set.items[0].type==HPKCS7_REVOCATION_CHOICE_CRL && rev_set.items[1].type==HPKCS7_REVOCATION_CHOICE_OTHER,"revocation set items") && ok;
        required=0;
        ok=hp_test_expect_status(hpkcs7_revocation_set_encode(&rev_set,NULL,0,&required,NULL),HPKCS7_OK,"revocation set encode length") && ok;
        encoded.resize(required);
        ok=hp_test_expect_status(hpkcs7_revocation_set_encode(&rev_set,encoded.data(),encoded.size(),&required,NULL),HPKCS7_OK,"revocation set encode") && ok;
        ok=hp_test_expect(hp_test_same(encoded,rev_set_der),"revocation set roundtrip") && ok;
        hpkcs7_revocation_set_free(&rev_set);
        hpkcs7_limits_init(&limits);
        limits.max_crls=1;
        hpkcs7_revocation_set_init(&rev_set);
        status=hpkcs7_revocation_set_parse(rev_set_der.data(),rev_set_der.size(),&limits,&rev_set);
        ok=hp_test_expect_status(status,HPKCS7_ERROR_TOO_MANY_ELEMENTS,"revocation set limit") && ok;
        hpkcs7_revocation_set_free(&rev_set);
    }

    printf("hpkcs7_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpkcs7_test(argc,argv);
}
