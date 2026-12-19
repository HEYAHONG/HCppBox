/***************************************************************
 * Name:      htls_bio.c
 * Purpose:   实现轻量BIO传输包装
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-07
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls_tls.c包含,不单独编译。 */
#include "htls_internal.h"

static int h_htls_bio_lock(const htls_bio_t *bio)
{
    if(bio==NULL)
    {
        return 0;
    }
    return htls_lock_acquire(bio->lock_callback,bio->unlock_callback,bio->lock_usr);
}

static void h_htls_bio_unlock(int lock_token,const htls_bio_t *bio)
{
    if((lock_token==0) || (bio==NULL))
    {
        return;
    }
    htls_lock_release(lock_token,bio->unlock_callback,bio->lock_usr);
}

void htls_bio_init(htls_bio_t *bio,htls_net_t *net,uint8_t *buffer,size_t buffer_capacity)
{
    if(bio==NULL)
    {
        return;
    }
    memset(bio,0,sizeof(*bio));
    bio->net=net;
    bio->buffer=buffer;
    bio->buffer_capacity=(buffer==NULL)?0:buffer_capacity;
}

static void h_htls_bio_set_limits(htls_bio_t *bio,size_t read_limit,size_t write_limit)
{
    if(bio==NULL)
    {
        return;
    }
    bio->read_limit=read_limit;
    bio->write_limit=write_limit;
}

static void h_htls_bio_reset_counters(htls_bio_t *bio)
{
    if(bio==NULL)
    {
        return;
    }
    bio->bytes_read=0;
    bio->bytes_written=0;
}

static int h_htls_bio_read(htls_bio_t *bio,uint8_t *data,size_t length)
{
    if((bio==NULL) || (data==NULL))
    {
        return -1;
    }
    if((length==0) || (bio->net==NULL) || (bio->net->flags.closed))
    {
        return 0;
    }
    size_t limit=length;
    if((bio->read_limit>0) && (limit>bio->read_limit))
    {
        limit=bio->read_limit;
    }
    if(bio->buffer_length>bio->buffer_offset)
    {
        size_t available=bio->buffer_length-bio->buffer_offset;
        size_t copy=(available<limit)?available:limit;
        memcpy(data,bio->buffer+bio->buffer_offset,copy);
        bio->buffer_offset+=copy;
        if(bio->buffer_offset>=bio->buffer_length)
        {
            bio->buffer_length=0;
            bio->buffer_offset=0;
        }
        bio->bytes_read+=copy;
        return (int)copy;
    }
    bio->buffer_length=0;
    bio->buffer_offset=0;
    if((bio->buffer!=NULL) && (bio->buffer_capacity>0))
    {
        /* 读缓冲允许预取；read_limit限制单次返回/预取上限。 */
        size_t request=bio->buffer_capacity;
        if((bio->read_limit>0) && (request>bio->read_limit))
        {
            request=bio->read_limit;
        }
        int result=htls_net_read(bio->net,bio->buffer,request);
        if(result<=0)
        {
            return result;
        }
        bio->buffer_length=(size_t)result;
        size_t copy=((size_t)result<limit)?(size_t)result:limit;
        memcpy(data,bio->buffer,copy);
        bio->buffer_offset=copy;
        if(bio->buffer_offset>=bio->buffer_length)
        {
            bio->buffer_length=0;
            bio->buffer_offset=0;
        }
        bio->bytes_read+=copy;
        return (int)copy;
    }
    int result=htls_net_read(bio->net,data,limit);
    if(result>0)
    {
        bio->bytes_read+=(size_t)result;
    }
    return result;
}

static int h_htls_bio_write(htls_bio_t *bio,const uint8_t *data,size_t length)
{
    if((bio==NULL) || (data==NULL))
    {
        return -1;
    }
    if((length==0) || (bio->net==NULL) || (bio->net->flags.closed))
    {
        return 0;
    }
    size_t limit=length;
    if((bio->write_limit>0) && (limit>bio->write_limit))
    {
        limit=bio->write_limit;
    }
    int result=htls_net_write(bio->net,data,limit);
    if(result>0)
    {
        bio->bytes_written+=(size_t)result;
    }
    return result;
}


void htls_bio_set_lock(htls_bio_t *bio,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr)
{
    if(bio==NULL)
    {
        return;
    }
    htls_unlock_callback_t old_unlock=bio->unlock_callback;
    void *old_usr=bio->lock_usr;
    int lock_token=htls_lock_acquire(bio->lock_callback,bio->unlock_callback,bio->lock_usr);
    bio->lock_callback=lock_callback;
    bio->unlock_callback=unlock_callback;
    bio->lock_usr=usr;
    htls_lock_release(lock_token,old_unlock,old_usr);
}

void htls_bio_set_limits(htls_bio_t *bio,size_t read_limit,size_t write_limit)
{
    int lock_token=h_htls_bio_lock(bio);
    h_htls_bio_set_limits(bio,read_limit,write_limit);
    h_htls_bio_unlock(lock_token,bio);
}

void htls_bio_reset_counters(htls_bio_t *bio)
{
    int lock_token=h_htls_bio_lock(bio);
    h_htls_bio_reset_counters(bio);
    h_htls_bio_unlock(lock_token,bio);
}

int htls_bio_read(htls_bio_t *bio,uint8_t *data,size_t length)
{
    int lock_token=h_htls_bio_lock(bio);
    int result=h_htls_bio_read(bio,data,length);
    h_htls_bio_unlock(lock_token,bio);
    return result;
}

int htls_bio_write(htls_bio_t *bio,const uint8_t *data,size_t length)
{
    int lock_token=h_htls_bio_lock(bio);
    int result=h_htls_bio_write(bio,data,length);
    h_htls_bio_unlock(lock_token,bio);
    return result;
}
