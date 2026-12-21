/***************************************************************
 * Name:      htls_util.c
 * Purpose:   实现htls通用工具
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls.c包含,不单独编译。 */
#include "htls_internal.h"

static void htls_set_error(htls_context_t *context,htls_error_t error)
{
    if(context==NULL)
    {
        return;
    }
    if(error!=HTLS_ERROR_NONE)
    {
        context->error_queue[context->error_queue_head]=(uint8_t)error;
        context->error_queue_head=(uint8_t)((context->error_queue_head+1)%HTLS_ERROR_QUEUE_CAPACITY);
        if(context->error_queue_count<HTLS_ERROR_QUEUE_CAPACITY)
        {
            context->error_queue_count++;
        }
    }
    if(context->htls_tls_error==HTLS_ERROR_NONE)
    {
        context->htls_tls_error=error;
    }
#if HTLS_ENABLE_OPS_HOOKS
    if(error!=HTLS_ERROR_NONE)
    {
        htls_ops_event_emit(context,HTLS_OPS_EVENT_ERROR,HTLS_OPS_LOG_WARN,(uint32_t)error,0,0);
    }
#endif
}

static void htls_keylog(htls_context_t *context,const char *label,const uint8_t *secret,size_t secret_length)
{
    if((context==NULL) || (context->htls_tls_config.keylog_callback==NULL) || (label==NULL) || (secret==NULL))
    {
        return;
    }
    static const char hex[]="0123456789abcdef";
    char line[256];
    size_t offset=0;
    size_t label_length=strlen(label);
    if((label_length+1+sizeof(context->client_random)*2+1+secret_length*2+1)>sizeof(line))
    {
        return;
    }
    memcpy(line+offset,label,label_length);
    offset+=label_length;
    line[offset++]=' ';
    for(size_t i=0; i<sizeof(context->client_random); i++)
    {
        line[offset++]=hex[(context->client_random[i]>>4)&0x0f];
        line[offset++]=hex[context->client_random[i]&0x0f];
    }
    line[offset++]=' ';
    for(size_t i=0; i<secret_length; i++)
    {
        line[offset++]=hex[(secret[i]>>4)&0x0f];
        line[offset++]=hex[secret[i]&0x0f];
    }
    line[offset]='\0';
    context->htls_tls_config.keylog_callback(context->htls_tls_config.keylog_usr,line);
}

static int htls_protocol_fail(htls_context_t *context,htls_error_t error)
{
    htls_set_error(context,error);
    return -1;
}

static bool htls_range_valid(size_t offset,size_t length,size_t total)
{
    /* 减法式边界检查，避免offset+length无符号回绕。 */
    return (offset<=total) && (length<=(total-offset));
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_range_valid(size_t offset,size_t length,size_t total)
{
    return htls_range_valid(offset,length,total);
}
#endif

static void htls_reader_init(htls_reader_t *reader,const uint8_t *data,size_t length)
{
    reader->htls_tls_data=data;
    reader->htls_tls_length=length;
    reader->htls_tls_offset=0;
    reader->flags.ok=true;
}

static uint8_t htls_reader_u8(htls_reader_t *reader)
{
    if(!reader->flags.ok || !htls_range_valid(reader->htls_tls_offset,1,reader->htls_tls_length))
    {
        reader->flags.ok=false;
        return 0;
    }
    return reader->htls_tls_data[reader->htls_tls_offset++];
}

static uint16_t htls_reader_u16(htls_reader_t *reader)
{
    uint16_t value=htls_reader_u8(reader);
    value=(uint16_t)((value<<8)|htls_reader_u8(reader));
    return value;
}

static uint32_t htls_reader_u24(htls_reader_t *reader)
{
    uint32_t value=htls_reader_u8(reader);
    value=(value<<8)|htls_reader_u8(reader);
    value=(value<<8)|htls_reader_u8(reader);
    return value;
}

static uint32_t htls_reader_u32(htls_reader_t *reader)
{
    uint32_t value=htls_reader_u16(reader);
    value=(value<<16)|htls_reader_u16(reader);
    return value;
}

static const uint8_t *htls_reader_bytes(htls_reader_t *reader,size_t length)
{
    if(!reader->flags.ok || !htls_range_valid(reader->htls_tls_offset,length,reader->htls_tls_length))
    {
        reader->flags.ok=false;
        return NULL;
    }
    const uint8_t *data=reader->htls_tls_data+reader->htls_tls_offset;
    reader->htls_tls_offset+=length;
    return data;
}

static void htls_writer_init(htls_writer_t *writer,uint8_t *data,size_t capacity)
{
    writer->htls_tls_data=data;
    writer->htls_tls_capacity=capacity;
    writer->htls_tls_length=0;
    writer->flags.ok=true;
}

static void htls_writer_u8(htls_writer_t *writer,uint8_t value)
{
    if(!writer->flags.ok || !htls_range_valid(writer->htls_tls_length,1,writer->htls_tls_capacity))
    {
        writer->flags.ok=false;
        return;
    }
    writer->htls_tls_data[writer->htls_tls_length++]=value;
}

static void htls_writer_u16(htls_writer_t *writer,uint16_t value)
{
    htls_writer_u8(writer,(uint8_t)(value>>8));
    htls_writer_u8(writer,(uint8_t)value);
}

static void htls_writer_u24(htls_writer_t *writer,uint32_t value)
{
    htls_writer_u8(writer,(uint8_t)(value>>16));
    htls_writer_u8(writer,(uint8_t)(value>>8));
    htls_writer_u8(writer,(uint8_t)value);
}

static void htls_writer_u32(htls_writer_t *writer,uint32_t value)
{
    htls_writer_u8(writer,(uint8_t)(value>>24));
    htls_writer_u8(writer,(uint8_t)(value>>16));
    htls_writer_u8(writer,(uint8_t)(value>>8));
    htls_writer_u8(writer,(uint8_t)value);
}

static void htls_writer_bytes(htls_writer_t *writer,const uint8_t *data,size_t length)
{
    if(!writer->flags.ok || !htls_range_valid(writer->htls_tls_length,length,writer->htls_tls_capacity))
    {
        writer->flags.ok=false;
        return;
    }
    if(length > 0)
    {
        memcpy(writer->htls_tls_data+writer->htls_tls_length,data,length);
        writer->htls_tls_length+=length;
    }
}

static void htls_secure_zero(void *pointer,size_t length)
{
    volatile uint8_t *current=(volatile uint8_t *)pointer;
    while(length>0)
    {
        *current=0;
        current++;
        length--;
    }
}

static bool htls_secure_equal(const uint8_t *left,const uint8_t *right,size_t length)
{
    uint8_t difference=0;
    for(size_t i=0; i<length; i++)
    {
        difference|=(uint8_t)(left[i]^right[i]);
    }
    return difference==0;
}

static int64_t htls_time_now(void)
{
    hgettimeofday_timeval_t now;
    memset(&now,0,sizeof(now));
    if(hgettimeofday(&now,NULL)==0)
    {
        return (int64_t)now.tv_sec;
    }
    return 0;
}

uint64_t htls_internal_monotonic_now_us(void)
{
    htimespec_t now;
    memset(&now,0,sizeof(now));
    if(hclock_gettime(HCLOCK_MONOTONIC,&now)==0)
    {
        return (uint64_t)now.tv_sec*1000000ULL+(uint64_t)(now.tv_nsec/1000);
    }
    hgettimeofday_timeval_t fallback;
    memset(&fallback,0,sizeof(fallback));
    if(hgettimeofday(&fallback,NULL)!=0)
    {
        return 0;
    }
    return (uint64_t)fallback.tv_sec*1000000ULL+(uint64_t)fallback.tv_usec;
}

uint64_t htls_internal_monotonic_now_ms(void)
{
    return htls_internal_monotonic_now_us()/1000ULL;
}

static bool htls_random_init(htls_context_t *context)
{
    uint8_t seed[32+12];
    context->flags.rng_ready=false;
    if(hgetrandom(seed,sizeof(seed),0)==(hgetrandom_ssize_t)sizeof(seed))
    {
        context->flags.rng_ready=hrng_chacha20_srand(&context->rng,seed,seed+32,0);
    }
    if(!context->flags.rng_ready)
    {
        hrng_chacha20_rand(NULL,seed,sizeof(seed));
        context->flags.rng_ready=hrng_chacha20_srand(&context->rng,seed,seed+32,0);
    }
    htls_secure_zero(seed,sizeof(seed));
    return context->flags.rng_ready;
}

static void htls_random(htls_context_t *context,uint8_t *buffer,size_t length)
{
    if((context!=NULL) && context->flags.rng_ready)
    {
        hrng_chacha20_rand(&context->rng,buffer,length);
        return;
    }
    hrng_chacha20_rand(NULL,buffer,length);
}
