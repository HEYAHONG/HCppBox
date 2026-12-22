/*
 * hbox 单元测试
 * ASN.1 BOOLEAN/DER值保持与无模板重编码测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "hbox.h"

static bool bool_eq(bool left,bool right)
{
    return left==right;
}

static bool test_boolean_basic(void)
{
    bool ok=true;
    const uint8_t encoded_false[]={0x01,0x01,0x00};
    const uint8_t encoded_true[]={0x01,0x01,0xFF};
    for(size_t i=0; i<2; i++)
    {
        const uint8_t *input=(i==0)?encoded_false:encoded_true;
        bool expected=(i!=0);
        for(int encoding_index=0; encoding_index<2; encoding_index++)
        {
            hasn1_ber_encoding_t encoding=(encoding_index==0)?HASN1_BER_ENCODING_DER:HASN1_BER_ENCODING_BER;
            hasn1_ber_boolean_t parsed;
            ok=ok && (hasn1_ber_boolean_parse(&parsed,input,3,encoding)==HASN1_BER_OK);
            ok=ok && bool_eq(parsed.value,expected);
            ok=ok && parsed.tlv.canonical_der;
            ok=ok && (parsed.tlv.raw==input) && (parsed.tlv.raw_length==3);
            ok=ok && (parsed.tlv.value==input+2) && (parsed.tlv.value_length==1);
            size_t consumed=0;
            ok=ok && (hasn1_ber_boolean_get(&parsed,input,3,encoding,&consumed)==HASN1_BER_OK);
            ok=ok && (consumed==3);
        }
    }
    uint8_t output[8]={0};
    size_t output_length=0;
    ok=ok && (hasn1_ber_boolean_encode(false,NULL,0,&output_length)==HASN1_BER_OK) && (output_length==3);
    ok=ok && (hasn1_ber_boolean_encode(false,output,sizeof(output),&output_length)==HASN1_BER_OK);
    ok=ok && (output_length==3) && (memcmp(output,encoded_false,3)==0);
    ok=ok && (hasn1_ber_boolean_encode(true,output,sizeof(output),&output_length)==HASN1_BER_OK);
    ok=ok && (output_length==3) && (memcmp(output,encoded_true,3)==0);
    memset(output,0x5A,sizeof(output));
    ok=ok && (hasn1_ber_boolean_encode(true,output,2,&output_length)==HASN1_BER_ERROR_BUFFER_TOO_SMALL);
    ok=ok && (output_length==3);
    bool unchanged=true;
    for(size_t j=0; j<sizeof(output); j++)
    {
        unchanged=unchanged && (output[j]==0x5A);
    }
    ok=ok && unchanged;
    ok=ok && (hasn1_ber_boolean_encode(true,output,3,NULL)==HASN1_BER_ERROR_INVALID_ARGUMENT);
    ok=ok && (hasn1_ber_boolean_parse(NULL,encoded_true,3,HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_INVALID_ARGUMENT);
    ok=ok && (hasn1_ber_boolean_parse(NULL,NULL,3,HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_INVALID_ARGUMENT);
    return ok;
}

static bool test_boolean_noncanonical(void)
{
    bool ok=true;
    static const uint8_t noncanonical_values[]={0x01,0x02,0x7F,0x80,0xFE};
    for(size_t i=0; i<sizeof(noncanonical_values); i++)
    {
        uint8_t input[3]={0x01,0x01,noncanonical_values[i]};
        hasn1_ber_boolean_t parsed;
        ok=ok && (hasn1_ber_boolean_parse(&parsed,input,sizeof(input),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_NONCANONICAL);
        ok=ok && (parsed.tlv.raw==NULL) && !parsed.value;
        memset(&parsed,0xA5,sizeof(parsed));
        ok=ok && (hasn1_ber_boolean_parse(&parsed,input,sizeof(input),HASN1_BER_ENCODING_BER)==HASN1_BER_OK);
        ok=ok && parsed.value && !parsed.tlv.canonical_der;
        ok=ok && (parsed.tlv.raw==input) && (parsed.tlv.raw_length==3);
        ok=ok && (parsed.tlv.value[0]==noncanonical_values[i]);
        uint8_t output[4]={0};
        size_t output_length=0;
        ok=ok && (hasn1_ber_boolean_reencode(&parsed,output,sizeof(output),&output_length)==HASN1_BER_OK);
        ok=ok && (output_length==3) && (output[0]==0x01) && (output[1]==0x01) && (output[2]==0xFF);
        output_length=0;
        bool value=false;
        ok=ok && (hasn1_ber_boolean_normalize(input,sizeof(input),HASN1_BER_ENCODING_BER,output,sizeof(output),&output_length,&value)==HASN1_BER_OK);
        ok=ok && value && (output_length==3) && (output[2]==0xFF);
        ok=ok && (hasn1_ber_boolean_normalize(input,sizeof(input),HASN1_BER_ENCODING_DER,output,sizeof(output),&output_length,&value)==HASN1_BER_ERROR_NONCANONICAL);
        ok=ok && !value;
    }
    const uint8_t canonical_false[]={0x01,0x01,0x00};
    uint8_t output[4]={0};
    size_t output_length=0;
    bool value=true;
    ok=ok && (hasn1_ber_boolean_normalize(canonical_false,sizeof(canonical_false),HASN1_BER_ENCODING_DER,output,sizeof(output),&output_length,&value)==HASN1_BER_OK);
    ok=ok && !value && (output_length==3) && (output[2]==0x00);
    ok=ok && (hasn1_ber_boolean_normalize(canonical_false,sizeof(canonical_false),HASN1_BER_ENCODING_DER,NULL,0,&output_length,&value)==HASN1_BER_OK);
    ok=ok && (output_length==3);
    memset(output,0x5A,sizeof(output));
    output_length=0;
    ok=ok && (hasn1_ber_boolean_normalize(canonical_false,sizeof(canonical_false),HASN1_BER_ENCODING_DER,output,2,&output_length,&value)==HASN1_BER_ERROR_BUFFER_TOO_SMALL);
    ok=ok && (output_length==3) && (output[0]==0x5A) && (output[2]==0x5A);
    return ok;
}

static bool test_boolean_negative(void)
{
    bool ok=true;
    hasn1_ber_boolean_t parsed;
    ok=ok && (hasn1_ber_boolean_parse(&parsed,NULL,0,HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_INVALID_ARGUMENT);
    const uint8_t empty_pointer[1]={0x01};
    ok=ok && (hasn1_ber_boolean_parse(&parsed,empty_pointer,0,HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_TRUNCATED);
    const uint8_t truncated_tag[]={0x01};
    const uint8_t truncated_value[]={0x01,0x01};
    ok=ok && (hasn1_ber_boolean_parse(&parsed,truncated_tag,sizeof(truncated_tag),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_TRUNCATED);
    ok=ok && (hasn1_ber_boolean_parse(&parsed,truncated_value,sizeof(truncated_value),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_TRUNCATED);
    const uint8_t wrong_tag[]={0x02,0x01,0x00};
    ok=ok && (hasn1_ber_boolean_parse(&parsed,wrong_tag,sizeof(wrong_tag),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_UNEXPECTED_TAG);
    const uint8_t wrong_length_empty[]={0x01,0x00};
    const uint8_t wrong_length_two[]={0x01,0x02,0x00,0x00};
    ok=ok && (hasn1_ber_boolean_parse(&parsed,wrong_length_empty,sizeof(wrong_length_empty),HASN1_BER_ENCODING_BER)==HASN1_BER_ERROR_MALFORMED);
    ok=ok && (hasn1_ber_boolean_parse(&parsed,wrong_length_two,sizeof(wrong_length_two),HASN1_BER_ENCODING_BER)==HASN1_BER_ERROR_MALFORMED);
    const uint8_t constructed_bool[]={0x21,0x03,0x01,0x01,0xFF};
    ok=ok && (hasn1_ber_boolean_parse(&parsed,constructed_bool,sizeof(constructed_bool),HASN1_BER_ENCODING_BER)==HASN1_BER_ERROR_MALFORMED);
    const uint8_t trailing[]={0x01,0x01,0x00,0x00};
    size_t consumed=0;
    ok=ok && (hasn1_ber_boolean_get(&parsed,trailing,sizeof(trailing),HASN1_BER_ENCODING_DER,&consumed)==HASN1_BER_OK);
    ok=ok && (consumed==3) && !parsed.value;
    ok=ok && (hasn1_ber_boolean_parse(&parsed,trailing,sizeof(trailing),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_TRAILING_DATA);
    ok=ok && (parsed.tlv.raw==NULL);
    ok=ok && (hasn1_ber_boolean_parse(&parsed,wrong_tag,sizeof(wrong_tag),(hasn1_ber_encoding_t)99)==HASN1_BER_ERROR_INVALID_ARGUMENT);
    ok=ok && (hasn1_ber_boolean_encode(true,NULL,0,NULL)==HASN1_BER_ERROR_INVALID_ARGUMENT);
    return ok;
}

static bool test_raw_copy(void)
{
    bool ok=true;
    hasn1_ber_raw_t raw;
    hasn1_ber_raw_init(&raw);
    ok=ok && (raw.data==NULL) && (raw.length==0);
    const uint8_t source[]={0x30,0x03,0x01,0x01,0xFF};
    ok=ok && (hasn1_ber_raw_copy(&raw,source,sizeof(source))==HASN1_BER_OK);
    ok=ok && (raw.length==sizeof(source)) && (raw.data!=NULL) && (raw.data!=source)
       && (memcmp(raw.data,source,sizeof(source))==0);
    hasn1_ber_raw_free(&raw);
    ok=ok && (raw.data==NULL) && (raw.length==0);
    hasn1_ber_raw_free(&raw);
    ok=ok && (hasn1_ber_raw_copy(&raw,NULL,0)==HASN1_BER_OK) && (raw.data==NULL);
    const uint8_t byte=0x00;
    ok=ok && (hasn1_ber_raw_copy(&raw,&byte,1)==HASN1_BER_OK) && (raw.length==1);
    ok=ok && (hasn1_ber_raw_copy(&raw,NULL,1)==HASN1_BER_ERROR_INVALID_ARGUMENT);
    ok=ok && (raw.length==1);
    hasn1_ber_raw_free(&raw);
    ok=ok && (hasn1_ber_raw_copy(NULL,source,sizeof(source))==HASN1_BER_ERROR_INVALID_ARGUMENT);
    return ok;
}

static const hdefaults_api_table_t *raw_failure_saved_table=NULL;
static hdefaults_api_table_t raw_failure_table;
static bool raw_failure_active=false;

static void *raw_failure_alloc(size_t size,void *usr)
{
    if(raw_failure_active)
    {
        return NULL;
    }
    return raw_failure_saved_table->mem_alloc(size,usr);
}

static void raw_failure_free(void *ptr,void *usr)
{
    raw_failure_saved_table->mem_free(ptr,usr);
}

static bool test_raw_allocation_failure(void)
{
    bool ok=true;
    raw_failure_saved_table=hdefaults_get_api_table();
    raw_failure_table=*raw_failure_saved_table;
    raw_failure_table.mem_alloc=raw_failure_alloc;
    raw_failure_table.mem_free=raw_failure_free;
    hdefaults_set_api_table(&raw_failure_table);
    hasn1_ber_raw_t raw;
    hasn1_ber_raw_init(&raw);
    const uint8_t source[]={0x04,0x01,0xAA};
    hasn1_ber_status_t status=hasn1_ber_raw_copy(&raw,source,sizeof(source));
    ok=ok && (status==HASN1_BER_OK) && (raw.length==sizeof(source));
    raw_failure_active=true;
    status=hasn1_ber_raw_copy(&raw,source,sizeof(source));
    raw_failure_active=false;
    ok=ok && (status==HASN1_BER_ERROR_ALLOCATION);
    ok=ok && (raw.data==NULL) && (raw.length==0);
    status=hasn1_ber_raw_copy(&raw,source,sizeof(source));
    ok=ok && (status==HASN1_BER_OK) && (raw.length==sizeof(source))
       && (memcmp(raw.data,source,sizeof(source))==0);
    hasn1_ber_raw_free(&raw);
    hdefaults_set_api_table(raw_failure_saved_table);
    raw_failure_saved_table=NULL;
    return ok;
}

static bool test_tlv_normalization(void)
{
    bool ok=true;
    const uint8_t sequence_der[]={0x30,0x0A,0x01,0x01,0xFF,0x02,0x01,0x05,0x04,0x02,0xAA,0xBB};
    hasn1_ber_tlv_t tlv;
    size_t consumed=0;
    ok=ok && (hasn1_ber_tlv_get(&tlv,sequence_der,sizeof(sequence_der),HASN1_BER_ENCODING_DER,&consumed)==HASN1_BER_OK);
    ok=ok && (consumed==sizeof(sequence_der)) && tlv.constructed && !tlv.indefinite && tlv.canonical_der;
    ok=ok && (tlv.raw==sequence_der) && (tlv.raw_length==sizeof(sequence_der));
    ok=ok && (tlv.value==sequence_der+2) && (tlv.value_length==10);
    ok=ok && (hasn1_ber_tlv_validate(sequence_der,sizeof(sequence_der),HASN1_BER_ENCODING_DER)==HASN1_BER_OK);
    ok=ok && (hasn1_ber_tlv_validate(sequence_der,sizeof(sequence_der),HASN1_BER_ENCODING_BER)==HASN1_BER_OK);
    bool was_canonical=false;
    size_t output_length=0;
    ok=ok && (hasn1_ber_tlv_normalize(sequence_der,sizeof(sequence_der),NULL,0,&output_length,&was_canonical)==HASN1_BER_OK);
    ok=ok && (output_length==sizeof(sequence_der)) && was_canonical;

    const uint8_t long_length[]={0x04,0x81,0x03,0xAA,0xBB,0xCC};
    ok=ok && (hasn1_ber_tlv_validate(long_length,sizeof(long_length),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_NONCANONICAL);
    ok=ok && (hasn1_ber_tlv_validate(long_length,sizeof(long_length),HASN1_BER_ENCODING_BER)==HASN1_BER_OK);
    ok=ok && (hasn1_ber_tlv_get(&tlv,long_length,sizeof(long_length),HASN1_BER_ENCODING_BER,&consumed)==HASN1_BER_OK);
    ok=ok && !tlv.canonical_der && (tlv.raw_length==6) && (tlv.value_length==3);
    uint8_t normalized[32]={0};
    output_length=0;
    ok=ok && (hasn1_ber_tlv_normalize(long_length,sizeof(long_length),normalized,sizeof(normalized),&output_length,&was_canonical)==HASN1_BER_OK);
    {
        const uint8_t expected[]={0x04,0x03,0xAA,0xBB,0xCC};
        ok=ok && !was_canonical && (output_length==sizeof(expected)) && (memcmp(normalized,expected,sizeof(expected))==0);
        ok=ok && (hasn1_ber_tlv_normalize(normalized,output_length,NULL,0,&output_length,&was_canonical)==HASN1_BER_OK);
        ok=ok && was_canonical;
    }

    const uint8_t indefinite[]={0x30,0x80,0x01,0x01,0x01,0x00,0x00};
    ok=ok && (hasn1_ber_tlv_validate(indefinite,sizeof(indefinite),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_NONCANONICAL);
    ok=ok && (hasn1_ber_tlv_get(&tlv,indefinite,sizeof(indefinite),HASN1_BER_ENCODING_BER,&consumed)==HASN1_BER_OK);
    ok=ok && (consumed==sizeof(indefinite)) && tlv.indefinite && tlv.constructed && !tlv.canonical_der;
    ok=ok && (tlv.value_length==3) && (tlv.raw_length==7);
    output_length=0;
    ok=ok && (hasn1_ber_tlv_normalize(indefinite,sizeof(indefinite),normalized,sizeof(normalized),&output_length,&was_canonical)==HASN1_BER_OK);
    {
        const uint8_t expected[]={0x30,0x03,0x01,0x01,0xFF};
        ok=ok && !was_canonical && (output_length==sizeof(expected)) && (memcmp(normalized,expected,sizeof(expected))==0);
    }

    static const struct
    {
        uint8_t input[4];
        size_t input_length;
        uint8_t expected[4];
        size_t expected_length;
        bool canonical_input;
    } integer_cases[]=
    {
        {{0x02,0x02,0x00,0x01},4,{0x02,0x01,0x01},3,false},
        {{0x02,0x02,0xFF,0x7F},4,{0x02,0x02,0xFF,0x7F},4,true},
        {{0x02,0x02,0xFF,0x80},4,{0x02,0x01,0x80},3,false},
        {{0x02,0x02,0x00,0x00},4,{0x02,0x01,0x00},3,false},
        {{0x02,0x02,0x00,0x80},4,{0x02,0x02,0x00,0x80},4,true},
        {{0x02,0x02,0xFF,0xFF},4,{0x02,0x01,0xFF},3,false},
    };
    for(size_t i=0; i<(sizeof(integer_cases)/sizeof(integer_cases[0])); i++)
    {
        ok=ok && (hasn1_ber_tlv_normalize(integer_cases[i].input,integer_cases[i].input_length,normalized,sizeof(normalized),&output_length,&was_canonical)==HASN1_BER_OK);
        ok=ok && (output_length==integer_cases[i].expected_length)
           && (memcmp(normalized,integer_cases[i].expected,integer_cases[i].expected_length)==0)
           && bool_eq(was_canonical,integer_cases[i].canonical_input);
    }

    const uint8_t nonminimal_integer[]={0x02,0x02,0x00,0x01};
    ok=ok && (hasn1_ber_tlv_validate(nonminimal_integer,sizeof(nonminimal_integer),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_NONCANONICAL);
    const uint8_t long_length_zero[]={0x04,0x82,0x00,0x01,0xAA};
    ok=ok && (hasn1_ber_tlv_validate(long_length_zero,sizeof(long_length_zero),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_NONCANONICAL);
    ok=ok && (hasn1_ber_tlv_normalize(long_length_zero,sizeof(long_length_zero),normalized,sizeof(normalized),&output_length,&was_canonical)==HASN1_BER_OK);
    ok=ok && (output_length==3) && (normalized[0]==0x04) && (normalized[1]==0x01) && (normalized[2]==0xAA);

    const uint8_t high_tag[]={0x1F,0x02,0x01,0x00};
    ok=ok && (hasn1_ber_tlv_validate(high_tag,sizeof(high_tag),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_NONCANONICAL);
    ok=ok && (hasn1_ber_tlv_normalize(high_tag,sizeof(high_tag),normalized,sizeof(normalized),&output_length,&was_canonical)==HASN1_BER_OK);
    ok=ok && (output_length==3) && (normalized[0]==0x02) && (normalized[1]==0x01) && (normalized[2]==0x00);
    const uint8_t high_tag_leading_zero[]={0x1F,0x80,0x02,0x01,0x00};
    ok=ok && (hasn1_ber_tlv_validate(high_tag_leading_zero,sizeof(high_tag_leading_zero),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_NONCANONICAL);
    ok=ok && (hasn1_ber_tlv_normalize(high_tag_leading_zero,sizeof(high_tag_leading_zero),normalized,sizeof(normalized),&output_length,&was_canonical)==HASN1_BER_OK);
    ok=ok && (output_length==3) && (normalized[0]==0x02);

    const uint8_t context_indefinite[]={0xA0,0x80,0x02,0x01,0x01,0x00,0x00};
    ok=ok && (hasn1_ber_tlv_validate(context_indefinite,sizeof(context_indefinite),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_NONCANONICAL);
    ok=ok && (hasn1_ber_tlv_normalize(context_indefinite,sizeof(context_indefinite),normalized,sizeof(normalized),&output_length,&was_canonical)==HASN1_BER_OK);
    {
        const uint8_t expected[]={0xA0,0x03,0x02,0x01,0x01};
        ok=ok && !was_canonical && (output_length==sizeof(expected)) && (memcmp(normalized,expected,sizeof(expected))==0);
    }
    const uint8_t high_tag_value[]={0x1F,0x87,0x68,0x01,0x05};
    ok=ok && (hasn1_ber_tlv_normalize(high_tag_value,sizeof(high_tag_value),normalized,sizeof(normalized),&output_length,&was_canonical)==HASN1_BER_OK);
    ok=ok && was_canonical && (output_length==sizeof(high_tag_value)) && (memcmp(normalized,high_tag_value,sizeof(high_tag_value))==0);

    const uint8_t ordered_set[]={0x31,0x06,0x02,0x01,0x01,0x02,0x01,0x02};
    ok=ok && (hasn1_ber_tlv_validate(ordered_set,sizeof(ordered_set),HASN1_BER_ENCODING_DER)==HASN1_BER_OK);
    ok=ok && (hasn1_ber_tlv_normalize(ordered_set,sizeof(ordered_set),normalized,sizeof(normalized),&output_length,&was_canonical)==HASN1_BER_OK);
    ok=ok && was_canonical && (output_length==sizeof(ordered_set)) && (memcmp(normalized,ordered_set,sizeof(ordered_set))==0);
    const uint8_t unordered_set[]={0x31,0x06,0x02,0x01,0x02,0x02,0x01,0x01};
    ok=ok && (hasn1_ber_tlv_validate(unordered_set,sizeof(unordered_set),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_NONCANONICAL);
    ok=ok && (hasn1_ber_tlv_validate(unordered_set,sizeof(unordered_set),HASN1_BER_ENCODING_BER)==HASN1_BER_OK);
    ok=ok && (hasn1_ber_tlv_normalize(unordered_set,sizeof(unordered_set),normalized,sizeof(normalized),&output_length,&was_canonical)==HASN1_BER_ERROR_UNSUPPORTED);

    const uint8_t set_indefinite_children[]={0x31,0x80,0x01,0x01,0x01,0x02,0x02,0x00,0x01,0x00,0x00};
    ok=ok && (hasn1_ber_tlv_normalize(set_indefinite_children,sizeof(set_indefinite_children),normalized,sizeof(normalized),&output_length,&was_canonical)==HASN1_BER_OK);
    {
        const uint8_t expected[]={0x31,0x06,0x01,0x01,0xFF,0x02,0x01,0x01};
        ok=ok && !was_canonical && (output_length==sizeof(expected)) && (memcmp(normalized,expected,sizeof(expected))==0);
    }
    const uint8_t set_long_length_children[]={0x31,0x81,0x08,0x02,0x81,0x01,0x01,0x02,0x02,0x00,0x02};
    ok=ok && (hasn1_ber_tlv_normalize(set_long_length_children,sizeof(set_long_length_children),normalized,sizeof(normalized),&output_length,&was_canonical)==HASN1_BER_OK);
    {
        const uint8_t expected[]={0x31,0x06,0x02,0x01,0x01,0x02,0x01,0x02};
        ok=ok && !was_canonical && (output_length==sizeof(expected)) && (memcmp(normalized,expected,sizeof(expected))==0);
    }
    const uint8_t set_normalized_unordered[]={0x31,0x07,0x02,0x01,0x02,0x02,0x81,0x01,0x01};
    ok=ok && (hasn1_ber_tlv_validate(set_normalized_unordered,sizeof(set_normalized_unordered),HASN1_BER_ENCODING_BER)==HASN1_BER_OK);
    ok=ok && (hasn1_ber_tlv_normalize(set_normalized_unordered,sizeof(set_normalized_unordered),normalized,sizeof(normalized),&output_length,&was_canonical)==HASN1_BER_ERROR_UNSUPPORTED);

    const uint8_t constructed_octets[]={0x24,0x80,0x04,0x02,0xAA,0xBB,0x04,0x01,0xCC,0x00,0x00};
    ok=ok && (hasn1_ber_tlv_validate(constructed_octets,sizeof(constructed_octets),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_NONCANONICAL);
    ok=ok && (hasn1_ber_tlv_validate(constructed_octets,sizeof(constructed_octets),HASN1_BER_ENCODING_BER)==HASN1_BER_OK);
    ok=ok && (hasn1_ber_tlv_normalize(constructed_octets,sizeof(constructed_octets),normalized,sizeof(normalized),&output_length,&was_canonical)==HASN1_BER_ERROR_UNSUPPORTED);

    const uint8_t oid_valid[]={0x06,0x03,0x2A,0x86,0x48};
    const uint8_t oid_nonminimal[]={0x06,0x02,0x80,0x01};
    const uint8_t bitstring_valid[]={0x03,0x02,0x01,0xFE};
    const uint8_t bitstring_bad_padding[]={0x03,0x02,0x01,0xFF};
    const uint8_t bitstring_bad_unused[]={0x03,0x02,0x08,0x00};
    const uint8_t null_bad[]={0x05,0x01,0x00};
    ok=ok && (hasn1_ber_tlv_validate(oid_valid,sizeof(oid_valid),HASN1_BER_ENCODING_DER)==HASN1_BER_OK);
    ok=ok && (hasn1_ber_tlv_validate(oid_nonminimal,sizeof(oid_nonminimal),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_MALFORMED);
    ok=ok && (hasn1_ber_tlv_validate(bitstring_valid,sizeof(bitstring_valid),HASN1_BER_ENCODING_DER)==HASN1_BER_OK);
    ok=ok && (hasn1_ber_tlv_validate(bitstring_bad_padding,sizeof(bitstring_bad_padding),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_MALFORMED);
    ok=ok && (hasn1_ber_tlv_validate(bitstring_bad_unused,sizeof(bitstring_bad_unused),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_MALFORMED);
    ok=ok && (hasn1_ber_tlv_validate(null_bad,sizeof(null_bad),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_MALFORMED);
    return ok;
}

static bool test_tlv_negative(void)
{
    bool ok=true;
    hasn1_ber_tlv_t tlv;
    size_t consumed=0;
    uint8_t output[32]={0};
    size_t output_length=0;
    bool was_canonical=false;
    ok=ok && (hasn1_ber_tlv_get(&tlv,NULL,1,HASN1_BER_ENCODING_DER,&consumed)==HASN1_BER_ERROR_INVALID_ARGUMENT);
    ok=ok && (hasn1_ber_tlv_get(NULL,output,1,HASN1_BER_ENCODING_DER,&consumed)==HASN1_BER_ERROR_INVALID_ARGUMENT);
    ok=ok && (hasn1_ber_tlv_get(&tlv,output,0,HASN1_BER_ENCODING_DER,&consumed)==HASN1_BER_ERROR_TRUNCATED);
    ok=ok && (hasn1_ber_tlv_get(&tlv,output,1,(hasn1_ber_encoding_t)-1,&consumed)==HASN1_BER_ERROR_INVALID_ARGUMENT);
    const uint8_t trailing[]={0x05,0x00,0x00};
    ok=ok && (hasn1_ber_tlv_validate(trailing,sizeof(trailing),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_TRAILING_DATA);
    ok=ok && (hasn1_ber_tlv_get(&tlv,trailing,sizeof(trailing),HASN1_BER_ENCODING_DER,&consumed)==HASN1_BER_OK);
    ok=ok && (consumed==2);
    ok=ok && (hasn1_ber_tlv_normalize(trailing,sizeof(trailing),output,sizeof(output),&output_length,&was_canonical)==HASN1_BER_ERROR_TRAILING_DATA);
    ok=ok && (output_length==0);
    const uint8_t truncated[]={0x30,0x05,0x02,0x01,0x01};
    ok=ok && (hasn1_ber_tlv_validate(truncated,sizeof(truncated),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_TRUNCATED);
    const uint8_t indefinite_primitive[]={0x04,0x80,0xAA,0x00,0x00};
    ok=ok && (hasn1_ber_tlv_validate(indefinite_primitive,sizeof(indefinite_primitive),HASN1_BER_ENCODING_BER)==HASN1_BER_ERROR_MALFORMED);
    const uint8_t indefinite_unterminated[]={0x30,0x80,0x01,0x01,0xFF};
    ok=ok && (hasn1_ber_tlv_validate(indefinite_unterminated,sizeof(indefinite_unterminated),HASN1_BER_ENCODING_BER)==HASN1_BER_ERROR_TRUNCATED);
    const uint8_t length_too_large[]={0x04,0x89,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01};
    ok=ok && (hasn1_ber_tlv_validate(length_too_large,sizeof(length_too_large),HASN1_BER_ENCODING_BER)==HASN1_BER_ERROR_TOO_LARGE);
    const uint8_t truncated_length[]={0x04,0x82,0x01};
    ok=ok && (hasn1_ber_tlv_validate(truncated_length,sizeof(truncated_length),HASN1_BER_ENCODING_BER)==HASN1_BER_ERROR_TRUNCATED);
    const uint8_t empty_integer[]={0x02,0x00};
    ok=ok && (hasn1_ber_tlv_validate(empty_integer,sizeof(empty_integer),HASN1_BER_ENCODING_BER)==HASN1_BER_ERROR_MALFORMED);
    const uint8_t primitive_sequence[]={0x10,0x00};
    ok=ok && (hasn1_ber_tlv_validate(primitive_sequence,sizeof(primitive_sequence),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_MALFORMED);
    const uint8_t tag_too_large[]={0x1F,0x81,0x81,0x81,0x81,0x81,0x81,0x81,0x81,0x81,0x81,0x81,0x01,0x00};
    ok=ok && (hasn1_ber_tlv_validate(tag_too_large,sizeof(tag_too_large),HASN1_BER_ENCODING_BER)==HASN1_BER_ERROR_TOO_LARGE);

    const uint8_t valid_sequence[]={0x30,0x05,0x02,0x01,0x01,0x05,0x00};
    for(size_t length=0; length<sizeof(valid_sequence); length++)
    {
        ok=ok && (hasn1_ber_tlv_validate(valid_sequence,length,HASN1_BER_ENCODING_DER)!=HASN1_BER_OK);
        ok=ok && (hasn1_ber_tlv_validate(valid_sequence,length,HASN1_BER_ENCODING_BER)!=HASN1_BER_OK);
        ok=ok && (hasn1_ber_tlv_normalize(valid_sequence,length,output,sizeof(output),&output_length,&was_canonical)!=HASN1_BER_OK);
    }
    memset(output,0x5A,sizeof(output));
    output_length=0;
    ok=ok && (hasn1_ber_tlv_normalize(valid_sequence,sizeof(valid_sequence),output,sizeof(valid_sequence)-1,&output_length,&was_canonical)==HASN1_BER_ERROR_BUFFER_TOO_SMALL);
    ok=ok && (output_length==sizeof(valid_sequence));
    bool unchanged=true;
    for(size_t i=0; i<sizeof(output); i++)
    {
        unchanged=unchanged && (output[i]==0x5A);
    }
    ok=ok && unchanged;

    std::vector<uint8_t> nested(1,0x05);
    nested[0]=0x05;
    nested.push_back(0x00);
    for(size_t depth=0; depth<80; depth++)
    {
        std::vector<uint8_t> next;
        size_t content_length=nested.size();
        next.push_back(0x30);
        if(content_length<128)
        {
            next.push_back((uint8_t)content_length);
        }
        else if(content_length<256)
        {
            next.push_back(0x81);
            next.push_back((uint8_t)content_length);
        }
        else
        {
            next.push_back(0x82);
            next.push_back((uint8_t)(content_length>>8));
            next.push_back((uint8_t)(content_length&0xFF));
        }
        next.insert(next.end(),nested.begin(),nested.end());
        nested.swap(next);
    }
    ok=ok && (hasn1_ber_tlv_validate(nested.data(),nested.size(),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_DEPTH_EXCEEDED);
    ok=ok && (hasn1_ber_tlv_validate(nested.data(),nested.size(),HASN1_BER_ENCODING_BER)==HASN1_BER_ERROR_DEPTH_EXCEEDED);

    std::vector<uint8_t> many_elements;
    size_t child_count=(size_t)HASN1_BER_DER_MAX_ELEMENTS;
    many_elements.push_back(0x30);
    size_t content_length=child_count*2;
    if(content_length<128)
    {
        many_elements.push_back((uint8_t)content_length);
    }
    else if(content_length<65536)
    {
        many_elements.push_back(0x82);
        many_elements.push_back((uint8_t)(content_length>>8));
        many_elements.push_back((uint8_t)(content_length&0xFF));
    }
    else
    {
        many_elements.push_back(0x83);
        many_elements.push_back((uint8_t)(content_length>>16));
        many_elements.push_back((uint8_t)(content_length>>8));
        many_elements.push_back((uint8_t)(content_length&0xFF));
    }
    for(size_t i=0; i<child_count; i++)
    {
        many_elements.push_back(0x05);
        many_elements.push_back(0x00);
    }
    ok=ok && (hasn1_ber_tlv_validate(many_elements.data(),many_elements.size(),HASN1_BER_ENCODING_DER)==HASN1_BER_ERROR_TOO_MANY_ELEMENTS);
    return ok;
}

static bool test_tlv_encode(void)
{
    bool ok=true;
    hasn1_ber_type_t type;
    memset(&type,0,sizeof(type));
    hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_UNIVERSAL);
    hasn1_ber_type_p_c_set(&type,HASN1_BER_TYPE_PRIMITIVE);
    hasn1_ber_type_tag_set(&type,HASN1_BER_TYPE_TAG_OCTETSTRING);
    const uint8_t octets[]={0xAA,0xBB,0xCC};
    uint8_t output[32]={0};
    size_t output_length=0;
    ok=ok && (hasn1_ber_tlv_encode(&type,octets,sizeof(octets),NULL,0,&output_length)==HASN1_BER_OK);
    ok=ok && (output_length==5);
    ok=ok && (hasn1_ber_tlv_encode(&type,octets,sizeof(octets),output,sizeof(output),&output_length)==HASN1_BER_OK);
    {
        const uint8_t expected[]={0x04,0x03,0xAA,0xBB,0xCC};
        ok=ok && (output_length==sizeof(expected)) && (memcmp(output,expected,sizeof(expected))==0);
        ok=ok && (hasn1_ber_tlv_validate(output,output_length,HASN1_BER_ENCODING_DER)==HASN1_BER_OK);
    }
    memset(output,0x5A,sizeof(output));
    ok=ok && (hasn1_ber_tlv_encode(&type,octets,sizeof(octets),output,4,&output_length)==HASN1_BER_ERROR_BUFFER_TOO_SMALL);
    ok=ok && (output_length==5) && (output[0]==0x5A) && (output[4]==0x5A);

    memset(&type,0,sizeof(type));
    hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_UNIVERSAL);
    hasn1_ber_type_p_c_set(&type,HASN1_BER_TYPE_PRIMITIVE);
    hasn1_ber_type_tag_set(&type,HASN1_BER_TYPE_TAG_BOOLEAN);
    const uint8_t bad_boolean[]={0x01};
    const uint8_t good_boolean[]={0xFF};
    ok=ok && (hasn1_ber_tlv_encode(&type,bad_boolean,1,output,sizeof(output),&output_length)==HASN1_BER_ERROR_NONCANONICAL);
    ok=ok && (hasn1_ber_tlv_encode(&type,good_boolean,1,output,sizeof(output),&output_length)==HASN1_BER_OK);
    ok=ok && (output_length==3) && (output[0]==0x01) && (output[1]==0x01) && (output[2]==0xFF);
    const uint8_t two_bytes[]={0x00,0x00};
    ok=ok && (hasn1_ber_tlv_encode(&type,two_bytes,2,output,sizeof(output),&output_length)==HASN1_BER_ERROR_MALFORMED);

    memset(&type,0,sizeof(type));
    hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_UNIVERSAL);
    hasn1_ber_type_p_c_set(&type,HASN1_BER_TYPE_PRIMITIVE);
    hasn1_ber_type_tag_set(&type,HASN1_BER_TYPE_TAG_INTEGER);
    const uint8_t bad_integer[]={0x00,0x01};
    const uint8_t good_integer[]={0x01};
    ok=ok && (hasn1_ber_tlv_encode(&type,bad_integer,2,output,sizeof(output),&output_length)==HASN1_BER_ERROR_NONCANONICAL);
    ok=ok && (hasn1_ber_tlv_encode(&type,good_integer,1,output,sizeof(output),&output_length)==HASN1_BER_OK);
    ok=ok && (output_length==3) && (output[0]==0x02) && (output[2]==0x01);

    memset(&type,0,sizeof(type));
    hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_UNIVERSAL);
    hasn1_ber_type_p_c_set(&type,HASN1_BER_TYPE_PRIMITIVE);
    hasn1_ber_type_tag_set(&type,HASN1_BER_TYPE_TAG_NULL);
    ok=ok && (hasn1_ber_tlv_encode(&type,NULL,0,output,sizeof(output),&output_length)==HASN1_BER_OK);
    ok=ok && (output_length==2) && (output[0]==0x05) && (output[1]==0x00);
    ok=ok && (hasn1_ber_tlv_encode(&type,good_integer,1,output,sizeof(output),&output_length)==HASN1_BER_ERROR_MALFORMED);

    memset(&type,0,sizeof(type));
    hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_UNIVERSAL);
    hasn1_ber_type_p_c_set(&type,HASN1_BER_TYPE_CONSTRUCTED);
    hasn1_ber_type_tag_set(&type,HASN1_BER_TYPE_TAG_SEQUENCE);
    const uint8_t children[]={0x02,0x01,0x01,0x01,0x01,0x00};
    ok=ok && (hasn1_ber_tlv_encode(&type,children,sizeof(children),output,sizeof(output),&output_length)==HASN1_BER_OK);
    ok=ok && (output_length==8) && (output[0]==0x30) && (output[1]==0x06);
    {
        const uint8_t bad_children[]={0x01,0x01,0x01};
        ok=ok && (hasn1_ber_tlv_encode(&type,bad_children,sizeof(bad_children),output,sizeof(output),&output_length)==HASN1_BER_ERROR_NONCANONICAL);
    }

    memset(&type,0,sizeof(type));
    hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_UNIVERSAL);
    hasn1_ber_type_p_c_set(&type,HASN1_BER_TYPE_CONSTRUCTED);
    hasn1_ber_type_tag_set(&type,HASN1_BER_TYPE_TAG_SET);
    const uint8_t unordered_children[]={0x02,0x01,0x02,0x02,0x01,0x01};
    ok=ok && (hasn1_ber_tlv_encode(&type,unordered_children,sizeof(unordered_children),output,sizeof(output),&output_length)==HASN1_BER_ERROR_NONCANONICAL);

    memset(&type,0,sizeof(type));
    hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_CONTEXT_SPECIFIC);
    hasn1_ber_type_p_c_set(&type,HASN1_BER_TYPE_CONSTRUCTED);
    hasn1_ber_type_tag_set(&type,0);
    const uint8_t explicit_value[]={0x02,0x01,0x01};
    ok=ok && (hasn1_ber_tlv_encode(&type,explicit_value,sizeof(explicit_value),output,sizeof(output),&output_length)==HASN1_BER_OK);
    ok=ok && (output_length==5) && (output[0]==0xA0) && (output[1]==0x03) && (output[2]==0x02);

    memset(&type,0,sizeof(type));
    hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_UNIVERSAL);
    hasn1_ber_type_p_c_set(&type,HASN1_BER_TYPE_PRIMITIVE);
    type.type=(uint8_t)(type.type|0x1Fu);
    type.tag[0]=0x87;
    type.tag[1]=0x68;
    const uint8_t tag_value[]={0x05};
    ok=ok && (hasn1_ber_tlv_encode(&type,tag_value,1,output,sizeof(output),&output_length)==HASN1_BER_OK);
    {
        const uint8_t expected[]={0x1F,0x87,0x68,0x01,0x05};
        ok=ok && (output_length==sizeof(expected)) && (memcmp(output,expected,sizeof(expected))==0);
    }
    ok=ok && (hasn1_ber_tlv_validate(output,output_length,HASN1_BER_ENCODING_DER)==HASN1_BER_OK);
    type.tag[0]=0x80;
    type.tag[1]=0x02;
    ok=ok && (hasn1_ber_tlv_encode(&type,tag_value,1,output,sizeof(output),&output_length)==HASN1_BER_ERROR_NONCANONICAL);
    type.tag[0]=0x02;
    ok=ok && (hasn1_ber_tlv_encode(&type,tag_value,1,output,sizeof(output),&output_length)==HASN1_BER_ERROR_NONCANONICAL);
    for(size_t i=0; i<sizeof(type.tag); i++)
    {
        type.tag[i]=0x81;
    }
    ok=ok && (hasn1_ber_tlv_encode(&type,tag_value,1,output,sizeof(output),&output_length)==HASN1_BER_ERROR_MALFORMED);
    for(size_t i=0; i<sizeof(type.tag); i++)
    {
        type.tag[i]=0xFF;
    }
    type.tag[sizeof(type.tag)-1]=0x7F;
    ok=ok && (hasn1_ber_tlv_encode(&type,tag_value,1,output,sizeof(output),&output_length)==HASN1_BER_ERROR_TOO_LARGE);

    memset(&type,0,sizeof(type));
    hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_UNIVERSAL);
    hasn1_ber_type_tag_set(&type,HASN1_BER_TYPE_TAG_INTEGER);
    hasn1_ber_type_p_c_set(&type,HASN1_BER_TYPE_PRIMITIVE);
    ok=ok && (hasn1_ber_tlv_encode(&type,NULL,1,output,sizeof(output),&output_length)==HASN1_BER_ERROR_INVALID_ARGUMENT);
    memset(&type,0,sizeof(type));
    hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_UNIVERSAL);
    hasn1_ber_type_p_c_set(&type,HASN1_BER_TYPE_PRIMITIVE);
    hasn1_ber_type_tag_set(&type,HASN1_BER_TYPE_TAG_OCTETSTRING);
    ok=ok && (hasn1_ber_tlv_encode(&type,good_integer,(size_t)SIZE_MAX,output,sizeof(output),&output_length)==HASN1_BER_ERROR_TOO_LARGE);
    ok=ok && (output_length==0);
    ok=ok && (hasn1_ber_tlv_encode(NULL,good_integer,1,output,sizeof(output),&output_length)==HASN1_BER_ERROR_INVALID_ARGUMENT);
    ok=ok && (hasn1_ber_tlv_encode(&type,good_integer,1,output,sizeof(output),NULL)==HASN1_BER_ERROR_INVALID_ARGUMENT);
    return ok;
}


static bool test_high_tag_encoding(void)
{
    bool ok=true;
    static const uint64_t tags[]=
    {
        (uint64_t)31,(uint64_t)127,(uint64_t)128,(uint64_t)0x3FFF,
        (uint64_t)0x4000,UINT64_MAX
    };
    static const size_t encoded_lengths[]={2,2,3,3,4,11};
    for(size_t i=0; i<sizeof(tags)/sizeof(tags[0]); i++)
    {
        hasn1_ber_type_t type;
        memset(&type,0xA5,sizeof(type));
        hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_CONTEXT_SPECIFIC);
        hasn1_ber_type_p_c_set(&type,HASN1_BER_TYPE_CONSTRUCTED);
        hasn1_ber_type_tag_set(&type,tags[i]);
        ok=ok && (hasn1_ber_type_tag_get(&type)==tags[i]);
        ok=ok && ((type.type&0x1fU)==0x1fU);
        ok=ok && ((type.type&0xC0U)==0x80U) && ((type.type&0x20U)==0x20U);
        uint8_t encoded[32];
        memset(encoded,0x5A,sizeof(encoded));
        size_t encoded_length=hasn1_ber_type_set(&type,encoded,sizeof(encoded));
        ok=ok && (encoded_length==encoded_lengths[i]);
        if(i+1<sizeof(tags)/sizeof(tags[0]))
        {
            ok=ok && (encoded_length<=encoded_lengths[i+1]);
        }
        hasn1_ber_type_t parsed;
        memset(&parsed,0x5A,sizeof(parsed));
        ok=ok && (hasn1_ber_type_get(&parsed,encoded,encoded_length)==encoded_length);
        ok=ok && (parsed.type==type.type);
        ok=ok && (hasn1_ber_type_tag_get(&parsed)==tags[i]);
        ok=ok && (memcmp(parsed.tag,type.tag,sizeof(type.tag))==0);
        /* 写入短缓冲区必须返回0且不输出部分标签 */
        for(size_t short_length=1; short_length<encoded_length; short_length++)
        {
            uint8_t short_buffer[32];
            memset(short_buffer,0x5A,sizeof(short_buffer));
            ok=ok && (hasn1_ber_type_set(&type,short_buffer,short_length)==0);
            bool unchanged=true;
            for(size_t j=0; j<sizeof(short_buffer); j++) unchanged=unchanged && (short_buffer[j]==0x5A);
            ok=ok && unchanged;
        }
    }
    /* 设置低标签或较短高标签时清理旧tag字节 */
    hasn1_ber_type_t type;
    memset(&type,0,sizeof(type));
    hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_APPLICATION);
    hasn1_ber_type_tag_set(&type,UINT64_MAX);
    hasn1_ber_type_tag_set(&type,HASN1_BER_TYPE_TAG_INTEGER);
    ok=ok && (hasn1_ber_type_tag_get(&type)==HASN1_BER_TYPE_TAG_INTEGER);
    for(size_t i=0; i<sizeof(type.tag); i++) ok=ok && (type.tag[i]==0U);
    hasn1_ber_type_tag_set(&type,0x4000);
    hasn1_ber_type_tag_set(&type,128);
    ok=ok && (hasn1_ber_type_tag_get(&type)==128);
    for(size_t i=3; i<sizeof(type.tag); i++) ok=ok && (type.tag[i]==0U);
    uint8_t buffer[4]={0};
    ok=ok && (hasn1_ber_type_set(&type,buffer,sizeof(buffer))==3);
    {
        const uint8_t expected[]={0x5F,0x81,0x00};
        ok=ok && (memcmp(buffer,expected,sizeof(expected))==0);
    }
    ok=ok && (hasn1_ber_type_set(NULL,buffer,sizeof(buffer))==0);
    ok=ok && (hasn1_ber_type_set(&type,NULL,sizeof(buffer))==0);
    ok=ok && (hasn1_ber_type_set(&type,buffer,0)==0);
    return ok;
}

static bool test_fixed_seed_negative(void)
{
    bool ok=true;
    uint32_t state=0x5A17C0DEu;
    static const uint8_t seed_vectors[][12]=
    {
        {0x30,0x0A,0x01,0x01,0xFF,0x02,0x01,0x05,0x04,0x02,0xAA,0xBB},
        {0x31,0x06,0x02,0x01,0x01,0x02,0x01,0x02,0x05,0x00,0x00,0x00},
        {0x04,0x81,0x03,0xAA,0xBB,0xCC,0x00,0x00,0x00,0x00,0x00,0x00},
    };
    static const size_t seed_lengths[]={12,8,6,12};
    for(size_t iteration=0; iteration<3000; iteration++)
    {
        uint8_t data[32]={0};
        size_t length=1+(size_t)(iteration%sizeof(data));
        if((iteration%3)==0)
        {
            size_t vector_index=(iteration/3)%(sizeof(seed_vectors)/sizeof(seed_vectors[0]));
            length=seed_lengths[vector_index];
            if(length>sizeof(data))
            {
                length=sizeof(data);
            }
            memcpy(data,seed_vectors[vector_index],length);
            state=state*1664525u+1013904223u;
            size_t mutation_count=1+(size_t)(state%3u);
            for(size_t m=0; m<mutation_count; m++)
            {
                state=state*1664525u+1013904223u;
                size_t index=(size_t)(state%length);
                state=state*1664525u+1013904223u;
                data[index]=(uint8_t)(data[index]^(uint8_t)(1u<<(state%8u)));
            }
        }
        else
        {
            for(size_t i=0; i<length; i++)
            {
                state=state*1664525u+1013904223u;
                data[i]=(uint8_t)(state>>24);
            }
        }
        hasn1_ber_tlv_t tlv;
        size_t consumed=0;
        hasn1_ber_status_t get_ber=hasn1_ber_tlv_get(&tlv,data,length,HASN1_BER_ENCODING_BER,&consumed);
        ok=ok && (hasn1_ber_tlv_validate(data,length,HASN1_BER_ENCODING_BER)!=HASN1_BER_ERROR_INVALID_ARGUMENT);
        ok=ok && (hasn1_ber_tlv_validate(data,length,HASN1_BER_ENCODING_DER)!=HASN1_BER_ERROR_INVALID_ARGUMENT);
        if(get_ber==HASN1_BER_OK)
        {
            ok=ok && (consumed>0) && (consumed<=length);
            ok=ok && (hasn1_ber_tlv_validate(data,consumed,HASN1_BER_ENCODING_BER)==HASN1_BER_OK);
            if(consumed<length)
            {
                ok=ok && (hasn1_ber_tlv_validate(data,length,HASN1_BER_ENCODING_BER)==HASN1_BER_ERROR_TRAILING_DATA);
            }
        }
        uint8_t normalized[128]={0};
        size_t normalized_length=0;
        bool was_canonical=false;
        hasn1_ber_status_t status=hasn1_ber_tlv_normalize(data,length,normalized,sizeof(normalized),&normalized_length,&was_canonical);
        if(status==HASN1_BER_OK)
        {
            ok=ok && (normalized_length<=sizeof(normalized)) && (normalized_length>0);
            ok=ok && (hasn1_ber_tlv_validate(normalized,normalized_length,HASN1_BER_ENCODING_DER)==HASN1_BER_OK);
            uint8_t normalized_again[128]={0};
            size_t normalized_again_length=0;
            bool second_canonical=false;
            status=hasn1_ber_tlv_normalize(normalized,normalized_length,normalized_again,sizeof(normalized_again),&normalized_again_length,&second_canonical);
            ok=ok && (status==HASN1_BER_OK) && second_canonical && (normalized_again_length==normalized_length)
               && (memcmp(normalized,normalized_again,normalized_length)==0);
        }
        else
        {
            ok=ok && (status!=HASN1_BER_ERROR_ALLOCATION);
        }
        hasn1_ber_boolean_t boolean_ber_result;
        hasn1_ber_boolean_t boolean_der_result;
        hasn1_ber_status_t boolean_ber=hasn1_ber_boolean_parse(&boolean_ber_result,data,length,HASN1_BER_ENCODING_BER);
        hasn1_ber_status_t boolean_der=hasn1_ber_boolean_parse(&boolean_der_result,data,length,HASN1_BER_ENCODING_DER);
        if(boolean_der==HASN1_BER_OK)
        {
            ok=ok && (boolean_ber==HASN1_BER_OK) && boolean_der_result.tlv.canonical_der;
        }
        if(boolean_ber==HASN1_BER_OK)
        {
            uint8_t encoded[4]={0};
            size_t encoded_length=0;
            ok=ok && (hasn1_ber_boolean_reencode(&boolean_ber_result,encoded,sizeof(encoded),&encoded_length)==HASN1_BER_OK);
            ok=ok && (encoded_length==3) && (encoded[0]==0x01) && (encoded[1]==0x01)
               && (encoded[2]==(boolean_ber_result.value?0xFFu:0x00u));
        }
    }
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    bool basic=test_boolean_basic();
    bool noncanonical=test_boolean_noncanonical();
    bool negative=test_boolean_negative();
    bool raw=test_raw_copy();
    bool allocation=test_raw_allocation_failure();
    bool normalization=test_tlv_normalization();
    bool tlv_negative=test_tlv_negative();
    bool encode=test_tlv_encode();
    bool high_tag=test_high_tag_encoding();
    bool fixed_seed=test_fixed_seed_negative();
    printf("hcrypto asn1 der: boolean-basic=%d boolean-noncanonical=%d boolean-negative=%d raw=%d allocation=%d normalize=%d tlv-negative=%d encode=%d high-tag=%d fixed-seed=%d\r\n",
           (int)basic,(int)noncanonical,(int)negative,(int)raw,(int)allocation,
           (int)normalization,(int)tlv_negative,(int)encode,(int)high_tag,(int)fixed_seed);
    ok=basic && noncanonical && negative && raw && allocation && normalization
       && tlv_negative && encode && high_tag && fixed_seed;
    printf("hcrypto asn1 der test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
