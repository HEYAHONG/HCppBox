/*
 * hbox 单元测试
 * ASN.1 BER解析健壮性测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "hbox.h"

typedef struct
{
    size_t count;
} hasn1_ber_robust_context_t;

static void hasn1_ber_robust_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    (void)index;
    (void)type;
    (void)value;
    hasn1_ber_robust_context_t *context=(hasn1_ber_robust_context_t *)usr;
    if(context!=NULL)
    {
        context->count++;
    }
}

static bool hasn1_ber_robust_parse(const uint8_t *data,size_t length)
{
    hasn1_ber_robust_context_t context={0};
    return hasn1_ber_parse(hasn1_ber_robust_callback,&context,0,data,length);
}

static size_t hasn1_ber_robust_length_bytes(size_t length)
{
    if(length<128)
    {
        return 1;
    }
    size_t bytes=0;
    while(length>0)
    {
        length>>=8;
        bytes++;
    }
    return 1+bytes;
}

static void hasn1_ber_robust_write_length(std::vector<uint8_t> &buffer,size_t length)
{
    if(length<128)
    {
        buffer.push_back((uint8_t)length);
        return;
    }
    size_t bytes=0;
    size_t value=length;
    while(value>0)
    {
        value>>=8;
        bytes++;
    }
    buffer.push_back((uint8_t)(0x80|bytes));
    for(size_t i=0; i<bytes; i++)
    {
        buffer.push_back((uint8_t)(length>>(8*(bytes-1-i))));
    }
}

static std::vector<uint8_t> hasn1_ber_robust_nested(size_t depth)
{
    std::vector<size_t> sizes(depth,0);
    size_t previous=0;
    for(size_t i=0; i<depth; i++)
    {
        previous=1+hasn1_ber_robust_length_bytes(previous)+previous;
        sizes[i]=previous;
    }
    std::vector<uint8_t> buffer;
    buffer.reserve(previous);
    for(size_t i=depth; i>0; i--)
    {
        size_t level=i-1;
        buffer.push_back(0x30);
        size_t content_length=(level==0)?0:sizes[level-1];
        hasn1_ber_robust_write_length(buffer,content_length);
    }
    return buffer;
}

int hasn1_ber_robust_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    {
        const uint8_t indefinite_empty[]={0x30,0x80,0x00,0x00};
        hasn1_ber_length_t length={0};
        bool length_ok=(hasn1_ber_length_get(&length,indefinite_empty,sizeof(indefinite_empty))==1) && (length.length==0);
        bool parse_ok=!hasn1_ber_robust_parse(indefinite_empty,sizeof(indefinite_empty));
        printf("hcrypto asn1 robust: indefinite empty length=%d parse-reject=%d\r\n",(int)length_ok,(int)parse_ok);
        ok=length_ok && parse_ok && ok;
    }
    {
        const uint8_t truncated_zero[]={0x30,0x80,0x00};
        const uint8_t truncated_nonzero[]={0x30,0x80,0x01,0x00};
        hasn1_ber_length_t length={0};
        bool reject=(hasn1_ber_length_get(&length,truncated_zero,sizeof(truncated_zero))==0)
                    && (hasn1_ber_length_get(&length,truncated_nonzero,sizeof(truncated_nonzero))==0);
        printf("hcrypto asn1 robust: indefinite truncated reject=%d\r\n",(int)reject);
        ok=reject && ok;
    }
    {
        static const struct
        {
            uint64_t value;
            size_t encoded_length;
            uint8_t encoded[3];
        } cases[]=
        {
            {0,1,{0x00,0x00,0x00}},
            {127,1,{0x7F,0x00,0x00}},
            {128,2,{0x81,0x80,0x00}},
            {255,2,{0x81,0xFF,0x00}},
            {256,3,{0x82,0x01,0x00}},
            {65535,3,{0x82,0xFF,0xFF}},
        };
        bool encode_ok=true;
        for(size_t i=0; i<(sizeof(cases)/sizeof(cases[0])); i++)
        {
            uint8_t buffer[8]={0x04,0xAA,0xAA,0xAA,0xAA,0xAA,0xAA,0xAA};
            hasn1_ber_length_t length;
            length.length=cases[i].value;
            size_t encoded_length=hasn1_ber_length_set(&length,buffer,sizeof(buffer));
            if((encoded_length!=cases[i].encoded_length)
                    || (memcmp(&buffer[1],cases[i].encoded,cases[i].encoded_length)!=0))
            {
                encode_ok=false;
            }
        }
        printf("hcrypto asn1 robust: length encode=%d\r\n",(int)encode_ok);
        ok=encode_ok && ok;
    }
    {
        uint8_t buffer[4]={0x04,0x5A,0x5A,0x5A};
        hasn1_ber_length_t length;
        length.length=65536;
        size_t encoded_length=hasn1_ber_length_set(&length,buffer,sizeof(buffer));
        bool short_ok=(encoded_length==0) && (buffer[1]==0x5A) && (buffer[2]==0x5A) && (buffer[3]==0x5A);
        printf("hcrypto asn1 robust: length encode short=%d\r\n",(int)short_ok);
        ok=short_ok && ok;
    }
    {
        const uint8_t truncated_tag[]={0x1F,0x80};
        bool reject=!hasn1_ber_robust_parse(truncated_tag,sizeof(truncated_tag));
        printf("hcrypto asn1 robust: truncated tag reject=%d\r\n",(int)reject);
        ok=reject && ok;
    }
    {
        const uint8_t truncated_length[]={0x04,0x82,0xFF,0xFF};
        bool reject=!hasn1_ber_robust_parse(truncated_length,sizeof(truncated_length));
        printf("hcrypto asn1 robust: long length reject=%d\r\n",(int)reject);
        ok=reject && ok;
    }
    {
        const uint8_t huge_length[]={0x30,0x84,0x7F,0xFF,0xFF,0xFF};
        bool reject=!hasn1_ber_robust_parse(huge_length,sizeof(huge_length));
        printf("hcrypto asn1 robust: huge length reject=%d\r\n",(int)reject);
        ok=reject && ok;
    }
    {
        const uint8_t type_only[]={0x04};
        const uint8_t length_only[]={0x04,0x01};
        const uint8_t missing_length_bytes[]={0x04,0x82,0x01};
        bool reject=!hasn1_ber_robust_parse(type_only,sizeof(type_only))
                    && !hasn1_ber_robust_parse(length_only,sizeof(length_only))
                    && !hasn1_ber_robust_parse(missing_length_bytes,sizeof(missing_length_bytes));
        printf("hcrypto asn1 robust: truncated inputs reject=%d\r\n",(int)reject);
        ok=reject && ok;
    }
    {
        const uint8_t empty_sequence[]={0x30,0x00};
        bool accept=hasn1_ber_robust_parse(empty_sequence,sizeof(empty_sequence));
        printf("hcrypto asn1 robust: empty sequence accept=%d\r\n",(int)accept);
        ok=accept && ok;
    }
    {
        std::vector<uint8_t> nested=hasn1_ber_robust_nested(10000);
        bool reject=!hasn1_ber_robust_parse(nested.data(),nested.size());
        printf("hcrypto asn1 robust: depth 10000 reject=%d\r\n",(int)reject);
        ok=reject && ok;
    }
    {
        std::vector<uint8_t> nested=hasn1_ber_robust_nested(8);
        bool accept=hasn1_ber_robust_parse(nested.data(),nested.size());
        printf("hcrypto asn1 robust: depth 8 accept=%d\r\n",(int)accept);
        ok=accept && ok;
    }
    {
        hasn1_ber_type_t type;
        memset(&type,0,sizeof(type));
        hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_UNIVERSAL);
        hasn1_ber_type_p_c_set(&type,HASN1_BER_TYPE_PRIMITIVE);
        hasn1_ber_type_tag_set(&type,HASN1_BER_TYPE_TAG_INTEGER);
        uint8_t value_data[]={0x01,0x02,0x03};
        hasn1_ber_value_t value={value_data,sizeof(value_data)};
        uint8_t encoded[16]={0};
        size_t encoded_length=hasn1_ber_encode(&type,&value,encoded,sizeof(encoded));
        bool roundtrip=(encoded_length==5) && hasn1_ber_robust_parse(encoded,encoded_length);
        printf("hcrypto asn1 robust: valid roundtrip=%d\r\n",(int)roundtrip);
        ok=roundtrip && ok;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hasn1_ber_robust_test(argc,argv);
}
