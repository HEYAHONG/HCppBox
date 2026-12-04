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
    if((context!=NULL) && (context->error==HTLS_ERROR_NONE))
    {
        context->error=error;
    }
}

static int htls_protocol_fail(htls_context_t *context,htls_error_t error)
{
    htls_set_error(context,error);
    return -1;
}

static void htls_reader_init(htls_reader_t *reader,const uint8_t *data,size_t length)
{
    reader->data=data;
    reader->length=length;
    reader->offset=0;
    reader->ok=true;
}

static uint8_t htls_reader_u8(htls_reader_t *reader)
{
    if(!reader->ok || (reader->offset+1 > reader->length))
    {
        reader->ok=false;
        return 0;
    }
    return reader->data[reader->offset++];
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

static const uint8_t *htls_reader_bytes(htls_reader_t *reader,size_t length)
{
    if(!reader->ok || (reader->offset+length > reader->length))
    {
        reader->ok=false;
        return NULL;
    }
    const uint8_t *data=reader->data+reader->offset;
    reader->offset+=length;
    return data;
}

static void htls_reader_skip(htls_reader_t *reader,size_t length)
{
    (void)htls_reader_bytes(reader,length);
}

static void htls_writer_init(htls_writer_t *writer,uint8_t *data,size_t capacity)
{
    writer->data=data;
    writer->capacity=capacity;
    writer->length=0;
    writer->ok=true;
}

static void htls_writer_u8(htls_writer_t *writer,uint8_t value)
{
    if(!writer->ok || (writer->length+1 > writer->capacity))
    {
        writer->ok=false;
        return;
    }
    writer->data[writer->length++]=value;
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

static void htls_writer_bytes(htls_writer_t *writer,const uint8_t *data,size_t length)
{
    if(!writer->ok || (writer->length+length > writer->capacity))
    {
        writer->ok=false;
        return;
    }
    if(length > 0)
    {
        memcpy(writer->data+writer->length,data,length);
        writer->length+=length;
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

static bool htls_random_init(htls_context_t *context)
{
    uint8_t seed[32+12];
    context->rng_ready=false;
    if(hgetrandom(seed,sizeof(seed),0)==(hgetrandom_ssize_t)sizeof(seed))
    {
        context->rng_ready=hrng_chacha20_srand(&context->rng,seed,seed+32,0);
    }
    if(!context->rng_ready)
    {
        hrng_chacha20_rand(NULL,seed,sizeof(seed));
        context->rng_ready=hrng_chacha20_srand(&context->rng,seed,seed+32,0);
    }
    htls_secure_zero(seed,sizeof(seed));
    return context->rng_ready;
}

static void htls_random(htls_context_t *context,uint8_t *buffer,size_t length)
{
    if((context!=NULL) && context->rng_ready)
    {
        hrng_chacha20_rand(&context->rng,buffer,length);
        return;
    }
    hrng_chacha20_rand(NULL,buffer,length);
}
