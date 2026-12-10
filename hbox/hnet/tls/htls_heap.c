/***************************************************************
 * Name:      htls_heap.c
 * Purpose:   实现htls单连接无锁堆
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-06
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "htls_heap.h"

#define HTLS_HEAP_FREE_FLAG 0x00000001U

static size_t htls_heap_align_up(size_t size)
{
    return (size+(HTLS_HEAP_ALIGNMENT-1U))&~(size_t)(HTLS_HEAP_ALIGNMENT-1U);
}

static size_t htls_heap_align_down(size_t size)
{
    return size&~(size_t)(HTLS_HEAP_ALIGNMENT-1U);
}

static htls_heap_block_t *htls_heap_block_at(const htls_heap_t *heap,uint32_t offset)
{
    if((heap==NULL) || (offset==HTLS_HEAP_NO_BLOCK)
            || ((size_t)offset+sizeof(htls_heap_block_t)>heap->capacity))
    {
        return NULL;
    }
    return (htls_heap_block_t *)(heap->region+offset);
}

static bool htls_heap_block_valid(const htls_heap_t *heap,const htls_heap_block_t *block,uint32_t offset)
{
    if((heap==NULL) || (block==NULL) || (block->magic!=HTLS_HEAP_BLOCK_MAGIC))
    {
        return false;
    }
    if(((size_t)offset+sizeof(htls_heap_block_t)+block->size)>heap->capacity)
    {
        return false;
    }
    return true;
}

static void htls_heap_set_first_block(htls_heap_t *heap)
{
    size_t payload=htls_heap_align_down(heap->capacity-sizeof(htls_heap_block_t));
    htls_heap_block_t *block=(htls_heap_block_t *)heap->region;
    memset(block,0,sizeof(*block));
    block->size=(uint32_t)payload;
    block->prev_offset=HTLS_HEAP_NO_BLOCK;
    block->next_offset=HTLS_HEAP_NO_BLOCK;
    block->flags=HTLS_HEAP_FREE_FLAG;
    block->magic=HTLS_HEAP_BLOCK_MAGIC;
    heap->first_offset=0;
    heap->free_size=payload;
    heap->used_size=0;
    heap->peak_size=0;
}

bool htls_heap_init(htls_heap_t *heap,void *region,size_t capacity)
{
    if(heap==NULL)
    {
        return false;
    }
    memset(heap,0,sizeof(*heap));
    if(region==NULL)
    {
        return false;
    }
    uintptr_t address=(uintptr_t)region;
    size_t adjust=(size_t)((HTLS_HEAP_ALIGNMENT-(address%HTLS_HEAP_ALIGNMENT))%HTLS_HEAP_ALIGNMENT);
    if(capacity<adjust)
    {
        return false;
    }
    region=(uint8_t *)region+adjust;
    capacity-=adjust;
    if(capacity<(sizeof(htls_heap_block_t)+HTLS_HEAP_ALIGNMENT))
    {
        return false;
    }
    capacity=htls_heap_align_down(capacity);
    if(capacity>(size_t)UINT32_MAX)
    {
        /* 块大小/偏移为32位，超限时拒绝而不是截断。 */
        return false;
    }
    memset(region,0,capacity);
    heap->region=(uint8_t *)region;
    heap->capacity=capacity;
    heap->initialized=true;
    htls_heap_set_first_block(heap);
    return true;
}

void htls_heap_reset(htls_heap_t *heap)
{
    if((heap==NULL) || !heap->initialized)
    {
        return;
    }
    htls_heap_set_first_block(heap);
}

void *htls_heap_alloc(htls_heap_t *heap,size_t size)
{
    if((heap==NULL) || !heap->initialized)
    {
        return NULL;
    }
    if(size==0)
    {
        size=1;
    }
    size_t aligned=htls_heap_align_up(size);
    if((aligned<size) || (aligned==0))
    {
        return NULL;
    }
    uint32_t offset=heap->first_offset;
    while(offset!=HTLS_HEAP_NO_BLOCK)
    {
        htls_heap_block_t *block=htls_heap_block_at(heap,offset);
        if(!htls_heap_block_valid(heap,block,offset))
        {
            return NULL;
        }
        if((block->flags&HTLS_HEAP_FREE_FLAG) && (block->size>=aligned))
        {
            size_t remainder=block->size-aligned;
            if(remainder>=(sizeof(htls_heap_block_t)+HTLS_HEAP_ALIGNMENT))
            {
                uint32_t new_offset=(uint32_t)((size_t)offset+sizeof(htls_heap_block_t)+aligned);
                htls_heap_block_t *new_block=htls_heap_block_at(heap,new_offset);
                if(new_block==NULL)
                {
                    return NULL;
                }
                memset(new_block,0,sizeof(*new_block));
                new_block->size=(uint32_t)(remainder-sizeof(htls_heap_block_t));
                new_block->prev_offset=offset;
                new_block->next_offset=block->next_offset;
                new_block->flags=HTLS_HEAP_FREE_FLAG;
                new_block->magic=HTLS_HEAP_BLOCK_MAGIC;
                if(block->next_offset!=HTLS_HEAP_NO_BLOCK)
                {
                    htls_heap_block_t *next=htls_heap_block_at(heap,block->next_offset);
                    if(next!=NULL)
                    {
                        next->prev_offset=new_offset;
                    }
                }
                block->next_offset=new_offset;
                block->size=(uint32_t)aligned;
            }
            block->flags&=(~HTLS_HEAP_FREE_FLAG);
            heap->free_size-=block->size;
            heap->used_size+=block->size;
            if(heap->used_size>heap->peak_size)
            {
                heap->peak_size=heap->used_size;
            }
            return heap->region+offset+sizeof(htls_heap_block_t);
        }
        offset=block->next_offset;
    }
    return NULL;
}

void *htls_heap_calloc(htls_heap_t *heap,size_t count,size_t size)
{
    if((count!=0) && (size>((size_t)-1)/count))
    {
        return NULL;
    }
    size_t total=count*size;
    void *ptr=htls_heap_alloc(heap,total);
    if(ptr!=NULL)
    {
        memset(ptr,0,total);
    }
    return ptr;
}

bool htls_heap_is_allocated(const htls_heap_t *heap,const void *ptr)
{
    if((heap==NULL) || !heap->initialized || (ptr==NULL))
    {
        return false;
    }
    const uint8_t *p=(const uint8_t *)ptr;
    if((p<heap->region) || (p>=(heap->region+heap->capacity)))
    {
        return false;
    }
    uint32_t offset=heap->first_offset;
    while(offset!=HTLS_HEAP_NO_BLOCK)
    {
        const htls_heap_block_t *block=htls_heap_block_at(heap,offset);
        if(!htls_heap_block_valid(heap,block,offset))
        {
            return false;
        }
        const uint8_t *payload=heap->region+offset+sizeof(htls_heap_block_t);
        if(p==payload)
        {
            return (block->flags&HTLS_HEAP_FREE_FLAG)==0;
        }
        offset=block->next_offset;
    }
    return false;
}

bool htls_heap_contains(const htls_heap_t *heap,const void *ptr)
{
    if((heap==NULL) || !heap->initialized || (ptr==NULL))
    {
        return false;
    }
    const uint8_t *p=(const uint8_t *)ptr;
    return (p>=heap->region) && (p<(heap->region+heap->capacity));
}

bool htls_heap_free_checked(htls_heap_t *heap,void *ptr)
{
    if((heap==NULL) || !heap->initialized || (ptr==NULL))
    {
        return false;
    }
    uint8_t *p=(uint8_t *)ptr;
    if((p<heap->region) || (p>=(heap->region+heap->capacity)))
    {
        return false;
    }
    uint32_t offset=heap->first_offset;
    while(offset!=HTLS_HEAP_NO_BLOCK)
    {
        htls_heap_block_t *block=htls_heap_block_at(heap,offset);
        if(!htls_heap_block_valid(heap,block,offset))
        {
            return false;
        }
        uint8_t *payload=heap->region+offset+sizeof(htls_heap_block_t);
        if(p==payload)
        {
            if(block->flags&HTLS_HEAP_FREE_FLAG)
            {
                return false;
            }
            block->flags|=HTLS_HEAP_FREE_FLAG;
            heap->used_size-=block->size;
            heap->free_size+=block->size;
            /* 与后一块合并 */
            uint32_t next_offset=block->next_offset;
            htls_heap_block_t *next=htls_heap_block_at(heap,next_offset);
            if((next!=NULL) && htls_heap_block_valid(heap,next,next_offset)
                    && (next->flags&HTLS_HEAP_FREE_FLAG))
            {
                block->size+=(uint32_t)(sizeof(htls_heap_block_t)+next->size);
                block->next_offset=next->next_offset;
                if(next->next_offset!=HTLS_HEAP_NO_BLOCK)
                {
                    htls_heap_block_t *next_next=htls_heap_block_at(heap,next->next_offset);
                    if(next_next!=NULL)
                    {
                        next_next->prev_offset=offset;
                    }
                }
                next->magic=0;
            }
            /* 与前一块合并 */
            uint32_t prev_offset=block->prev_offset;
            htls_heap_block_t *prev=htls_heap_block_at(heap,prev_offset);
            if((prev!=NULL) && htls_heap_block_valid(heap,prev,prev_offset)
                    && (prev->flags&HTLS_HEAP_FREE_FLAG))
            {
                prev->size+=(uint32_t)(sizeof(htls_heap_block_t)+block->size);
                prev->next_offset=block->next_offset;
                if(block->next_offset!=HTLS_HEAP_NO_BLOCK)
                {
                    htls_heap_block_t *next_next=htls_heap_block_at(heap,block->next_offset);
                    if(next_next!=NULL)
                    {
                        next_next->prev_offset=prev_offset;
                    }
                }
                block->magic=0;
            }
            return true;
        }
        offset=block->next_offset;
    }
    return false;
}

void htls_heap_free(htls_heap_t *heap,void *ptr)
{
    (void)htls_heap_free_checked(heap,ptr);
}

void *htls_heap_realloc(htls_heap_t *heap,void *ptr,size_t size)
{
    if(ptr==NULL)
    {
        return htls_heap_alloc(heap,size);
    }
    if(size==0)
    {
        (void)htls_heap_free_checked(heap,ptr);
        return NULL;
    }
    if((heap==NULL) || !heap->initialized || !htls_heap_is_allocated(heap,ptr))
    {
        return NULL;
    }
    uint8_t *p=(uint8_t *)ptr;
    uint32_t offset=(uint32_t)(p-heap->region-sizeof(htls_heap_block_t));
    htls_heap_block_t *block=htls_heap_block_at(heap,offset);
    if(!htls_heap_block_valid(heap,block,offset))
    {
        return NULL;
    }
    size_t aligned=htls_heap_align_up(size);
    if(aligned==0)
    {
        return NULL;
    }
    if(block->size>=aligned)
    {
        return ptr;
    }
    void *new_ptr=htls_heap_alloc(heap,size);
    if(new_ptr==NULL)
    {
        return NULL;
    }
    memcpy(new_ptr,ptr,block->size);
    (void)htls_heap_free_checked(heap,ptr);
    return new_ptr;
}

size_t htls_heap_free_size(const htls_heap_t *heap)
{
    return (heap!=NULL)?heap->free_size:0;
}

size_t htls_heap_used_size(const htls_heap_t *heap)
{
    return (heap!=NULL)?heap->used_size:0;
}

size_t htls_heap_peak_size(const htls_heap_t *heap)
{
    return (heap!=NULL)?heap->peak_size:0;
}
