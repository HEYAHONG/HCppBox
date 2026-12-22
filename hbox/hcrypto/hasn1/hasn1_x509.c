/***************************************************************
 * Name:      hasn1_x509.c
 * Purpose:   实现X.509扩展、CRL与OCSP的ASN.1接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hasn1_x509.h"
#include "string.h"

typedef struct
{
    uint8_t type_class;
    uint32_t type_tag;
    bool constructed;
    const uint8_t *value;
    size_t value_length;
    const uint8_t *raw;
    size_t raw_length;
} hasn1_x509_tlv_t;

typedef struct
{
    const uint8_t *data;
    size_t length;
} hasn1_x509_cursor_t;

static bool hasn1_x509_cursor_next(hasn1_x509_cursor_t *cursor,hasn1_x509_tlv_t *tlv)
{
    if((cursor==NULL) || (tlv==NULL) || (cursor->length<2))
    {
        return false;
    }
    size_t offset=0;
    uint8_t first=cursor->data[offset++];
    tlv->type_class=(first>>6)&0x03;
    tlv->constructed=(first&0x20)!=0;
    tlv->type_tag=first&0x1F;
    if(tlv->type_tag==0x1F)
    {
        tlv->type_tag=0;
        while(offset<cursor->length)
        {
            uint8_t value=cursor->data[offset++];
            tlv->type_tag=(tlv->type_tag<<7)|(value&0x7F);
            if((value&0x80)==0)
            {
                break;
            }
        }
    }
    if(offset>=cursor->length)
    {
        return false;
    }
    size_t length=cursor->data[offset++];
    if(length&0x80)
    {
        size_t count=length&0x7F;
        if((count==0) || (count>sizeof(size_t)) || ((offset+count)>cursor->length))
        {
            return false;
        }
        if((cursor->data[offset]==0) || ((count==1) && (cursor->data[offset]<0x80)))
        {
            return false;
        }
        length=0;
        for(size_t i=0; i<count; i++)
        {
            length=(length<<8)|cursor->data[offset+i];
        }
        offset+=count;
    }
    if((offset>cursor->length) || (length>(cursor->length-offset)))
    {
        return false;
    }
    tlv->raw=cursor->data;
    tlv->raw_length=offset+length;
    tlv->value=&cursor->data[offset];
    tlv->value_length=length;
    cursor->data+=tlv->raw_length;
    cursor->length-=tlv->raw_length;
    return true;
}

static bool hasn1_x509_is_universal(const hasn1_x509_tlv_t *tlv,uint32_t tag)
{
    return (tlv->type_class==0) && (tlv->type_tag==tag);
}

static bool hasn1_x509_is_context(const hasn1_x509_tlv_t *tlv,uint32_t tag)
{
    return (tlv->type_class==2) && (tlv->type_tag==tag);
}

static bool hasn1_x509_is_sequence(const hasn1_x509_tlv_t *tlv)
{
    return hasn1_x509_is_universal(tlv,16) && tlv->constructed;
}

static bool hasn1_x509_is_oid(const hasn1_x509_tlv_t *tlv)
{
    return hasn1_x509_is_universal(tlv,6) && !tlv->constructed;
}

static bool hasn1_x509_is_integer(const hasn1_x509_tlv_t *tlv)
{
    return hasn1_x509_is_universal(tlv,2) && !tlv->constructed;
}

static bool hasn1_x509_is_octet_string(const hasn1_x509_tlv_t *tlv)
{
    return hasn1_x509_is_universal(tlv,4) && !tlv->constructed;
}

static bool hasn1_x509_is_bit_string(const hasn1_x509_tlv_t *tlv)
{
    return hasn1_x509_is_universal(tlv,3) && !tlv->constructed;
}

static bool hasn1_x509_is_time(const hasn1_x509_tlv_t *tlv)
{
    return (hasn1_x509_is_universal(tlv,23) || hasn1_x509_is_universal(tlv,24)) && !tlv->constructed;
}

static int hasn1_x509_digit(const uint8_t *data,size_t length,size_t offset)
{
    if((offset+1)>=length)
    {
        return -1;
    }
    if((data[offset]<'0') || (data[offset]>'9') || (data[offset+1]<'0') || (data[offset+1]>'9'))
    {
        return -1;
    }
    return (data[offset]-'0')*10+(data[offset+1]-'0');
}

static bool hasn1_x509_time_fields_valid(int year,int month,int day,int hour,int minute,int second)
{
    if((month<1) || (month>12) || (day<1) || (hour<0) || (hour>23)
            || (minute<0) || (minute>59) || (second<0) || (second>59))
    {
        return false;
    }
    static const uint8_t days_in_month[]={31,28,31,30,31,30,31,31,30,31,30,31};
    int max_day=days_in_month[month-1];
    bool leap=((year%4)==0) && (((year%100)!=0) || ((year%400)==0));
    if((month==2) && leap)
    {
        max_day=29;
    }
    return day<=max_day;
}

bool hasn1_x509_time_parse(const uint8_t *data,size_t length,hasn1_x509_time_t *time)
{
    if((data==NULL) || (time==NULL))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={data,length};
    hasn1_x509_tlv_t tlv;
    if(!hasn1_x509_cursor_next(&cursor,&tlv) || (cursor.length!=0) || !hasn1_x509_is_time(&tlv))
    {
        return false;
    }
    bool utc=hasn1_x509_is_universal(&tlv,23);
    size_t expected_length=utc?13:15;
    if((tlv.value_length!=expected_length) || (tlv.value[expected_length-1]!='Z'))
    {
        return false;
    }
    for(size_t i=0; i<(expected_length-1); i++)
    {
        if((tlv.value[i]<'0') || (tlv.value[i]>'9'))
        {
            return false;
        }
    }
    size_t offset=0;
    int year=0;
    if(utc)
    {
        int yy=hasn1_x509_digit(tlv.value,tlv.value_length,0);
        if(yy<0)
        {
            return false;
        }
        year=(yy<50)?(2000+yy):(1900+yy);
        offset=0;
    }
    else
    {
        int y0=hasn1_x509_digit(tlv.value,tlv.value_length,0);
        int y1=hasn1_x509_digit(tlv.value,tlv.value_length,2);
        if((y0<0) || (y1<0))
        {
            return false;
        }
        year=y0*100+y1;
        offset=2;
    }
    int month=hasn1_x509_digit(tlv.value,tlv.value_length,offset+2);
    int day=hasn1_x509_digit(tlv.value,tlv.value_length,offset+4);
    int hour=hasn1_x509_digit(tlv.value,tlv.value_length,offset+6);
    int minute=hasn1_x509_digit(tlv.value,tlv.value_length,offset+8);
    int second=hasn1_x509_digit(tlv.value,tlv.value_length,offset+10);
    if(!hasn1_x509_time_fields_valid(year,month,day,hour,minute,second))
    {
        return false;
    }
    time->year=year;
    time->month=month;
    time->day=day;
    time->hour=hour;
    time->minute=minute;
    time->second=second;
    return true;
}

static bool hasn1_x509_integer_content_bytes(const uint8_t *raw,size_t raw_length,const uint8_t **value,size_t *length)
{
    if((raw==NULL) || (value==NULL) || (length==NULL) || (raw_length==0))
    {
        return false;
    }
    if((raw[0]&0x80)!=0)
    {
        return false;
    }
    if((raw_length>1) && (raw[0]==0) && ((raw[1]&0x80)==0))
    {
        return false;
    }
    size_t offset=((raw_length>1) && (raw[0]==0))?1:0;
    *value=&raw[offset];
    *length=raw_length-offset;
    return true;
}

static bool hasn1_x509_integer_bytes(const hasn1_x509_tlv_t *tlv,const uint8_t **value,size_t *length)
{
    if(!hasn1_x509_is_integer(tlv))
    {
        return false;
    }
    return hasn1_x509_integer_content_bytes(tlv->value,tlv->value_length,value,length);
}

static uint8_t hasn1_x509_lower(uint8_t c)
{
    if((c>='A') && (c<='Z'))
    {
        return c-'A'+'a';
    }
    return c;
}

static bool hasn1_x509_string_equals(const uint8_t *a,size_t a_length,const uint8_t *b,size_t b_length)
{
    if(a_length!=b_length)
    {
        return false;
    }
    for(size_t i=0; i<a_length; i++)
    {
        if(hasn1_x509_lower(a[i])!=hasn1_x509_lower(b[i]))
        {
            return false;
        }
    }
    return true;
}

static bool hasn1_x509_string_ends_with(const uint8_t *value,size_t value_length,const uint8_t *suffix,size_t suffix_length)
{
    if((suffix_length==0) || (value_length<suffix_length))
    {
        return false;
    }
    return hasn1_x509_string_equals(&value[value_length-suffix_length],suffix_length,suffix,suffix_length);
}

static bool hasn1_x509_contains_nul(const uint8_t *data,size_t length)
{
    return (length>0) && (data!=NULL) && (memchr(data,0,length)!=NULL);
}

static bool hasn1_x509_dns_match(const uint8_t *base,size_t base_length,const uint8_t *name,size_t name_length)
{
    if((base_length==0) || hasn1_x509_contains_nul(base,base_length) || hasn1_x509_contains_nul(name,name_length))
    {
        return false;
    }
    if(base[0]=='.')
    {
        return hasn1_x509_string_ends_with(name,name_length,base,base_length);
    }
    if(hasn1_x509_string_equals(base,base_length,name,name_length))
    {
        return true;
    }
    if(name_length>base_length && name[name_length-base_length-1]=='.')
    {
        return hasn1_x509_string_ends_with(name,name_length,base,base_length);
    }
    return false;
}

static bool hasn1_x509_email_match(const uint8_t *base,size_t base_length,const uint8_t *name,size_t name_length)
{
    if((base_length==0) || hasn1_x509_contains_nul(base,base_length) || hasn1_x509_contains_nul(name,name_length))
    {
        return false;
    }
    size_t base_at=base_length;
    for(size_t i=base_length; i>0; i--)
    {
        if(base[i-1]=='@')
        {
            base_at=i-1;
            break;
        }
    }
    size_t name_at=name_length;
    for(size_t i=name_length; i>0; i--)
    {
        if(name[i-1]=='@')
        {
            name_at=i-1;
            break;
        }
    }
    const uint8_t *host=name;
    size_t host_length=name_length;
    if(name_at<name_length)
    {
        host=&name[name_at+1];
        host_length=name_length-name_at-1;
    }
    if(base_at==base_length)
    {
        if(base[0]=='.')
        {
            return (host_length>base_length) && hasn1_x509_string_ends_with(host,host_length,base,base_length);
        }
        return (host_length>0) && hasn1_x509_string_equals(base,base_length,host,host_length);
    }
    if(name_at>=name_length)
    {
        return false;
    }
    if(base_at>0)
    {
        if(base_at!=name_at)
        {
            return false;
        }
        if(memcmp(base,name,base_at)!=0)
        {
            return false;
        }
    }
    const uint8_t *base_host=&base[base_at+1];
    size_t base_host_length=base_length-base_at-1;
    return (base_host_length>0) && (host_length>0)
           && hasn1_x509_string_equals(base_host,base_host_length,host,host_length);
}

static bool hasn1_x509_uri_port_valid(const uint8_t *port,size_t port_length)
{
    if(port_length==0)
    {
        return false;
    }
    uint32_t value=0;
    for(size_t i=0; i<port_length; i++)
    {
        if((port[i]<'0') || (port[i]>'9'))
        {
            return false;
        }
        value=value*10+(port[i]-'0');
        if(value>65535)
        {
            return false;
        }
    }
    return true;
}

static bool hasn1_x509_uri_host(const uint8_t *name,size_t name_length,const uint8_t **host,size_t *host_length)
{
    if(hasn1_x509_contains_nul(name,name_length))
    {
        return false;
    }
    size_t offset=0;
    bool has_authority=false;
    if((name_length>0) && (((name[0]>='A') && (name[0]<='Z')) || ((name[0]>='a') && (name[0]<='z'))))
    {
        for(size_t i=1; (i+2)<name_length; i++)
        {
            uint8_t c=name[i];
            if((c==':') && (name[i+1]=='/') && (name[i+2]=='/'))
            {
                offset=i+3;
                has_authority=true;
                break;
            }
            bool scheme_char=((c>='A') && (c<='Z')) || ((c>='a') && (c<='z'))
                             || ((c>='0') && (c<='9')) || (c=='+') || (c=='-') || (c=='.');
            if(!scheme_char)
            {
                break;
            }
        }
    }
    if(!has_authority)
    {
        return false;
    }
    size_t end=offset;
    while((end<name_length) && (name[end]!='/') && (name[end]!='?') && (name[end]!='#'))
    {
        end++;
    }
    size_t host_start=offset;
    for(size_t i=offset; i<end; i++)
    {
        if(name[i]=='@')
        {
            host_start=i+1;
        }
    }
    if((host_start<end) && (name[host_start]=='['))
    {
        size_t i=host_start+1;
        while((i<end) && (name[i]!=']'))
        {
            i++;
        }
        if(i>=end)
        {
            return false;
        }
        size_t after_bracket=i+1;
        if(after_bracket<end)
        {
            if((name[after_bracket]!=':')
                    || !hasn1_x509_uri_port_valid(&name[after_bracket+1],end-after_bracket-1))
            {
                return false;
            }
        }
        *host=&name[host_start+1];
        *host_length=i-host_start-1;
        return (*host_length>0);
    }
    size_t host_end=end;
    size_t port_start=end;
    size_t colon_count=0;
    for(size_t i=host_start; i<end; i++)
    {
        if(name[i]==':')
        {
            if(colon_count==0)
            {
                host_end=i;
                port_start=i+1;
            }
            colon_count++;
        }
    }
    if((colon_count>1)
            || ((colon_count==1) && !hasn1_x509_uri_port_valid(&name[port_start],end-port_start)))
    {
        return false;
    }
    *host=&name[host_start];
    *host_length=host_end-host_start;
    return (*host_length>0);
}

static bool hasn1_x509_uri_host_match(const uint8_t *base,size_t base_length,const uint8_t *name,size_t name_length)
{
    const uint8_t *host=NULL;
    size_t host_length=0;
    if((base_length==0) || hasn1_x509_contains_nul(base,base_length) || hasn1_x509_contains_nul(name,name_length)
            || !hasn1_x509_uri_host(name,name_length,&host,&host_length))
    {
        return false;
    }
    if(base[0]=='.')
    {
        return (host_length>base_length) && hasn1_x509_string_ends_with(host,host_length,base,base_length);
    }
    return hasn1_x509_string_equals(base,base_length,host,host_length);
}

static bool hasn1_x509_ip_match(const uint8_t *base,size_t base_length,const uint8_t *name,size_t name_length)
{
    size_t address_length=0;
    if(name_length==4)
    {
        address_length=4;
    }
    else if(name_length==16)
    {
        address_length=16;
    }
    else
    {
        return false;
    }
    if(base_length!=(address_length*2))
    {
        return false;
    }
    for(size_t i=0; i<address_length; i++)
    {
        uint8_t mask=base[address_length+i];
        if((name[i]&mask)!=(base[i]&mask))
        {
            return false;
        }
    }
    return true;
}

static void hasn1_x509_name_unwrap(const uint8_t **data,size_t *length)
{
    hasn1_x509_cursor_t cursor={*data,*length};
    hasn1_x509_tlv_t tlv;
    if(hasn1_x509_cursor_next(&cursor,&tlv) && hasn1_x509_is_sequence(&tlv) && (tlv.raw_length==*length))
    {
        *data=tlv.value;
        *length=tlv.value_length;
    }
}

static bool hasn1_x509_is_set(const hasn1_x509_tlv_t *tlv)
{
    return hasn1_x509_is_universal(tlv,17) && tlv->constructed;
}

static bool hasn1_x509_is_directory_string(uint32_t tag)
{
    switch(tag)
    {
    case 12: /* UTF8String */
    case 19: /* PrintableString */
    case 20: /* TeletexString */
    case 22: /* IA5String */
    case 26: /* VisibleString */
    case 28: /* UniversalString */
    case 30: /* BMPString */
        return true;
    default:
        return false;
    }
}

static bool hasn1_x509_directory_string_next(const uint8_t *data,size_t length,size_t *offset,uint32_t tag,uint32_t *codepoint,bool *error)
{
    if(*offset>=length)
    {
        return false;
    }
    if((tag==30) || (tag==28))
    {
        size_t width=(tag==30)?2:4;
        if((length-*offset)<width)
        {
            *error=true;
            return false;
        }
        uint32_t value=0;
        for(size_t i=0; i<width; i++)
        {
            value=(value<<8)|data[*offset+i];
        }
        *offset+=width;
        if((value>0x10FFFF) || ((value>=0xD800) && (value<=0xDFFF)))
        {
            *error=true;
            return false;
        }
        *codepoint=value;
        return true;
    }
    if(tag==12)
    {
        uint8_t first=data[(*offset)++];
        if(first<0x80)
        {
            *codepoint=first;
            return true;
        }
        size_t continuation=0;
        uint32_t value=0;
        if((first&0xE0)==0xC0)
        {
            continuation=1;
            value=first&0x1F;
        }
        else if((first&0xF0)==0xE0)
        {
            continuation=2;
            value=first&0x0F;
        }
        else if((first&0xF8)==0xF0)
        {
            continuation=3;
            value=first&0x07;
        }
        else
        {
            *error=true;
            return false;
        }
        if((length-*offset)<continuation)
        {
            *error=true;
            return false;
        }
        for(size_t i=0; i<continuation; i++)
        {
            uint8_t next=data[(*offset)++];
            if((next&0xC0)!=0x80)
            {
                *error=true;
                return false;
            }
            value=(value<<6)|(next&0x3F);
        }
        if(((continuation==1) && (value<0x80))
                || ((continuation==2) && (value<0x800))
                || ((continuation==3) && (value<0x10000))
                || (value>0x10FFFF)
                || ((value>=0xD800) && (value<=0xDFFF)))
        {
            *error=true;
            return false;
        }
        *codepoint=value;
        return true;
    }
    *codepoint=data[(*offset)++];
    return true;
}

typedef struct
{
    const uint8_t *data;
    size_t length;
    size_t offset;
    uint32_t tag;
    bool started;
    bool has_pending;
    uint32_t pending;
    bool error;
} hasn1_x509_norm_cursor_t;

static bool hasn1_x509_norm_space(uint32_t codepoint)
{
    return (codepoint==' ') || ((codepoint>=0x09) && (codepoint<=0x0D));
}

static uint32_t hasn1_x509_norm_lower(uint32_t codepoint)
{
    if((codepoint>='A') && (codepoint<='Z'))
    {
        return codepoint-'A'+'a';
    }
    return codepoint;
}

static bool hasn1_x509_norm_next(hasn1_x509_norm_cursor_t *cursor,uint32_t *codepoint)
{
    if(cursor->has_pending)
    {
        *codepoint=cursor->pending;
        cursor->has_pending=false;
        cursor->started=true;
        return true;
    }
    while(true)
    {
        uint32_t value=0;
        if(!hasn1_x509_directory_string_next(cursor->data,cursor->length,&cursor->offset,cursor->tag,&value,&cursor->error))
        {
            return false;
        }
        if(!cursor->started)
        {
            if(hasn1_x509_norm_space(value))
            {
                continue;
            }
            cursor->started=true;
            *codepoint=hasn1_x509_norm_lower(value);
            return true;
        }
        if(hasn1_x509_norm_space(value))
        {
            do
            {
                if(!hasn1_x509_directory_string_next(cursor->data,cursor->length,&cursor->offset,cursor->tag,&value,&cursor->error))
                {
                    return false;
                }
            }
            while(hasn1_x509_norm_space(value));
            cursor->pending=hasn1_x509_norm_lower(value);
            cursor->has_pending=true;
            *codepoint=' ';
            return true;
        }
        *codepoint=hasn1_x509_norm_lower(value);
        return true;
    }
}

static bool hasn1_x509_directory_string_equals(const hasn1_x509_tlv_t *a,const hasn1_x509_tlv_t *b)
{
    hasn1_x509_norm_cursor_t left={a->value,a->value_length,0,a->type_tag,false,false,0,false};
    hasn1_x509_norm_cursor_t right={b->value,b->value_length,0,b->type_tag,false,false,0,false};
    while(true)
    {
        uint32_t left_codepoint=0;
        uint32_t right_codepoint=0;
        bool left_next=hasn1_x509_norm_next(&left,&left_codepoint);
        bool right_next=hasn1_x509_norm_next(&right,&right_codepoint);
        if(left.error || right.error)
        {
            return false;
        }
        if(left_next!=right_next)
        {
            return false;
        }
        if(!left_next)
        {
            return true;
        }
        if(left_codepoint!=right_codepoint)
        {
            return false;
        }
    }
}

static bool hasn1_x509_attribute_value_equal(const hasn1_x509_tlv_t *a,const hasn1_x509_tlv_t *b)
{
    bool a_string=(a->type_class==0) && hasn1_x509_is_directory_string(a->type_tag);
    bool b_string=(b->type_class==0) && hasn1_x509_is_directory_string(b->type_tag);
    if(a_string && b_string)
    {
        return hasn1_x509_directory_string_equals(a,b);
    }
    return (a->type_class==b->type_class) && (a->type_tag==b->type_tag)
           && (a->constructed==b->constructed) && (a->value_length==b->value_length)
           && ((a->value_length==0) || (memcmp(a->value,b->value,a->value_length)==0));
}

static bool hasn1_x509_rdn_attribute_parse(const hasn1_x509_tlv_t *attribute,hasn1_x509_tlv_t *oid,hasn1_x509_tlv_t *value)
{
    if(!hasn1_x509_is_sequence(attribute))
    {
        return false;
    }
    hasn1_x509_cursor_t fields={attribute->value,attribute->value_length};
    if(!hasn1_x509_cursor_next(&fields,oid) || !hasn1_x509_is_oid(oid))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&fields,value) || (fields.length!=0))
    {
        return false;
    }
    return true;
}

static bool hasn1_x509_rdn_attribute_equal(const hasn1_x509_tlv_t *a,const hasn1_x509_tlv_t *b)
{
    hasn1_x509_tlv_t a_oid;
    hasn1_x509_tlv_t a_value;
    hasn1_x509_tlv_t b_oid;
    hasn1_x509_tlv_t b_value;
    if(!hasn1_x509_rdn_attribute_parse(a,&a_oid,&a_value)
            || !hasn1_x509_rdn_attribute_parse(b,&b_oid,&b_value))
    {
        return false;
    }
    return (a_oid.value_length==b_oid.value_length)
           && (memcmp(a_oid.value,b_oid.value,a_oid.value_length)==0)
           && hasn1_x509_attribute_value_equal(&a_value,&b_value);
}

static bool hasn1_x509_rdn_equal(const hasn1_x509_tlv_t *a,const hasn1_x509_tlv_t *b)
{
    if(!hasn1_x509_is_set(a) || !hasn1_x509_is_set(b))
    {
        return false;
    }
    size_t a_count=0;
    size_t b_count=0;
    hasn1_x509_cursor_t a_cursor={a->value,a->value_length};
    hasn1_x509_cursor_t b_cursor={b->value,b->value_length};
    hasn1_x509_tlv_t attribute;
    while(hasn1_x509_cursor_next(&a_cursor,&attribute))
    {
        if(!hasn1_x509_is_sequence(&attribute))
        {
            return false;
        }
        a_count++;
    }
    while(hasn1_x509_cursor_next(&b_cursor,&attribute))
    {
        if(!hasn1_x509_is_sequence(&attribute))
        {
            return false;
        }
        b_count++;
    }
    if(a_count!=b_count)
    {
        return false;
    }
    a_cursor.data=a->value;
    a_cursor.length=a->value_length;
    hasn1_x509_tlv_t current;
    while(hasn1_x509_cursor_next(&a_cursor,&current))
    {
        size_t previous=0;
        hasn1_x509_cursor_t previous_cursor={a->value,a->value_length};
        hasn1_x509_tlv_t earlier;
        while(hasn1_x509_cursor_next(&previous_cursor,&earlier))
        {
            if(earlier.raw==current.raw)
            {
                break;
            }
            if(hasn1_x509_rdn_attribute_equal(&earlier,&current))
            {
                previous++;
            }
        }
        size_t matches=0;
        b_cursor.data=b->value;
        b_cursor.length=b->value_length;
        while(hasn1_x509_cursor_next(&b_cursor,&attribute))
        {
            if(hasn1_x509_rdn_attribute_equal(&attribute,&current))
            {
                matches++;
            }
        }
        if(matches<(previous+1))
        {
            return false;
        }
    }
    return true;
}

static bool hasn1_x509_dn_match(const uint8_t *base,size_t base_length,const uint8_t *name,size_t name_length)
{
    hasn1_x509_name_unwrap(&base,&base_length);
    hasn1_x509_name_unwrap(&name,&name_length);
    hasn1_x509_cursor_t base_cursor={base,base_length};
    hasn1_x509_cursor_t name_cursor={name,name_length};
    size_t base_count=0;
    while(base_cursor.length>0)
    {
        hasn1_x509_tlv_t base_rdn;
        hasn1_x509_tlv_t name_rdn;
        if(!hasn1_x509_cursor_next(&base_cursor,&base_rdn))
        {
            return false;
        }
        if(!hasn1_x509_cursor_next(&name_cursor,&name_rdn))
        {
            return false;
        }
        if(!hasn1_x509_rdn_equal(&base_rdn,&name_rdn))
        {
            return false;
        }
        base_count++;
    }
    return (base_count>0) || (base_length==0);
}

static bool hasn1_x509_ipv4_parse(const uint8_t *data,size_t length,uint8_t address[4])
{
    size_t part=0;
    int value=0;
    bool has_digit=false;
    for(size_t i=0; i<=length; i++)
    {
        if((i==length) || (data[i]=='.'))
        {
            if(!has_digit || (part>=4) || (value>255))
            {
                return false;
            }
            address[part++]=(uint8_t)value;
            value=0;
            has_digit=false;
        }
        else if((data[i]>='0') && (data[i]<='9'))
        {
            has_digit=true;
            value=value*10+(data[i]-'0');
            if(value>255)
            {
                return false;
            }
        }
        else
        {
            return false;
        }
    }
    return part==4;
}

static bool hasn1_x509_dns_name_is_valid(const uint8_t *data,size_t length)
{
    if((length==0) || (length>253))
    {
        return false;
    }
    size_t label_length=0;
    for(size_t i=0; i<length; i++)
    {
        uint8_t c=data[i];
        if(c=='.')
        {
            if((label_length==0) || (data[i-1]=='-'))
            {
                return false;
            }
            label_length=0;
            continue;
        }
        bool alnum=((c>='0') && (c<='9')) || ((c>='A') && (c<='Z')) || ((c>='a') && (c<='z'));
        if(!alnum && (c!='-'))
        {
            return false;
        }
        if((label_length==0) && (c=='-'))
        {
            return false;
        }
        label_length++;
        if(label_length>63)
        {
            return false;
        }
    }
    return (label_length>0) && (data[length-1]!='-');
}

static int hasn1_x509_name_constraints_check_name(const hasn1_x509_tlv_t *permitted,const hasn1_x509_tlv_t *excluded,const uint8_t *name,size_t name_length,uint8_t type);
static int hasn1_x509_name_constraints_has_type(const hasn1_x509_tlv_t *permitted,const hasn1_x509_tlv_t *excluded,uint8_t type);

static bool hasn1_x509_subject_dn_check(const hasn1_x509_tlv_t *permitted,const hasn1_x509_tlv_t *excluded,const uint8_t *subject_dn,size_t subject_dn_length)
{
    hasn1_x509_cursor_t cursor={subject_dn,subject_dn_length};
    hasn1_x509_tlv_t name;
    if(!hasn1_x509_cursor_next(&cursor,&name) || !hasn1_x509_is_sequence(&name))
    {
        return false;
    }
    hasn1_x509_cursor_t rdns={name.value,name.value_length};
    hasn1_x509_tlv_t rdn;
    while(hasn1_x509_cursor_next(&rdns,&rdn))
    {
        hasn1_x509_cursor_t attributes={rdn.value,rdn.value_length};
        hasn1_x509_tlv_t attribute;
        while(hasn1_x509_cursor_next(&attributes,&attribute))
        {
            hasn1_x509_cursor_t fields={attribute.value,attribute.value_length};
            hasn1_x509_tlv_t oid;
            hasn1_x509_tlv_t value;
            if(!hasn1_x509_cursor_next(&fields,&oid) || !hasn1_x509_is_oid(&oid))
            {
                return false;
            }
            if(!hasn1_x509_cursor_next(&fields,&value))
            {
                return false;
            }
            static const uint8_t oid_cn[]={0x55,0x04,0x03};
            if((oid.value_length==sizeof(oid_cn)) && (memcmp(oid.value,oid_cn,sizeof(oid_cn))==0))
            {
                uint8_t address[4];
                const uint8_t *dns_name=value.value;
                size_t dns_name_length=value.value_length;
                if((dns_name_length>1) && (dns_name[dns_name_length-1]=='.'))
                {
                    dns_name_length--;
                }
                if(hasn1_x509_ipv4_parse(value.value,value.value_length,address))
                {
                    if(hasn1_x509_name_constraints_check_name(permitted,excluded,address,sizeof(address),7)<=0)
                    {
                        return false;
                    }
                }
                else if(hasn1_x509_dns_name_is_valid(dns_name,dns_name_length))
                {
                    if(hasn1_x509_name_constraints_check_name(permitted,excluded,dns_name,dns_name_length,2)<=0)
                    {
                        return false;
                    }
                }
                else
                {
                    bool has_wildcard=false;
                    bool wildcard_dns=true;
                    for(size_t i=0; i<dns_name_length; i++)
                    {
                        uint8_t c=dns_name[i];
                        if(c=='*')
                        {
                            has_wildcard=true;
                            continue;
                        }
                        if(!((c>='0') && (c<='9')) && !((c>='A') && (c<='Z'))
                                && !((c>='a') && (c<='z')) && (c!='-') && (c!='.'))
                        {
                            wildcard_dns=false;
                            break;
                        }
                    }
                    if(has_wildcard && wildcard_dns)
                    {
                        int has_type=hasn1_x509_name_constraints_has_type(permitted,excluded,2);
                        if((has_type<0) || (has_type>0))
                        {
                            return false;
                        }
                    }
                }
            }
        }
    }
    return true;
}

static bool hasn1_x509_subject_email_check(const hasn1_x509_tlv_t *permitted,const hasn1_x509_tlv_t *excluded,const uint8_t *subject_dn,size_t subject_dn_length)
{
    hasn1_x509_cursor_t cursor={subject_dn,subject_dn_length};
    hasn1_x509_tlv_t name;
    if(!hasn1_x509_cursor_next(&cursor,&name) || !hasn1_x509_is_sequence(&name))
    {
        return false;
    }
    hasn1_x509_cursor_t rdns={name.value,name.value_length};
    hasn1_x509_tlv_t rdn;
    while(hasn1_x509_cursor_next(&rdns,&rdn))
    {
        hasn1_x509_cursor_t attributes={rdn.value,rdn.value_length};
        hasn1_x509_tlv_t attribute;
        while(hasn1_x509_cursor_next(&attributes,&attribute))
        {
            hasn1_x509_cursor_t fields={attribute.value,attribute.value_length};
            hasn1_x509_tlv_t oid;
            hasn1_x509_tlv_t value;
            if(!hasn1_x509_cursor_next(&fields,&oid) || !hasn1_x509_is_oid(&oid))
            {
                return false;
            }
            if(!hasn1_x509_cursor_next(&fields,&value))
            {
                return false;
            }
            static const uint8_t oid_email[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x01};
            if((oid.value_length==sizeof(oid_email)) && (memcmp(oid.value,oid_email,sizeof(oid_email))==0))
            {
                if(hasn1_x509_contains_nul(value.value,value.value_length)
                        || (hasn1_x509_name_constraints_check_name(permitted,excluded,value.value,value.value_length,1)<=0))
                {
                    return false;
                }
            }
        }
    }
    return true;
}

typedef struct
{
    const uint8_t *data;
    size_t length;
    uint8_t type;
} hasn1_x509_general_subtree_t;

static int hasn1_x509_general_subtree_next(hasn1_x509_cursor_t *cursor,hasn1_x509_general_subtree_t *subtree)
{
    if((cursor==NULL) || (subtree==NULL))
    {
        return -1;
    }
    if(cursor->length==0)
    {
        return 0;
    }
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(cursor,&sequence) || !hasn1_x509_is_sequence(&sequence))
    {
        return -1;
    }
    hasn1_x509_cursor_t fields={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t base;
    if(!hasn1_x509_cursor_next(&fields,&base))
    {
        return -1;
    }
    if(base.type_class!=2)
    {
        return -1;
    }
    if(base.type_tag>8)
    {
        return -1;
    }
    bool base_constructed=(base.type_tag==0) || (base.type_tag==3) || (base.type_tag==4) || (base.type_tag==5);
    if(base.constructed!=base_constructed)
    {
        return -1;
    }
    bool has_minimum=false;
    while(fields.length>0)
    {
        hasn1_x509_tlv_t extra;
        if(!hasn1_x509_cursor_next(&fields,&extra))
        {
            return -1;
        }
        if(hasn1_x509_is_context(&extra,0) && !extra.constructed && !has_minimum)
        {
            if((extra.value_length!=1) || (extra.value[0]!=0))
            {
                return -1;
            }
            has_minimum=true;
            continue;
        }
        return -1;
    }
    subtree->type=(uint8_t)base.type_tag;
    subtree->data=base.value;
    subtree->length=base.value_length;
    return 1;
}

static bool hasn1_x509_general_name_list_validate(const hasn1_x509_tlv_t *tagged)
{
    if((tagged==NULL) || !tagged->constructed)
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={tagged->value,tagged->value_length};
    while(cursor.length>0)
    {
        hasn1_x509_general_subtree_t subtree;
        if(hasn1_x509_general_subtree_next(&cursor,&subtree)!=1)
        {
            return false;
        }
        if(((subtree.type==1) || (subtree.type==2) || (subtree.type==6))
                && hasn1_x509_contains_nul(subtree.data,subtree.length))
        {
            return false;
        }
    }
    return true;
}

static int hasn1_x509_general_name_list_has_type(const hasn1_x509_tlv_t *tagged,uint8_t type)
{
    if(tagged==NULL)
    {
        return 0;
    }
    if(!tagged->constructed)
    {
        return -1;
    }
    hasn1_x509_cursor_t cursor={tagged->value,tagged->value_length};
    while(true)
    {
        hasn1_x509_general_subtree_t subtree;
        int status=hasn1_x509_general_subtree_next(&cursor,&subtree);
        if(status<0)
        {
            return -1;
        }
        if(status==0)
        {
            return 0;
        }
        if(subtree.type==type)
        {
            return 1;
        }
    }
}

static int hasn1_x509_name_constraints_has_type(const hasn1_x509_tlv_t *permitted,const hasn1_x509_tlv_t *excluded,uint8_t type)
{
    int left=hasn1_x509_general_name_list_has_type(permitted,type);
    if(left<0)
    {
        return -1;
    }
    int right=hasn1_x509_general_name_list_has_type(excluded,type);
    if(right<0)
    {
        return -1;
    }
    return (left>0) || (right>0);
}

static int hasn1_x509_general_name_list_check(const hasn1_x509_tlv_t *tagged,const uint8_t *name,size_t name_length,uint8_t type)
{
    if((tagged==NULL) || !tagged->constructed)
    {
        return -1;
    }
    hasn1_x509_cursor_t cursor={tagged->value,tagged->value_length};
    while(true)
    {
        hasn1_x509_general_subtree_t subtree;
        int status=hasn1_x509_general_subtree_next(&cursor,&subtree);
        if(status<0)
        {
            return -1;
        }
        if(status==0)
        {
            return 0;
        }
        if(subtree.type!=type)
        {
            continue;
        }
        bool match=false;
        switch(type)
        {
        case 1:
            match=hasn1_x509_email_match(subtree.data,subtree.length,name,name_length);
            break;
        case 2:
            match=hasn1_x509_dns_match(subtree.data,subtree.length,name,name_length);
            break;
        case 4:
            match=hasn1_x509_dn_match(subtree.data,subtree.length,name,name_length);
            break;
        case 6:
            match=hasn1_x509_uri_host_match(subtree.data,subtree.length,name,name_length);
            break;
        case 7:
            match=hasn1_x509_ip_match(subtree.data,subtree.length,name,name_length);
            break;
        default:
            match=hasn1_x509_string_equals(subtree.data,subtree.length,name,name_length);
            break;
        }
        if(match)
        {
            return 1;
        }
    }
}

static int hasn1_x509_name_constraints_check_name(const hasn1_x509_tlv_t *permitted,const hasn1_x509_tlv_t *excluded,const uint8_t *name,size_t name_length,uint8_t type)
{
    if(excluded!=NULL)
    {
        int ret=hasn1_x509_general_name_list_check(excluded,name,name_length,type);
        if(ret<0)
        {
            return -1;
        }
        if(ret>0)
        {
            return 0;
        }
    }
    if(permitted!=NULL)
    {
        int has_permitted_of_type=hasn1_x509_general_name_list_has_type(permitted,type);
        if(has_permitted_of_type<0)
        {
            return -1;
        }
        if(has_permitted_of_type>0)
        {
            int ret=hasn1_x509_general_name_list_check(permitted,name,name_length,type);
            if(ret<0)
            {
                return -1;
            }
            if(ret==0)
            {
                return 0;
            }
        }
    }
    return 1;
}

bool hasn1_x509_name_constraints_check_ex(const uint8_t *name_constraints,size_t name_constraints_length,const uint8_t *subject_alt_names,size_t subject_alt_names_length,const uint8_t *subject_dn,size_t subject_dn_length)
{
    if(name_constraints==NULL)
    {
        return true;
    }
    if(name_constraints_length==0)
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={name_constraints,name_constraints_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || !hasn1_x509_is_sequence(&sequence) || (cursor.length!=0))
    {
        return false;
    }
    hasn1_x509_cursor_t fields={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t field;
    hasn1_x509_tlv_t permitted_storage;
    hasn1_x509_tlv_t excluded_storage;
    const hasn1_x509_tlv_t *permitted=NULL;
    const hasn1_x509_tlv_t *excluded=NULL;
    while(fields.length>0)
    {
        if(!hasn1_x509_cursor_next(&fields,&field))
        {
            return false;
        }
        if(hasn1_x509_is_context(&field,0) && field.constructed)
        {
            if(permitted!=NULL)
            {
                return false;
            }
            permitted_storage=field;
            permitted=&permitted_storage;
        }
        else if(hasn1_x509_is_context(&field,1) && field.constructed)
        {
            if(excluded!=NULL)
            {
                return false;
            }
            excluded_storage=field;
            excluded=&excluded_storage;
        }
        else
        {
            return false;
        }
    }
    if((permitted!=NULL) && !hasn1_x509_general_name_list_validate(permitted))
    {
        return false;
    }
    if((excluded!=NULL) && !hasn1_x509_general_name_list_validate(excluded))
    {
        return false;
    }
    bool has_subject=false;
    if((subject_dn!=NULL) && (subject_dn_length>0))
    {
        hasn1_x509_cursor_t subject_cursor={subject_dn,subject_dn_length};
        hasn1_x509_tlv_t subject_name;
        if(!hasn1_x509_cursor_next(&subject_cursor,&subject_name) || !hasn1_x509_is_sequence(&subject_name))
        {
            return false;
        }
        has_subject=true;
        if(hasn1_x509_name_constraints_check_name(permitted,excluded,subject_name.value,subject_name.value_length,4)<=0)
        {
            return false;
        }
        if(!hasn1_x509_subject_email_check(permitted,excluded,subject_dn,subject_dn_length))
        {
            return false;
        }
    }

    bool has_san_name=false;
    if(subject_alt_names!=NULL)
    {
        if(subject_alt_names_length==0)
        {
            return false;
        }
        hasn1_x509_cursor_t san_cursor={subject_alt_names,subject_alt_names_length};
        hasn1_x509_tlv_t san_sequence;
        if(!hasn1_x509_cursor_next(&san_cursor,&san_sequence) || !hasn1_x509_is_sequence(&san_sequence)
                || (san_cursor.length!=0) || (san_sequence.value_length==0))
        {
            return false;
        }
        hasn1_x509_cursor_t names={san_sequence.value,san_sequence.value_length};
        hasn1_x509_tlv_t name;
        while(names.length>0)
        {
            if(!hasn1_x509_cursor_next(&names,&name))
            {
                return false;
            }
            if(name.type_class!=2)
            {
                continue;
            }
            has_san_name=true;
            uint8_t type=(uint8_t)name.type_tag;
            if(((type==1) || (type==2) || (type==6)) && hasn1_x509_contains_nul(name.value,name.value_length))
            {
                return false;
            }
            if((type!=1) && (type!=2) && (type!=4) && (type!=6) && (type!=7))
            {
                continue;
            }
            if(hasn1_x509_name_constraints_check_name(permitted,excluded,name.value,name.value_length,type)<=0)
            {
                return false;
            }
        }
    }
    if(!has_san_name && has_subject)
    {
        return hasn1_x509_subject_dn_check(permitted,excluded,subject_dn,subject_dn_length);
    }
    return true;
}

bool hasn1_x509_name_constraints_check(const uint8_t *name_constraints,size_t name_constraints_length,const uint8_t *subject_alt_names,size_t subject_alt_names_length)
{
    return hasn1_x509_name_constraints_check_ex(name_constraints,name_constraints_length,subject_alt_names,subject_alt_names_length,NULL,0);
}

static bool hasn1_x509_crl_integer_value(const hasn1_x509_tlv_t *tlv,size_t *value)
{
    const uint8_t *integer=NULL;
    size_t integer_length=0;
    if(!hasn1_x509_integer_bytes(tlv,&integer,&integer_length) || (integer_length>sizeof(size_t)))
    {
        return false;
    }
    size_t result=0;
    for(size_t i=0; i<integer_length; i++)
    {
        result=(result<<8)|integer[i];
    }
    *value=result;
    return true;
}

static bool hasn1_x509_general_names_iterate(const uint8_t *data,size_t length,hasn1_x509_general_name_callback_t callback,void *usr);

static bool hasn1_x509_crl_dp_name_noop_callback(void *usr,uint8_t type,const uint8_t *value,size_t value_length)
{
    (void)usr;
    (void)type;
    (void)value;
    (void)value_length;
    return true;
}

static bool hasn1_x509_crl_dp_name_iterate(const uint8_t *field_value,size_t field_length,hasn1_x509_general_name_callback_t callback,void *usr)
{
    hasn1_x509_cursor_t cursor={field_value,field_length};
    hasn1_x509_tlv_t name;
    if(!hasn1_x509_cursor_next(&cursor,&name) || (cursor.length!=0) || (name.type_class!=2) || !name.constructed)
    {
        return false;
    }
    if(name.type_tag==0)
    {
        return hasn1_x509_general_names_iterate(name.value,name.value_length,callback,usr);
    }
    if(name.type_tag==1)
    {
        return callback(usr,1,name.value,name.value_length);
    }
    return false;
}

bool hasn1_x509_issuing_distribution_point_parse(const uint8_t *der,size_t der_length,hasn1_x509_issuing_distribution_point_t *idp)
{
    if((der==NULL) || (idp==NULL))
    {
        return false;
    }
    memset(idp,0,sizeof(*idp));
    hasn1_x509_cursor_t cursor={der,der_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || (cursor.length!=0) || !hasn1_x509_is_sequence(&sequence))
    {
        return false;
    }
    hasn1_x509_cursor_t fields={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t field;
    uint32_t last_tag=0;
    bool has_last=false;
    while(hasn1_x509_cursor_next(&fields,&field))
    {
        if((field.type_class!=2) || (field.type_tag>5) || (has_last && (field.type_tag<=last_tag)))
        {
            return false;
        }
        has_last=true;
        last_tag=field.type_tag;
        switch(field.type_tag)
        {
        case 0:
            if(!field.constructed || (field.value_length==0))
            {
                return false;
            }
            if(!hasn1_x509_crl_dp_name_iterate(field.value,field.value_length,hasn1_x509_crl_dp_name_noop_callback,NULL))
            {
                return false;
            }
            idp->has_distribution_point=true;
            idp->distribution_point=field.raw;
            idp->distribution_point_length=field.raw_length;
            break;
        case 1:
        case 2:
        case 4:
        case 5:
            if(field.constructed || (field.value_length!=1) || ((field.value[0]!=0x00) && (field.value[0]!=0xFF)))
            {
                return false;
            }
            if(field.type_tag==1) idp->only_contains_user_certs=(field.value[0]!=0);
            else if(field.type_tag==2) idp->only_contains_ca_certs=(field.value[0]!=0);
            else if(field.type_tag==4) idp->indirect_crl=(field.value[0]!=0);
            else idp->only_contains_attribute_certs=(field.value[0]!=0);
            break;
        case 3:
        {
            if(field.constructed || (field.value_length<2))
            {
                return false;
            }
            uint8_t unused=field.value[0];
            if(unused>7)
            {
                return false;
            }
            size_t content_length=field.value_length-1U;
            if((content_length>2U) || (unused!=0 && ((field.value[field.value_length-1U]&((1U<<unused)-1U))!=0)))
            {
                return false;
            }
            size_t bit_count=content_length*8U-unused;
            if(bit_count>9U)
            {
                return false;
            }
            uint16_t reasons=0;
            for(size_t i=0; i<bit_count; i++)
            {
                uint8_t byte=field.value[1U+(i/8U)];
                if((byte&(uint8_t)(0x80U>>(i%8U)))!=0)
                {
                    reasons|=(uint16_t)(1U<<i);
                }
            }
            idp->only_some_reasons=true;
            idp->reasons=reasons;
            break;
        }
        default:
            return false;
        }
    }
    if(fields.length!=0)
    {
        return false;
    }
    size_t exclusive=(idp->only_contains_user_certs?1U:0U)
                    +(idp->only_contains_ca_certs?1U:0U)
                    +(idp->only_contains_attribute_certs?1U:0U);
    return exclusive<=1U;
}

bool hasn1_x509_issuing_distribution_point_names_parse(const hasn1_x509_issuing_distribution_point_t *idp,hasn1_x509_general_name_callback_t callback,void *usr)
{
    if((idp==NULL) || (callback==NULL))
    {
        return false;
    }
    if(!idp->has_distribution_point)
    {
        return true;
    }
    if((idp->distribution_point==NULL) || (idp->distribution_point_length==0))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={idp->distribution_point,idp->distribution_point_length};
    hasn1_x509_tlv_t field;
    if(!hasn1_x509_cursor_next(&cursor,&field) || (cursor.length!=0)
            || (field.type_class!=2) || (field.type_tag!=0) || !field.constructed)
    {
        return false;
    }
    return hasn1_x509_crl_dp_name_iterate(field.value,field.value_length,callback,usr);
}

static bool hasn1_x509_crl_is_known_extension(const uint8_t *oid,size_t oid_length)
{
    static const uint8_t known[][3] =
    {
        {0x55,0x1D,0x12},
        {0x55,0x1D,0x14},
        {0x55,0x1D,0x1B},
        {0x55,0x1D,0x1C},
        {0x55,0x1D,0x23},
        {0x55,0x1D,0x2E}
    };
    for(size_t i=0; i<sizeof(known)/sizeof(known[0]); i++)
    {
        if((oid_length==sizeof(known[i])) && (memcmp(oid,known[i],oid_length)==0))
        {
            return true;
        }
    }
    return false;
}

static bool hasn1_x509_crl_parse_extensions(const hasn1_x509_tlv_t *tagged,hasn1_x509_crl_t *crl)
{
    static const uint8_t oid_crl_number[]={0x55,0x1D,0x14};
    static const uint8_t oid_delta_crl_indicator[]={0x55,0x1D,0x1B};
    static const uint8_t oid_issuing_distribution_point[]={0x55,0x1D,0x1C};
    if((tagged==NULL) || (crl==NULL) || !tagged->constructed)
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={tagged->value,tagged->value_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || (cursor.length!=0) || !hasn1_x509_is_sequence(&sequence))
    {
        return false;
    }
    hasn1_x509_cursor_t extensions={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t extension;
    while(hasn1_x509_cursor_next(&extensions,&extension))
    {
        if(!hasn1_x509_is_sequence(&extension))
        {
            return false;
        }
        hasn1_x509_cursor_t fields={extension.value,extension.value_length};
        hasn1_x509_tlv_t oid;
        hasn1_x509_tlv_t field;
        if(!hasn1_x509_cursor_next(&fields,&oid) || !hasn1_x509_is_oid(&oid) || (oid.value_length==0))
        {
            return false;
        }
        if(!hasn1_x509_cursor_next(&fields,&field))
        {
            return false;
        }
        bool critical=false;
        if((field.type_class==0) && (field.type_tag==1))
        {
            if(field.constructed || (field.value_length!=1)
                    || ((field.value[0]!=0x00) && (field.value[0]!=0xFF)))
            {
                return false;
            }
            critical=(field.value[0]!=0);
            if(!hasn1_x509_cursor_next(&fields,&field))
            {
                return false;
            }
        }
        if((fields.length!=0) || !hasn1_x509_is_octet_string(&field))
        {
            return false;
        }
        hasn1_x509_cursor_t prior={sequence.value,(size_t)(extension.raw-sequence.value)};
        hasn1_x509_tlv_t prior_extension;
        while(hasn1_x509_cursor_next(&prior,&prior_extension))
        {
            if(!hasn1_x509_is_sequence(&prior_extension))
            {
                return false;
            }
            hasn1_x509_cursor_t prior_fields={prior_extension.value,prior_extension.value_length};
            hasn1_x509_tlv_t prior_oid;
            if(!hasn1_x509_cursor_next(&prior_fields,&prior_oid) || !hasn1_x509_is_oid(&prior_oid))
            {
                return false;
            }
            if((prior_oid.value_length==oid.value_length)
                    && (memcmp(prior_oid.value,oid.value,oid.value_length)==0))
            {
                return false;
            }
        }
        if((prior.length!=0) || (critical && !hasn1_x509_crl_is_known_extension(oid.value,oid.value_length)))
        {
            return false;
        }
        if((oid.value_length==sizeof(oid_crl_number)) && (memcmp(oid.value,oid_crl_number,sizeof(oid_crl_number))==0))
        {
            hasn1_x509_cursor_t value_cursor={field.value,field.value_length};
            hasn1_x509_tlv_t integer;
            if(!hasn1_x509_cursor_next(&value_cursor,&integer) || (value_cursor.length!=0)
                    || !hasn1_x509_is_integer(&integer)
                    || !hasn1_x509_crl_integer_value(&integer,&crl->crl_number))
            {
                return false;
            }
            crl->has_crl_number=true;
        }
        else if((oid.value_length==sizeof(oid_delta_crl_indicator)) && (memcmp(oid.value,oid_delta_crl_indicator,sizeof(oid_delta_crl_indicator))==0))
        {
            hasn1_x509_cursor_t value_cursor={field.value,field.value_length};
            hasn1_x509_tlv_t integer;
            if(!hasn1_x509_cursor_next(&value_cursor,&integer) || (value_cursor.length!=0)
                    || !hasn1_x509_is_integer(&integer)
                    || !hasn1_x509_crl_integer_value(&integer,&crl->base_crl_number))
            {
                return false;
            }
            crl->is_delta=true;
            crl->has_delta_crl_indicator=true;
        }
        else if((oid.value_length==sizeof(oid_issuing_distribution_point))
                && (memcmp(oid.value,oid_issuing_distribution_point,sizeof(oid_issuing_distribution_point))==0))
        {
            if(!hasn1_x509_issuing_distribution_point_parse(field.value,field.value_length,&crl->issuing_distribution_point))
            {
                return false;
            }
            crl->has_issuing_distribution_point=true;
        }
    }
    return extensions.length==0;
}

static bool hasn1_x509_crl_validate_revoked(const hasn1_x509_tlv_t *revoked)
{
    if((revoked==NULL) || !hasn1_x509_is_sequence(revoked))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={revoked->value,revoked->value_length};
    hasn1_x509_tlv_t entry;
    while(hasn1_x509_cursor_next(&cursor,&entry))
    {
        if(!hasn1_x509_is_sequence(&entry))
        {
            return false;
        }
        hasn1_x509_cursor_t fields={entry.value,entry.value_length};
        hasn1_x509_tlv_t serial;
        hasn1_x509_tlv_t time;
        if(!hasn1_x509_cursor_next(&fields,&serial) || !hasn1_x509_is_integer(&serial))
        {
            return false;
        }
        if(!hasn1_x509_cursor_next(&fields,&time) || !hasn1_x509_is_time(&time))
        {
            return false;
        }
        hasn1_x509_time_t parsed;
        if(!hasn1_x509_time_parse(time.raw,time.raw_length,&parsed))
        {
            return false;
        }
        if(fields.length>0)
        {
            hasn1_x509_tlv_t extensions;
            if(!hasn1_x509_cursor_next(&fields,&extensions) || (fields.length!=0) || !hasn1_x509_is_sequence(&extensions))
            {
                return false;
            }
        }
    }
    return cursor.length==0;
}

bool hasn1_x509_crl_parse(const uint8_t *der,size_t der_length,hasn1_x509_crl_t *crl)
{
    if((der==NULL) || (crl==NULL))
    {
        return false;
    }
    memset(crl,0,sizeof(*crl));
    hasn1_x509_cursor_t cursor={der,der_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || !hasn1_x509_is_sequence(&sequence) || (cursor.length!=0))
    {
        return false;
    }
    hasn1_x509_cursor_t fields={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t tbs;
    hasn1_x509_tlv_t signature_algorithm;
    hasn1_x509_tlv_t signature;
    if(!hasn1_x509_cursor_next(&fields,&tbs) || !hasn1_x509_is_sequence(&tbs))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&fields,&signature_algorithm) || !hasn1_x509_is_sequence(&signature_algorithm))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&fields,&signature) || !hasn1_x509_is_bit_string(&signature) || (signature.value_length<1) || (signature.value[0]!=0) || (fields.length!=0))
    {
        return false;
    }
    crl->tbs_cert_list.data=tbs.raw;
    crl->tbs_cert_list.length=tbs.raw_length;
    crl->signature_algorithm.data=signature_algorithm.raw;
    crl->signature_algorithm.length=signature_algorithm.raw_length;
    crl->signature.data=signature.value+1;
    crl->signature.length=signature.value_length-1;

    hasn1_x509_cursor_t tbs_cursor={tbs.value,tbs.value_length};
    hasn1_x509_tlv_t field;
    if(!hasn1_x509_cursor_next(&tbs_cursor,&field))
    {
        return false;
    }
    if(hasn1_x509_is_integer(&field))
    {
        if(!hasn1_x509_cursor_next(&tbs_cursor,&field))
        {
            return false;
        }
    }
    if(!hasn1_x509_is_sequence(&field))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&tbs_cursor,&field) || !hasn1_x509_is_sequence(&field))
    {
        return false;
    }
    crl->issuer.data=field.raw;
    crl->issuer.length=field.raw_length;
    if(!hasn1_x509_cursor_next(&tbs_cursor,&field) || !hasn1_x509_is_time(&field))
    {
        return false;
    }
    if(!hasn1_x509_time_parse(field.raw,field.raw_length,&crl->this_update))
    {
        return false;
    }
    bool has_revoked=false;
    bool has_extensions=false;
    while(hasn1_x509_cursor_next(&tbs_cursor,&field))
    {
        if(hasn1_x509_is_time(&field))
        {
            if(crl->has_next_update || has_revoked || has_extensions)
            {
                return false;
            }
            if(!hasn1_x509_time_parse(field.raw,field.raw_length,&crl->next_update))
            {
                return false;
            }
            crl->has_next_update=true;
        }
        else if(hasn1_x509_is_sequence(&field))
        {
            if(has_revoked || has_extensions || !hasn1_x509_crl_validate_revoked(&field))
            {
                return false;
            }
            has_revoked=true;
        }
        else if(hasn1_x509_is_context(&field,0))
        {
            if(has_extensions || !field.constructed || !hasn1_x509_crl_parse_extensions(&field,crl))
            {
                return false;
            }
            has_extensions=true;
        }
        else
        {
            return false;
        }
    }
    return tbs_cursor.length==0;
}

static bool hasn1_x509_crl_get_revoked(const uint8_t *der,size_t der_length,hasn1_x509_tlv_t *revoked,bool *has_revoked)
{
    hasn1_x509_crl_t parsed;
    if(!hasn1_x509_crl_parse(der,der_length,&parsed))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={der,der_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || !hasn1_x509_is_sequence(&sequence))
    {
        return false;
    }
    hasn1_x509_cursor_t fields={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t tbs;
    hasn1_x509_tlv_t field;
    if(!hasn1_x509_cursor_next(&fields,&tbs) || !hasn1_x509_is_sequence(&tbs))
    {
        return false;
    }
    hasn1_x509_cursor_t tbs_cursor={tbs.value,tbs.value_length};
    if(!hasn1_x509_cursor_next(&tbs_cursor,&field))
    {
        return false;
    }
    if(hasn1_x509_is_integer(&field))
    {
        if(!hasn1_x509_cursor_next(&tbs_cursor,&field))
        {
            return false;
        }
    }
    if(!hasn1_x509_is_sequence(&field))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&tbs_cursor,&field) || !hasn1_x509_is_sequence(&field))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&tbs_cursor,&field) || !hasn1_x509_is_time(&field))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&tbs_cursor,&field))
    {
        *has_revoked=false;
        return true;
    }
    if(hasn1_x509_is_time(&field))
    {
        if(!hasn1_x509_cursor_next(&tbs_cursor,&field))
        {
            *has_revoked=false;
            return true;
        }
    }
    if(hasn1_x509_is_sequence(&field))
    {
        *revoked=field;
        *has_revoked=true;
        return true;
    }
    if(hasn1_x509_is_context(&field,0))
    {
        *has_revoked=false;
        return true;
    }
    return false;
}

static bool hasn1_x509_crl_entry_reason_parse(const hasn1_x509_tlv_t *extensions,bool *has_reason,size_t *reason)
{
    static const uint8_t oid_reason_code[]={0x55,0x1D,0x15};
    if((extensions==NULL) || (has_reason==NULL) || (reason==NULL) || !hasn1_x509_is_sequence(extensions))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={extensions->value,extensions->value_length};
    hasn1_x509_tlv_t extension;
    while(hasn1_x509_cursor_next(&cursor,&extension))
    {
        if(!hasn1_x509_is_sequence(&extension))
        {
            return false;
        }
        hasn1_x509_cursor_t fields={extension.value,extension.value_length};
        hasn1_x509_tlv_t oid;
        hasn1_x509_tlv_t field;
        if(!hasn1_x509_cursor_next(&fields,&oid) || !hasn1_x509_is_oid(&oid))
        {
            return false;
        }
        if(!hasn1_x509_cursor_next(&fields,&field))
        {
            return false;
        }
        if(hasn1_x509_is_universal(&field,1))
        {
            if(field.constructed || (field.value_length!=1) || !hasn1_x509_cursor_next(&fields,&field))
            {
                return false;
            }
        }
        if((fields.length!=0) || !hasn1_x509_is_octet_string(&field))
        {
            return false;
        }
        if((oid.value_length==sizeof(oid_reason_code))
                && (memcmp(oid.value,oid_reason_code,sizeof(oid_reason_code))==0))
        {
            if(*has_reason)
            {
                return false;
            }
            hasn1_x509_cursor_t value_cursor={field.value,field.value_length};
            hasn1_x509_tlv_t enumerated;
            if(!hasn1_x509_cursor_next(&value_cursor,&enumerated) || (value_cursor.length!=0)
                    || !hasn1_x509_is_universal(&enumerated,10) || enumerated.constructed)
            {
                return false;
            }
            const uint8_t *value=NULL;
            size_t value_length=0;
            if(!hasn1_x509_integer_content_bytes(enumerated.value,enumerated.value_length,&value,&value_length)
                    || (value_length>sizeof(size_t)))
            {
                return false;
            }
            size_t result=0;
            for(size_t i=0; i<value_length; i++)
            {
                result=(result<<8)|value[i];
            }
            if((result>10) || (result==7))
            {
                return false;
            }
            *has_reason=true;
            *reason=result;
        }
    }
    return cursor.length==0;
}

bool hasn1_x509_crl_entry_status(const uint8_t *der,size_t der_length,const uint8_t *serial,size_t serial_length,hasn1_x509_crl_entry_status_t *status)
{
    if((der==NULL) || (serial==NULL) || (status==NULL))
    {
        return false;
    }
    *status=HASN1_X509_CRL_ENTRY_NOT_LISTED;
    hasn1_x509_tlv_t revoked_list;
    bool has_revoked=false;
    if(!hasn1_x509_crl_get_revoked(der,der_length,&revoked_list,&has_revoked))
    {
        return false;
    }
    if(!has_revoked)
    {
        return true;
    }
    const uint8_t *serial_value=serial;
    size_t serial_value_length=serial_length;
    while((serial_value_length>0) && (serial_value[0]==0))
    {
        serial_value++;
        serial_value_length--;
    }
    hasn1_x509_cursor_t cursor={revoked_list.value,revoked_list.value_length};
    hasn1_x509_tlv_t entry;
    while(hasn1_x509_cursor_next(&cursor,&entry))
    {
        if(!hasn1_x509_is_sequence(&entry))
        {
            return false;
        }
        hasn1_x509_cursor_t entry_cursor={entry.value,entry.value_length};
        hasn1_x509_tlv_t serial_tlv;
        hasn1_x509_tlv_t revocation_date;
        if(!hasn1_x509_cursor_next(&entry_cursor,&serial_tlv) || !hasn1_x509_is_integer(&serial_tlv))
        {
            return false;
        }
        if(!hasn1_x509_cursor_next(&entry_cursor,&revocation_date) || !hasn1_x509_is_time(&revocation_date))
        {
            return false;
        }
        hasn1_x509_time_t parsed_time;
        if(!hasn1_x509_time_parse(revocation_date.raw,revocation_date.raw_length,&parsed_time))
        {
            return false;
        }
        bool has_reason=false;
        size_t reason=0;
        if(entry_cursor.length!=0)
        {
            hasn1_x509_tlv_t extensions;
            if(!hasn1_x509_cursor_next(&entry_cursor,&extensions) || (entry_cursor.length!=0)
                    || !hasn1_x509_crl_entry_reason_parse(&extensions,&has_reason,&reason))
            {
                return false;
            }
        }
        const uint8_t *current_serial=NULL;
        size_t current_serial_length=0;
        if(!hasn1_x509_integer_bytes(&serial_tlv,&current_serial,&current_serial_length))
        {
            return false;
        }
        if((current_serial_length==serial_value_length)
                && (memcmp(current_serial,serial_value,serial_value_length)==0))
        {
            *status=(has_reason && (reason==8))?HASN1_X509_CRL_ENTRY_REMOVED:HASN1_X509_CRL_ENTRY_REVOKED;
            return true;
        }
    }
    return cursor.length==0;
}

bool hasn1_x509_crl_is_revoked(const uint8_t *der,size_t der_length,const uint8_t *serial,size_t serial_length,bool *revoked)
{
    if((der==NULL) || (serial==NULL) || (revoked==NULL))
    {
        return false;
    }
    hasn1_x509_crl_entry_status_t status=HASN1_X509_CRL_ENTRY_NOT_LISTED;
    if(!hasn1_x509_crl_entry_status(der,der_length,serial,serial_length,&status))
    {
        return false;
    }
    *revoked=(status==HASN1_X509_CRL_ENTRY_REVOKED);
    return true;
}

static const uint8_t hasn1_x509_oid_ocsp_basic[] = {0x2B,0x06,0x01,0x05,0x05,0x07,0x30,0x01,0x01};

static bool hasn1_x509_ocsp_hash_algorithm_valid(const hasn1_x509_tlv_t *algorithm)
{
    if((algorithm==NULL) || !hasn1_x509_is_sequence(algorithm))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={algorithm->value,algorithm->value_length};
    hasn1_x509_tlv_t oid;
    if(!hasn1_x509_cursor_next(&cursor,&oid) || !hasn1_x509_is_oid(&oid) || (oid.value_length==0U))
    {
        return false;
    }
    if(cursor.length>0)
    {
        hasn1_x509_tlv_t parameter;
        if(!hasn1_x509_cursor_next(&cursor,&parameter))
        {
            return false;
        }
    }
    return cursor.length==0U;
}

static bool hasn1_x509_ocsp_single_extensions_valid(const hasn1_x509_tlv_t *tagged)
{
    if((tagged==NULL) || !hasn1_x509_is_context(tagged,1) || !tagged->constructed)
    {
        return false;
    }
    hasn1_x509_cursor_t outer={tagged->value,tagged->value_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&outer,&sequence) || (outer.length!=0U) || !hasn1_x509_is_sequence(&sequence))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={sequence.value,sequence.value_length};
    size_t count=0U;
    hasn1_x509_tlv_t extension;
    while(hasn1_x509_cursor_next(&cursor,&extension))
    {
        if(!hasn1_x509_is_sequence(&extension))
        {
            return false;
        }
        hasn1_x509_cursor_t fields={extension.value,extension.value_length};
        hasn1_x509_tlv_t oid;
        hasn1_x509_tlv_t field;
        if(!hasn1_x509_cursor_next(&fields,&oid) || !hasn1_x509_is_oid(&oid) || (oid.value_length==0U))
        {
            return false;
        }
        if(!hasn1_x509_cursor_next(&fields,&field))
        {
            return false;
        }
        if(hasn1_x509_is_universal(&field,1))
        {
            if(field.constructed || (field.value_length!=1U)
                    || ((field.value[0]!=0x00U) && (field.value[0]!=0xFFU)))
            {
                return false;
            }
            if(!hasn1_x509_cursor_next(&fields,&field))
            {
                return false;
            }
        }
        if((fields.length!=0U) || !hasn1_x509_is_octet_string(&field))
        {
            return false;
        }
        hasn1_x509_cursor_t prior={sequence.value,(size_t)(extension.raw-sequence.value)};
        hasn1_x509_tlv_t prior_extension;
        while(hasn1_x509_cursor_next(&prior,&prior_extension))
        {
            if(!hasn1_x509_is_sequence(&prior_extension))
            {
                return false;
            }
            hasn1_x509_cursor_t prior_fields={prior_extension.value,prior_extension.value_length};
            hasn1_x509_tlv_t prior_oid;
            if(!hasn1_x509_cursor_next(&prior_fields,&prior_oid) || !hasn1_x509_is_oid(&prior_oid))
            {
                return false;
            }
            if((prior_oid.value_length==oid.value_length)
                    && (memcmp(prior_oid.value,oid.value,oid.value_length)==0))
            {
                return false;
            }
        }
        if(prior.length!=0U)
        {
            return false;
        }
        count++;
    }
    return (cursor.length==0U) && (count>0U);
}

static bool hasn1_x509_ocsp_parse_single_response(const hasn1_x509_tlv_t *single,hasn1_x509_ocsp_single_response_t *out)
{
    if((single==NULL) || (out==NULL) || !hasn1_x509_is_sequence(single))
    {
        return false;
    }
    hasn1_x509_ocsp_single_response_t parsed;
    memset(&parsed,0,sizeof(parsed));
    hasn1_x509_cursor_t cursor={single->value,single->value_length};
    hasn1_x509_tlv_t cert_id;
    if(!hasn1_x509_cursor_next(&cursor,&cert_id) || !hasn1_x509_is_sequence(&cert_id))
    {
        return false;
    }
    hasn1_x509_cursor_t cert_id_cursor={cert_id.value,cert_id.value_length};
    hasn1_x509_tlv_t hash_algorithm;
    hasn1_x509_tlv_t issuer_name_hash;
    hasn1_x509_tlv_t issuer_key_hash;
    hasn1_x509_tlv_t serial_tlv;
    if(!hasn1_x509_cursor_next(&cert_id_cursor,&hash_algorithm)
            || !hasn1_x509_ocsp_hash_algorithm_valid(&hash_algorithm))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&cert_id_cursor,&issuer_name_hash)
            || !hasn1_x509_is_octet_string(&issuer_name_hash))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&cert_id_cursor,&issuer_key_hash)
            || !hasn1_x509_is_octet_string(&issuer_key_hash))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&cert_id_cursor,&serial_tlv)
            || !hasn1_x509_is_integer(&serial_tlv) || (cert_id_cursor.length!=0U))
    {
        return false;
    }
    const uint8_t *current_serial=NULL;
    size_t current_serial_length=0U;
    if(!hasn1_x509_integer_bytes(&serial_tlv,&current_serial,&current_serial_length))
    {
        return false;
    }
    parsed.hash_algorithm.data=hash_algorithm.raw;
    parsed.hash_algorithm.length=hash_algorithm.raw_length;
    parsed.issuer_name_hash.data=issuer_name_hash.value;
    parsed.issuer_name_hash.length=issuer_name_hash.value_length;
    parsed.issuer_key_hash.data=issuer_key_hash.value;
    parsed.issuer_key_hash.length=issuer_key_hash.value_length;
    parsed.serial=current_serial;
    parsed.serial_length=current_serial_length;

    hasn1_x509_tlv_t cert_status;
    if(!hasn1_x509_cursor_next(&cursor,&cert_status) || (cert_status.type_class!=2))
    {
        return false;
    }
    switch(cert_status.type_tag)
    {
    case 0:
        if(cert_status.constructed || (cert_status.value_length!=0U))
        {
            return false;
        }
        parsed.status=HASN1_X509_OCSP_STATUS_GOOD;
        break;
    case 1:
    {
        if(!cert_status.constructed)
        {
            return false;
        }
        hasn1_x509_cursor_t revoked={cert_status.value,cert_status.value_length};
        hasn1_x509_tlv_t revocation_time;
        if(!hasn1_x509_cursor_next(&revoked,&revocation_time) || !hasn1_x509_is_time(&revocation_time))
        {
            return false;
        }
        hasn1_x509_time_t parsed_time;
        if(!hasn1_x509_time_parse(revocation_time.raw,revocation_time.raw_length,&parsed_time))
        {
            return false;
        }
        if(revoked.length>0)
        {
            hasn1_x509_tlv_t reason_wrapper;
            if(!hasn1_x509_cursor_next(&revoked,&reason_wrapper)
                    || !hasn1_x509_is_context(&reason_wrapper,0) || !reason_wrapper.constructed
                    || (revoked.length!=0U))
            {
                return false;
            }
            hasn1_x509_cursor_t reason_cursor={reason_wrapper.value,reason_wrapper.value_length};
            hasn1_x509_tlv_t reason;
            if(!hasn1_x509_cursor_next(&reason_cursor,&reason)
                    || !hasn1_x509_is_universal(&reason,10) || reason.constructed
                    || (reason_cursor.length!=0U))
            {
                return false;
            }
        }
        parsed.status=HASN1_X509_OCSP_STATUS_REVOKED;
        break;
    }
    case 2:
        if(cert_status.constructed || (cert_status.value_length!=0U))
        {
            return false;
        }
        parsed.status=HASN1_X509_OCSP_STATUS_UNKNOWN;
        break;
    default:
        return false;
    }

    hasn1_x509_tlv_t update;
    if(!hasn1_x509_cursor_next(&cursor,&update) || !hasn1_x509_is_time(&update))
    {
        return false;
    }
    if(!hasn1_x509_time_parse(update.raw,update.raw_length,&parsed.this_update))
    {
        return false;
    }
    bool has_next_update=false;
    bool has_single_extensions=false;
    while(hasn1_x509_cursor_next(&cursor,&update))
    {
        if(hasn1_x509_is_context(&update,0))
        {
            if(has_next_update || has_single_extensions || !update.constructed)
            {
                return false;
            }
            hasn1_x509_cursor_t next_cursor={update.value,update.value_length};
            hasn1_x509_tlv_t next;
            if(!hasn1_x509_cursor_next(&next_cursor,&next) || (next_cursor.length!=0U)
                    || !hasn1_x509_is_time(&next))
            {
                return false;
            }
            if(!hasn1_x509_time_parse(next.raw,next.raw_length,&parsed.next_update))
            {
                return false;
            }
            parsed.has_next_update=true;
            has_next_update=true;
        }
        else if(hasn1_x509_is_context(&update,1))
        {
            if(has_single_extensions || !update.constructed
                    || !hasn1_x509_ocsp_single_extensions_valid(&update))
            {
                return false;
            }
            has_single_extensions=true;
        }
        else
        {
            return false;
        }
    }
    if(cursor.length!=0U)
    {
        return false;
    }
    *out=parsed;
    return true;
}

bool hasn1_x509_ocsp_cert_status(const uint8_t *response,size_t response_length,const uint8_t *serial,size_t serial_length,hasn1_x509_ocsp_cert_status_t *status)
{
    if((response==NULL) || (serial==NULL) || (status==NULL))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={response,response_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || !hasn1_x509_is_sequence(&sequence))
    {
        return false;
    }
    hasn1_x509_cursor_t fields={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t field;
    if(!hasn1_x509_cursor_next(&fields,&field) || !hasn1_x509_is_universal(&field,10) || (field.value_length<1) || (field.value[0]!=0))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&fields,&field) || !hasn1_x509_is_context(&field,0))
    {
        return false;
    }
    hasn1_x509_cursor_t explicit_cursor={field.value,field.value_length};
    hasn1_x509_tlv_t response_bytes;
    if(!hasn1_x509_cursor_next(&explicit_cursor,&response_bytes) || !hasn1_x509_is_sequence(&response_bytes))
    {
        return false;
    }
    hasn1_x509_cursor_t response_fields={response_bytes.value,response_bytes.value_length};
    hasn1_x509_tlv_t oid;
    hasn1_x509_tlv_t basic_octet;
    if(!hasn1_x509_cursor_next(&response_fields,&oid) || !hasn1_x509_is_oid(&oid))
    {
        return false;
    }
    if((oid.value_length!=sizeof(hasn1_x509_oid_ocsp_basic)) || (memcmp(oid.value,hasn1_x509_oid_ocsp_basic,sizeof(hasn1_x509_oid_ocsp_basic))!=0))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&response_fields,&basic_octet) || !hasn1_x509_is_octet_string(&basic_octet))
    {
        return false;
    }
    hasn1_x509_cursor_t basic_cursor={basic_octet.value,basic_octet.value_length};
    hasn1_x509_tlv_t basic;
    if(!hasn1_x509_cursor_next(&basic_cursor,&basic) || !hasn1_x509_is_sequence(&basic))
    {
        return false;
    }
    hasn1_x509_cursor_t basic_fields={basic.value,basic.value_length};
    hasn1_x509_tlv_t response_data;
    if(!hasn1_x509_cursor_next(&basic_fields,&response_data) || !hasn1_x509_is_sequence(&response_data))
    {
        return false;
    }
    hasn1_x509_cursor_t data_cursor={response_data.value,response_data.value_length};
    if(!hasn1_x509_cursor_next(&data_cursor,&field))
    {
        return false;
    }
    if(hasn1_x509_is_context(&field,0))
    {
        if(!hasn1_x509_cursor_next(&data_cursor,&field))
        {
            return false;
        }
    }
    if(field.type_class!=2)
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&data_cursor,&field) || !hasn1_x509_is_time(&field))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&data_cursor,&field) || !hasn1_x509_is_sequence(&field))
    {
        return false;
    }
    hasn1_x509_cursor_t responses={field.value,field.value_length};
    hasn1_x509_tlv_t single;
    while(hasn1_x509_cursor_next(&responses,&single))
    {
        hasn1_x509_ocsp_single_response_t parsed;
        if(!hasn1_x509_ocsp_parse_single_response(&single,&parsed))
        {
            return false;
        }
        if(!hasn1_x509_string_equals(parsed.serial,parsed.serial_length,serial,serial_length))
        {
            continue;
        }
        *status=parsed.status;
        return true;
    }
    return false;
}

bool hasn1_x509_ocsp_basic_response_parse(const uint8_t *response,size_t response_length,hasn1_x509_ocsp_basic_response_t *basic)
{
    if((response==NULL) || (basic==NULL))
    {
        return false;
    }
    memset(basic,0,sizeof(*basic));
    hasn1_x509_cursor_t cursor={response,response_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || !hasn1_x509_is_sequence(&sequence) || (cursor.length!=0))
    {
        return false;
    }
    hasn1_x509_cursor_t fields={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t status;
    if(!hasn1_x509_cursor_next(&fields,&status) || !hasn1_x509_is_universal(&status,10) || (status.value_length!=1) || (status.value[0]!=0))
    {
        return false;
    }
    hasn1_x509_tlv_t response_bytes_tag;
    if(!hasn1_x509_cursor_next(&fields,&response_bytes_tag) || !hasn1_x509_is_context(&response_bytes_tag,0) || !response_bytes_tag.constructed || (fields.length!=0))
    {
        return false;
    }
    hasn1_x509_cursor_t explicit_cursor={response_bytes_tag.value,response_bytes_tag.value_length};
    hasn1_x509_tlv_t response_bytes;
    if(!hasn1_x509_cursor_next(&explicit_cursor,&response_bytes) || !hasn1_x509_is_sequence(&response_bytes) || (explicit_cursor.length!=0))
    {
        return false;
    }
    hasn1_x509_cursor_t response_fields={response_bytes.value,response_bytes.value_length};
    hasn1_x509_tlv_t oid;
    hasn1_x509_tlv_t basic_octet;
    if(!hasn1_x509_cursor_next(&response_fields,&oid) || !hasn1_x509_is_oid(&oid))
    {
        return false;
    }
    if((oid.value_length!=sizeof(hasn1_x509_oid_ocsp_basic)) || (memcmp(oid.value,hasn1_x509_oid_ocsp_basic,sizeof(hasn1_x509_oid_ocsp_basic))!=0))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&response_fields,&basic_octet) || !hasn1_x509_is_octet_string(&basic_octet) || (response_fields.length!=0))
    {
        return false;
    }
    hasn1_x509_cursor_t basic_cursor={basic_octet.value,basic_octet.value_length};
    hasn1_x509_tlv_t basic_sequence;
    if(!hasn1_x509_cursor_next(&basic_cursor,&basic_sequence) || !hasn1_x509_is_sequence(&basic_sequence) || (basic_cursor.length!=0))
    {
        return false;
    }
    hasn1_x509_cursor_t basic_fields={basic_sequence.value,basic_sequence.value_length};
    hasn1_x509_tlv_t tbs;
    hasn1_x509_tlv_t signature_algorithm;
    hasn1_x509_tlv_t signature;
    if(!hasn1_x509_cursor_next(&basic_fields,&tbs) || !hasn1_x509_is_sequence(&tbs))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&basic_fields,&signature_algorithm) || !hasn1_x509_is_sequence(&signature_algorithm))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&basic_fields,&signature) || !hasn1_x509_is_bit_string(&signature) || (signature.value_length<2) || (signature.value[0]!=0))
    {
        return false;
    }
    if(basic_fields.length!=0)
    {
        hasn1_x509_tlv_t certs_tag;
        if(!hasn1_x509_cursor_next(&basic_fields,&certs_tag) || !hasn1_x509_is_context(&certs_tag,0) || !certs_tag.constructed || (basic_fields.length!=0))
        {
            return false;
        }
        hasn1_x509_cursor_t certs_explicit={certs_tag.value,certs_tag.value_length};
        hasn1_x509_tlv_t certs_sequence;
        if(!hasn1_x509_cursor_next(&certs_explicit,&certs_sequence) || !hasn1_x509_is_sequence(&certs_sequence) || (certs_explicit.length!=0))
        {
            return false;
        }
        hasn1_x509_cursor_t certs_cursor={certs_sequence.value,certs_sequence.value_length};
        hasn1_x509_tlv_t certificate;
        while(hasn1_x509_cursor_next(&certs_cursor,&certificate))
        {
            if(!hasn1_x509_is_sequence(&certificate))
            {
                return false;
            }
        }
        if(certs_cursor.length!=0)
        {
            return false;
        }
    }
    basic->tbs_response_data.data=tbs.raw;
    basic->tbs_response_data.length=tbs.raw_length;
    basic->signature_algorithm.data=signature_algorithm.raw;
    basic->signature_algorithm.length=signature_algorithm.raw_length;
    basic->signature.data=signature.value+1;
    basic->signature.length=signature.value_length-1;
    return true;
}

bool hasn1_x509_ocsp_response_find(const uint8_t *response,size_t response_length,const uint8_t *serial,size_t serial_length,hasn1_x509_ocsp_single_response_t *single)
{
    if((response==NULL) || (serial==NULL) || (single==NULL))
    {
        return false;
    }
    hasn1_x509_ocsp_basic_response_t basic;
    if(!hasn1_x509_ocsp_basic_response_parse(response,response_length,&basic))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={basic.tbs_response_data.data,basic.tbs_response_data.length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || !hasn1_x509_is_sequence(&sequence))
    {
        return false;
    }
    hasn1_x509_cursor_t fields={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t field;
    if(!hasn1_x509_cursor_next(&fields,&field))
    {
        return false;
    }
    if(hasn1_x509_is_context(&field,0))
    {
        if(!hasn1_x509_cursor_next(&fields,&field))
        {
            return false;
        }
    }
    if(field.type_class!=2)
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&fields,&field) || !hasn1_x509_is_time(&field))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&fields,&field) || !hasn1_x509_is_sequence(&field))
    {
        return false;
    }
    hasn1_x509_cursor_t responses={field.value,field.value_length};
    hasn1_x509_tlv_t single_tlv;
    const uint8_t *serial_value=serial;
    size_t serial_value_length=serial_length;
    while((serial_value_length>0) && (serial_value[0]==0))
    {
        serial_value++;
        serial_value_length--;
    }
    while(hasn1_x509_cursor_next(&responses,&single_tlv))
    {
        hasn1_x509_ocsp_single_response_t parsed;
        if(!hasn1_x509_ocsp_parse_single_response(&single_tlv,&parsed))
        {
            return false;
        }
        if((parsed.serial_length!=serial_value_length)
                || (memcmp(parsed.serial,serial_value,serial_value_length)!=0))
        {
            continue;
        }
        *single=parsed;
        return true;
    }
    return false;
}

bool hasn1_x509_certificate_policies_parse(const uint8_t *der,size_t der_length,hasn1_x509_policy_callback_t callback,void *usr)
{
    if((der==NULL) || (callback==NULL))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={der,der_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || !hasn1_x509_is_sequence(&sequence))
    {
        return false;
    }
    hasn1_x509_cursor_t policies={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t policy;
    while(hasn1_x509_cursor_next(&policies,&policy))
    {
        if(!hasn1_x509_is_sequence(&policy))
        {
            return false;
        }
        hasn1_x509_cursor_t fields={policy.value,policy.value_length};
        hasn1_x509_tlv_t oid;
        if(!hasn1_x509_cursor_next(&fields,&oid) || !hasn1_x509_is_oid(&oid))
        {
            return false;
        }
        if(!callback(usr,oid.value,oid.value_length))
        {
            return false;
        }
    }
    return true;
}

bool hasn1_x509_policy_mappings_parse(const uint8_t *der,size_t der_length,hasn1_x509_policy_mapping_callback_t callback,void *usr)
{
    if((der==NULL) || (callback==NULL))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={der,der_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || !hasn1_x509_is_sequence(&sequence))
    {
        return false;
    }
    hasn1_x509_cursor_t mappings={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t mapping;
    while(hasn1_x509_cursor_next(&mappings,&mapping))
    {
        if(!hasn1_x509_is_sequence(&mapping))
        {
            return false;
        }
        hasn1_x509_cursor_t fields={mapping.value,mapping.value_length};
        hasn1_x509_tlv_t issuer;
        hasn1_x509_tlv_t subject;
        if(!hasn1_x509_cursor_next(&fields,&issuer) || !hasn1_x509_is_oid(&issuer))
        {
            return false;
        }
        if(!hasn1_x509_cursor_next(&fields,&subject) || !hasn1_x509_is_oid(&subject))
        {
            return false;
        }
        if(!callback(usr,issuer.value,issuer.value_length,subject.value,subject.value_length))
        {
            return false;
        }
    }
    return true;
}

static bool hasn1_x509_skip_certs_value(const hasn1_x509_tlv_t *field,size_t *value)
{
    if(hasn1_x509_is_integer(field))
    {
        const uint8_t *integer=NULL;
        size_t integer_length=0;
        if(!hasn1_x509_integer_bytes(field,&integer,&integer_length) || (integer_length>sizeof(size_t)))
        {
            return false;
        }
        size_t result=0;
        for(size_t i=0; i<integer_length; i++)
        {
            result=(result<<8)|integer[i];
        }
        *value=result;
        return true;
    }
    if((field->type_class==2) && (!field->constructed))
    {
        hasn1_x509_cursor_t cursor={field->value,field->value_length};
        hasn1_x509_tlv_t integer;
        if(hasn1_x509_cursor_next(&cursor,&integer) && (cursor.length==0) && hasn1_x509_is_integer(&integer))
        {
            return hasn1_x509_skip_certs_value(&integer,value);
        }
        const uint8_t *integer_bytes=NULL;
        size_t integer_length=0;
        if(!hasn1_x509_integer_content_bytes(field->value,field->value_length,&integer_bytes,&integer_length)
                || (integer_length>sizeof(size_t)))
        {
            return false;
        }
        size_t result=0;
        for(size_t i=0; i<integer_length; i++)
        {
            result=(result<<8)|integer_bytes[i];
        }
        *value=result;
        return true;
    }
    return false;
}

bool hasn1_x509_policy_constraints_parse(const uint8_t *der,size_t der_length,bool *has_require_explicit_policy,size_t *require_explicit_policy,bool *has_inhibit_policy_mapping,size_t *inhibit_policy_mapping)
{
    if((der==NULL) || (has_require_explicit_policy==NULL) || (require_explicit_policy==NULL) || (has_inhibit_policy_mapping==NULL) || (inhibit_policy_mapping==NULL))
    {
        return false;
    }
    *has_require_explicit_policy=false;
    *require_explicit_policy=0;
    *has_inhibit_policy_mapping=false;
    *inhibit_policy_mapping=0;
    hasn1_x509_cursor_t cursor={der,der_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || !hasn1_x509_is_sequence(&sequence) || (cursor.length!=0))
    {
        return false;
    }
    hasn1_x509_cursor_t fields={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t field;
    uint32_t last_tag=0;
    bool has_last_tag=false;
    while(hasn1_x509_cursor_next(&fields,&field))
    {
        if((field.type_class!=2) || field.constructed || (field.type_tag>1) || (has_last_tag && (field.type_tag<=last_tag)))
        {
            return false;
        }
        has_last_tag=true;
        last_tag=field.type_tag;
        if(hasn1_x509_is_context(&field,0))
        {
            if(!hasn1_x509_skip_certs_value(&field,require_explicit_policy))
            {
                return false;
            }
            *has_require_explicit_policy=true;
        }
        else if(hasn1_x509_is_context(&field,1))
        {
            if(!hasn1_x509_skip_certs_value(&field,inhibit_policy_mapping))
            {
                return false;
            }
            *has_inhibit_policy_mapping=true;
        }
    }
    return fields.length==0;
}

bool hasn1_x509_inhibit_any_policy_parse(const uint8_t *der,size_t der_length,size_t *skip_certs)
{
    if((der==NULL) || (skip_certs==NULL))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={der,der_length};
    hasn1_x509_tlv_t integer;
    if(!hasn1_x509_cursor_next(&cursor,&integer) || !hasn1_x509_is_integer(&integer) || (cursor.length!=0))
    {
        return false;
    }
    return hasn1_x509_skip_certs_value(&integer,skip_certs);
}

bool hasn1_x509_authority_key_identifier_parse(const uint8_t *der,size_t der_length,const uint8_t **key_identifier,size_t *key_identifier_length)
{
    if((der==NULL) || (key_identifier==NULL) || (key_identifier_length==NULL))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={der,der_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || (cursor.length!=0) || !hasn1_x509_is_sequence(&sequence))
    {
        return false;
    }
    hasn1_x509_cursor_t fields={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t field;
    bool found=false;
    uint32_t last_tag=0;
    bool has_last=false;
    while(hasn1_x509_cursor_next(&fields,&field))
    {
        if((field.type_class!=2) || (field.type_tag>2) || (has_last && (field.type_tag<=last_tag)))
        {
            return false;
        }
        has_last=true;
        last_tag=field.type_tag;
        if(field.type_tag==0)
        {
            const uint8_t *value=field.value;
            size_t value_length=field.value_length;
            if(field.constructed)
            {
                hasn1_x509_cursor_t inner={field.value,field.value_length};
                hasn1_x509_tlv_t octet;
                if(hasn1_x509_cursor_next(&inner,&octet) && (inner.length==0)
                        && hasn1_x509_is_octet_string(&octet))
                {
                    value=octet.value;
                    value_length=octet.value_length;
                }
            }
            *key_identifier=value;
            *key_identifier_length=value_length;
            found=true;
        }
        else if(field.type_tag==1)
        {
            if(!field.constructed || (field.value_length==0))
            {
                return false;
            }
            hasn1_x509_cursor_t names={field.value,field.value_length};
            hasn1_x509_tlv_t name;
            while(hasn1_x509_cursor_next(&names,&name))
            {
                if(name.type_class!=2)
                {
                    return false;
                }
            }
            if(names.length!=0)
            {
                return false;
            }
        }
        else if(field.type_tag==2)
        {
            if(field.constructed || (field.value_length==0))
            {
                return false;
            }
            const uint8_t *integer=NULL;
            size_t integer_length=0;
            if(!hasn1_x509_integer_content_bytes(field.value,field.value_length,&integer,&integer_length))
            {
                return false;
            }
        }
    }
    return found && (fields.length==0);
}

bool hasn1_x509_subject_key_identifier_parse(const uint8_t *der,size_t der_length,const uint8_t **key_identifier,size_t *key_identifier_length)
{
    if((der==NULL) || (key_identifier==NULL) || (key_identifier_length==NULL))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={der,der_length};
    hasn1_x509_tlv_t octet;
    if(!hasn1_x509_cursor_next(&cursor,&octet) || (cursor.length!=0) || !hasn1_x509_is_octet_string(&octet))
    {
        return false;
    }
    *key_identifier=octet.value;
    *key_identifier_length=octet.value_length;
    return true;
}

static bool hasn1_x509_general_names_iterate(const uint8_t *data,size_t length,hasn1_x509_general_name_callback_t callback,void *usr)
{
    hasn1_x509_cursor_t cursor={data,length};
    hasn1_x509_tlv_t first;
    if(!hasn1_x509_cursor_next(&cursor,&first))
    {
        return false;
    }
    if(hasn1_x509_is_sequence(&first))
    {
        cursor.data=first.value;
        cursor.length=first.value_length;
    }
    else
    {
        cursor.data=data;
        cursor.length=length;
    }
    hasn1_x509_tlv_t name;
    while(hasn1_x509_cursor_next(&cursor,&name))
    {
        if(name.type_class!=2)
        {
            continue;
        }
        if(!callback(usr,(uint8_t)name.type_tag,name.value,name.value_length))
        {
            return false;
        }
    }
    return true;
}

bool hasn1_x509_crl_distribution_points_parse(const uint8_t *der,size_t der_length,hasn1_x509_general_name_callback_t callback,void *usr)
{
    if((der==NULL) || (callback==NULL))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={der,der_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || !hasn1_x509_is_sequence(&sequence))
    {
        return false;
    }
    hasn1_x509_cursor_t points={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t point;
    while(hasn1_x509_cursor_next(&points,&point))
    {
        if(!hasn1_x509_is_sequence(&point))
        {
            return false;
        }
        hasn1_x509_cursor_t fields={point.value,point.value_length};
        hasn1_x509_tlv_t field;
        while(hasn1_x509_cursor_next(&fields,&field))
        {
            if(hasn1_x509_is_context(&field,0))
            {
                hasn1_x509_cursor_t name_cursor={field.value,field.value_length};
                hasn1_x509_tlv_t name;
                if(hasn1_x509_cursor_next(&name_cursor,&name) && hasn1_x509_is_context(&name,0))
                {
                    if(!hasn1_x509_general_names_iterate(name.value,name.value_length,callback,usr))
                    {
                        return false;
                    }
                }
                else if(!hasn1_x509_general_names_iterate(field.value,field.value_length,callback,usr))
                {
                    return false;
                }
            }
        }
    }
    return true;
}

bool hasn1_x509_authority_info_access_parse(const uint8_t *der,size_t der_length,hasn1_x509_aia_callback_t callback,void *usr)
{
    if((der==NULL) || (callback==NULL))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={der,der_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || !hasn1_x509_is_sequence(&sequence))
    {
        return false;
    }
    hasn1_x509_cursor_t descriptions={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t description;
    while(hasn1_x509_cursor_next(&descriptions,&description))
    {
        if(!hasn1_x509_is_sequence(&description))
        {
            return false;
        }
        hasn1_x509_cursor_t fields={description.value,description.value_length};
        hasn1_x509_tlv_t method;
        hasn1_x509_tlv_t location;
        if(!hasn1_x509_cursor_next(&fields,&method) || !hasn1_x509_is_oid(&method))
        {
            return false;
        }
        if(!hasn1_x509_cursor_next(&fields,&location) || (location.type_class!=2))
        {
            return false;
        }
        if(!callback(usr,method.value,method.value_length,(uint8_t)location.type_tag,location.value,location.value_length))
        {
            return false;
        }
    }
    return true;
}

bool hasn1_x509_ocsp_certificates_parse(const uint8_t *response,size_t response_length,hasn1_x509_certificate_callback_t callback,void *usr)
{
    if((response==NULL) || (callback==NULL))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={response,response_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || !hasn1_x509_is_sequence(&sequence))
    {
        return false;
    }
    hasn1_x509_cursor_t fields={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t status;
    if(!hasn1_x509_cursor_next(&fields,&status) || !hasn1_x509_is_universal(&status,10) || (status.value_length<1) || (status.value[0]!=0))
    {
        return false;
    }
    hasn1_x509_tlv_t response_bytes_tag;
    if(!hasn1_x509_cursor_next(&fields,&response_bytes_tag) || !hasn1_x509_is_context(&response_bytes_tag,0))
    {
        return false;
    }
    hasn1_x509_cursor_t explicit_cursor={response_bytes_tag.value,response_bytes_tag.value_length};
    hasn1_x509_tlv_t response_bytes;
    if(!hasn1_x509_cursor_next(&explicit_cursor,&response_bytes) || !hasn1_x509_is_sequence(&response_bytes))
    {
        return false;
    }
    hasn1_x509_cursor_t response_fields={response_bytes.value,response_bytes.value_length};
    hasn1_x509_tlv_t oid;
    hasn1_x509_tlv_t basic_octet;
    if(!hasn1_x509_cursor_next(&response_fields,&oid) || !hasn1_x509_is_oid(&oid))
    {
        return false;
    }
    if((oid.value_length!=sizeof(hasn1_x509_oid_ocsp_basic)) || (memcmp(oid.value,hasn1_x509_oid_ocsp_basic,sizeof(hasn1_x509_oid_ocsp_basic))!=0))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&response_fields,&basic_octet) || !hasn1_x509_is_octet_string(&basic_octet))
    {
        return false;
    }
    hasn1_x509_cursor_t basic_cursor={basic_octet.value,basic_octet.value_length};
    hasn1_x509_tlv_t basic;
    if(!hasn1_x509_cursor_next(&basic_cursor,&basic) || !hasn1_x509_is_sequence(&basic))
    {
        return false;
    }
    hasn1_x509_cursor_t basic_fields={basic.value,basic.value_length};
    hasn1_x509_tlv_t field;
    if(!hasn1_x509_cursor_next(&basic_fields,&field) || !hasn1_x509_is_sequence(&field))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&basic_fields,&field) || !hasn1_x509_is_sequence(&field))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&basic_fields,&field) || !hasn1_x509_is_bit_string(&field))
    {
        return false;
    }
    if(!hasn1_x509_cursor_next(&basic_fields,&field) || !hasn1_x509_is_context(&field,0))
    {
        return true;
    }
    hasn1_x509_cursor_t certs_cursor={field.value,field.value_length};
    hasn1_x509_tlv_t certs;
    if(!hasn1_x509_cursor_next(&certs_cursor,&certs) || !hasn1_x509_is_sequence(&certs))
    {
        return false;
    }
    hasn1_x509_cursor_t cert_cursor={certs.value,certs.value_length};
    hasn1_x509_tlv_t cert;
    while(hasn1_x509_cursor_next(&cert_cursor,&cert))
    {
        if(!hasn1_x509_is_sequence(&cert))
        {
            return false;
        }
        if(!callback(usr,cert.raw,cert.raw_length))
        {
            return false;
        }
    }
    return true;
}

bool hasn1_x509_certificate_policies_parse_ex(const uint8_t *der,size_t der_length,hasn1_x509_policy_qualifier_callback_t callback,void *usr)
{
    if((der==NULL) || (callback==NULL))
    {
        return false;
    }
    hasn1_x509_cursor_t cursor={der,der_length};
    hasn1_x509_tlv_t sequence;
    if(!hasn1_x509_cursor_next(&cursor,&sequence) || !hasn1_x509_is_sequence(&sequence))
    {
        return false;
    }
    hasn1_x509_cursor_t policies={sequence.value,sequence.value_length};
    hasn1_x509_tlv_t policy;
    while(hasn1_x509_cursor_next(&policies,&policy))
    {
        if(!hasn1_x509_is_sequence(&policy))
        {
            return false;
        }
        hasn1_x509_cursor_t fields={policy.value,policy.value_length};
        hasn1_x509_tlv_t oid;
        if(!hasn1_x509_cursor_next(&fields,&oid) || !hasn1_x509_is_oid(&oid))
        {
            return false;
        }
        hasn1_x509_tlv_t qualifiers;
        if(!hasn1_x509_cursor_next(&fields,&qualifiers))
        {
            if(!callback(usr,oid.value,oid.value_length,NULL,0,NULL,0))
            {
                return false;
            }
            continue;
        }
        if(!hasn1_x509_is_sequence(&qualifiers))
        {
            return false;
        }
        hasn1_x509_cursor_t qualifier_cursor={qualifiers.value,qualifiers.value_length};
        hasn1_x509_tlv_t qualifier;
        while(hasn1_x509_cursor_next(&qualifier_cursor,&qualifier))
        {
            if(!hasn1_x509_is_sequence(&qualifier))
            {
                return false;
            }
            hasn1_x509_cursor_t qualifier_fields={qualifier.value,qualifier.value_length};
            hasn1_x509_tlv_t qualifier_oid;
            hasn1_x509_tlv_t qualifier_value;
            if(!hasn1_x509_cursor_next(&qualifier_fields,&qualifier_oid) || !hasn1_x509_is_oid(&qualifier_oid))
            {
                return false;
            }
            if(!hasn1_x509_cursor_next(&qualifier_fields,&qualifier_value))
            {
                return false;
            }
            if(!callback(usr,oid.value,oid.value_length,qualifier_oid.value,qualifier_oid.value_length,qualifier_value.value,qualifier_value.value_length))
            {
                return false;
            }
        }
    }
    return true;
}
