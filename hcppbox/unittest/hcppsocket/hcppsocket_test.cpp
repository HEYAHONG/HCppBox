/*
 * hcppbox 单元测试
 * 本文件参考 test/HCPPObjectTest/Socket.cpp 中的测试内容。
 * 为避免依赖网络，仅测试套接字初始化与地址封装。
 */
#include <stdio.h>
#include <string.h>
#include "HCPPBox.h"

int hcppsocket_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    void *socket_manager=HCPPSocketInit();
    printf("hcppsocket:init=%p\r\n",socket_manager);
    if(socket_manager==NULL)
    {
        ok=false;
    }

#ifdef HCPPSOCKET_HAVE_SOCKET_IPV4
    {
        HCPPSocketAddressIPV4 addr4;
        memset(&addr4,0,sizeof(addr4));
        addr4.sin_family=AF_INET;
        addr4.sin_port=htons(8080);
        if(inet_pton(AF_INET,"127.0.0.1",&addr4.sin_addr)!=1)
        {
            ok=false;
        }
        HCPPSocketAddressAuto auto_addr(addr4);
        HCPPSocketAddressIPV4 *get_addr4=(HCPPSocketAddressIPV4 *)auto_addr;
        if(get_addr4==NULL || get_addr4->sin_family!=AF_INET || ntohs(get_addr4->sin_port)!=8080)
        {
            ok=false;
        }
        if(auto_addr.Length()!=sizeof(HCPPSocketAddressIPV4))
        {
            ok=false;
        }
        printf("hcppsocket:ipv4 family=%d,port=%d,length=%d\r\n",
               (int)get_addr4->sin_family,
               (int)ntohs(get_addr4->sin_port),
               (int)auto_addr.Length());
    }
#endif

#ifdef HCPPSOCKET_HAVE_SOCKET_IPV6
    {
        HCPPSocketAddressIPV6 addr6;
        memset(&addr6,0,sizeof(addr6));
        addr6.sin6_family=AF_INET6;
        addr6.sin6_port=htons(8081);
        if(inet_pton(AF_INET6,"::1",&addr6.sin6_addr)!=1)
        {
            ok=false;
        }
        HCPPSocketAddressAuto auto_addr(addr6);
        HCPPSocketAddressIPV6 *get_addr6=(HCPPSocketAddressIPV6 *)auto_addr;
        if(get_addr6==NULL || get_addr6->sin6_family!=AF_INET6 || ntohs(get_addr6->sin6_port)!=8081)
        {
            ok=false;
        }
        if(auto_addr.Length()!=sizeof(HCPPSocketAddressIPV6))
        {
            ok=false;
        }
        printf("hcppsocket:ipv6 family=%d,port=%d,length=%d\r\n",
               (int)get_addr6->sin6_family,
               (int)ntohs(get_addr6->sin6_port),
               (int)auto_addr.Length());
    }
#endif

#ifdef HCPPSOCKET_HAVE_SOCKET_UNIX
    {
        HCPPSocketAddressUNIX addr_un;
        memset(&addr_un,0,sizeof(addr_un));
        addr_un.sun_family=AF_UNIX;
        snprintf(addr_un.sun_path,sizeof(addr_un.sun_path),"%s","hcppbox_unittest.sock");
        HCPPSocketAddressAuto auto_addr(addr_un);
        HCPPSocketAddressUNIX *get_addr_un=(HCPPSocketAddressUNIX *)auto_addr;
        if(get_addr_un==NULL || get_addr_un->sun_family!=AF_UNIX)
        {
            ok=false;
        }
        if(auto_addr.Length()!=sizeof(HCPPSocketAddressUNIX))
        {
            ok=false;
        }
        printf("hcppsocket:unix family=%d,path=%s,length=%d\r\n",
               (int)get_addr_un->sun_family,
               get_addr_un->sun_path,
               (int)auto_addr.Length());
    }
#endif

    printf("hcppsocket_test:%s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcppsocket_test(argc,argv);
}
