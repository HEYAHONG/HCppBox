/***************************************************************
 * Name:      hasn1_ber.c
 * Purpose:   实现hasn1_ber接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-04-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hasn1_ber.h"

hasn1_ber_type_class_t hasn1_ber_type_class_get(const hasn1_ber_type_t *type)
{
    if(type!=NULL)
    {
        return (hasn1_ber_type_class_t)(type->type & (3 << 6));
    }
    return HASN1_BER_TYPE_CLASS_UNIVERSAL;
}

void hasn1_ber_type_class_set(hasn1_ber_type_t *type,const hasn1_ber_type_class_t type_class)
{
    if(type!=NULL)
    {
        type->type &= (~(3 <<6));
        type->type |= type_class;
    }
}


hasn1_ber_type_p_c_t hasn1_ber_type_p_c_get(const hasn1_ber_type_t *type)
{
    if(type!=NULL)
    {
        return (hasn1_ber_type_p_c_t)(type->type & (1 << 5));
    }
    return HASN1_BER_TYPE_PRIMITIVE;
}

void hasn1_ber_type_p_c_set(hasn1_ber_type_t *type,const hasn1_ber_type_p_c_t type_p_c)
{
    if(type!=NULL)
    {
        type->type &= (~(1 <<5));
        type->type |= type_p_c;
    }
}

uint64_t hasn1_ber_type_tag_get(const hasn1_ber_type_t *type)
{
    uint64_t ret=0;
    if(type!=NULL)
    {
        ret=(type->type&0x1F);
        if(ret==HASN1_BER_TYPE_TAG_FOLLOW_BYTES)
        {
            ret=0;
            for(size_t i=0; i<sizeof(type->tag); i++)
            {
                ret<<=7;
                ret+=(type->tag[i]&0x7f);
                if((type->tag[i]&0x80)==0)
                {
                    break;
                }
            }
        }
    }
    return ret;
}

void hasn1_ber_type_tag_set(hasn1_ber_type_t *type,uint64_t tag)
{
    if(type!=NULL)
    {
        memset(type->tag,0,sizeof(type->tag));
        if(tag < 0x1F)
        {
            type->type &= (uint8_t)(~(0x1fU));
            type->type |= (uint8_t)tag;
        }
        else
        {
            /* 高标签按base-128每7位一组编码，最高位表示后续字节。 */
            type->type &= (uint8_t)(~(0x1fU));
            type->type |= 0x1fU;
            uint8_t groups[HASN1_BER_TYPE_TAG_MAX_LENGTH];
            memset(groups,0,sizeof(groups));
            size_t count=0;
            uint64_t value=tag;
            do
            {
                if(count<sizeof(groups))
                {
                    groups[count]=(uint8_t)(value&0x7fU);
                }
                count++;
                value>>=7;
            }
            while((value!=0U)&&(count<sizeof(groups)));
            size_t stored=(count>sizeof(type->tag))?sizeof(type->tag):count;
            if(count>sizeof(groups))
            {
                count=sizeof(groups);
            }
            for(size_t i=0; i<stored; i++)
            {
                uint8_t byte=groups[count-1-i];
                if(i+1<stored)
                {
                    byte|=0x80U;
                }
                type->tag[i]=byte;
            }
        }
    }
}

size_t hasn1_ber_type_get(hasn1_ber_type_t *type,const uint8_t *data,size_t data_length)
{
    size_t ret=0;
    if(data==NULL || data_length==0)
    {
        return ret;
    }
    uint8_t type_field=data[0];
    ret=1;
    if((type_field&0x1F)==HASN1_BER_TYPE_TAG_FOLLOW_BYTES)
    {
        //长度在后跟的字节中
        bool tag_ok=false;
        size_t limit=data_length;
        if(limit > (1+HASN1_BER_TYPE_TAG_MAX_LENGTH))
        {
            limit=1+HASN1_BER_TYPE_TAG_MAX_LENGTH;
        }
        for(size_t i=1; i < limit ; i++)
        {
            if((data[i] & 0x80)==0)
            {
                ret=(i+1);
                tag_ok=true;
                break;
            }
        }
        if(!tag_ok)
        {
            //tag过长，不能存储在hasn1_ber_type_t结构中
            ret=0;
        }
    }
    if(type!=NULL)
    {
        type->type=type_field;
        memset(type->tag,0,sizeof(type->tag));
        if(ret > 1)
        {
            memcpy(type->tag,&data[1],ret-1);
        }
    }
    return ret;
}

size_t hasn1_ber_type_set(const hasn1_ber_type_t *type,uint8_t *data,size_t data_length)
{
    if(type==NULL || data==NULL || data_length==0)
    {
        return 0;
    }

    size_t total=1;
    if((type->type&0x1F)==HASN1_BER_TYPE_TAG_FOLLOW_BYTES)
    {
        bool terminated=false;
        for(size_t i=0; i<sizeof(type->tag); i++)
        {
            total++;
            if((type->tag[i]&0x80)==0)
            {
                terminated=true;
                break;
            }
        }
        if(!terminated || total>data_length)
        {
            return 0;
        }
    }
    else if(total>data_length)
    {
        return 0;
    }
    data[0]=type->type;
    if(total>1)
    {
        memcpy(data+1,type->tag,total-1);
    }
    return total;
}


size_t hasn1_ber_length_get( hasn1_ber_length_t *length,const uint8_t *data,size_t data_length)
{
    size_t ret=0;
    if(data==NULL || data_length==0)
    {
        return ret;
    }
    {
        //跳过类型数据
        size_t type_len=hasn1_ber_type_get(NULL,data,data_length);
        if(type_len==0 || type_len>=data_length)
        {
            return ret;
        }
        data+=type_len;
        data_length-=type_len;
    }
    if(data[0] < 0x80 )
    {
        //长度小于127
        ret = 1;
        if(length!=NULL)
        {
            length->length=(data[0]&0x7f);
        }
    }
    else if(data[0]==0x80)
    {
        //长度动态(在发送时不确定，且需要立即发送数据时使用)，值（V）以两个00结尾（不计入长度字节与值字节）
        if(data_length<2)
        {
            return 0;
        }
        bool value_end_found=false;
        for(size_t i=0; (i+2)<data_length; i++)
        {
            if(data[1+i]==0x00 && data[1+i+1]==0x00)
            {
                if(length!=NULL)
                {
                    length->length=i;
                }
                value_end_found=true;
                break;
            }
        }
        if(!value_end_found)
        {
            return 0;
        }
        ret=1;
    }
    else
    {
        //长度值字节数在第一个字节的低7位给出
        size_t len=(data[0]&0x7f);
        if((len==0) || (len > sizeof(length->length)) || ((len+1) > data_length))
        {
            //长度所占空间过大或数据不足
            return 0;
        }
        if(length!=NULL)
        {
            length->length=0;
            for(size_t i=0; i<len; i++)
            {
                length->length <<= 8;
                length->length += data[1+i];
            }
        }
        ret=len+1;
    }
    return ret;
}

size_t hasn1_ber_length_set(const hasn1_ber_length_t *length,uint8_t *data,size_t data_length)
{
    size_t ret=0;
    if(data == NULL || data_length==0)
    {
        return ret;
    }
    {
        //跳过类型数据
        size_t type_len=hasn1_ber_type_get(NULL,data,data_length);
        if(type_len > 0)
        {
            data+=type_len;
            data_length-=type_len;
        }
        else
        {
            return ret;
        }
    }


    if(length!=NULL)
    {
        if(length->length >= 0x80)
        {
            size_t bytes_need=0;
            {
                size_t clz=0;
                for(size_t i=0; i<8*sizeof(length->length); i++)
                {
                    if(((1ULL << (8*sizeof(length->length)-1-i)) & length->length )!=0)
                    {
                        clz=i;
                        break;
                    }
                }
                bytes_need=(8*sizeof(length->length)-clz)/8 + (((8*sizeof(length->length)-clz)%8!=0)?1:0);
            }
            if(bytes_need + 1 <= data_length )
            {
                data[0]=(0x80 | bytes_need);
                for(size_t i=0; i<bytes_need; i++)
                {
                    data[1+i]=(0xff &(length->length >> ((bytes_need-1-i)*8)));
                }
                ret=bytes_need+1;
            }
        }
        else
        {
            if(data_length >= 1)
            {
                data[0]=(length->length&0x7f);
                ret=1;
            }
        }
    }
    else
    {
        if(data_length >= 1)
        {
            //动态长度，在值末尾添两个00结尾
            data[0]=0x80;
            ret=1;
        }
    }

    return ret;
}

size_t hasn1_ber_value_get( hasn1_ber_value_t *value,const uint8_t *data,size_t data_length)
{
    size_t ret=0;
    if(data==NULL || data_length ==0)
    {
        return ret;
    }
    size_t type_len=hasn1_ber_type_get(NULL,data,data_length);
    if((type_len==0) || (type_len>=data_length))
    {
        return ret;
    }
    hasn1_ber_length_t length;
    size_t length_len=hasn1_ber_length_get(&length,data,data_length);
    if(length_len==0)
    {
        return ret;
    }
    bool is_dynamic_length=(data[type_len]==0x80);
    size_t header=type_len+length_len;
    if(header>data_length)
    {
        return ret;
    }
    size_t available=data_length-header;
    if(length.length > available)
    {
        return ret;
    }
    size_t value_length=(size_t)length.length;
    if(is_dynamic_length)
    {
        if((available<2) || (value_length > (available-2)))
        {
            return ret;
        }
        //末尾00计入字节数
        ret=value_length+2;
    }
    else
    {
        ret=value_length;
    }
    if(value!=NULL)
    {
        value->value=data+header;
        value->length=length.length;
    }
    return ret;
}

size_t hasn1_ber_value_set(const hasn1_ber_value_t *value,uint8_t *data,size_t data_length)
{
    size_t ret=0;
    if(data==NULL || data_length ==0 || value == NULL)
    {
        return ret;
    }
    uint8_t *   original_data=data;
    size_t      original_data_length=data_length;
    {
        //跳过类型数据
        size_t type_len=hasn1_ber_type_get(NULL,original_data,original_data_length);
        if((type_len==0) || (type_len>=original_data_length))
        {
            return ret;
        }
        data+=type_len;
        data_length-=type_len;
    }
    bool is_dynamic_length=(data[0]==0x80);
    if(is_dynamic_length)
    {
        data+=1;
        data_length-=1;
        if(data_length >= (value->length+2))
        {
            memcpy(data,value->value,value->length);
            //末尾添加两个00字节
            memset(&data[value->length],0,2);
            ret=(value->length+2);
        }
    }
    else
    {
        hasn1_ber_length_t length;
        length.length=value->length;
        size_t length_len=hasn1_ber_length_set(&length,original_data,original_data_length);
        if(length_len > 0)
        {
            data+=length_len;
            data_length-=length_len;
            if(data_length >= value->length)
            {
                memcpy(data,value->value,value->length);
                ret=value->length;
            }
        }
    }

    return ret;
}

size_t hasn1_ber_encode_length(const hasn1_ber_length_t *length,uint8_t *data,size_t data_length)
{
    if(length == NULL)
    {
        //动态长度
        if(data == NULL)
        {
            return 1;
        }
        if(data_length < 1)
        {
            return 0;
        }
        data[0] = 0x80;
        return 1;
    }

    if(length->length < 0x80)
    {
        if(data == NULL)
        {
            return 1;
        }
        if(data_length < 1)
        {
            return 0;
        }
        data[0] = (uint8_t)length->length;
        return 1;
    }

    {
        size_t bytes_need = 1;
        uint64_t value = length->length;
        while(value > 0xFF)
        {
            value >>= 8;
            bytes_need++;
        }
        size_t ret = bytes_need+1;
        if(data == NULL)
        {
            return ret;
        }
        if(data_length < ret)
        {
            return 0;
        }
        data[0] = (uint8_t)(0x80 | bytes_need);
        for(size_t i = 0; i < bytes_need; i++)
        {
            data[1+i] = (uint8_t)(length->length >> ((bytes_need-1-i)*8));
        }
        return ret;
    }
}

size_t hasn1_ber_encode(const hasn1_ber_type_t *type,const hasn1_ber_value_t *value,uint8_t *data,size_t data_length)
{
    if(type == NULL)
    {
        return 0;
    }
    if((value != NULL) && (value->length > SIZE_MAX))
    {
        return 0;
    }

    uint8_t type_buffer[1+HASN1_BER_TYPE_TAG_MAX_LENGTH];
    size_t type_length = hasn1_ber_type_set(type,type_buffer,sizeof(type_buffer));
    if(type_length == 0)
    {
        return 0;
    }

    size_t value_length = (value != NULL)?(size_t)value->length:0;
    if((value != NULL) && (value_length > 0) && (value->value == NULL))
    {
        return 0;
    }

    size_t length_length = 1;
    if(value != NULL)
    {
        hasn1_ber_length_t ber_length;
        ber_length.length = value->length;
        length_length = hasn1_ber_encode_length(&ber_length,NULL,0);
        if(length_length == 0)
        {
            return 0;
        }
    }

    if((type_length > SIZE_MAX-length_length) || (type_length+length_length > SIZE_MAX-value_length))
    {
        return 0;
    }
    size_t ret = type_length+length_length+value_length;
    if(data == NULL)
    {
        return ret;
    }
    if(data_length < ret)
    {
        return 0;
    }

    memcpy(data,type_buffer,type_length);
    if(value == NULL)
    {
        data[type_length] = 0x80;
    }
    else
    {
        hasn1_ber_length_t ber_length;
        ber_length.length = value->length;
        size_t current_length_length = hasn1_ber_encode_length(&ber_length,&data[type_length],data_length-type_length);
        if(current_length_length == 0)
        {
            return 0;
        }
        if(value_length > 0)
        {
            memcpy(&data[type_length+current_length_length],value->value,value_length);
        }
    }

    return ret;
}

#ifndef HASN1_BER_PARSE_MAX_DEPTH
#define HASN1_BER_PARSE_MAX_DEPTH 64
#endif // HASN1_BER_PARSE_MAX_DEPTH

bool hasn1_ber_parse(hasn1_ber_parse_callback_t callback,void *usr,size_t depth,const uint8_t *data,size_t data_length)
{
    bool ret=false;
    if(callback == NULL || data == NULL || data_length == 0 || depth >= HASN1_BER_PARSE_MAX_DEPTH)
    {
        return ret;
    }
    depth++;
    ret=true;
    size_t index=0;
    while(data_length > 0)
    {
        hasn1_ber_type_t type;
        size_t type_length=hasn1_ber_type_get(&type,data,data_length);
        if(type_length==0)
        {
            ret=false;
            break;
        }
        hasn1_ber_length_t length;
        size_t length_length=hasn1_ber_length_get(&length,data,data_length);
        if(length_length==0)
        {
            ret=false;
            break;
        }
        if(type_length > SIZE_MAX-length_length)
        {
            ret=false;
            break;
        }
#if SIZE_MAX < UINT64_MAX
        if(length.length > (uint64_t)SIZE_MAX)
        {
            ret=false;
            break;
        }
#endif
        bool is_dynamic_length=(data[type_length]==0x80);
        size_t value_length=(size_t)length.length;
        size_t current_length=type_length+length_length;
        if(is_dynamic_length)
        {
            //解析仅接受定长编码,避免不明确的值边界
            ret=false;
            break;
        }
        if(value_length > SIZE_MAX-current_length)
        {
            ret=false;
            break;
        }
        current_length+=value_length;
        if((current_length==0) || (current_length>data_length))
        {
            ret=false;
            break;
        }
        hasn1_ber_value_t value;
        value.value=data+type_length+length_length;
        value.length=length.length;
        callback(usr,depth,index,&type,&value);
        if((hasn1_ber_type_p_c_get(&type)!=HASN1_BER_TYPE_PRIMITIVE) && (value_length>0))
        {
            if(!hasn1_ber_parse(callback,usr,depth,value.value,value_length))
            {
                ret=false;
                break;
            }
        }
        data+=current_length;
        data_length-=current_length;
        index++;
    }
    return ret;
}

/*
 * 扩展DER/BER TLV解析、BOOLEAN规范化与无模板DER重编码。
 */

typedef struct
{
    size_t max_depth;
    size_t max_elements;
    size_t elements;
    bool der;
    bool noncanonical;
} hasn1_ber_der_state_t;

typedef struct
{
    uint8_t class_pc;
    uint64_t tag;
} hasn1_ber_tag_info_t;

const char *hasn1_ber_status_string(hasn1_ber_status_t status)
{
    switch(status)
    {
    case HASN1_BER_OK:
        return "ok";
    case HASN1_BER_ERROR_INVALID_ARGUMENT:
        return "invalid argument";
    case HASN1_BER_ERROR_TRUNCATED:
        return "truncated";
    case HASN1_BER_ERROR_MALFORMED:
        return "malformed";
    case HASN1_BER_ERROR_NONCANONICAL:
        return "noncanonical";
    case HASN1_BER_ERROR_TRAILING_DATA:
        return "trailing data";
    case HASN1_BER_ERROR_TOO_LARGE:
        return "too large";
    case HASN1_BER_ERROR_DEPTH_EXCEEDED:
        return "depth exceeded";
    case HASN1_BER_ERROR_TOO_MANY_ELEMENTS:
        return "too many elements";
    case HASN1_BER_ERROR_BUFFER_TOO_SMALL:
        return "buffer too small";
    case HASN1_BER_ERROR_UNEXPECTED_TAG:
        return "unexpected tag";
    case HASN1_BER_ERROR_UNSUPPORTED:
        return "unsupported";
    case HASN1_BER_ERROR_ALLOCATION:
        return "allocation failed";
    default:
        return "unknown";
    }
}

void hasn1_ber_raw_init(hasn1_ber_raw_t *raw)
{
    if(raw!=NULL)
    {
        raw->data=NULL;
        raw->length=0;
    }
}

void hasn1_ber_raw_free(hasn1_ber_raw_t *raw)
{
    if(raw!=NULL)
    {
        if(raw->data!=NULL)
        {
            if(raw->length>0)
            {
                memset(raw->data,0,raw->length);
            }
            hfree(raw->data);
        }
        raw->data=NULL;
        raw->length=0;
    }
}

hasn1_ber_status_t hasn1_ber_raw_copy(hasn1_ber_raw_t *raw,const uint8_t *data,size_t length)
{
    if((raw==NULL) || ((data==NULL) && (length!=0)))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    hasn1_ber_raw_free(raw);
    if(length==0)
    {
        return HASN1_BER_OK;
    }
    uint8_t *copy=(uint8_t *)hmalloc(length);
    if(copy==NULL)
    {
        return HASN1_BER_ERROR_ALLOCATION;
    }
    memcpy(copy,data,length);
    raw->data=copy;
    raw->length=length;
    return HASN1_BER_OK;
}

static bool hasn1_ber_size_add_safe(size_t left,size_t right,size_t *result)
{
    if(result==NULL)
    {
        return false;
    }
    if(left > (SIZE_MAX-right))
    {
        return false;
    }
    *result=left+right;
    return true;
}

static int hasn1_ber_lexicographic_compare(const uint8_t *left,size_t left_length,const uint8_t *right,size_t right_length)
{
    size_t common=(left_length<right_length)?left_length:right_length;
    if(common>0)
    {
        int result=memcmp(left,right,common);
        if(result!=0)
        {
            return result;
        }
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

static hasn1_ber_status_t hasn1_ber_state_noncanonical(hasn1_ber_der_state_t *state)
{
    if(state==NULL)
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    if(state->der)
    {
        return HASN1_BER_ERROR_NONCANONICAL;
    }
    state->noncanonical=true;
    return HASN1_BER_OK;
}

static hasn1_ber_status_t hasn1_ber_state_add_element(hasn1_ber_der_state_t *state)
{
    if(state==NULL)
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    if((state->max_elements==0) || (state->elements >= state->max_elements))
    {
        return HASN1_BER_ERROR_TOO_MANY_ELEMENTS;
    }
    state->elements++;
    return HASN1_BER_OK;
}

static hasn1_ber_status_t hasn1_ber_tag_parse(const uint8_t *data,size_t length,hasn1_ber_type_t *type,size_t *type_length,bool *noncanonical)
{
    if((data==NULL) || (type==NULL) || (type_length==NULL) || (noncanonical==NULL))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    if(length==0)
    {
        return HASN1_BER_ERROR_TRUNCATED;
    }
    memset(type,0,sizeof(*type));
    type->type=data[0];
    *noncanonical=false;
    if((data[0]&0x1Fu)!=0x1Fu)
    {
        *type_length=1;
        return HASN1_BER_OK;
    }
    if(length<2)
    {
        return HASN1_BER_ERROR_TRUNCATED;
    }
    if(data[1]==0x80u)
    {
        *noncanonical=true;
    }
    uint64_t tag_value=0;
    size_t position=1;
    size_t tag_index=0;
    for(;;)
    {
        if(position>=length)
        {
            return HASN1_BER_ERROR_TRUNCATED;
        }
        if(tag_index >= sizeof(type->tag))
        {
            return HASN1_BER_ERROR_TOO_LARGE;
        }
        if(tag_value > (UINT64_MAX >> 7))
        {
            return HASN1_BER_ERROR_TOO_LARGE;
        }
        uint8_t current=data[position];
        tag_value=(tag_value<<7)|(uint64_t)(current&0x7Fu);
        type->tag[tag_index]=current;
        tag_index++;
        position++;
        if((current&0x80u)==0)
        {
            break;
        }
    }
    if(tag_value < 31u)
    {
        *noncanonical=true;
    }
    *type_length=position;
    return HASN1_BER_OK;
}

static hasn1_ber_status_t hasn1_ber_length_parse(const uint8_t *data,size_t length,size_t *field_length,size_t *value_length,bool *indefinite,bool *noncanonical)
{
    if((data==NULL) || (field_length==NULL) || (value_length==NULL) || (indefinite==NULL) || (noncanonical==NULL))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    *indefinite=false;
    *noncanonical=false;
    if(length==0)
    {
        return HASN1_BER_ERROR_TRUNCATED;
    }
    uint8_t first=data[0];
    if(first < 0x80u)
    {
        *field_length=1;
        *value_length=(size_t)first;
        return HASN1_BER_OK;
    }
    if(first == 0x80u)
    {
        *field_length=1;
        *value_length=0;
        *indefinite=true;
        *noncanonical=true;
        return HASN1_BER_OK;
    }
    size_t count=(size_t)(first & 0x7Fu);
    if(count > sizeof(size_t))
    {
        return HASN1_BER_ERROR_TOO_LARGE;
    }
    if(length < (1+count))
    {
        return HASN1_BER_ERROR_TRUNCATED;
    }
    if(data[1]==0x00u)
    {
        *noncanonical=true;
    }
    size_t result=0;
    for(size_t i=0; i<count; i++)
    {
        result=(result<<8)|(size_t)data[1+i];
    }
    if((count==1) && (result < 0x80u))
    {
        *noncanonical=true;
    }
    *field_length=1+count;
    *value_length=result;
    return HASN1_BER_OK;
}

static bool hasn1_ber_tag_is_primitive_string(uint64_t tag)
{
    switch(tag)
    {
    case HASN1_BER_TYPE_TAG_BITSTRING:
    case HASN1_BER_TYPE_TAG_OCTETSTRING:
    case HASN1_BER_TYPE_TAG_UTF8STRING:
    case HASN1_BER_TYPE_TAG_NUMERICSTRING:
    case HASN1_BER_TYPE_TAG_PRINTABLESTRING:
    case HASN1_BER_TYPE_TAG_TELETEXSTRING:
    case HASN1_BER_TYPE_TAG_VIDEOTEXSTRING:
    case HASN1_BER_TYPE_TAG_IA5STRING:
    case HASN1_BER_TYPE_TAG_UTC:
    case HASN1_BER_TYPE_TAG_GENERALIZEDTIME:
    case HASN1_BER_TYPE_TAG_GRAPHICSTRING:
    case HASN1_BER_TYPE_TAG_VISIBLESSTRING:
    case HASN1_BER_TYPE_TAG_GENERALSTRING:
    case HASN1_BER_TYPE_TAG_UNIVERSALSTRING:
    case HASN1_BER_TYPE_TAG_BMPSTRING:
        return true;
    default:
        return false;
    }
}

static bool hasn1_ber_tag_is_valid_oid_content(const uint8_t *data,size_t length)
{
    if((data==NULL) || (length==0))
    {
        return false;
    }
    size_t position=0;
    while(position < length)
    {
        if(data[position]==0x80u)
        {
            return false;
        }
        for(;;)
        {
            if(position >= length)
            {
                return false;
            }
            uint8_t current=data[position];
            position++;
            if((current&0x80u)==0)
            {
                break;
            }
        }
    }
    return true;
}

static bool hasn1_ber_der_integer_minimal(const uint8_t *data,size_t length)
{
    if((data==NULL) || (length==0))
    {
        return false;
    }
    if(length>1)
    {
        if(((data[0]==0x00u) && ((data[1]&0x80u)==0))
                || ((data[0]==0xFFu) && ((data[1]&0x80u)!=0)))
        {
            return false;
        }
    }
    return true;
}

static size_t hasn1_ber_der_integer_normalized_offset(const uint8_t *data,size_t length)
{
    size_t offset=0;
    while((length-offset)>1)
    {
        if((data[offset]==0x00u) && ((data[offset+1]&0x80u)==0))
        {
            offset++;
            continue;
        }
        if((data[offset]==0xFFu) && ((data[offset+1]&0x80u)!=0))
        {
            offset++;
            continue;
        }
        break;
    }
    return offset;
}

static hasn1_ber_status_t hasn1_ber_validate_universal(hasn1_ber_der_state_t *state,const hasn1_ber_tlv_t *tlv)
{
    if((state==NULL) || (tlv==NULL))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    if(hasn1_ber_type_class_get(&tlv->type)!=HASN1_BER_TYPE_CLASS_UNIVERSAL)
    {
        return HASN1_BER_OK;
    }
    uint64_t tag=hasn1_ber_type_tag_get(&tlv->type);
    if(tag==0)
    {
        return HASN1_BER_ERROR_MALFORMED;
    }
    bool constructed=tlv->constructed;
    switch(tag)
    {
    case HASN1_BER_TYPE_TAG_SEQUENCE:
    case HASN1_BER_TYPE_TAG_SET:
    case HASN1_BER_TYPE_TAG_EXTERNAL:
    case HASN1_BER_TYPE_TAG_EMBEDDED_PDV:
    case HASN1_BER_TYPE_TAG_CHARACTER_STRING:
        if(!constructed)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        return HASN1_BER_OK;
    case HASN1_BER_TYPE_TAG_BOOLEAN:
        if(constructed)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        if(tlv->value_length!=1)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        if((tlv->value[0]!=0x00u) && (tlv->value[0]!=0xFFu))
        {
            hasn1_ber_status_t status=hasn1_ber_state_noncanonical(state);
            if(status!=HASN1_BER_OK)
            {
                return status;
            }
        }
        return HASN1_BER_OK;
    case HASN1_BER_TYPE_TAG_INTEGER:
    case HASN1_BER_TYPE_TAG_ENUMERATED:
        if(constructed)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        if(tlv->value_length==0)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        if(!hasn1_ber_der_integer_minimal(tlv->value,tlv->value_length))
        {
            hasn1_ber_status_t status=hasn1_ber_state_noncanonical(state);
            if(status!=HASN1_BER_OK)
            {
                return status;
            }
        }
        return HASN1_BER_OK;
    case HASN1_BER_TYPE_TAG_NULL:
        if(constructed)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        if(tlv->value_length!=0)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        return HASN1_BER_OK;
    case HASN1_BER_TYPE_TAG_BITSTRING:
        if(constructed)
        {
            hasn1_ber_status_t status=hasn1_ber_state_noncanonical(state);
            if(status!=HASN1_BER_OK)
            {
                return status;
            }
            return HASN1_BER_OK;
        }
        if(tlv->value_length==0)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        {
            uint8_t unused=tlv->value[0];
            if(unused>7u)
            {
                return HASN1_BER_ERROR_MALFORMED;
            }
            if((tlv->value_length==1) && (unused!=0u))
            {
                return HASN1_BER_ERROR_MALFORMED;
            }
            if(unused>0u)
            {
                uint8_t mask=(uint8_t)((1u<<unused)-1u);
                if((tlv->value[tlv->value_length-1]&mask)!=0)
                {
                    return HASN1_BER_ERROR_MALFORMED;
                }
            }
        }
        return HASN1_BER_OK;
    case HASN1_BER_TYPE_TAG_OCTETSTRING:
    case HASN1_BER_TYPE_TAG_UTF8STRING:
    case HASN1_BER_TYPE_TAG_NUMERICSTRING:
    case HASN1_BER_TYPE_TAG_PRINTABLESTRING:
    case HASN1_BER_TYPE_TAG_TELETEXSTRING:
    case HASN1_BER_TYPE_TAG_VIDEOTEXSTRING:
    case HASN1_BER_TYPE_TAG_IA5STRING:
    case HASN1_BER_TYPE_TAG_UTC:
    case HASN1_BER_TYPE_TAG_GENERALIZEDTIME:
    case HASN1_BER_TYPE_TAG_GRAPHICSTRING:
    case HASN1_BER_TYPE_TAG_VISIBLESSTRING:
    case HASN1_BER_TYPE_TAG_GENERALSTRING:
    case HASN1_BER_TYPE_TAG_UNIVERSALSTRING:
    case HASN1_BER_TYPE_TAG_BMPSTRING:
        if(constructed)
        {
            hasn1_ber_status_t status=hasn1_ber_state_noncanonical(state);
            if(status!=HASN1_BER_OK)
            {
                return status;
            }
        }
        return HASN1_BER_OK;
    case HASN1_BER_TYPE_TAG_IDENTIFIER:
    case HASN1_BER_TYPE_TAG_RELATIVE_OID:
        if(constructed)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        if(!hasn1_ber_tag_is_valid_oid_content(tlv->value,tlv->value_length))
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        return HASN1_BER_OK;
    default:
        return HASN1_BER_OK;
    }
}

static hasn1_ber_status_t hasn1_ber_parse_internal(const uint8_t *data,size_t length,size_t depth,hasn1_ber_der_state_t *state,hasn1_ber_tlv_t *tlv,size_t *consumed)
{
    if((data==NULL) || (state==NULL) || (tlv==NULL) || (consumed==NULL))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    memset(tlv,0,sizeof(*tlv));
    *consumed=0;
    if(depth >= state->max_depth)
    {
        return HASN1_BER_ERROR_DEPTH_EXCEEDED;
    }
    if(length==0)
    {
        return HASN1_BER_ERROR_TRUNCATED;
    }
    hasn1_ber_status_t status=hasn1_ber_state_add_element(state);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    bool tag_noncanonical=false;
    size_t type_length=0;
    status=hasn1_ber_tag_parse(data,length,&tlv->type,&type_length,&tag_noncanonical);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    if(tag_noncanonical)
    {
        status=hasn1_ber_state_noncanonical(state);
        if(status!=HASN1_BER_OK)
        {
            return status;
        }
    }
    if(type_length >= length)
    {
        return HASN1_BER_ERROR_TRUNCATED;
    }
    bool length_noncanonical=false;
    bool indefinite=false;
    size_t length_field=0;
    size_t content_length=0;
    status=hasn1_ber_length_parse(data+type_length,length-type_length,&length_field,&content_length,&indefinite,&length_noncanonical);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    if(length_noncanonical)
    {
        status=hasn1_ber_state_noncanonical(state);
        if(status!=HASN1_BER_OK)
        {
            return status;
        }
    }
    size_t header_length=0;
    if(!hasn1_ber_size_add_safe(type_length,length_field,&header_length) || (header_length > length))
    {
        return HASN1_BER_ERROR_TOO_LARGE;
    }
    bool constructed=(hasn1_ber_type_p_c_get(&tlv->type)==HASN1_BER_TYPE_CONSTRUCTED);
    bool check_set_order=(hasn1_ber_type_class_get(&tlv->type)==HASN1_BER_TYPE_CLASS_UNIVERSAL)
                         && (hasn1_ber_type_tag_get(&tlv->type)==HASN1_BER_TYPE_TAG_SET);
    const uint8_t *previous_raw=NULL;
    size_t previous_length=0;
    if(indefinite)
    {
        if(!constructed)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        size_t position=header_length;
        bool end_found=false;
        while(position < length)
        {
            if(((length-position)>=2) && (data[position]==0x00u) && (data[position+1]==0x00u))
            {
                end_found=true;
                break;
            }
            hasn1_ber_tlv_t child;
            size_t child_consumed=0;
            status=hasn1_ber_parse_internal(data+position,length-position,depth+1,state,&child,&child_consumed);
            if(status!=HASN1_BER_OK)
            {
                return status;
            }
            if((child_consumed==0) || (child_consumed > (length-position)))
            {
                return HASN1_BER_ERROR_MALFORMED;
            }
            if(check_set_order && (previous_raw!=NULL))
            {
                if(hasn1_ber_lexicographic_compare(previous_raw,previous_length,child.raw,child.raw_length)>0)
                {
                    status=hasn1_ber_state_noncanonical(state);
                    if(status!=HASN1_BER_OK)
                    {
                        return status;
                    }
                }
            }
            previous_raw=child.raw;
            previous_length=child.raw_length;
            position+=child_consumed;
        }
        if(!end_found)
        {
            return HASN1_BER_ERROR_TRUNCATED;
        }
        size_t raw_length=0;
        if(!hasn1_ber_size_add_safe(position,2,&raw_length) || (raw_length > length))
        {
            return HASN1_BER_ERROR_TRUNCATED;
        }
        tlv->raw=data;
        tlv->raw_length=raw_length;
        tlv->value=data+header_length;
        tlv->value_length=position-header_length;
        tlv->constructed=true;
        tlv->indefinite=true;
        *consumed=raw_length;
    }
    else
    {
        if(content_length > (length-header_length))
        {
            return HASN1_BER_ERROR_TRUNCATED;
        }
        size_t raw_length=0;
        if(!hasn1_ber_size_add_safe(header_length,content_length,&raw_length))
        {
            return HASN1_BER_ERROR_TOO_LARGE;
        }
        const uint8_t *value=data+header_length;
        if(constructed)
        {
            size_t position=0;
            while(position < content_length)
            {
                hasn1_ber_tlv_t child;
                size_t child_consumed=0;
                status=hasn1_ber_parse_internal(value+position,content_length-position,depth+1,state,&child,&child_consumed);
                if(status!=HASN1_BER_OK)
                {
                    return status;
                }
                if((child_consumed==0) || (child_consumed > (content_length-position)))
                {
                    return HASN1_BER_ERROR_MALFORMED;
                }
                if(check_set_order && (previous_raw!=NULL))
                {
                    if(hasn1_ber_lexicographic_compare(previous_raw,previous_length,child.raw,child.raw_length)>0)
                    {
                        status=hasn1_ber_state_noncanonical(state);
                        if(status!=HASN1_BER_OK)
                        {
                            return status;
                        }
                    }
                }
                previous_raw=child.raw;
                previous_length=child.raw_length;
                position+=child_consumed;
            }
        }
        tlv->raw=data;
        tlv->raw_length=raw_length;
        tlv->value=value;
        tlv->value_length=content_length;
        tlv->constructed=constructed;
        tlv->indefinite=false;
        *consumed=raw_length;
    }
    status=hasn1_ber_validate_universal(state,tlv);
    if(status!=HASN1_BER_OK)
    {
        memset(tlv,0,sizeof(*tlv));
        *consumed=0;
        return status;
    }
    return HASN1_BER_OK;
}

hasn1_ber_status_t hasn1_ber_tlv_get(hasn1_ber_tlv_t *tlv,const uint8_t *data,size_t data_length,hasn1_ber_encoding_t encoding,size_t *consumed)
{
    if(tlv!=NULL)
    {
        memset(tlv,0,sizeof(*tlv));
    }
    if(consumed!=NULL)
    {
        *consumed=0;
    }
    if((tlv==NULL) || (data==NULL)
            || ((encoding!=HASN1_BER_ENCODING_DER) && (encoding!=HASN1_BER_ENCODING_BER)))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    if(data_length==0)
    {
        return HASN1_BER_ERROR_TRUNCATED;
    }
    hasn1_ber_der_state_t state;
    memset(&state,0,sizeof(state));
    state.max_depth=(size_t)HASN1_BER_DER_MAX_DEPTH;
    state.max_elements=(size_t)HASN1_BER_DER_MAX_ELEMENTS;
    state.der=(encoding==HASN1_BER_ENCODING_DER);
    size_t parsed_length=0;
    hasn1_ber_status_t status=hasn1_ber_parse_internal(data,data_length,0,&state,tlv,&parsed_length);
    if(status!=HASN1_BER_OK)
    {
        memset(tlv,0,sizeof(*tlv));
        return status;
    }
    tlv->canonical_der=(encoding==HASN1_BER_ENCODING_DER) || !state.noncanonical;
    if(consumed!=NULL)
    {
        *consumed=parsed_length;
    }
    return HASN1_BER_OK;
}

hasn1_ber_status_t hasn1_ber_tlv_validate(const uint8_t *data,size_t data_length,hasn1_ber_encoding_t encoding)
{
    hasn1_ber_tlv_t tlv;
    size_t consumed=0;
    hasn1_ber_status_t status=hasn1_ber_tlv_get(&tlv,data,data_length,encoding,&consumed);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    if(consumed!=data_length)
    {
        return HASN1_BER_ERROR_TRAILING_DATA;
    }
    return HASN1_BER_OK;
}

static hasn1_ber_status_t hasn1_ber_tag_encode_value(uint8_t class_pc,uint64_t tag,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((output==NULL) || (output_length==NULL) || (output_capacity==0))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    *output_length=0;
    if(tag<=30u)
    {
        output[0]=(uint8_t)(class_pc|(uint8_t)tag);
        *output_length=1;
        return HASN1_BER_OK;
    }
    uint8_t groups[10];
    size_t group_count=0;
    uint64_t value=tag;
    while(value>0)
    {
        if(group_count >= sizeof(groups))
        {
            return HASN1_BER_ERROR_TOO_LARGE;
        }
        groups[group_count]=(uint8_t)(value&0x7Fu);
        group_count++;
        value>>=7;
    }
    if((1+group_count) > output_capacity)
    {
        return HASN1_BER_ERROR_BUFFER_TOO_SMALL;
    }
    output[0]=(uint8_t)(class_pc|0x1Fu);
    for(size_t i=0; i<group_count; i++)
    {
        uint8_t current=groups[group_count-1-i];
        if(i+1<group_count)
        {
            current=(uint8_t)(current|0x80u);
        }
        output[1+i]=current;
    }
    *output_length=1+group_count;
    return HASN1_BER_OK;
}

static hasn1_ber_status_t hasn1_ber_tag_canonicalize(const hasn1_ber_type_t *type,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((type==NULL) || (output==NULL) || (output_capacity==0) || (output_length==NULL))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    *output_length=0;
    uint8_t class_pc=(uint8_t)(type->type&0xE0u);
    uint8_t low=(uint8_t)(type->type&0x1Fu);
    uint64_t tag=low;
    if(low==0x1Fu)
    {
        if(type->tag[0]==0x80u)
        {
            return HASN1_BER_ERROR_NONCANONICAL;
        }
        tag=0;
        size_t index=0;
        bool terminated=false;
        while(index<sizeof(type->tag))
        {
            uint8_t current=type->tag[index];
            if(tag > (UINT64_MAX >> 7))
            {
                return HASN1_BER_ERROR_TOO_LARGE;
            }
            tag=(tag<<7)|(uint64_t)(current&0x7Fu);
            index++;
            if((current&0x80u)==0)
            {
                terminated=true;
                break;
            }
        }
        if(!terminated)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        if(tag<31u)
        {
            return HASN1_BER_ERROR_NONCANONICAL;
        }
    }
    if((hasn1_ber_type_class_get(type)==HASN1_BER_TYPE_CLASS_UNIVERSAL) && (tag==0))
    {
        return HASN1_BER_ERROR_MALFORMED;
    }
    return hasn1_ber_tag_encode_value(class_pc,tag,output,output_capacity,output_length);
}

static size_t hasn1_ber_tag_canonical_length(const hasn1_ber_type_t *type)
{
    uint64_t tag=hasn1_ber_type_tag_get(type);
    if(tag<=30u)
    {
        return 1;
    }
    size_t count=0;
    uint64_t value=tag;
    while(value>0)
    {
        count++;
        value>>=7;
    }
    return 1+count;
}

static size_t hasn1_ber_length_canonical_size(size_t length)
{
    if(length < 0x80u)
    {
        return 1;
    }
    size_t bytes=0;
    size_t value=length;
    while(value>0)
    {
        bytes++;
        value>>=8;
    }
    return 1+bytes;
}

static size_t hasn1_ber_length_write_canonical(uint8_t *output,size_t length)
{
    if(length < 0x80u)
    {
        output[0]=(uint8_t)length;
        return 1;
    }
    size_t bytes=0;
    size_t value=length;
    while(value>0)
    {
        bytes++;
        value>>=8;
    }
    output[0]=(uint8_t)(0x80u|bytes);
    for(size_t i=0; i<bytes; i++)
    {
        output[1+i]=(uint8_t)(length >> (8*(bytes-1-i)));
    }
    return 1+bytes;
}

static hasn1_ber_status_t hasn1_ber_validate_der_children(const uint8_t *data,size_t length,size_t depth,hasn1_ber_der_state_t *state,bool check_set_order)
{
    if((data==NULL) && (length!=0))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    size_t position=0;
    const uint8_t *previous_raw=NULL;
    size_t previous_length=0;
    while(position < length)
    {
        hasn1_ber_tlv_t child;
        size_t child_consumed=0;
        hasn1_ber_status_t status=hasn1_ber_parse_internal(data+position,length-position,depth,state,&child,&child_consumed);
        if(status!=HASN1_BER_OK)
        {
            return status;
        }
        if((child_consumed==0) || (child_consumed > (length-position)))
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        if(check_set_order && (previous_raw!=NULL))
        {
            if(hasn1_ber_lexicographic_compare(previous_raw,previous_length,child.raw,child.raw_length)>0)
            {
                return HASN1_BER_ERROR_NONCANONICAL;
            }
        }
        previous_raw=child.raw;
        previous_length=child.raw_length;
        position+=child_consumed;
    }
    return HASN1_BER_OK;
}

static hasn1_ber_status_t hasn1_ber_validate_der_value(const hasn1_ber_type_t *type,const uint8_t *value,size_t value_length)
{
    if(type==NULL)
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    if((value==NULL) && (value_length!=0))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    bool universal=(hasn1_ber_type_class_get(type)==HASN1_BER_TYPE_CLASS_UNIVERSAL);
    uint64_t tag=hasn1_ber_type_tag_get(type);
    bool constructed=(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_CONSTRUCTED);
    if(universal && (tag==0))
    {
        return HASN1_BER_ERROR_MALFORMED;
    }
    if(constructed)
    {
        if(universal)
        {
            if((tag==HASN1_BER_TYPE_TAG_BOOLEAN) || (tag==HASN1_BER_TYPE_TAG_INTEGER)
                    || (tag==HASN1_BER_TYPE_TAG_ENUMERATED) || (tag==HASN1_BER_TYPE_TAG_NULL)
                    || (tag==HASN1_BER_TYPE_TAG_IDENTIFIER) || (tag==HASN1_BER_TYPE_TAG_RELATIVE_OID))
            {
                return HASN1_BER_ERROR_MALFORMED;
            }
            if((tag==HASN1_BER_TYPE_TAG_SEQUENCE) || (tag==HASN1_BER_TYPE_TAG_SET)
                    || (tag==HASN1_BER_TYPE_TAG_EXTERNAL) || (tag==HASN1_BER_TYPE_TAG_EMBEDDED_PDV)
                    || (tag==HASN1_BER_TYPE_TAG_CHARACTER_STRING))
            {
                /* 这些通用类型本身为构造类型 */
            }
            else if(hasn1_ber_tag_is_primitive_string(tag))
            {
                return HASN1_BER_ERROR_NONCANONICAL;
            }
            else
            {
                return HASN1_BER_ERROR_NONCANONICAL;
            }
        }
        hasn1_ber_der_state_t state;
        memset(&state,0,sizeof(state));
        state.max_depth=(size_t)HASN1_BER_DER_MAX_DEPTH;
        state.max_elements=(size_t)HASN1_BER_DER_MAX_ELEMENTS;
        state.der=true;
        state.elements=1;
        bool check_set_order=universal && (tag==HASN1_BER_TYPE_TAG_SET);
        return hasn1_ber_validate_der_children(value,value_length,1,&state,check_set_order);
    }
    if(!universal)
    {
        return HASN1_BER_OK;
    }
    switch(tag)
    {
    case HASN1_BER_TYPE_TAG_SEQUENCE:
    case HASN1_BER_TYPE_TAG_SET:
    case HASN1_BER_TYPE_TAG_EXTERNAL:
    case HASN1_BER_TYPE_TAG_EMBEDDED_PDV:
    case HASN1_BER_TYPE_TAG_CHARACTER_STRING:
        return HASN1_BER_ERROR_MALFORMED;
    case HASN1_BER_TYPE_TAG_BOOLEAN:
        if(value_length!=1)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        if((value[0]!=0x00u) && (value[0]!=0xFFu))
        {
            return HASN1_BER_ERROR_NONCANONICAL;
        }
        return HASN1_BER_OK;
    case HASN1_BER_TYPE_TAG_INTEGER:
    case HASN1_BER_TYPE_TAG_ENUMERATED:
        if(value_length==0)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        if(!hasn1_ber_der_integer_minimal(value,value_length))
        {
            return HASN1_BER_ERROR_NONCANONICAL;
        }
        return HASN1_BER_OK;
    case HASN1_BER_TYPE_TAG_NULL:
        if(value_length!=0)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        return HASN1_BER_OK;
    case HASN1_BER_TYPE_TAG_BITSTRING:
        if(value_length==0)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        {
            uint8_t unused=value[0];
            if(unused>7u)
            {
                return HASN1_BER_ERROR_MALFORMED;
            }
            if((value_length==1) && (unused!=0u))
            {
                return HASN1_BER_ERROR_MALFORMED;
            }
            if(unused>0u)
            {
                uint8_t mask=(uint8_t)((1u<<unused)-1u);
                if((value[value_length-1]&mask)!=0)
                {
                    return HASN1_BER_ERROR_MALFORMED;
                }
            }
        }
        return HASN1_BER_OK;
    case HASN1_BER_TYPE_TAG_IDENTIFIER:
    case HASN1_BER_TYPE_TAG_RELATIVE_OID:
        if(!hasn1_ber_tag_is_valid_oid_content(value,value_length))
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        return HASN1_BER_OK;
    default:
        return HASN1_BER_OK;
    }
}

hasn1_ber_status_t hasn1_ber_tlv_encode(const hasn1_ber_type_t *type,const uint8_t *value,size_t value_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length!=NULL)
    {
        *output_length=0;
    }
    if((type==NULL) || (output_length==NULL) || ((value==NULL) && (value_length!=0)))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    uint8_t tag_buffer[1+HASN1_BER_TYPE_TAG_MAX_LENGTH];
    size_t tag_length=0;
    hasn1_ber_status_t status=hasn1_ber_tag_canonicalize(type,tag_buffer,sizeof(tag_buffer),&tag_length);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    status=hasn1_ber_validate_der_value(type,value,value_length);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    size_t length_field_size=hasn1_ber_length_canonical_size(value_length);
    size_t header_length=0;
    size_t total_length=0;
    if(!hasn1_ber_size_add_safe(tag_length,length_field_size,&header_length)
            || !hasn1_ber_size_add_safe(header_length,value_length,&total_length))
    {
        return HASN1_BER_ERROR_TOO_LARGE;
    }
    *output_length=total_length;
    if(output==NULL)
    {
        return HASN1_BER_OK;
    }
    if(output_capacity < total_length)
    {
        return HASN1_BER_ERROR_BUFFER_TOO_SMALL;
    }
    memcpy(output,tag_buffer,tag_length);
    size_t written=hasn1_ber_length_write_canonical(output+tag_length,value_length);
    if(written!=length_field_size)
    {
        memset(output,0,total_length);
        *output_length=0;
        return HASN1_BER_ERROR_MALFORMED;
    }
    if(value_length>0)
    {
        memcpy(output+tag_length+written,value,value_length);
    }
    return HASN1_BER_OK;
}

static hasn1_ber_status_t hasn1_ber_scan_tlv(const uint8_t *data,size_t length,size_t depth,hasn1_ber_tlv_t *tlv)
{
    if((data==NULL) || (tlv==NULL))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    memset(tlv,0,sizeof(*tlv));
    if(depth >= (size_t)HASN1_BER_DER_MAX_DEPTH)
    {
        return HASN1_BER_ERROR_DEPTH_EXCEEDED;
    }
    if(length==0)
    {
        return HASN1_BER_ERROR_TRUNCATED;
    }
    bool ignored_noncanonical=false;
    size_t type_length=0;
    hasn1_ber_status_t status=hasn1_ber_tag_parse(data,length,&tlv->type,&type_length,&ignored_noncanonical);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    if(type_length >= length)
    {
        return HASN1_BER_ERROR_TRUNCATED;
    }
    size_t length_field=0;
    size_t content_length=0;
    bool indefinite=false;
    status=hasn1_ber_length_parse(data+type_length,length-type_length,&length_field,&content_length,&indefinite,&ignored_noncanonical);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    size_t header_length=0;
    if(!hasn1_ber_size_add_safe(type_length,length_field,&header_length) || (header_length > length))
    {
        return HASN1_BER_ERROR_TOO_LARGE;
    }
    bool constructed=(hasn1_ber_type_p_c_get(&tlv->type)==HASN1_BER_TYPE_CONSTRUCTED);
    if(indefinite)
    {
        if(!constructed)
        {
            return HASN1_BER_ERROR_MALFORMED;
        }
        size_t position=header_length;
        bool end_found=false;
        while(position < length)
        {
            if(((length-position)>=2) && (data[position]==0x00u) && (data[position+1]==0x00u))
            {
                end_found=true;
                break;
            }
            hasn1_ber_tlv_t child;
            status=hasn1_ber_scan_tlv(data+position,length-position,depth+1,&child);
            if(status!=HASN1_BER_OK)
            {
                return status;
            }
            if((child.raw_length==0) || (child.raw_length > (length-position)))
            {
                return HASN1_BER_ERROR_MALFORMED;
            }
            position+=child.raw_length;
        }
        if(!end_found)
        {
            return HASN1_BER_ERROR_TRUNCATED;
        }
        size_t raw_length=0;
        if(!hasn1_ber_size_add_safe(position,2,&raw_length) || (raw_length > length))
        {
            return HASN1_BER_ERROR_TRUNCATED;
        }
        tlv->raw=data;
        tlv->raw_length=raw_length;
        tlv->value=data+header_length;
        tlv->value_length=position-header_length;
        tlv->constructed=true;
        tlv->indefinite=true;
        return HASN1_BER_OK;
    }
    if(content_length > (length-header_length))
    {
        return HASN1_BER_ERROR_TRUNCATED;
    }
    size_t raw_length=0;
    if(!hasn1_ber_size_add_safe(header_length,content_length,&raw_length))
    {
        return HASN1_BER_ERROR_TOO_LARGE;
    }
    tlv->raw=data;
    tlv->raw_length=raw_length;
    tlv->value=data+header_length;
    tlv->value_length=content_length;
    tlv->constructed=constructed;
    tlv->indefinite=false;
    return HASN1_BER_OK;
}

static bool hasn1_ber_is_constructed_string_tag(uint64_t tag)
{
    if(tag==HASN1_BER_TYPE_TAG_BITSTRING)
    {
        return true;
    }
    return hasn1_ber_tag_is_primitive_string(tag);
}

static hasn1_ber_status_t hasn1_ber_normalize_compare_tlv(const uint8_t *left,size_t left_length,size_t left_depth,const uint8_t *right,size_t right_length,size_t right_depth,int *comparison);

static hasn1_ber_status_t hasn1_ber_normalize_size_tlv_internal(const uint8_t *data,size_t length,size_t depth,size_t *out_size,size_t *out_content_size,bool check_set_order)
{
    if((out_size==NULL) || (data==NULL))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    *out_size=0;
    if(out_content_size!=NULL)
    {
        *out_content_size=0;
    }
    hasn1_ber_tlv_t tlv;
    hasn1_ber_status_t status=hasn1_ber_scan_tlv(data,length,depth,&tlv);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    bool universal=(hasn1_ber_type_class_get(&tlv.type)==HASN1_BER_TYPE_CLASS_UNIVERSAL);
    uint64_t tag=hasn1_ber_type_tag_get(&tlv.type);
    if(universal && tlv.constructed && hasn1_ber_is_constructed_string_tag(tag))
    {
        return HASN1_BER_ERROR_UNSUPPORTED;
    }
    size_t content_size=0;
    if(tlv.constructed)
    {
        bool check_children_order=check_set_order && universal && (tag==HASN1_BER_TYPE_TAG_SET);
        const uint8_t *previous_raw=NULL;
        size_t previous_length=0;
        size_t position=0;
        while(position < tlv.value_length)
        {
            hasn1_ber_tlv_t child;
            status=hasn1_ber_scan_tlv(tlv.value+position,tlv.value_length-position,depth+1,&child);
            if(status!=HASN1_BER_OK)
            {
                return status;
            }
            if((child.raw_length==0) || (child.raw_length > (tlv.value_length-position)))
            {
                return HASN1_BER_ERROR_MALFORMED;
            }
            size_t child_size=0;
            status=hasn1_ber_normalize_size_tlv_internal(child.raw,child.raw_length,depth+1,&child_size,NULL,check_set_order);
            if(status!=HASN1_BER_OK)
            {
                return status;
            }
            if(check_children_order && (previous_raw!=NULL))
            {
                int comparison=0;
                status=hasn1_ber_normalize_compare_tlv(previous_raw,previous_length,depth+1,child.raw,child.raw_length,depth+1,&comparison);
                if(status!=HASN1_BER_OK)
                {
                    return status;
                }
                if(comparison>0)
                {
                    return HASN1_BER_ERROR_UNSUPPORTED;
                }
            }
            previous_raw=child.raw;
            previous_length=child.raw_length;
            if(!hasn1_ber_size_add_safe(content_size,child_size,&content_size))
            {
                return HASN1_BER_ERROR_TOO_LARGE;
            }
            position+=child.raw_length;
        }
    }
    else if(universal && (tag==HASN1_BER_TYPE_TAG_BOOLEAN))
    {
        content_size=1;
    }
    else if(universal && ((tag==HASN1_BER_TYPE_TAG_INTEGER) || (tag==HASN1_BER_TYPE_TAG_ENUMERATED)))
    {
        size_t offset=hasn1_ber_der_integer_normalized_offset(tlv.value,tlv.value_length);
        content_size=tlv.value_length-offset;
    }
    else
    {
        content_size=tlv.value_length;
    }
    size_t tag_length=hasn1_ber_tag_canonical_length(&tlv.type);
    size_t length_size=hasn1_ber_length_canonical_size(content_size);
    size_t header_size=0;
    size_t total_size=0;
    if(!hasn1_ber_size_add_safe(tag_length,length_size,&header_size)
            || !hasn1_ber_size_add_safe(header_size,content_size,&total_size))
    {
        return HASN1_BER_ERROR_TOO_LARGE;
    }
    *out_size=total_size;
    if(out_content_size!=NULL)
    {
        *out_content_size=content_size;
    }
    return HASN1_BER_OK;
}

static hasn1_ber_status_t hasn1_ber_normalize_size_tlv(const uint8_t *data,size_t length,size_t depth,size_t *out_size,size_t *out_content_size)
{
    return hasn1_ber_normalize_size_tlv_internal(data,length,depth,out_size,out_content_size,true);
}

static hasn1_ber_status_t hasn1_ber_normalize_compare_tlv(const uint8_t *left,size_t left_length,size_t left_depth,const uint8_t *right,size_t right_length,size_t right_depth,int *comparison)
{
    if((left==NULL) || (right==NULL) || (comparison==NULL))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    *comparison=0;
    hasn1_ber_tlv_t left_tlv;
    hasn1_ber_tlv_t right_tlv;
    hasn1_ber_status_t status=hasn1_ber_scan_tlv(left,left_length,left_depth,&left_tlv);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    status=hasn1_ber_scan_tlv(right,right_length,right_depth,&right_tlv);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    uint8_t left_tag[1+HASN1_BER_TYPE_TAG_MAX_LENGTH];
    uint8_t right_tag[1+HASN1_BER_TYPE_TAG_MAX_LENGTH];
    size_t left_tag_length=0;
    size_t right_tag_length=0;
    status=hasn1_ber_tag_encode_value((uint8_t)(left_tlv.type.type&0xE0u),hasn1_ber_type_tag_get(&left_tlv.type),left_tag,sizeof(left_tag),&left_tag_length);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    status=hasn1_ber_tag_encode_value((uint8_t)(right_tlv.type.type&0xE0u),hasn1_ber_type_tag_get(&right_tlv.type),right_tag,sizeof(right_tag),&right_tag_length);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    int result=hasn1_ber_lexicographic_compare(left_tag,left_tag_length,right_tag,right_tag_length);
    if(result!=0)
    {
        *comparison=result;
        return HASN1_BER_OK;
    }
    size_t left_size=0;
    size_t right_size=0;
    size_t left_content_size=0;
    size_t right_content_size=0;
    status=hasn1_ber_normalize_size_tlv_internal(left,left_length,left_depth,&left_size,&left_content_size,false);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    status=hasn1_ber_normalize_size_tlv_internal(right,right_length,right_depth,&right_size,&right_content_size,false);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    uint8_t left_length_bytes[16];
    uint8_t right_length_bytes[16];
    size_t left_length_size=hasn1_ber_length_write_canonical(left_length_bytes,left_content_size);
    size_t right_length_size=hasn1_ber_length_write_canonical(right_length_bytes,right_content_size);
    result=hasn1_ber_lexicographic_compare(left_length_bytes,left_length_size,right_length_bytes,right_length_size);
    if(result!=0)
    {
        *comparison=result;
        return HASN1_BER_OK;
    }
    bool universal=(hasn1_ber_type_class_get(&left_tlv.type)==HASN1_BER_TYPE_CLASS_UNIVERSAL);
    uint64_t tag=hasn1_ber_type_tag_get(&left_tlv.type);
    if(left_tlv.constructed)
    {
        size_t left_position=0;
        size_t right_position=0;
        while((left_position<left_tlv.value_length) && (right_position<right_tlv.value_length))
        {
            hasn1_ber_tlv_t left_child;
            hasn1_ber_tlv_t right_child;
            status=hasn1_ber_scan_tlv(left_tlv.value+left_position,left_tlv.value_length-left_position,left_depth+1,&left_child);
            if(status!=HASN1_BER_OK)
            {
                return status;
            }
            status=hasn1_ber_scan_tlv(right_tlv.value+right_position,right_tlv.value_length-right_position,right_depth+1,&right_child);
            if(status!=HASN1_BER_OK)
            {
                return status;
            }
            if((left_child.raw_length==0) || (left_child.raw_length>(left_tlv.value_length-left_position))
                    || (right_child.raw_length==0) || (right_child.raw_length>(right_tlv.value_length-right_position)))
            {
                return HASN1_BER_ERROR_MALFORMED;
            }
            int child_result=0;
            status=hasn1_ber_normalize_compare_tlv(left_child.raw,left_child.raw_length,left_depth+1,right_child.raw,right_child.raw_length,right_depth+1,&child_result);
            if(status!=HASN1_BER_OK)
            {
                return status;
            }
            if(child_result!=0)
            {
                *comparison=child_result;
                return HASN1_BER_OK;
            }
            left_position+=left_child.raw_length;
            right_position+=right_child.raw_length;
        }
        if(left_position<left_tlv.value_length)
        {
            *comparison=1;
        }
        else if(right_position<right_tlv.value_length)
        {
            *comparison=-1;
        }
        return HASN1_BER_OK;
    }
    if(universal && (tag==HASN1_BER_TYPE_TAG_BOOLEAN))
    {
        uint8_t left_value=((left_tlv.value_length>0) && (left_tlv.value[0]!=0x00u))?0xFFu:0x00u;
        uint8_t right_value=((right_tlv.value_length>0) && (right_tlv.value[0]!=0x00u))?0xFFu:0x00u;
        *comparison=(left_value<right_value)?-1:((left_value>right_value)?1:0);
        return HASN1_BER_OK;
    }
    if(universal && ((tag==HASN1_BER_TYPE_TAG_INTEGER) || (tag==HASN1_BER_TYPE_TAG_ENUMERATED)))
    {
        size_t left_offset=hasn1_ber_der_integer_normalized_offset(left_tlv.value,left_tlv.value_length);
        size_t right_offset=hasn1_ber_der_integer_normalized_offset(right_tlv.value,right_tlv.value_length);
        *comparison=hasn1_ber_lexicographic_compare(left_tlv.value+left_offset,left_tlv.value_length-left_offset,right_tlv.value+right_offset,right_tlv.value_length-right_offset);
        return HASN1_BER_OK;
    }
    *comparison=hasn1_ber_lexicographic_compare(left_tlv.value,left_tlv.value_length,right_tlv.value,right_tlv.value_length);
    return HASN1_BER_OK;
}

static hasn1_ber_status_t hasn1_ber_normalize_emit_tlv(const uint8_t *data,size_t length,size_t depth,uint8_t *output,size_t output_capacity,size_t *position)
{
    if((data==NULL) || (output==NULL) || (position==NULL))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    hasn1_ber_tlv_t tlv;
    hasn1_ber_status_t status=hasn1_ber_scan_tlv(data,length,depth,&tlv);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    bool universal=(hasn1_ber_type_class_get(&tlv.type)==HASN1_BER_TYPE_CLASS_UNIVERSAL);
    uint64_t tag=hasn1_ber_type_tag_get(&tlv.type);
    size_t content_size=0;
    size_t ignored_size=0;
    status=hasn1_ber_normalize_size_tlv(data,length,depth,&ignored_size,&content_size);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    size_t tag_length=hasn1_ber_tag_canonical_length(&tlv.type);
    size_t length_size=hasn1_ber_length_canonical_size(content_size);
    size_t header_size=0;
    size_t total_size=0;
    if(!hasn1_ber_size_add_safe(tag_length,length_size,&header_size)
            || !hasn1_ber_size_add_safe(header_size,content_size,&total_size))
    {
        return HASN1_BER_ERROR_TOO_LARGE;
    }
    if((*position > output_capacity) || (total_size > (output_capacity-*position)))
    {
        return HASN1_BER_ERROR_BUFFER_TOO_SMALL;
    }
    uint8_t class_pc=(uint8_t)(tlv.type.type&0xE0u);
    size_t written_tag=0;
    status=hasn1_ber_tag_encode_value(class_pc,tag,output+*position,output_capacity-*position,&written_tag);
    if((status!=HASN1_BER_OK) || (written_tag!=tag_length))
    {
        return (status!=HASN1_BER_OK)?status:HASN1_BER_ERROR_MALFORMED;
    }
    size_t written_length=hasn1_ber_length_write_canonical(output+*position+written_tag,content_size);
    if(written_length!=length_size)
    {
        return HASN1_BER_ERROR_MALFORMED;
    }
    *position+=header_size;
    if(tlv.constructed)
    {
        size_t source_position=0;
        while(source_position < tlv.value_length)
        {
            hasn1_ber_tlv_t child;
            status=hasn1_ber_scan_tlv(tlv.value+source_position,tlv.value_length-source_position,depth+1,&child);
            if(status!=HASN1_BER_OK)
            {
                return status;
            }
            if((child.raw_length==0) || (child.raw_length > (tlv.value_length-source_position)))
            {
                return HASN1_BER_ERROR_MALFORMED;
            }
            status=hasn1_ber_normalize_emit_tlv(child.raw,child.raw_length,depth+1,output,output_capacity,position);
            if(status!=HASN1_BER_OK)
            {
                return status;
            }
            source_position+=child.raw_length;
        }
    }
    else if(universal && (tag==HASN1_BER_TYPE_TAG_BOOLEAN))
    {
        output[*position]=(tlv.value[0]==0x00u)?0x00u:0xFFu;
        *position+=1;
    }
    else if(universal && ((tag==HASN1_BER_TYPE_TAG_INTEGER) || (tag==HASN1_BER_TYPE_TAG_ENUMERATED)))
    {
        size_t offset=hasn1_ber_der_integer_normalized_offset(tlv.value,tlv.value_length);
        memcpy(output+*position,tlv.value+offset,content_size);
        *position+=content_size;
    }
    else
    {
        if(content_size>0)
        {
            memcpy(output+*position,tlv.value,content_size);
        }
        *position+=content_size;
    }
    return HASN1_BER_OK;
}

hasn1_ber_status_t hasn1_ber_tlv_normalize(const uint8_t *data,size_t data_length,uint8_t *output,size_t output_capacity,size_t *output_length,bool *was_canonical)
{
    if(output_length!=NULL)
    {
        *output_length=0;
    }
    if(was_canonical!=NULL)
    {
        *was_canonical=false;
    }
    if((output_length==NULL) || (data==NULL))
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    if(data_length==0)
    {
        return HASN1_BER_ERROR_TRUNCATED;
    }
    hasn1_ber_der_state_t state;
    memset(&state,0,sizeof(state));
    state.max_depth=(size_t)HASN1_BER_DER_MAX_DEPTH;
    state.max_elements=(size_t)HASN1_BER_DER_MAX_ELEMENTS;
    state.der=false;
    hasn1_ber_tlv_t tlv;
    size_t consumed=0;
    hasn1_ber_status_t status=hasn1_ber_parse_internal(data,data_length,0,&state,&tlv,&consumed);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    if(consumed!=data_length)
    {
        return HASN1_BER_ERROR_TRAILING_DATA;
    }
    bool input_canonical=!state.noncanonical;
    size_t normalized_length=0;
    status=hasn1_ber_normalize_size_tlv(data,data_length,0,&normalized_length,NULL);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    *output_length=normalized_length;
    if(output==NULL)
    {
        if(was_canonical!=NULL)
        {
            *was_canonical=input_canonical;
        }
        return HASN1_BER_OK;
    }
    if(output_capacity < normalized_length)
    {
        return HASN1_BER_ERROR_BUFFER_TOO_SMALL;
    }
    size_t position=0;
    status=hasn1_ber_normalize_emit_tlv(data,data_length,0,output,output_capacity,&position);
    if((status!=HASN1_BER_OK) || (position!=normalized_length))
    {
        if(normalized_length>0)
        {
            memset(output,0,normalized_length);
        }
        *output_length=0;
        return (status!=HASN1_BER_OK)?status:HASN1_BER_ERROR_MALFORMED;
    }
    if(was_canonical!=NULL)
    {
        *was_canonical=input_canonical && (normalized_length==data_length)
                        && (memcmp(data,output,normalized_length)==0);
    }
    return HASN1_BER_OK;
}

static void hasn1_ber_boolean_clear(hasn1_ber_boolean_t *boolean)
{
    if(boolean!=NULL)
    {
        memset(boolean,0,sizeof(*boolean));
    }
}

hasn1_ber_status_t hasn1_ber_boolean_get(hasn1_ber_boolean_t *boolean,const uint8_t *data,size_t data_length,hasn1_ber_encoding_t encoding,size_t *consumed)
{
    if(boolean!=NULL)
    {
        hasn1_ber_boolean_clear(boolean);
    }
    if(consumed!=NULL)
    {
        *consumed=0;
    }
    if(boolean==NULL)
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    size_t tlv_consumed=0;
    hasn1_ber_tlv_t tlv;
    hasn1_ber_status_t status=hasn1_ber_tlv_get(&tlv,data,data_length,encoding,&tlv_consumed);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    if((hasn1_ber_type_class_get(&tlv.type)!=HASN1_BER_TYPE_CLASS_UNIVERSAL)
            || (hasn1_ber_type_tag_get(&tlv.type)!=HASN1_BER_TYPE_TAG_BOOLEAN)
            || (hasn1_ber_type_p_c_get(&tlv.type)!=HASN1_BER_TYPE_PRIMITIVE)
            || (tlv.value_length!=1))
    {
        return HASN1_BER_ERROR_UNEXPECTED_TAG;
    }
    boolean->tlv=tlv;
    boolean->value=(tlv.value[0]!=0x00u);
    if(consumed!=NULL)
    {
        *consumed=tlv_consumed;
    }
    return HASN1_BER_OK;
}

hasn1_ber_status_t hasn1_ber_boolean_parse(hasn1_ber_boolean_t *boolean,const uint8_t *data,size_t data_length,hasn1_ber_encoding_t encoding)
{
    if(boolean!=NULL)
    {
        hasn1_ber_boolean_clear(boolean);
    }
    if(boolean==NULL)
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    size_t consumed=0;
    hasn1_ber_status_t status=hasn1_ber_boolean_get(boolean,data,data_length,encoding,&consumed);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    if(consumed!=data_length)
    {
        hasn1_ber_boolean_clear(boolean);
        return HASN1_BER_ERROR_TRAILING_DATA;
    }
    return HASN1_BER_OK;
}

hasn1_ber_status_t hasn1_ber_boolean_encode(bool value,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length==NULL)
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    *output_length=3;
    if(output==NULL)
    {
        return HASN1_BER_OK;
    }
    if(output_capacity < 3)
    {
        return HASN1_BER_ERROR_BUFFER_TOO_SMALL;
    }
    output[0]=(uint8_t)((unsigned)HASN1_BER_TYPE_CLASS_UNIVERSAL|(unsigned)HASN1_BER_TYPE_PRIMITIVE|(unsigned)HASN1_BER_TYPE_TAG_BOOLEAN);
    output[1]=1;
    output[2]=(value)?0xFFu:0x00u;
    return HASN1_BER_OK;
}

hasn1_ber_status_t hasn1_ber_boolean_reencode(const hasn1_ber_boolean_t *boolean,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((boolean==NULL) || (output_length==NULL))
    {
        if(output_length!=NULL)
        {
            *output_length=0;
        }
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    if((hasn1_ber_type_class_get(&boolean->tlv.type)!=HASN1_BER_TYPE_CLASS_UNIVERSAL)
            || (hasn1_ber_type_tag_get(&boolean->tlv.type)!=HASN1_BER_TYPE_TAG_BOOLEAN))
    {
        *output_length=0;
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    return hasn1_ber_boolean_encode(boolean->value,output,output_capacity,output_length);
}

hasn1_ber_status_t hasn1_ber_boolean_normalize(const uint8_t *data,size_t data_length,hasn1_ber_encoding_t encoding,uint8_t *output,size_t output_capacity,size_t *output_length,bool *value)
{
    if(output_length!=NULL)
    {
        *output_length=0;
    }
    if(value!=NULL)
    {
        *value=false;
    }
    if(output_length==NULL)
    {
        return HASN1_BER_ERROR_INVALID_ARGUMENT;
    }
    hasn1_ber_boolean_t boolean;
    hasn1_ber_status_t status=hasn1_ber_boolean_parse(&boolean,data,data_length,encoding);
    if(status!=HASN1_BER_OK)
    {
        return status;
    }
    status=hasn1_ber_boolean_reencode(&boolean,output,output_capacity,output_length);
    if(status!=HASN1_BER_OK)
    {
        if((status!=HASN1_BER_ERROR_BUFFER_TOO_SMALL) && (output_length!=NULL))
        {
            *output_length=0;
        }
        return status;
    }
    if(value!=NULL)
    {
        *value=boolean.value;
    }
    return HASN1_BER_OK;
}
