/***************************************************************
 * Name:      hmemory.c
 * Purpose:   实现hmemory接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-04-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/

#define HMEMORY_IMPLEMENTATION  1

#include "hmemory.h"

/*
 * 堆
 */
#include "hmemory/hmemoryheap.c"

/*
 * hash
 */
#include "hmemory/hmemoryhash.c"

/*
 * 环形缓冲区
 */
#include "hmemory/hringbuf.c"


/*
 * 对象
 */
#include "hmemory/hobject.c"

/*
 * 双向链表
 */
#include "hmemory/hdoublylinkedlist.c"

/*
 * 双向链表(链表结构体与节点结构体分离)
 */
#include "hmemory/hdoublylinkedlist2.c"

/*
 * 红黑树
 */
#include "hmemory/hrbtree.c"

/*
 * 跳表
 */
#include "hmemory/hskiplist.c"


/*
 * 软件虚拟内存
 */
#include "hmemory/hsoftwarevirtualmemory.c"

/*
 * 静态内存分配
 */
#include "hmemory/hmemorystaticallocator.c"

/*
 * 文件描述符
 */
#include "hmemory/hfiledescriptor.c"
