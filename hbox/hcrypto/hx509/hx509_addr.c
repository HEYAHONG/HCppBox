/***************************************************************
 * Name:      hx509_addr.c
 * Purpose:   实现hx509 RFC 3779 IPAddrBlocks/ASIdentifiers接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hx509.h"
#include "../../hdefaults.h"
#include "string.h"

typedef struct
{
    const uint8_t *data;
    size_t length;
    size_t offset;
} hx509_addr_reader_t;

typedef struct
{
    hx509_ip_addr_family_t info;
    hx509_ip_addr_range_t *ranges;
} hx509_addr_family_internal_t;

struct hx509_ip_addr_blocks
{
    size_t count;
    size_t capacity;
    hx509_addr_family_internal_t *families;
};

struct hx509_as_identifiers
{
    bool present[2];
    bool inherit[2];
    size_t count[2];
    size_t capacity[2];
    hx509_as_range_t *ranges[2];
};

static void hx509_addr_set_status(hx509_rfc3779_status_t *status,hx509_rfc3779_status_t value)
{
    if(status!=NULL)
    {
        *status=value;
    }
}

static bool hx509_addr_read_tlv(hx509_addr_reader_t *reader,uint8_t *tag,const uint8_t **value,size_t *value_length)
{
    if((reader==NULL) || (tag==NULL) || (value==NULL) || (value_length==NULL))
    {
        return false;
    }
    if(reader->offset>=reader->length)
    {
        return false;
    }
    uint8_t t=reader->data[reader->offset++];
    if((t&0x1F)==0x1F)
    {
        return false;
    }
    if(reader->offset>=reader->length)
    {
        return false;
    }
    uint8_t first=reader->data[reader->offset++];
    if(first==0x80)
    {
        return false;
    }
    size_t length=0;
    if((first&0x80)==0)
    {
        length=first;
    }
    else
    {
        size_t count=(size_t)(first&0x7F);
        if((count==0) || (count>sizeof(size_t)) || (count>(reader->length-reader->offset)))
        {
            return false;
        }
        if(reader->data[reader->offset]==0)
        {
            return false;
        }
        if((count==1) && (reader->data[reader->offset]<0x80))
        {
            return false;
        }
        for(size_t i=0; i<count; i++)
        {
            if(length>(SIZE_MAX>>8))
            {
                return false;
            }
            length=(length<<8)|reader->data[reader->offset++];
        }
    }
    if(length>(reader->length-reader->offset))
    {
        return false;
    }
    *tag=t;
    *value=reader->data+reader->offset;
    *value_length=length;
    reader->offset+=length;
    return true;
}

static bool hx509_addr_read_expected(hx509_addr_reader_t *reader,uint8_t expected_tag,const uint8_t **value,size_t *value_length)
{
    uint8_t tag=0;
    if(!hx509_addr_read_tlv(reader,&tag,value,value_length) || (tag!=expected_tag))
    {
        return false;
    }
    return true;
}

static bool hx509_addr_read_sequence(hx509_addr_reader_t *reader,hx509_addr_reader_t *content)
{
    const uint8_t *value=NULL;
    size_t value_length=0;
    if(!hx509_addr_read_expected(reader,0x30,&value,&value_length))
    {
        return false;
    }
    content->data=value;
    content->length=value_length;
    content->offset=0;
    return true;
}

static size_t hx509_addr_afi_bytes(uint16_t afi)
{
    if(afi==HX509_RFC3779_AFI_IPV4)
    {
        return 4;
    }
    if(afi==HX509_RFC3779_AFI_IPV6)
    {
        return 16;
    }
    return 0;
}

static uint32_t hx509_addr_afi_bits(uint16_t afi)
{
    if(afi==HX509_RFC3779_AFI_IPV4)
    {
        return 32;
    }
    if(afi==HX509_RFC3779_AFI_IPV6)
    {
        return 128;
    }
    return 0;
}

static bool hx509_addr_expand_bitstring(hx509_addr_reader_t *reader,uint32_t max_bits,bool fill_ones,uint8_t output[16],uint32_t *bit_length)
{
    const uint8_t *value=NULL;
    size_t value_length=0;
    if(!hx509_addr_read_expected(reader,0x03,&value,&value_length) || (value_length<1))
    {
        return false;
    }
    uint8_t unused=value[0];
    if(unused>7)
    {
        return false;
    }
    size_t data_length=value_length-1;
    if((data_length==0) && (unused!=0))
    {
        return false;
    }
    if(data_length>16)
    {
        return false;
    }
    uint64_t bits=(uint64_t)data_length*8u-(uint64_t)unused;
    if(bits>(uint64_t)max_bits)
    {
        return false;
    }
    if((unused>0) && ((value[value_length-1]&((uint8_t)((1u<<unused)-1u)))!=0))
    {
        return false;
    }
    memset(output,0,16);
    size_t address_bytes=(size_t)(max_bits/8u);
    if(data_length>0)
    {
        memcpy(output,value+1,data_length);
        if(fill_ones && (unused>0))
        {
            output[data_length-1]|=(uint8_t)((1u<<unused)-1u);
        }
    }
    if(fill_ones && (data_length<address_bytes))
    {
        memset(output+data_length,0xFF,address_bytes-data_length);
    }
    if(bit_length!=NULL)
    {
        *bit_length=(uint32_t)bits;
    }
    return true;
}

static void hx509_addr_prefix_max(const uint8_t *min,uint32_t prefix_length,size_t bytes,uint8_t max[16])
{
    memcpy(max,min,16);
    size_t full=(size_t)(prefix_length/8);
    uint32_t rem=prefix_length%8;
    if(rem>0)
    {
        if(full<bytes)
        {
            max[full]|=(uint8_t)(0xFFu>>rem);
        }
        full++;
    }
    for(size_t i=full; i<bytes; i++)
    {
        max[i]=0xFF;
    }
}

static bool hx509_addr_range_is_prefix(const uint8_t *min,const uint8_t *max,size_t bytes)
{
    size_t index=0;
    while((index<bytes) && (min[index]==max[index]))
    {
        index++;
    }
    if(index==bytes)
    {
        return true;
    }
    uint8_t diff=(uint8_t)(min[index]^max[index]);
    int bit=0;
    while((bit<8) && ((diff&(uint8_t)(0x80u>>bit))==0))
    {
        bit++;
    }
    if(bit>=8)
    {
        return false;
    }
    uint8_t mask=(uint8_t)((1u<<(7-bit))-1u);
    if((min[index]&mask)!=0 || (max[index]&mask)!=mask)
    {
        return false;
    }
    for(size_t i=index+1; i<bytes; i++)
    {
        if((min[i]!=0) || (max[i]!=0xFF))
        {
            return false;
        }
    }
    return true;
}

static bool hx509_addr_increment(const uint8_t *input,size_t bytes,uint8_t output[16])
{
    memcpy(output,input,16);
    for(size_t i=bytes; i>0; i--)
    {
        if(output[i-1]!=0xFF)
        {
            output[i-1]++;
            return true;
        }
        output[i-1]=0;
    }
    return false;
}

static int hx509_addr_bytes_compare(const uint8_t *left,const uint8_t *right,size_t bytes)
{
    return memcmp(left,right,bytes);
}

static bool hx509_addr_ranges_reserve(hx509_ip_addr_range_t **ranges,size_t *capacity,size_t needed)
{
    if(needed<=*capacity)
    {
        return true;
    }
    size_t new_capacity=(*capacity==0)?4:(*capacity*2);
    if(new_capacity<needed)
    {
        new_capacity=needed;
    }
    if(new_capacity>HX509_RFC3779_MAX_ADDRESS_RANGES)
    {
        new_capacity=HX509_RFC3779_MAX_ADDRESS_RANGES;
    }
    if(new_capacity<needed)
    {
        return false;
    }
    if(new_capacity>(SIZE_MAX/sizeof(hx509_ip_addr_range_t)))
    {
        return false;
    }
    hx509_ip_addr_range_t *new_ranges=(hx509_ip_addr_range_t *)hmalloc(new_capacity*sizeof(hx509_ip_addr_range_t));
    if(new_ranges==NULL)
    {
        return false;
    }
    if(*ranges!=NULL)
    {
        if(*capacity>0)
        {
            memcpy(new_ranges,*ranges,(*capacity)*sizeof(hx509_ip_addr_range_t));
        }
        hfree(*ranges);
    }
    *ranges=new_ranges;
    *capacity=new_capacity;
    return true;
}

static bool hx509_addr_blocks_reserve(hx509_ip_addr_blocks_t *blocks,size_t needed)
{
    if(needed<=blocks->capacity)
    {
        return true;
    }
    size_t new_capacity=(blocks->capacity==0)?4:(blocks->capacity*2);
    if(new_capacity<needed)
    {
        new_capacity=needed;
    }
    if(new_capacity>HX509_RFC3779_MAX_FAMILIES)
    {
        new_capacity=HX509_RFC3779_MAX_FAMILIES;
    }
    if(new_capacity<needed)
    {
        return false;
    }
    if(new_capacity>(SIZE_MAX/sizeof(hx509_addr_family_internal_t)))
    {
        return false;
    }
    hx509_addr_family_internal_t *new_families=(hx509_addr_family_internal_t *)hmalloc(new_capacity*sizeof(hx509_addr_family_internal_t));
    if(new_families==NULL)
    {
        return false;
    }
    if(blocks->families!=NULL)
    {
        if(blocks->capacity>0)
        {
            memcpy(new_families,blocks->families,blocks->capacity*sizeof(hx509_addr_family_internal_t));
        }
        hfree(blocks->families);
    }
    blocks->families=new_families;
    blocks->capacity=new_capacity;
    return true;
}

static int hx509_addr_family_key_compare(uint16_t afi_a,bool safi_present_a,uint8_t safi_a,uint16_t afi_b,bool safi_present_b,uint8_t safi_b)
{
    uint8_t left[3]={(uint8_t)(afi_a>>8),(uint8_t)afi_a,safi_a};
    uint8_t right[3]={(uint8_t)(afi_b>>8),(uint8_t)afi_b,safi_b};
    size_t left_length=safi_present_a?3:2;
    size_t right_length=safi_present_b?3:2;
    size_t common=(left_length<right_length)?left_length:right_length;
    int cmp=memcmp(left,right,common);
    if(cmp!=0)
    {
        return cmp;
    }
    if(left_length<right_length)
    {
        return -1;
    }
    if(left_length>right_length)
    {
        return 1;
    }
    return 0;
}

static bool hx509_addr_parse_ip_range(hx509_addr_reader_t *reader,size_t bytes,uint32_t max_bits,hx509_ip_addr_range_t *range)
{
    memset(range,0,sizeof(*range));
    uint8_t tag=0;
    if(reader->offset>=reader->length)
    {
        return false;
    }
    tag=reader->data[reader->offset];
    if(tag==0x03)
    {
        uint32_t bit_length=0;
        if(!hx509_addr_expand_bitstring(reader,max_bits,false,range->min,&bit_length))
        {
            return false;
        }
        hx509_addr_prefix_max(range->min,bit_length,bytes,range->max);
        range->prefix_length=(uint8_t)bit_length;
        range->is_prefix=true;
        return true;
    }
    if(tag==0x30)
    {
        hx509_addr_reader_t content;
        if(!hx509_addr_read_sequence(reader,&content))
        {
            return false;
        }
        if(!hx509_addr_expand_bitstring(&content,max_bits,false,range->min,NULL)
                || !hx509_addr_expand_bitstring(&content,max_bits,true,range->max,NULL)
                || (content.offset!=content.length))
        {
            return false;
        }
        range->is_prefix=false;
        range->prefix_length=0;
        return true;
    }
    return false;
}

static bool hx509_addr_parse_family(hx509_addr_reader_t *reader,hx509_addr_family_internal_t *family,hx509_rfc3779_status_t *status)
{
    hx509_addr_reader_t content;
    memset(family,0,sizeof(*family));
    if(!hx509_addr_read_sequence(reader,&content))
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    const uint8_t *family_bytes=NULL;
    size_t family_length=0;
    if(!hx509_addr_read_expected(&content,0x04,&family_bytes,&family_length)
            || (family_length<2) || (family_length>3))
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    uint16_t afi=(uint16_t)(((uint16_t)family_bytes[0]<<8)|(uint16_t)family_bytes[1]);
    size_t bytes=hx509_addr_afi_bytes(afi);
    if(bytes==0)
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_UNSUPPORTED_AFI);
        return false;
    }
    family->info.afi=afi;
    family->info.safi_present=(family_length==3);
    family->info.safi=family->info.safi_present?family_bytes[2]:0;
    if(content.offset>=content.length)
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    uint8_t choice_tag=content.data[content.offset];
    if(choice_tag==0x05)
    {
        const uint8_t *null_value=NULL;
        size_t null_length=0;
        if(!hx509_addr_read_expected(&content,0x05,&null_value,&null_length) || (null_length!=0)
                || (content.offset!=content.length))
        {
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
            return false;
        }
        family->info.inherit=true;
        family->info.range_count=0;
        return true;
    }
    if(choice_tag!=0x30)
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    hx509_addr_reader_t list;
    if(!hx509_addr_read_sequence(&content,&list) || (content.offset!=content.length))
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    if(list.length==0)
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_NON_CANONICAL);
        return false;
    }
    uint32_t max_bits=hx509_addr_afi_bits(afi);
    size_t count=0;
    size_t capacity=0;
    hx509_ip_addr_range_t *ranges=NULL;
    uint8_t max_plus_one[16];
    while(list.offset<list.length)
    {
        if(count>=HX509_RFC3779_MAX_ADDRESS_RANGES)
        {
            if(ranges!=NULL)
            {
                hfree(ranges);
            }
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_TOO_MANY_ENTRIES);
            return false;
        }
        hx509_ip_addr_range_t parsed_range;
        if(!hx509_addr_parse_ip_range(&list,bytes,max_bits,&parsed_range))
        {
            if(ranges!=NULL)
            {
                hfree(ranges);
            }
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
            return false;
        }
        if(hx509_addr_bytes_compare(parsed_range.min,parsed_range.max,bytes)>0)
        {
            if(ranges!=NULL)
            {
                hfree(ranges);
            }
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_NON_CANONICAL);
            return false;
        }
        if(!parsed_range.is_prefix && hx509_addr_range_is_prefix(parsed_range.min,parsed_range.max,bytes))
        {
            if(ranges!=NULL)
            {
                hfree(ranges);
            }
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_NON_CANONICAL);
            return false;
        }
        if(count>0)
        {
            const hx509_ip_addr_range_t *previous=&ranges[count-1];
            if(hx509_addr_bytes_compare(previous->min,parsed_range.min,bytes)>=0)
            {
                if(ranges!=NULL)
                {
                    hfree(ranges);
                }
                hx509_addr_set_status(status,HX509_RFC3779_STATUS_NON_CANONICAL);
                return false;
            }
            if(hx509_addr_bytes_compare(previous->max,parsed_range.min,bytes)>=0)
            {
                if(ranges!=NULL)
                {
                    hfree(ranges);
                }
                hx509_addr_set_status(status,HX509_RFC3779_STATUS_NON_CANONICAL);
                return false;
            }
            if(hx509_addr_increment(previous->max,bytes,max_plus_one)
                    && (hx509_addr_bytes_compare(max_plus_one,parsed_range.min,bytes)==0))
            {
                if(ranges!=NULL)
                {
                    hfree(ranges);
                }
                hx509_addr_set_status(status,HX509_RFC3779_STATUS_NON_CANONICAL);
                return false;
            }
        }
        if(!hx509_addr_ranges_reserve(&ranges,&capacity,count+1))
        {
            if(ranges!=NULL)
            {
                hfree(ranges);
            }
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_ERROR);
            return false;
        }
        ranges[count++]=parsed_range;
    }
    if(list.offset!=list.length)
    {
        if(ranges!=NULL)
        {
            hfree(ranges);
        }
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    family->ranges=ranges;
    family->info.range_count=count;
    family->info.inherit=false;
    return true;
}

bool hx509_ip_addr_blocks_parse(const uint8_t *der,size_t der_length,hx509_ip_addr_blocks_t **blocks,hx509_rfc3779_status_t *status)
{
    hx509_addr_set_status(status,HX509_RFC3779_STATUS_ERROR);
    if(blocks!=NULL)
    {
        *blocks=NULL;
    }
    if((der==NULL) || (der_length==0) || (blocks==NULL))
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_INVALID_ARGUMENT);
        return false;
    }
    hx509_addr_reader_t reader={der,der_length,0};
    hx509_addr_reader_t list;
    if(!hx509_addr_read_sequence(&reader,&list) || (reader.offset!=reader.length))
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    hx509_ip_addr_blocks_t *result=(hx509_ip_addr_blocks_t *)hmalloc(sizeof(hx509_ip_addr_blocks_t));
    if(result==NULL)
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_ERROR);
        return false;
    }
    memset(result,0,sizeof(*result));
    bool ok=true;
    while(list.offset<list.length)
    {
        if(result->count>=HX509_RFC3779_MAX_FAMILIES)
        {
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_TOO_MANY_ENTRIES);
            ok=false;
            break;
        }
        hx509_addr_family_internal_t family;
        if(!hx509_addr_parse_family(&list,&family,status))
        {
            ok=false;
            break;
        }
        if(result->count>0)
        {
            const hx509_ip_addr_family_t *previous=&result->families[result->count-1].info;
            int cmp=hx509_addr_family_key_compare(previous->afi,previous->safi_present,previous->safi,
                                                   family.info.afi,family.info.safi_present,family.info.safi);
            if(cmp>=0)
            {
                if(family.ranges!=NULL)
                {
                    hfree(family.ranges);
                }
                hx509_addr_set_status(status,HX509_RFC3779_STATUS_NON_CANONICAL);
                ok=false;
                break;
            }
        }
        if(!hx509_addr_blocks_reserve(result,result->count+1))
        {
            if(family.ranges!=NULL)
            {
                hfree(family.ranges);
            }
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_ERROR);
            ok=false;
            break;
        }
        result->families[result->count++]=family;
    }
    if(ok && (list.offset!=list.length))
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        ok=false;
    }
    if(!ok)
    {
        hx509_ip_addr_blocks_free(result);
        return false;
    }
    *blocks=result;
    hx509_addr_set_status(status,HX509_RFC3779_STATUS_OK);
    return true;
}

void hx509_ip_addr_blocks_free(hx509_ip_addr_blocks_t *blocks)
{
    if(blocks==NULL)
    {
        return;
    }
    if(blocks->families!=NULL)
    {
        for(size_t i=0; i<blocks->count; i++)
        {
            if(blocks->families[i].ranges!=NULL)
            {
                hfree(blocks->families[i].ranges);
            }
        }
        hfree(blocks->families);
    }
    hfree(blocks);
}

size_t hx509_ip_addr_blocks_family_count(const hx509_ip_addr_blocks_t *blocks)
{
    if(blocks==NULL)
    {
        return 0;
    }
    return blocks->count;
}

bool hx509_ip_addr_blocks_family_get(const hx509_ip_addr_blocks_t *blocks,size_t index,hx509_ip_addr_family_t *family)
{
    if((blocks==NULL) || (family==NULL) || (index>=blocks->count))
    {
        return false;
    }
    *family=blocks->families[index].info;
    return true;
}

bool hx509_ip_addr_blocks_range_get(const hx509_ip_addr_blocks_t *blocks,size_t family_index,size_t range_index,hx509_ip_addr_range_t *range)
{
    if((blocks==NULL) || (range==NULL) || (family_index>=blocks->count))
    {
        return false;
    }
    const hx509_addr_family_internal_t *family=&blocks->families[family_index];
    if((family->ranges==NULL) || (range_index>=family->info.range_count))
    {
        return false;
    }
    *range=family->ranges[range_index];
    return true;
}

uint16_t hx509_ip_addr_family_get_afi(const hx509_ip_addr_family_t *family)
{
    if(family==NULL)
    {
        return 0;
    }
    return family->afi;
}

uint8_t hx509_ip_addr_family_get_safi(const hx509_ip_addr_family_t *family)
{
    if((family==NULL) || !family->safi_present)
    {
        return 0;
    }
    return family->safi;
}

static bool hx509_addr_family_canonical(const hx509_addr_family_internal_t *family)
{
    if(family==NULL)
    {
        return false;
    }
    size_t bytes=hx509_addr_afi_bytes(family->info.afi);
    if(bytes==0)
    {
        return false;
    }
    if(family->info.inherit)
    {
        return (family->info.range_count==0) && (family->ranges==NULL);
    }
    if((family->info.range_count==0) || (family->ranges==NULL))
    {
        return false;
    }
    uint32_t max_bits=hx509_addr_afi_bits(family->info.afi);
    uint8_t max_plus_one[16];
    for(size_t i=0; i<family->info.range_count; i++)
    {
        const hx509_ip_addr_range_t *current=&family->ranges[i];
        if(hx509_addr_bytes_compare(current->min,current->max,bytes)>0)
        {
            return false;
        }
        if(current->is_prefix)
        {
            if((uint32_t)current->prefix_length>max_bits)
            {
                return false;
            }
            uint8_t prefix_max[16];
            hx509_addr_prefix_max(current->min,(uint32_t)current->prefix_length,bytes,prefix_max);
            if(hx509_addr_bytes_compare(prefix_max,current->max,bytes)!=0)
            {
                return false;
            }
        }
        else if(hx509_addr_range_is_prefix(current->min,current->max,bytes))
        {
            return false;
        }
        if(i>0)
        {
            const hx509_ip_addr_range_t *previous=&family->ranges[i-1];
            if(hx509_addr_bytes_compare(previous->min,current->min,bytes)>=0)
            {
                return false;
            }
            if(hx509_addr_bytes_compare(previous->max,current->min,bytes)>=0)
            {
                return false;
            }
            if(hx509_addr_increment(previous->max,bytes,max_plus_one)
                    && (hx509_addr_bytes_compare(max_plus_one,current->min,bytes)==0))
            {
                return false;
            }
        }
    }
    return true;
}

bool hx509_ip_addr_blocks_is_canonical(const hx509_ip_addr_blocks_t *blocks)
{
    if(blocks==NULL)
    {
        return true;
    }
    for(size_t i=0; i<blocks->count; i++)
    {
        const hx509_addr_family_internal_t *family=&blocks->families[i];
        if(!hx509_addr_family_canonical(family))
        {
            return false;
        }
        if(i>0)
        {
            const hx509_ip_addr_family_t *previous=&blocks->families[i-1].info;
            if(hx509_addr_family_key_compare(previous->afi,previous->safi_present,previous->safi,
                                             family->info.afi,family->info.safi_present,family->info.safi)>=0)
            {
                return false;
            }
        }
    }
    return true;
}

bool hx509_ip_addr_blocks_inherits(const hx509_ip_addr_blocks_t *blocks)
{
    if(blocks==NULL)
    {
        return false;
    }
    for(size_t i=0; i<blocks->count; i++)
    {
        if(blocks->families[i].info.inherit)
        {
            return true;
        }
    }
    return false;
}

static const hx509_addr_family_internal_t *hx509_addr_find_family(const hx509_ip_addr_blocks_t *blocks,const hx509_ip_addr_family_t *info)
{
    if((blocks==NULL) || (info==NULL))
    {
        return NULL;
    }
    for(size_t i=0; i<blocks->count; i++)
    {
        const hx509_addr_family_internal_t *candidate=&blocks->families[i];
        if(hx509_addr_family_key_compare(candidate->info.afi,candidate->info.safi_present,candidate->info.safi,
                                         info->afi,info->safi_present,info->safi)==0)
        {
            return candidate;
        }
    }
    return NULL;
}

static bool hx509_addr_ranges_contain(const hx509_addr_family_internal_t *parent,const hx509_addr_family_internal_t *child,size_t bytes)
{
    if(child==parent)
    {
        return true;
    }
    if((parent==NULL) || (child==NULL))
    {
        return false;
    }
    if(parent->info.inherit || child->info.inherit)
    {
        return false;
    }
    size_t parent_index=0;
    for(size_t child_index=0; child_index<child->info.range_count; child_index++)
    {
        const hx509_ip_addr_range_t *child_range=&child->ranges[child_index];
        while(parent_index<parent->info.range_count)
        {
            const hx509_ip_addr_range_t *parent_range=&parent->ranges[parent_index];
            if(hx509_addr_bytes_compare(parent_range->max,child_range->max,bytes)<0)
            {
                parent_index++;
                continue;
            }
            if(hx509_addr_bytes_compare(parent_range->min,child_range->min,bytes)>0)
            {
                return false;
            }
            break;
        }
        if(parent_index>=parent->info.range_count)
        {
            return false;
        }
    }
    return true;
}

bool hx509_ip_addr_blocks_subset(const hx509_ip_addr_blocks_t *a,const hx509_ip_addr_blocks_t *b)
{
    if((a==NULL) || (a==b))
    {
        return true;
    }
    if(b==NULL)
    {
        return false;
    }
    if(hx509_ip_addr_blocks_inherits(a) || hx509_ip_addr_blocks_inherits(b))
    {
        return false;
    }
    for(size_t i=0; i<a->count; i++)
    {
        const hx509_addr_family_internal_t *family_a=&a->families[i];
        const hx509_addr_family_internal_t *family_b=hx509_addr_find_family(b,&family_a->info);
        if(family_b==NULL)
        {
            return false;
        }
        size_t bytes=hx509_addr_afi_bytes(family_a->info.afi);
        if((bytes==0) || !hx509_addr_ranges_contain(family_b,family_a,bytes))
        {
            return false;
        }
    }
    return true;
}

static bool hx509_addr_read_integer_u32(hx509_addr_reader_t *reader,uint32_t *value,hx509_rfc3779_status_t *status)
{
    const uint8_t *data=NULL;
    size_t length=0;
    if(!hx509_addr_read_expected(reader,0x02,&data,&length) || (length==0))
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    if((data[0]&0x80)!=0)
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    if((length>1) && (data[0]==0) && ((data[1]&0x80)==0))
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    size_t offset=((length>1) && (data[0]==0))?1:0;
    size_t effective=length-offset;
    if((effective==0) || (effective>4))
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_RANGE_OVERFLOW);
        return false;
    }
    uint32_t result=0;
    for(size_t i=offset; i<length; i++)
    {
        result=(result<<8)|data[i];
    }
    *value=result;
    return true;
}

static bool hx509_addr_as_ranges_reserve(hx509_as_range_t **ranges,size_t *capacity,size_t needed)
{
    if(needed<=*capacity)
    {
        return true;
    }
    size_t new_capacity=(*capacity==0)?4:(*capacity*2);
    if(new_capacity<needed)
    {
        new_capacity=needed;
    }
    if(new_capacity>HX509_RFC3779_MAX_AS_RANGES)
    {
        new_capacity=HX509_RFC3779_MAX_AS_RANGES;
    }
    if(new_capacity<needed)
    {
        return false;
    }
    if(new_capacity>(SIZE_MAX/sizeof(hx509_as_range_t)))
    {
        return false;
    }
    hx509_as_range_t *new_ranges=(hx509_as_range_t *)hmalloc(new_capacity*sizeof(hx509_as_range_t));
    if(new_ranges==NULL)
    {
        return false;
    }
    if(*ranges!=NULL)
    {
        if(*capacity>0)
        {
            memcpy(new_ranges,*ranges,(*capacity)*sizeof(hx509_as_range_t));
        }
        hfree(*ranges);
    }
    *ranges=new_ranges;
    *capacity=new_capacity;
    return true;
}

static bool hx509_addr_parse_as_range(hx509_addr_reader_t *reader,hx509_as_range_t *range,hx509_rfc3779_status_t *status)
{
    if(reader->offset>=reader->length)
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    uint8_t tag=reader->data[reader->offset];
    if(tag==0x02)
    {
        uint32_t id=0;
        if(!hx509_addr_read_integer_u32(reader,&id,status))
        {
            return false;
        }
        range->min=id;
        range->max=id;
        range->is_range=false;
        return true;
    }
    if(tag==0x30)
    {
        hx509_addr_reader_t content;
        if(!hx509_addr_read_sequence(reader,&content))
        {
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
            return false;
        }
        uint32_t min=0;
        uint32_t max=0;
        if(!hx509_addr_read_integer_u32(&content,&min,status)
                || !hx509_addr_read_integer_u32(&content,&max,status)
                || (content.offset!=content.length))
        {
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
            return false;
        }
        if(min>=max)
        {
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_NON_CANONICAL);
            return false;
        }
        range->min=min;
        range->max=max;
        range->is_range=true;
        return true;
    }
    hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
    return false;
}

static bool hx509_addr_parse_as_choice(hx509_addr_reader_t *reader,bool *inherit,hx509_as_range_t **ranges,size_t *count,size_t *capacity,hx509_rfc3779_status_t *status)
{
    if(reader->offset>=reader->length)
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    uint8_t tag=reader->data[reader->offset];
    *inherit=false;
    *ranges=NULL;
    *count=0;
    *capacity=0;
    if(tag==0x05)
    {
        const uint8_t *value=NULL;
        size_t length=0;
        if(!hx509_addr_read_expected(reader,0x05,&value,&length) || (length!=0)
                || (reader->offset!=reader->length))
        {
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
            return false;
        }
        *inherit=true;
        return true;
    }
    if(tag!=0x30)
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    hx509_addr_reader_t list;
    if(!hx509_addr_read_sequence(reader,&list) || (reader->offset!=reader->length))
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    if(list.length==0)
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_NON_CANONICAL);
        return false;
    }
    while(list.offset<list.length)
    {
        if(*count>=HX509_RFC3779_MAX_AS_RANGES)
        {
            if(*ranges!=NULL)
            {
                hfree(*ranges);
            }
            *ranges=NULL;
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_TOO_MANY_ENTRIES);
            return false;
        }
        hx509_as_range_t parsed;
        if(!hx509_addr_parse_as_range(&list,&parsed,status))
        {
            if(*ranges!=NULL)
            {
                hfree(*ranges);
            }
            *ranges=NULL;
            return false;
        }
        if(*count>0)
        {
            const hx509_as_range_t *previous=&(*ranges)[*count-1];
            if(parsed.min<=previous->min)
            {
                if(*ranges!=NULL)
                {
                    hfree(*ranges);
                }
                *ranges=NULL;
                hx509_addr_set_status(status,HX509_RFC3779_STATUS_NON_CANONICAL);
                return false;
            }
            if(previous->max>=parsed.min)
            {
                if(*ranges!=NULL)
                {
                    hfree(*ranges);
                }
                *ranges=NULL;
                hx509_addr_set_status(status,HX509_RFC3779_STATUS_NON_CANONICAL);
                return false;
            }
            if((previous->max!=UINT32_MAX) && ((previous->max+1u)==parsed.min))
            {
                if(*ranges!=NULL)
                {
                    hfree(*ranges);
                }
                *ranges=NULL;
                hx509_addr_set_status(status,HX509_RFC3779_STATUS_NON_CANONICAL);
                return false;
            }
        }
        if(!hx509_addr_as_ranges_reserve(ranges,capacity,*count+1))
        {
            if(*ranges!=NULL)
            {
                hfree(*ranges);
            }
            *ranges=NULL;
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_ERROR);
            return false;
        }
        (*ranges)[(*count)++]=parsed;
    }
    if(list.offset!=list.length)
    {
        if(*ranges!=NULL)
        {
            hfree(*ranges);
        }
        *ranges=NULL;
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    return true;
}

bool hx509_as_identifiers_parse(const uint8_t *der,size_t der_length,hx509_as_identifiers_t **identifiers,hx509_rfc3779_status_t *status)
{
    hx509_addr_set_status(status,HX509_RFC3779_STATUS_ERROR);
    if(identifiers!=NULL)
    {
        *identifiers=NULL;
    }
    if((der==NULL) || (der_length==0) || (identifiers==NULL))
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_INVALID_ARGUMENT);
        return false;
    }
    hx509_addr_reader_t reader={der,der_length,0};
    hx509_addr_reader_t list;
    if(!hx509_addr_read_sequence(&reader,&list) || (reader.offset!=reader.length))
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        return false;
    }
    hx509_as_identifiers_t *result=(hx509_as_identifiers_t *)hmalloc(sizeof(hx509_as_identifiers_t));
    if(result==NULL)
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_ERROR);
        return false;
    }
    memset(result,0,sizeof(*result));
    bool ok=true;
    while(list.offset<list.length)
    {
        uint8_t tag=0;
        const uint8_t *value=NULL;
        size_t value_length=0;
        if(!hx509_addr_read_tlv(&list,&tag,&value,&value_length) || ((tag!=0xA0) && (tag!=0xA1)))
        {
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
            ok=false;
            break;
        }
        unsigned int index=(tag==0xA0)?0u:1u;
        if(result->present[index] || ((index==0u) && result->present[1]))
        {
            hx509_addr_set_status(status,HX509_RFC3779_STATUS_NON_CANONICAL);
            ok=false;
            break;
        }
        hx509_addr_reader_t choice_reader={value,value_length,0};
        bool inherit=false;
        hx509_as_range_t *ranges=NULL;
        size_t count=0;
        size_t capacity=0;
        if(!hx509_addr_parse_as_choice(&choice_reader,&inherit,&ranges,&count,&capacity,status))
        {
            ok=false;
            break;
        }
        result->present[index]=true;
        result->inherit[index]=inherit;
        result->ranges[index]=ranges;
        result->count[index]=count;
        result->capacity[index]=capacity;
    }
    if(ok && (list.offset!=list.length))
    {
        hx509_addr_set_status(status,HX509_RFC3779_STATUS_MALFORMED);
        ok=false;
    }
    if(!ok)
    {
        hx509_as_identifiers_free(result);
        return false;
    }
    *identifiers=result;
    hx509_addr_set_status(status,HX509_RFC3779_STATUS_OK);
    return true;
}

void hx509_as_identifiers_free(hx509_as_identifiers_t *identifiers)
{
    if(identifiers==NULL)
    {
        return;
    }
    for(size_t i=0; i<2; i++)
    {
        if(identifiers->ranges[i]!=NULL)
        {
            hfree(identifiers->ranges[i]);
        }
    }
    hfree(identifiers);
}

bool hx509_as_identifiers_choice_get(const hx509_as_identifiers_t *identifiers,unsigned int which,hx509_as_identifier_choice_t *choice)
{
    if((identifiers==NULL) || (choice==NULL) || (which>1))
    {
        return false;
    }
    choice->present=identifiers->present[which];
    choice->inherit=identifiers->inherit[which];
    choice->range_count=identifiers->count[which];
    return true;
}

bool hx509_as_identifiers_range_get(const hx509_as_identifiers_t *identifiers,unsigned int which,size_t index,hx509_as_range_t *range)
{
    if((identifiers==NULL) || (range==NULL) || (which>1) || (index>=identifiers->count[which])
            || (identifiers->ranges[which]==NULL))
    {
        return false;
    }
    *range=identifiers->ranges[which][index];
    return true;
}

static bool hx509_addr_as_choice_canonical(const hx509_as_identifiers_t *identifiers,unsigned int which)
{
    if((identifiers==NULL) || (which>1))
    {
        return false;
    }
    if(!identifiers->present[which])
    {
        return (identifiers->inherit[which]==false) && (identifiers->count[which]==0)
               && (identifiers->ranges[which]==NULL);
    }
    if(identifiers->inherit[which])
    {
        return (identifiers->count[which]==0) && (identifiers->ranges[which]==NULL);
    }
    if((identifiers->count[which]==0) || (identifiers->ranges[which]==NULL))
    {
        return false;
    }
    for(size_t i=0; i<identifiers->count[which]; i++)
    {
        const hx509_as_range_t *current=&identifiers->ranges[which][i];
        if(current->min>current->max)
        {
            return false;
        }
        if(current->is_range && (current->min==current->max))
        {
            return false;
        }
        if(i>0)
        {
            const hx509_as_range_t *previous=&identifiers->ranges[which][i-1];
            if(current->min<=previous->min)
            {
                return false;
            }
            if(previous->max>=current->min)
            {
                return false;
            }
            if((previous->max!=UINT32_MAX) && ((previous->max+1u)==current->min))
            {
                return false;
            }
        }
    }
    return true;
}

bool hx509_as_identifiers_is_canonical(const hx509_as_identifiers_t *identifiers)
{
    if(identifiers==NULL)
    {
        return true;
    }
    return hx509_addr_as_choice_canonical(identifiers,0) && hx509_addr_as_choice_canonical(identifiers,1);
}

bool hx509_as_identifiers_inherits(const hx509_as_identifiers_t *identifiers)
{
    if(identifiers==NULL)
    {
        return false;
    }
    return (identifiers->present[0] && identifiers->inherit[0])
           || (identifiers->present[1] && identifiers->inherit[1]);
}

static bool hx509_addr_as_ranges_contain(const hx509_as_identifiers_t *parent,const hx509_as_identifiers_t *child,unsigned int which)
{
    if(child==parent)
    {
        return true;
    }
    if((parent==NULL) || (child==NULL) || (which>1))
    {
        return false;
    }
    if(!child->present[which])
    {
        return true;
    }
    if(!parent->present[which] || parent->inherit[which] || child->inherit[which])
    {
        return false;
    }
    size_t parent_index=0;
    for(size_t child_index=0; child_index<child->count[which]; child_index++)
    {
        const hx509_as_range_t *child_range=&child->ranges[which][child_index];
        while(parent_index<parent->count[which])
        {
            const hx509_as_range_t *parent_range=&parent->ranges[which][parent_index];
            if(parent_range->max<child_range->max)
            {
                parent_index++;
                continue;
            }
            if(parent_range->min>child_range->min)
            {
                return false;
            }
            break;
        }
        if(parent_index>=parent->count[which])
        {
            return false;
        }
    }
    return true;
}

bool hx509_as_identifiers_subset(const hx509_as_identifiers_t *a,const hx509_as_identifiers_t *b)
{
    if((a==NULL) || (a==b))
    {
        return true;
    }
    if(b==NULL)
    {
        return false;
    }
    if(hx509_as_identifiers_inherits(a) || hx509_as_identifiers_inherits(b))
    {
        return false;
    }
    if(!hx509_addr_as_ranges_contain(b,a,0) || !hx509_addr_as_ranges_contain(b,a,1))
    {
        return false;
    }
    return true;
}
