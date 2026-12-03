/***************************************************************
 * Name:      hx509_hostname.c
 * Purpose:   实现证书主机名校验
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hx509.h"
#include "../../hdefaults.h"
#include "../hasn1.h"

static uint8_t hx509_hostname_lower(uint8_t c)
{
    if((c>='A') && (c<='Z'))
    {
        return c-'A'+'a';
    }
    return c;
}

static bool hx509_hostname_string_equals(const uint8_t *left,size_t left_length,const uint8_t *right,size_t right_length)
{
    if(left_length!=right_length)
    {
        return false;
    }
    for(size_t i=0; i<left_length; i++)
    {
        if(hx509_hostname_lower(left[i])!=hx509_hostname_lower(right[i]))
        {
            return false;
        }
    }
    return true;
}

static bool hx509_hostname_dns_match(const uint8_t *pattern,size_t pattern_length,const char *hostname,size_t hostname_length)
{
    if((pattern_length>2) && (pattern[0]=='*') && (pattern[1]=='.'))
    {
        size_t offset=0;
        while((offset<hostname_length) && (hostname[offset]!='.'))
        {
            offset++;
        }
        if((offset==0) || (offset>=hostname_length))
        {
            return false;
        }
        return hx509_hostname_string_equals(&pattern[2],pattern_length-2,(const uint8_t *)&hostname[offset+1],hostname_length-offset-1);
    }
    return hx509_hostname_string_equals(pattern,pattern_length,(const uint8_t *)hostname,hostname_length);
}

static bool hx509_hostname_parse_ipv4(const char *text,uint8_t address[4])
{
    size_t index=0;
    for(size_t part=0; part<4; part++)
    {
        unsigned int value=0;
        size_t digits=0;
        while((text[index]>='0') && (text[index]<='9'))
        {
            value=value*10+(unsigned int)(text[index]-'0');
            index++;
            digits++;
            if(value>255)
            {
                return false;
            }
        }
        if((digits==0) || (digits>3))
        {
            return false;
        }
        address[part]=(uint8_t)value;
        if(part<3)
        {
            if(text[index]!='.')
            {
                return false;
            }
            index++;
        }
    }
    return text[index]=='\0';
}

static bool hx509_hostname_parse_ipv6(const char *text,uint8_t address[16])
{
    uint16_t groups[8];
    size_t count=0;
    size_t compress=8;
    size_t index=0;
    if(text[0]=='\0')
    {
        return false;
    }
    if((text[0]==':') && (text[1]!=':'))
    {
        return false;
    }
    while(text[index]!='\0')
    {
        if((text[index]==':') && (text[index+1]==':'))
        {
            if(compress!=8)
            {
                return false;
            }
            compress=count;
            index+=2;
            if(text[index]=='\0')
            {
                break;
            }
            continue;
        }
        unsigned int value=0;
        size_t digits=0;
        while(true)
        {
            char c=text[index];
            unsigned int digit=0;
            if((c>='0') && (c<='9'))
            {
                digit=(unsigned int)(c-'0');
            }
            else if((c>='a') && (c<='f'))
            {
                digit=(unsigned int)(c-'a'+10);
            }
            else if((c>='A') && (c<='F'))
            {
                digit=(unsigned int)(c-'A'+10);
            }
            else
            {
                break;
            }
            value=(value<<4)|digit;
            index++;
            digits++;
            if(digits>4)
            {
                return false;
            }
        }
        if(digits==0)
        {
            return false;
        }
        if(count>=8)
        {
            return false;
        }
        groups[count++]=(uint16_t)value;
        if(text[index]==':')
        {
            index++;
            if(text[index]=='\0')
            {
                return false;
            }
        }
        else if(text[index]!='\0')
        {
            return false;
        }
    }
    if(compress==8)
    {
        if(count!=8)
        {
            return false;
        }
    }
    else
    {
        if(count>=8)
        {
            return false;
        }
        size_t tail=count-compress;
        for(size_t i=0; i<tail; i++)
        {
            groups[7-i]=groups[count-1-i];
        }
        for(size_t i=compress; i<(8-tail); i++)
        {
            groups[i]=0;
        }
    }
    for(size_t i=0; i<8; i++)
    {
        address[i*2]=(uint8_t)(groups[i]>>8);
        address[i*2+1]=(uint8_t)(groups[i]&0xFF);
    }
    return true;
}

static bool hx509_hostname_ip_match(const uint8_t *pattern,size_t pattern_length,const char *hostname)
{
    uint8_t address[16];
    size_t length=0;
    if((hostname[0]=='[') && (strlen(hostname)>2) && (hostname[strlen(hostname)-1]==']'))
    {
        size_t text_length=strlen(hostname)-2;
        char text[64];
        if(text_length>=sizeof(text))
        {
            return false;
        }
        memcpy(text,&hostname[1],text_length);
        text[text_length]='\0';
        if(hx509_hostname_parse_ipv6(text,address))
        {
            length=16;
        }
        else
        {
            return false;
        }
    }
    else if(strchr(hostname,':')!=NULL)
    {
        if(hx509_hostname_parse_ipv6(hostname,address))
        {
            length=16;
        }
        else
        {
            return false;
        }
    }
    else if(hx509_hostname_parse_ipv4(hostname,address))
    {
        length=4;
    }
    else
    {
        return false;
    }
    return (pattern_length==length) && (memcmp(pattern,address,length)==0);
}

bool hx509_certificate_match_hostname(const uint8_t *cert_der,size_t cert_length,const char *hostname)
{
    if((cert_der==NULL) || (hostname==NULL) || (hostname[0]=='\0'))
    {
        return false;
    }
    static const uint8_t oid_subject_alt_name[] = {0x55,0x1D,0x11};
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    const uint8_t *value=NULL;
    size_t value_length=0;
    bool critical=false;
    if(!hx509_extension_get(&object.data.certificate.extensions,oid_subject_alt_name,sizeof(oid_subject_alt_name),&value,&value_length,&critical))
    {
        return false;
    }
    hx509_cursor_t cursor={value,value_length};
    hx509_tlv_t sequence;
    if(!hx509_cursor_next(&cursor,&sequence) || !hx509_tlv_is_sequence(&sequence))
    {
        return false;
    }
    hx509_cursor_t names={sequence.value,sequence.value_length};
    hx509_tlv_t name;
    size_t hostname_length=strlen(hostname);
    bool has_dns=false;
    bool dns_matched=false;
    bool ip_matched=false;
    while(hx509_cursor_next(&names,&name))
    {
        if(hasn1_ber_type_class_get(&name.type)!=HASN1_BER_TYPE_CLASS_CONTEXT_SPECIFIC)
        {
            continue;
        }
        if(hasn1_ber_type_tag_get(&name.type)==2)
        {
            has_dns=true;
            if(hx509_hostname_dns_match(name.value,name.value_length,hostname,hostname_length))
            {
                dns_matched=true;
            }
        }
        else if(hasn1_ber_type_tag_get(&name.type)==7)
        {
            if(hx509_hostname_ip_match(name.value,name.value_length,hostname))
            {
                ip_matched=true;
            }
        }
    }
    return dns_matched || ip_matched || (!has_dns && false);
}
