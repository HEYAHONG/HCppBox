/***************************************************************
 * Name:      hpkcs7_internal.h
 * Purpose:   声明hpkcs7内部解析与编码辅助接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HPKCS7_INTERNAL_H__
#define __HPKCS7_INTERNAL_H__

#include "../hpkcs7.h"
#include "../../hdefaults.h"
#include "../hsecurezero.h"
#include "string.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct
{
    hpkcs7_limits_t limits;
    size_t elements;
}   hpkcs7_parse_state_t;

typedef struct
{
    const uint8_t *data;
    size_t length;
    size_t offset;
    hpkcs7_parse_state_t *state;
    size_t depth;
}   hpkcs7_cursor_t;

void hpkcs7_state_init(hpkcs7_parse_state_t *state,const hpkcs7_limits_t *limits);
hpkcs7_status_t hpkcs7_check_input_length(const hpkcs7_limits_t *limits,size_t length);

hpkcs7_status_t hpkcs7_read_der_shallow(hpkcs7_parse_state_t *state,const uint8_t *data,size_t length,size_t depth,hpkcs7_tlv_t *tlv,size_t *consumed);
hpkcs7_status_t hpkcs7_validate_der_children(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,size_t depth);
hpkcs7_status_t hpkcs7_validate_der_prefix(hpkcs7_parse_state_t *state,const uint8_t *data,size_t length,size_t depth,hpkcs7_tlv_t *tlv,size_t *consumed);
hpkcs7_status_t hpkcs7_validate_ber_one(hpkcs7_parse_state_t *state,const uint8_t *data,size_t length,size_t depth,hpkcs7_tlv_t *tlv,size_t *consumed);

void hpkcs7_cursor_init(hpkcs7_cursor_t *cursor,hpkcs7_parse_state_t *state,const uint8_t *data,size_t length,size_t depth);
bool hpkcs7_cursor_has_more(const hpkcs7_cursor_t *cursor);
hpkcs7_status_t hpkcs7_cursor_next(hpkcs7_cursor_t *cursor,hpkcs7_tlv_t *tlv);
hpkcs7_status_t hpkcs7_cursor_next_child(hpkcs7_cursor_t *cursor,const hpkcs7_tlv_t *parent,hpkcs7_tlv_t *tlv);

hpkcs7_status_t hpkcs7_read_sequence(hpkcs7_cursor_t *cursor,hpkcs7_tlv_t *tlv);
hpkcs7_status_t hpkcs7_read_oid(hpkcs7_cursor_t *cursor,const hpkcs7_parse_state_t *state,hpkcs7_tlv_t *tlv);
hpkcs7_status_t hpkcs7_read_integer_tlv(hpkcs7_cursor_t *cursor,hpkcs7_tlv_t *tlv);
hpkcs7_status_t hpkcs7_integer_tlv_to_u32(const hpkcs7_tlv_t *tlv,uint32_t *value);

hpkcs7_status_t hpkcs7_oid_validate_content(const uint8_t *data,size_t length,const hpkcs7_limits_t *limits);
hpkcs7_status_t hpkcs7_validate_der_blob(const uint8_t *data,size_t length,const hpkcs7_limits_t *limits);

size_t hpkcs7_der_header_size(size_t content_length);
size_t hpkcs7_der_write_header(uint8_t tag,size_t content_length,uint8_t *output);
bool hpkcs7_size_add(size_t a,size_t b,size_t *result);
bool hpkcs7_size_mul(size_t a,size_t b,size_t *result);
int hpkcs7_der_compare(const uint8_t *left,size_t left_length,const uint8_t *right,size_t right_length);
hpkcs7_status_t hpkcs7_der_encode_wrap(uint8_t tag,const uint8_t *content,size_t content_length,uint8_t *output,size_t output_capacity,size_t *output_length);
hpkcs7_status_t hpkcs7_alloc_copy(const uint8_t *data,size_t length,uint8_t **output);
void hpkcs7_free_buffer(uint8_t **data,size_t *length);

hpkcs7_status_t hpkcs7_encode_attribute_internal(const hpkcs7_attribute_t *attribute,const hpkcs7_limits_t *limits,uint8_t **output,size_t *output_length);
hpkcs7_status_t hpkcs7_parse_attribute_internal(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,size_t depth,const hpkcs7_limits_t *limits,hpkcs7_attribute_t *attribute);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HPKCS7_INTERNAL_H__
