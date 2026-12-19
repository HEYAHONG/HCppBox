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

/*
 * 获取对象锁。仅当lock与unlock回调同时非空时启用。
 * 返回值1表示已加锁，0表示未加锁。
 * 锁的递归/重入语义完全由用户回调提供，htls不识别当前线程持锁状态。
 */
static int htls_lock_acquire(htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr)
{
    if((lock_callback==NULL) || (unlock_callback==NULL))
    {
        return 0;
    }
    lock_callback(usr);
    return 1;
}

static void htls_lock_release(int locked,htls_unlock_callback_t unlock_callback,void *usr)
{
    if((locked==0) || (unlock_callback==NULL))
    {
        return;
    }
    unlock_callback(usr);
}
