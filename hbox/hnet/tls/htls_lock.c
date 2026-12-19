/***************************************************************
 * Name:      htls_lock.c
 * Purpose:   实现htls对象锁回调辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-19
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls_tls.c包含,不单独编译。 */
#include "htls_internal.h"

#if defined(_MSC_VER)
#define HTLS_LOCK_THREAD_LOCAL __declspec(thread)
#elif defined(__GNUC__) || defined(__clang__)
#define HTLS_LOCK_THREAD_LOCAL __thread
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
#define HTLS_LOCK_THREAD_LOCAL _Thread_local
#else
#define HTLS_LOCK_THREAD_LOCAL
#define HTLS_LOCK_NO_THREAD_LOCAL 1
#endif

#ifndef HTLS_LOCK_DEPTH_MAX
#define HTLS_LOCK_DEPTH_MAX 16
#endif

typedef struct
{
    htls_lock_callback_t lock_callback;
    htls_unlock_callback_t unlock_callback;
    void *usr;
} htls_lock_frame_t;

#if !defined(HTLS_LOCK_NO_THREAD_LOCAL)
static HTLS_LOCK_THREAD_LOCAL htls_lock_frame_t htls_lock_frames[HTLS_LOCK_DEPTH_MAX];
#endif

/*
 * 获取对象锁。仅当lock与unlock回调同时非空时启用。
 * 同一线程对同一(lock,unlock,usr)组合的嵌套调用不再重复调用回调，
 * 避免内部公共API转发与用户回调重入同一上下文时自锁。
 * 返回值>0为当前线程持锁帧索引，-1为持锁但超出跟踪深度，0为未获取锁。
 */
static int htls_lock_acquire(htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr)
{
    if((lock_callback==NULL) || (unlock_callback==NULL))
    {
        return 0;
    }
#if !defined(HTLS_LOCK_NO_THREAD_LOCAL)
    for(size_t i=0; i<HTLS_LOCK_DEPTH_MAX; i++)
    {
        if((htls_lock_frames[i].lock_callback==lock_callback)
                && (htls_lock_frames[i].unlock_callback==unlock_callback)
                && (htls_lock_frames[i].usr==usr))
        {
            return 0;
        }
    }
    int token=0;
    for(size_t i=0; i<HTLS_LOCK_DEPTH_MAX; i++)
    {
        if(htls_lock_frames[i].lock_callback==NULL)
        {
            htls_lock_frames[i].lock_callback=lock_callback;
            htls_lock_frames[i].unlock_callback=unlock_callback;
            htls_lock_frames[i].usr=usr;
            token=(int)(i+1);
            break;
        }
    }
    lock_callback(usr);
    return (token!=0)?token:-1;
#else
    lock_callback(usr);
    return -1;
#endif
}

static void htls_lock_release(int token,htls_unlock_callback_t unlock_callback,void *usr)
{
    if((token==0) || (unlock_callback==NULL))
    {
        return;
    }
#if !defined(HTLS_LOCK_NO_THREAD_LOCAL)
    if(token>0)
    {
        size_t index=(size_t)(token-1);
        if(index<HTLS_LOCK_DEPTH_MAX)
        {
            htls_lock_frames[index].lock_callback=NULL;
            htls_lock_frames[index].unlock_callback=NULL;
            htls_lock_frames[index].usr=NULL;
        }
    }
#endif
    unlock_callback(usr);
}
