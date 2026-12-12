/***************************************************************
 * Name:      hbase64.c
 * Purpose:   声明base64实现，参考RFC2045～RFC2049。
 * Author:    HYH (hyhsystem.cn)
 * Created:   2024-09-02
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hbase64.h"
static uint8_t hbase64_get_value_by_encoding(char encoding)
{
    if(encoding >= 'A' && encoding <= 'Z')
    {
        return 0+encoding-'A';
    }
    if(encoding >= 'a' && encoding <= 'z')
    {
        return 26+encoding-'a';
    }
    if(encoding >= '0' && encoding <= '9')
    {
        return 52+encoding-'0';
    }
    if(encoding == '+')
    {
        return 62;
    }
    if(encoding == '/')
    {
        return 63;
    }
    return 0;
}

static char hbase64_get_encoding_by_value(uint8_t value)
{
    if(value < 26)
    {
        return 'A'+value;
    }
    if(value < 52)
    {
        return 'a'+value-26;
    }
    if(value < 62)
    {
        return '0'+value-52;
    }
    if(value == 62)
    {
        return '+';
    }
    if(value == 63)
    {
        return '/';
    }
    return '=';
}

/** \brief 单次解码
 *
 * \param value uint8_t* 待解码数据的缓冲区
 * \param value_length size_t 待解码数据的缓冲区长度
 * \param encoding const char* 编码数据缓冲区
 * \param encoding_length size_t 解码数据的缓冲区长度
 * \return size_t 已解码长度
 */
static size_t hbase64_single_decode(uint8_t *value,size_t value_length,const char *encoding,size_t encoding_length)
{
    (void)encoding_length;
    size_t len=3;
    if(encoding[3]=='=')
    {
        len=2;
        if(encoding[2]=='=')
        {
            len=1;
        }
    }
    if(value==NULL)
    {
        return len;
    }
    if(value_length<len)
    {
        return 0;
    }
    value[0]=(hbase64_get_value_by_encoding(encoding[0])<<2)|(hbase64_get_value_by_encoding(encoding[1])>>4);
    if(len>1)
    {
        value[1]=(hbase64_get_value_by_encoding(encoding[1])<<4)|(hbase64_get_value_by_encoding(encoding[2])>>2);
    }
    if(len>2)
    {
        value[2]=(hbase64_get_value_by_encoding(encoding[2])<<6)|(hbase64_get_value_by_encoding(encoding[3]));
    }
    return len;
}

/** \brief 单次编码
 *
 * \param encoding char* 编码数据缓冲区
 * \param encoding_length size_t 编码数据缓冲区长度
 * \param uint8_t*value const 待编码数据缓冲区
 * \param value_length size_t 待编码数据缓冲区长长度
 * \return size_t 已编码长度
 *
 */
static size_t hbase64_single_encode(char *encoding,size_t encoding_length,const uint8_t*value,size_t value_length)
{
    (void)encoding_length;
    size_t len=4;
    if(value_length > 0)
    {
        encoding[0]=hbase64_get_encoding_by_value(value[0]>>2);
        if(value_length > 1)
        {
            encoding[1]=hbase64_get_encoding_by_value(((value[0]&0x3)<<4)|(value[1]>>4));
            if(value_length>2)
            {
                encoding[2]=hbase64_get_encoding_by_value(((value[1]&0xF)<<2)|(value[2]>>6));
                encoding[3]=hbase64_get_encoding_by_value((value[2]&0x3F));
            }
            else
            {
                encoding[2]=hbase64_get_encoding_by_value((value[1]&0xF)<<2);
                encoding[3]='=';
            }
        }
        else
        {
            encoding[1]=hbase64_get_encoding_by_value((value[0]&0x3)<<4);
            encoding[2]='=';
            encoding[3]='=';
        }
    }
    return len;
}



size_t hbase64_decode(uint8_t *value,size_t value_length,const char *encoding,size_t encoding_length)
{
    if(encoding==NULL || encoding_length==0)
    {
        return 0;
    }

    size_t len=0;
    char encoding_buffer[5]= {0};
    size_t encoding_index=0;
    while(encoding_index < encoding_length)
    {
        memset(encoding_buffer,0,sizeof(encoding_buffer));
        size_t j=0;
        for(j=0; j < 4 ; j++)
        {
            while(encoding_index < encoding_length
                    && (encoding[encoding_index]=='\r' || encoding[encoding_index]=='\n' || encoding[encoding_index]==' '))
            {
                /*
                * 跳过回车换行符、空格
                */
                encoding_index++;
            }
            if(encoding_index >= encoding_length)
            {
                break;
            }
            encoding_buffer[j]=encoding[encoding_index++];
        }
        if(j<4)
        {
            break;
        }
        size_t single_decode_length=0;
        size_t required_length=3;
        if(encoding_buffer[3]=='=')
        {
            required_length=2;
            if(encoding_buffer[2]=='=')
            {
                required_length=1;
            }
        }
        if(value==NULL)
        {
            single_decode_length=hbase64_single_decode(NULL,0,encoding_buffer,j);
        }
        else
        {
            if(value_length-len<required_length)
            {
                /*
                 * 剩余缓冲区容量不足，停止解码并返回已写入长度
                 */
                break;
            }
            single_decode_length=hbase64_single_decode(value+len,value_length-len,encoding_buffer,j);
            if(single_decode_length==0)
            {
                break;
            }
        }
        len+=single_decode_length;
        if(single_decode_length < 3)
        {
            break;
        }
    }

    return len;
}

static bool hbase64_is_whitespace(char encoding)
{
    return (encoding==' ') || (encoding=='\t') || (encoding=='\r') || (encoding=='\n');
}

static bool hbase64_strict_get_value(char encoding,unsigned int flags,uint8_t *value)
{
    if(encoding >= 'A' && encoding <= 'Z')
    {
        *value=(uint8_t)(encoding-'A');
        return true;
    }
    if(encoding >= 'a' && encoding <= 'z')
    {
        *value=(uint8_t)(26+encoding-'a');
        return true;
    }
    if(encoding >= '0' && encoding <= '9')
    {
        *value=(uint8_t)(52+encoding-'0');
        return true;
    }
    if((flags & HBASE64_DECODE_FLAG_URL_SAFE)!=0)
    {
        if(encoding=='-')
        {
            *value=62;
            return true;
        }
        if(encoding=='_')
        {
            *value=63;
            return true;
        }
    }
    else
    {
        if(encoding=='+')
        {
            *value=62;
            return true;
        }
        if(encoding=='/')
        {
            *value=63;
            return true;
        }
    }
    return false;
}

hbase64_decode_status_t hbase64_decode_ex(uint8_t *value,size_t value_length,const char *encoding,size_t encoding_length,unsigned int flags,size_t *decoded_length)
{
    if(decoded_length!=NULL)
    {
        *decoded_length=0;
    }
    if(((encoding==NULL) && (encoding_length!=0))
            || ((flags & ~(HBASE64_DECODE_FLAG_ALLOW_WHITESPACE|HBASE64_DECODE_FLAG_URL_SAFE))!=0))
    {
        return HBASE64_DECODE_STATUS_INVALID;
    }
    uint8_t quantum[4];
    size_t quantum_length=0;
    size_t padding_length=0;
    bool padded=false;
    size_t required_length=0;
    for(size_t i=0; i<encoding_length; i++)
    {
        char current=encoding[i];
        if(((flags & HBASE64_DECODE_FLAG_ALLOW_WHITESPACE)!=0) && hbase64_is_whitespace(current))
        {
            continue;
        }
        if(current=='=')
        {
            if(padded)
            {
                padding_length++;
                if(padding_length>2)
                {
                    return HBASE64_DECODE_STATUS_INVALID;
                }
                continue;
            }
            if(quantum_length<2)
            {
                return HBASE64_DECODE_STATUS_INVALID;
            }
            padded=true;
            padding_length=1;
            continue;
        }
        if(padded)
        {
            return HBASE64_DECODE_STATUS_INVALID;
        }
        uint8_t current_value=0;
        if(!hbase64_strict_get_value(current,flags,&current_value))
        {
            return HBASE64_DECODE_STATUS_INVALID;
        }
        if(quantum_length==4)
        {
            required_length+=3;
            quantum_length=0;
        }
        quantum[quantum_length++]=current_value;
    }
    if(padded)
    {
        if((quantum_length==2) && (padding_length==2))
        {
            /* 2个字符加2个填充，合法 */
        }
        else if((quantum_length==3) && (padding_length==1))
        {
            /* 3个字符加1个填充，合法 */
        }
        else
        {
            return HBASE64_DECODE_STATUS_INVALID;
        }
    }
    if(quantum_length==1)
    {
        return HBASE64_DECODE_STATUS_INVALID;
    }
    else if(quantum_length==2)
    {
        if((quantum[1]&0x0F)!=0)
        {
            return HBASE64_DECODE_STATUS_INVALID;
        }
        required_length+=1;
    }
    else if(quantum_length==3)
    {
        if((quantum[2]&0x03)!=0)
        {
            return HBASE64_DECODE_STATUS_INVALID;
        }
        required_length+=2;
    }
    else if(quantum_length==4)
    {
        required_length+=3;
    }
    if(decoded_length!=NULL)
    {
        *decoded_length=required_length;
    }
    if((value==NULL) || (required_length==0))
    {
        return HBASE64_DECODE_STATUS_OK;
    }
    if(value_length<required_length)
    {
        return HBASE64_DECODE_STATUS_NO_SPACE;
    }
    size_t output_length=0;
    quantum_length=0;
    for(size_t i=0; i<encoding_length; i++)
    {
        char current=encoding[i];
        if(((flags & HBASE64_DECODE_FLAG_ALLOW_WHITESPACE)!=0) && hbase64_is_whitespace(current))
        {
            continue;
        }
        if(current=='=')
        {
            break;
        }
        uint8_t current_value=0;
        (void)hbase64_strict_get_value(current,flags,&current_value);
        quantum[quantum_length++]=current_value;
        if(quantum_length==4)
        {
            value[output_length++]=(uint8_t)((quantum[0]<<2)|(quantum[1]>>4));
            value[output_length++]=(uint8_t)((quantum[1]<<4)|(quantum[2]>>2));
            value[output_length++]=(uint8_t)((quantum[2]<<6)|quantum[3]);
            quantum_length=0;
        }
    }
    if(quantum_length==2)
    {
        value[output_length++]=(uint8_t)((quantum[0]<<2)|(quantum[1]>>4));
    }
    else if(quantum_length==3)
    {
        value[output_length++]=(uint8_t)((quantum[0]<<2)|(quantum[1]>>4));
        value[output_length++]=(uint8_t)((quantum[1]<<4)|(quantum[2]>>2));
    }
    return HBASE64_DECODE_STATUS_OK;
}



size_t hbase64_encode(char *encoding,size_t encoding_length,const uint8_t*value,size_t value_length)
{
    if(value==NULL || value_length==0)
    {
        return 0;
    }
    size_t max_cnt=value_length/3;
    if(value_length%3!=0)
    {
        max_cnt++;
    }
    size_t cur_cnt=0;
    for(size_t i=0; i<max_cnt; i++)
    {
        if(encoding!=NULL && ((cur_cnt+1)*4 <= encoding_length))
        {
            hbase64_single_encode(&encoding[cur_cnt*4],encoding_length-(cur_cnt*4),&value[cur_cnt*3],value_length-cur_cnt*3);
        }
        cur_cnt++;
    }
    return cur_cnt*4;
}

size_t hbase64_encode_with_null_terminator(char *encoding,size_t encoding_length,const uint8_t*value,size_t value_length)
{
    size_t required=hbase64_encode(NULL,0,value,value_length)+1;//添加'\0'字符长度
    if(encoding==NULL)
    {
        return required;
    }
    if(encoding_length < required)
    {
        return 0;
    }
    hbase64_encode(encoding,encoding_length,value,value_length);
    encoding[required-1]='\0';
    return required;
}

size_t hbase64_get_encoding_length(const char *encoding)
{
    size_t ret=0;
    if(encoding!=NULL)
    {
        while(((*encoding)!='\0') && ((*encoding)!='\n') && ((*encoding)!='\r'))
        {
            encoding++;
            ret++;
        }
    }
    return ret;
}
