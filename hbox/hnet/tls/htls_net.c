/***************************************************************
 * Name:      htls_net.c
 * Purpose:   实现htls网络抽象
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-06
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "htls_net.h"
#include "string.h"

void htls_net_init(htls_net_t *net)
{
    if(net==NULL)
    {
        return;
    }
    memset(net,0,sizeof(*net));
    net->flags.stream=1;
}

void htls_net_set_peer(htls_net_t *net,const uint8_t *address,size_t length)
{
    if(net==NULL)
    {
        return;
    }
    net->peer_address_length=0;
    if((address==NULL) || (length==0))
    {
        return;
    }
    if(length>sizeof(net->peer_address))
    {
        length=sizeof(net->peer_address);
    }
    memcpy(net->peer_address,address,length);
    net->peer_address_length=length;
}

const uint8_t *htls_net_get_peer(const htls_net_t *net,size_t *length)
{
    if(length!=NULL)
    {
        *length=0;
    }
    if((net==NULL) || (net->peer_address_length==0))
    {
        return NULL;
    }
    if(length!=NULL)
    {
        *length=net->peer_address_length;
    }
    return net->peer_address;
}

void htls_net_set_callbacks(htls_net_t *net,htls_net_read_callback_t read_callback,htls_net_write_callback_t write_callback,htls_net_close_callback_t close_callback,void *user)
{
    if(net==NULL)
    {
        return;
    }
    net->read_callback=read_callback;
    net->write_callback=write_callback;
    net->close_callback=close_callback;
    net->user=user;
}

void htls_net_set_stream(htls_net_t *net,bool stream)
{
    if(net==NULL)
    {
        return;
    }
    net->flags.stream=stream?1u:0u;
}

bool htls_net_is_stream(const htls_net_t *net)
{
    if(net==NULL)
    {
        return false;
    }
    return net->flags.stream!=0;
}

int htls_net_read(htls_net_t *net,uint8_t *buffer,size_t length)
{
    if((net==NULL) || (buffer==NULL) || (length==0) || (net->read_callback==NULL))
    {
        return -1;
    }
    int result=net->read_callback(net,buffer,length);
    if(!net->flags.stream)
    {
        /*
         * 数据报网络：一次必须取得完整数据包。
         * result==0表示暂无数据；result>length表示数据包超出缓冲区。
         */
        if((result<0) || ((size_t)result>length))
        {
            return -1;
        }
    }
    return result;
}

int htls_net_write(htls_net_t *net,const uint8_t *buffer,size_t length)
{
    if((net==NULL) || (buffer==NULL) || (length==0) || (net->write_callback==NULL))
    {
        return -1;
    }
    int result=net->write_callback(net,buffer,length);
    if(!net->flags.stream)
    {
        /*
         * 数据报网络：禁止部分写入。0表示暂不可写，可重试整包。
         */
        if(result==0)
        {
            return 0;
        }
        if((result<0) || ((size_t)result!=length))
        {
            return -1;
        }
    }
    return result;
}

void htls_net_close(htls_net_t *net)
{
    if((net==NULL) || net->flags.closed)
    {
        return;
    }
    net->flags.closed=1;
    if(net->close_callback!=NULL)
    {
        net->close_callback(net);
    }
}

void *htls_net_get_user(const htls_net_t *net)
{
    if(net==NULL)
    {
        return NULL;
    }
    return net->user;
}
