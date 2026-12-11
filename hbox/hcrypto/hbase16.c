/***************************************************************
 * Name:      hbase16.c
 * Purpose:   声明base16实现。
 * Author:    HYH (hyhsystem.cn)
 * Created:   2024-04-23
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hbase16.h"

static bool hbase16_is_space(char code)
{
    return (code==' ') || (code=='\t') || (code=='\r') || (code=='\n') || (code=='\v') || (code=='\f');
}

static bool hbase16_is_valid_char(char code)
{
    return (code >= '0' && code <= '9')
           || (code >= 'A' && code <= 'F')
           || (code >= 'a' && code <= 'f');
}

static uint8_t hbase16_decode_single_char(char code)
{
    if(code >= '0' && code <= '9')
    {
        return code-'0'+0;
    }
    if(code >= 'A' && code <= 'F')
    {
        return code-'A'+0xA;
    }
    if(code >= 'a' && code <= 'f')
    {
        return code-'a'+0xa;
    }
    return 0;
}

/** \brief 解析下一个字节
 *
 * \param encoding const char* 待解码数据
 * \param encoding_length size_t 待解码数据长度
 * \param index size_t* 当前解析位置
 * \param value uint8_t* 解析结果，可为NULL
 * \return int 1=解析成功,0=已到末尾,-1=编码非法
 */
static int hbase16_decode_next(const char *encoding,size_t encoding_length,size_t *index,uint8_t *value)
{
    size_t i=*index;
    while(i < encoding_length && hbase16_is_space(encoding[i]))
    {
        i++;
    }
    if(i >= encoding_length)
    {
        *index=i;
        return 0;
    }
    if(encoding[i]=='0' && (i+1) < encoding_length && (encoding[i+1]=='x' || encoding[i+1]=='X'))
    {
        //跳过0x,0X
        i+=2;
    }
    if((encoding_length-i) < 2 || !hbase16_is_valid_char(encoding[i]) || !hbase16_is_valid_char(encoding[i+1]))
    {
        *index=i;
        return -1;
    }
    if(value!=NULL)
    {
        *value=(uint8_t)((hbase16_decode_single_char(encoding[i])<<4)|hbase16_decode_single_char(encoding[i+1]));
    }
    *index=i+2;
    return 1;
}

size_t hbase16_decode(uint8_t *value,size_t value_length,const char *encoding,size_t encoding_length)
{
    if(encoding==NULL || encoding_length==0)
    {
        return 0;
    }
    size_t len=0;
    size_t index=0;
    int ret=0;
    while((ret=hbase16_decode_next(encoding,encoding_length,&index,NULL))==1)
    {
        len++;
    }
    if(ret < 0)
    {
        //存在非法字符或者奇数个字符
        return 0;
    }
    if(value==NULL)
    {
        return len;
    }
    index=0;
    size_t written=0;
    uint8_t byte=0;
    while(hbase16_decode_next(encoding,encoding_length,&index,&byte)==1)
    {
        if(written < value_length)
        {
            value[written]=byte;
        }
        written++;
    }
    return len;
}

static char hbase16_encode_single_char(uint8_t code)
{
    if(code >= 0x10)
    {
        //异常情况不处理，返回空格
        return ' ';
    }
    if(code < 0xA)
    {
        return code-0x0+'0';
    }
    else
    {
        return code-0xA+'A';
    }
}

size_t hbase16_encode(char *encoding,size_t encoding_length,const uint8_t*value,size_t value_length)
{
    if(value==NULL || value_length==0)
    {
        return 0;
    }
    size_t bytes_encode=0;
    for(size_t i=0; i<value_length; i++)
    {
        if(encoding!=NULL)
        {
            if(encoding_length-bytes_encode*2 < 2)
            {
                break;
            }
            encoding[bytes_encode*2+0]=hbase16_encode_single_char((value[i]>>4)&0xF);
            encoding[bytes_encode*2+1]=hbase16_encode_single_char((value[i]>>0)&0xF);
        }
        bytes_encode++;
    }
    return bytes_encode*2;//每个字符编码为2个字符
}

size_t hbase16_encode_with_null_terminator(char *encoding,size_t encoding_length,const uint8_t*value,size_t value_length)
{
    size_t required=hbase16_encode(NULL,0,value,value_length)+1;
    if(encoding==NULL)
    {
        return required;
    }
    if(encoding_length < required)
    {
        return 0;
    }
    hbase16_encode(encoding,encoding_length,value,value_length);
    encoding[required-1]='\0';
    return required;
}
