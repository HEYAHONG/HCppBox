#include "HCPPBox.h"
#include "hrc.h"
#ifdef HDEFAULTS_OS_UNIX
#include <signal.h>
#endif // HDEFAULTS_OS_UNIX
#include "inttypes.h"
#include H3RDPARTY_ARGTABLE3_HEADER
#ifdef HAVE_SYSLOG_H
#include "syslog.h"
#endif // HAVE_SYSLOG_H

#include <string>
#include <chrono>
#include <cctype>
#include <cstdlib>
#if defined(__unix__) || defined(__linux__)
#include <sys/select.h>
#endif

static std::string server_addr="8.8.8.8";
static std::string server_port="53";
static std::string bind_addr="0.0.0.0";
static std::string bind_port="0";
static std::string query_name;
static std::string query_type_string="A";
static std::string query_class_string="IN";
static bool use_mdns=false;
static int wait_ms=2000;

static uint16_t query_type=HDNS_TYPE_A;
static uint16_t query_class=HDNS_CLASS_IN;
static SOCKET hdns_fd=INVALID_SOCKET;
static HCPPSocketAddressIPV4 hdns_peer_addr;

static void show_banner()
{
    const char * banner=(const char *)RCGetHandle((const char *)"banner");
    if(banner!=NULL)
    {
        hprintf("\r\n%s\r\n",banner);
    }
}

static std::string upper_copy(const std::string &str)
{
    std::string ret=str;
    for(size_t i=0; i<ret.size(); i++)
    {
        ret[i]=(char)std::toupper((unsigned char)ret[i]);
    }
    return ret;
}

static bool parse_uint16(const std::string &str,uint16_t *value)
{
    if(value==NULL || str.empty())
    {
        return false;
    }
    char *end=NULL;
    unsigned long number=strtoul(str.c_str(),&end,0);
    if(end==str.c_str() || end==NULL || *end!='\0' || number>0xFFFF)
    {
        return false;
    }
    *value=(uint16_t)number;
    return true;
}

static bool type_from_string(const std::string &str,uint16_t *type)
{
    std::string name=upper_copy(str);
    if(name=="A")
    {
        *type=HDNS_TYPE_A;
    }
    else if(name=="NS")
    {
        *type=HDNS_TYPE_NS;
    }
    else if(name=="CNAME")
    {
        *type=HDNS_TYPE_CNAME;
    }
    else if(name=="SOA")
    {
        *type=HDNS_TYPE_SOA;
    }
    else if(name=="PTR")
    {
        *type=HDNS_TYPE_PTR;
    }
    else if(name=="MX")
    {
        *type=HDNS_TYPE_MX;
    }
    else if(name=="TXT")
    {
        *type=HDNS_TYPE_TXT;
    }
    else if(name=="AAAA")
    {
        *type=HDNS_TYPE_AAAA;
    }
    else if(name=="SRV")
    {
        *type=HDNS_TYPE_SRV;
    }
    else if(name=="OPT")
    {
        *type=HDNS_TYPE_OPT;
    }
    else if(name=="ANY")
    {
        *type=HDNS_TYPE_ANY;
    }
    else
    {
        return parse_uint16(str,type);
    }
    return true;
}

static bool class_from_string(const std::string &str,uint16_t *class_code)
{
    std::string name=upper_copy(str);
    if(name=="IN")
    {
        *class_code=HDNS_CLASS_IN;
    }
    else if(name=="CH")
    {
        *class_code=HDNS_CLASS_CH;
    }
    else if(name=="HS")
    {
        *class_code=HDNS_CLASS_HS;
    }
    else if(name=="NONE")
    {
        *class_code=HDNS_CLASS_NONE;
    }
    else if(name=="ANY")
    {
        *class_code=HDNS_CLASS_ANY;
    }
    else
    {
        return parse_uint16(str,class_code);
    }
    return true;
}

static std::string type_name(uint16_t type)
{
    switch(type)
    {
    case HDNS_TYPE_A:
        return "A";
    case HDNS_TYPE_NS:
        return "NS";
    case HDNS_TYPE_CNAME:
        return "CNAME";
    case HDNS_TYPE_SOA:
        return "SOA";
    case HDNS_TYPE_PTR:
        return "PTR";
    case HDNS_TYPE_MX:
        return "MX";
    case HDNS_TYPE_TXT:
        return "TXT";
    case HDNS_TYPE_AAAA:
        return "AAAA";
    case HDNS_TYPE_SRV:
        return "SRV";
    case HDNS_TYPE_OPT:
        return "OPT";
    case HDNS_TYPE_ANY:
        return "ANY";
    default:
        break;
    }
    char buffer[32];
    snprintf(buffer,sizeof(buffer),"TYPE%u",(unsigned)type);
    return buffer;
}

static std::string class_name(uint16_t class_code)
{
    switch(class_code&HDNS_CLASS_MASK)
    {
    case HDNS_CLASS_IN:
        return "IN";
    case HDNS_CLASS_CH:
        return "CH";
    case HDNS_CLASS_HS:
        return "HS";
    case HDNS_CLASS_NONE:
        return "NONE";
    case HDNS_CLASS_ANY:
        return "ANY";
    default:
        break;
    }
    char buffer[32];
    snprintf(buffer,sizeof(buffer),"CLASS%u",(unsigned)(class_code&HDNS_CLASS_MASK));
    return buffer;
}

static const char *section_name(hdns_section_t section)
{
    switch(section)
    {
    case HDNS_SECTION_ANSWER:
        return "answer";
    case HDNS_SECTION_AUTHORITY:
        return "authority";
    default:
        return "additional";
    }
}

static void check_args(int argc,char *argv[])
{
    struct arg_lit  * help=NULL;
    struct arg_lit  * mdns=NULL;
    struct arg_str  * server=NULL;
    struct arg_str  * port=NULL;
    struct arg_str  * bind=NULL;
    struct arg_str  * bindport=NULL;
    struct arg_str  * type=NULL;
    struct arg_str  * qclass=NULL;
    struct arg_lit  * qu=NULL;
    struct arg_int  * wait=NULL;
    struct arg_str  * query=NULL;
    void *argtable[]=
    {
        mdns=arg_lit0("m","mdns","use multicast DNS"),
        server=arg_str0("S","server","8.8.8.8","DNS server address"),
        port=arg_str0("p","server-port","53","DNS server port"),
        bind=arg_str0("B","bind","0.0.0.0","local bind address"),
        bindport=arg_str0("P","bind-port","0","local bind port"),
        type=arg_str0("t","type","A","query type"),
        qclass=arg_str0("c","class","IN","query class"),
        qu=arg_lit0("Q","qu","request unicast response (mDNS)"),
        wait=arg_int0("w","wait","2000","receive timeout(ms)"),
        query=arg_strn(NULL,NULL,"<name> [type]",0,2,"query name and optional type"),
        help=arg_lit0("H","help","print this help and exit"),
        arg_end(20)
    };
    if(arg_nullcheck(argtable)!=0)
    {
        hfprintf(stderr,"arg_nullcheck error!\r\n");
        arg_freetable(argtable,sizeof(argtable)/sizeof(argtable[0]));
        hexit(-1);
    }

    if(arg_parse(argc,argv,argtable)>0)
    {
        hfputs("arg_parse error!\r\n",stderr);
        hfputs("Usage:\r\n",stderr);
        arg_print_glossary(stderr,argtable,"  %-30s %s\n");
        arg_freetable(argtable,sizeof(argtable)/sizeof(argtable[0]));
        hexit(-1);
    }

    if(help->count > 0)
    {
        hfputs("Usage:\r\n",stdout);
        arg_print_glossary(stdout,argtable,"  %-30s %s\n");
        arg_freetable(argtable,sizeof(argtable)/sizeof(argtable[0]));
        hexit(0);
    }

    if(query->count == 0)
    {
        hfputs("query name required!\r\n",stderr);
        hfputs("Usage:\r\n",stderr);
        arg_print_glossary(stderr,argtable,"  %-30s %s\n");
        arg_freetable(argtable,sizeof(argtable)/sizeof(argtable[0]));
        hexit(-1);
    }

    query_name=query->sval[0];
    if(type->count > 0)
    {
        query_type_string=type->sval[0];
    }
    else if(query->count > 1)
    {
        query_type_string=query->sval[1];
    }
    if(qclass->count > 0)
    {
        query_class_string=qclass->sval[0];
    }

    if(!type_from_string(query_type_string,&query_type))
    {
        hfprintf(stderr,"invalid query type:%s\r\n",query_type_string.c_str());
        arg_freetable(argtable,sizeof(argtable)/sizeof(argtable[0]));
        hexit(-1);
    }
    if(!class_from_string(query_class_string,&query_class))
    {
        hfprintf(stderr,"invalid query class:%s\r\n",query_class_string.c_str());
        arg_freetable(argtable,sizeof(argtable)/sizeof(argtable[0]));
        hexit(-1);
    }

    use_mdns=(mdns->count > 0);
    if(qu->count > 0)
    {
        if(!use_mdns)
        {
            hfputs("--qu requires --mdns!\r\n",stderr);
            arg_freetable(argtable,sizeof(argtable)/sizeof(argtable[0]));
            hexit(-1);
        }
        /*
         * mDNS查询中类字段最高位表示请求单播响应。
         */
        query_class|=HDNS_CLASS_UNICAST_RESPONSE;
    }
    if(server->count > 0)
    {
        server_addr=server->sval[0];
    }
    else if(use_mdns)
    {
        server_addr=HDNS_MDNS_IPV4_ADDR;
    }
    if(port->count > 0)
    {
        server_port=port->sval[0];
    }
    else if(use_mdns)
    {
        server_port="5353";
    }
    if(bind->count > 0)
    {
        bind_addr=bind->sval[0];
    }
    if(bindport->count > 0)
    {
        bind_port=bindport->sval[0];
    }
    else if(use_mdns)
    {
        bind_port="5353";
    }
    if(wait->count > 0)
    {
        wait_ms=wait->ival[0];
    }
    if(wait_ms<=0)
    {
        hfprintf(stderr,"invalid wait time:%d\r\n",wait_ms);
        arg_freetable(argtable,sizeof(argtable)/sizeof(argtable[0]));
        hexit(-1);
    }

    arg_freetable(argtable,sizeof(argtable)/sizeof(argtable[0]));
}

static void tool_send(const hdns_looker_t *looker,const uint8_t *packet,size_t packet_size)
{
    (void)looker;
    if(hdns_fd==INVALID_SOCKET)
    {
        return;
    }
    sendto(hdns_fd,(const char *)packet,packet_size,0,(HCPPSocketAddress *)&hdns_peer_addr,sizeof(hdns_peer_addr));
}

static size_t tool_receive(const hdns_looker_t *looker,uint8_t *packet,size_t packet_size)
{
    (void)looker;
    if(hdns_fd==INVALID_SOCKET)
    {
        return 0;
    }
    int ret=recvfrom(hdns_fd,(char *)packet,packet_size,0,NULL,NULL);
    if(ret<=0)
    {
        return 0;
    }
    return (size_t)ret;
}

static void print_hex(const uint8_t *data,size_t data_len)
{
    if(data==NULL)
    {
        return;
    }
    for(size_t i=0; i<data_len; i++)
    {
        hprintf("%02X",(unsigned)data[i]);
    }
}

static void print_name_rdata(const hdns_looker_t *looker,const hdns_record_t *record,size_t extra_offset)
{
    char name[HDNS_MAX_NAME_LEN+1];
    if(looker->packet==NULL || record->rdata==NULL)
    {
        hprintf(" (invalid)");
        return;
    }
    size_t offset=record->rdata_offset+extra_offset;
    if(hdns_name_decode(looker->packet,looker->packet_len,&offset,name,sizeof(name)))
    {
        hprintf(" %s",name);
    }
    else
    {
        hprintf(" (invalid)");
    }
}

static void print_record(const hdns_looker_t *looker,size_t response_count,const hdns_record_t *record,hdns_section_t section)
{
    hprintf("[hdns] %s response=%lu %s %s class=%s",
            section_name(section),(unsigned long)response_count,
            record->name,type_name(record->type).c_str(),class_name(record->class_code).c_str());
    if((record->class_code&HDNS_CLASS_CACHE_FLUSH)!=0)
    {
        hprintf(" cache-flush");
    }
    hprintf(" ttl=%u",(unsigned)record->ttl);

    hdns_address_t address;
    if(hdns_record_address_get(record,&address))
    {
        char buffer[INET6_ADDRSTRLEN]= {0};
        if(address.family==HDNS_ADDRESS_FAMILY_IPV4)
        {
            inet_ntop(AF_INET,address.address.v4,buffer,sizeof(buffer));
        }
        else
        {
            inet_ntop(AF_INET6,address.address.v6,buffer,sizeof(buffer));
        }
        hprintf(" %s",buffer);
    }
    else if(record->type==HDNS_TYPE_PTR || record->type==HDNS_TYPE_CNAME || record->type==HDNS_TYPE_NS)
    {
        print_name_rdata(looker,record,0);
    }
    else if(record->type==HDNS_TYPE_MX)
    {
        if(record->rdlength>=3)
        {
            uint16_t preference=(uint16_t)(((uint16_t)record->rdata[0]<<8)|record->rdata[1]);
            hprintf(" preference=%u",(unsigned)preference);
            print_name_rdata(looker,record,2);
        }
    }
    else if(record->type==HDNS_TYPE_SRV)
    {
        if(record->rdlength>=7)
        {
            uint16_t priority=(uint16_t)(((uint16_t)record->rdata[0]<<8)|record->rdata[1]);
            uint16_t weight=(uint16_t)(((uint16_t)record->rdata[2]<<8)|record->rdata[3]);
            uint16_t port=(uint16_t)(((uint16_t)record->rdata[4]<<8)|record->rdata[5]);
            hprintf(" priority=%u weight=%u port=%u",(unsigned)priority,(unsigned)weight,(unsigned)port);
            print_name_rdata(looker,record,6);
        }
    }
    else if(record->type==HDNS_TYPE_SOA)
    {
        char mname[HDNS_MAX_NAME_LEN+1];
        char rname[HDNS_MAX_NAME_LEN+1];
        size_t offset=record->rdata_offset;
        if(looker->packet!=NULL &&
                hdns_name_decode(looker->packet,looker->packet_len,&offset,mname,sizeof(mname)) &&
                hdns_name_decode(looker->packet,looker->packet_len,&offset,rname,sizeof(rname)))
        {
            hprintf(" mname=%s rname=%s",mname,rname);
            if(offset+20<=looker->packet_len)
            {
                uint32_t serial=((uint32_t)looker->packet[offset]<<24)|((uint32_t)looker->packet[offset+1]<<16)|((uint32_t)looker->packet[offset+2]<<8)|looker->packet[offset+3];
                uint32_t refresh=((uint32_t)looker->packet[offset+4]<<24)|((uint32_t)looker->packet[offset+5]<<16)|((uint32_t)looker->packet[offset+6]<<8)|looker->packet[offset+7];
                uint32_t retry=((uint32_t)looker->packet[offset+8]<<24)|((uint32_t)looker->packet[offset+9]<<16)|((uint32_t)looker->packet[offset+10]<<8)|looker->packet[offset+11];
                uint32_t expire=((uint32_t)looker->packet[offset+12]<<24)|((uint32_t)looker->packet[offset+13]<<16)|((uint32_t)looker->packet[offset+14]<<8)|looker->packet[offset+15];
                uint32_t minimum=((uint32_t)looker->packet[offset+16]<<24)|((uint32_t)looker->packet[offset+17]<<16)|((uint32_t)looker->packet[offset+18]<<8)|looker->packet[offset+19];
                hprintf(" serial=%lu refresh=%lu retry=%lu expire=%lu minimum=%lu",
                        (unsigned long)serial,(unsigned long)refresh,(unsigned long)retry,(unsigned long)expire,(unsigned long)minimum);
            }
        }
    }
    else if(record->type==HDNS_TYPE_TXT)
    {
        if(record->rdata!=NULL)
        {
            size_t offset=0;
            while(offset<record->rdlength)
            {
                size_t length=record->rdata[offset];
                offset++;
                if(offset+length>record->rdlength)
                {
                    break;
                }
                hprintf(" \"");
                for(size_t i=0; i<length; i++)
                {
                    unsigned char c=record->rdata[offset+i];
                    if(c>=0x20 && c<0x7F)
                    {
                        hprintf("%c",c);
                    }
                    else
                    {
                        hprintf("\\x%02X",(unsigned)c);
                    }
                }
                hprintf("\"");
                offset+=length;
            }
        }
    }
    else if(record->type==HDNS_TYPE_OPT)
    {
        hprintf(" udp=%u ext-rcode=%u version=%u flags=0x%04X",
                (unsigned)(record->class_code&HDNS_CLASS_MASK),
                (unsigned)((record->ttl>>24)&0xFF),
                (unsigned)((record->ttl>>16)&0xFF),
                (unsigned)(record->ttl&0xFFFF));
    }
    else if(record->rdlength>0)
    {
        hprintf(" data=");
        print_hex(record->rdata,record->rdlength>16?16:record->rdlength);
        if(record->rdlength>16)
        {
            hprintf("...");
        }
    }
    hprintf("\r\n");
}

static void tool_answer(const hdns_looker_t *looker,size_t response_count,const hdns_record_t *record,hdns_section_t section)
{
    print_record(looker,response_count,record,section);
}

static void tool_done(const hdns_looker_t *looker,size_t response_count,uint8_t rcode,bool truncated)
{
    (void)looker;
    hprintf("[hdns] response=%lu rcode=%u truncated=%d\r\n",
            (unsigned long)response_count,(unsigned)rcode,truncated?1:0);
}

static bool wait_readable(SOCKET fd,long timeout_ms)
{
    if(timeout_ms<=0)
    {
        return false;
    }

    fd_set read_fds;
    FD_ZERO(&read_fds);
    FD_SET(fd,&read_fds);

    struct timeval tv;
    tv.tv_sec=timeout_ms/1000;
    tv.tv_usec=(timeout_ms%1000)*1000;

#ifdef WIN32
    int ret=select(0,&read_fds,NULL,NULL,&tv);
#else
    int ret=select(fd+1,&read_fds,NULL,NULL,&tv);
#endif
    return ret>0;
}

static bool resolve_server(const std::string &host,uint16_t port,HCPPSocketAddressIPV4 *addr)
{
    if(addr==NULL)
    {
        return false;
    }

    memset(addr,0,sizeof(*addr));
    addr->sin_family=AF_INET;
    addr->sin_port=htons(port);

    if(inet_pton(AF_INET,host.c_str(),&addr->sin_addr)==1)
    {
        return true;
    }

    HCPPSocketInit();
    bool ret=false;
    ret=HCPPSocketNslookup(host.c_str(),
                           [=](const char* hostname, const char *addr_string, HCPPSocketAddressIPV4* sock_addr,void *usr)
    {
        (void)hostname;
        (void)addr_string;
        (void)usr;
        if(sock_addr!=NULL)
        {
            *addr=*sock_addr;
            addr->sin_port=htons(port);
        }
    },NULL);
    if(!ret)
    {
        hfprintf(stderr,"[hdns] resolve server %s error!\r\n",host.c_str());
    }
    return ret;
}

static SOCKET socket_open(bool mdns,const std::string &local_addr,uint16_t local_port)
{
    SOCKET fd=socket(AF_INET,SOCK_DGRAM,0);
    if(fd==INVALID_SOCKET)
    {
        hfprintf(stderr,"[hdns] new socket error!\r\n");
        return INVALID_SOCKET;
    }

    if(mdns)
    {
        int reuse=1;
        setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,(const char *)&reuse,sizeof(reuse));
#if defined(SO_REUSEPORT)
        setsockopt(fd,SOL_SOCKET,SO_REUSEPORT,(const char *)&reuse,sizeof(reuse));
#endif
    }

    HCPPSocketAddressIPV4 local;
    memset(&local,0,sizeof(local));
    local.sin_family=AF_INET;
    local.sin_port=htons(local_port);
    if(inet_pton(AF_INET,local_addr.c_str(),&local.sin_addr)!=1)
    {
        local.sin_addr.s_addr=htonl(INADDR_ANY);
    }
    if(bind(fd,(HCPPSocketAddress *)&local,sizeof(local))!=0)
    {
        hfprintf(stderr,"[hdns] bind %s:%u error!\r\n",local_addr.c_str(),(unsigned)local_port);
        closesocket(fd);
        return INVALID_SOCKET;
    }

    if(mdns)
    {
        struct ip_mreq mreq;
        memset(&mreq,0,sizeof(mreq));
        if(inet_pton(AF_INET,HDNS_MDNS_IPV4_ADDR,&mreq.imr_multiaddr)!=1)
        {
            closesocket(fd);
            return INVALID_SOCKET;
        }
        if(local_addr=="0.0.0.0")
        {
            mreq.imr_interface.s_addr=htonl(INADDR_ANY);
        }
        else if(inet_pton(AF_INET,local_addr.c_str(),&mreq.imr_interface)!=1)
        {
            mreq.imr_interface.s_addr=htonl(INADDR_ANY);
        }
        if(setsockopt(fd,IPPROTO_IP,IP_ADD_MEMBERSHIP,(const char *)&mreq,sizeof(mreq))!=0)
        {
            hfprintf(stderr,"[hdns] join multicast group error!\r\n");
            closesocket(fd);
            return INVALID_SOCKET;
        }

        int ttl=255;
        setsockopt(fd,IPPROTO_IP,IP_MULTICAST_TTL,(const char *)&ttl,sizeof(ttl));
        int loop=1;
        setsockopt(fd,IPPROTO_IP,IP_MULTICAST_LOOP,(const char *)&loop,sizeof(loop));
        if(local_addr!="0.0.0.0")
        {
            struct in_addr interface_addr;
            if(inet_pton(AF_INET,local_addr.c_str(),&interface_addr)==1)
            {
                setsockopt(fd,IPPROTO_IP,IP_MULTICAST_IF,(const char *)&interface_addr,sizeof(interface_addr));
            }
        }
    }

    return fd;
}

static int hdns_main(void)
{
    HCPPSocketInit();

    uint16_t local_port=0;
    uint16_t remote_port=0;
    if(!parse_uint16(bind_port,&local_port))
    {
        hfprintf(stderr,"[hdns] invalid bind port:%s\r\n",bind_port.c_str());
        return -1;
    }
    if(!parse_uint16(server_port,&remote_port))
    {
        hfprintf(stderr,"[hdns] invalid server port:%s\r\n",server_port.c_str());
        return -1;
    }

    hdns_fd=socket_open(use_mdns,bind_addr,local_port);
    if(hdns_fd==INVALID_SOCKET)
    {
        return -1;
    }

    if(!resolve_server(server_addr,remote_port,&hdns_peer_addr))
    {
        closesocket(hdns_fd);
        hdns_fd=INVALID_SOCKET;
        return -1;
    }

    hprintf("[hdns] server=%s:%u mdns=%d\r\n",server_addr.c_str(),(unsigned)remote_port,use_mdns?1:0);
    hprintf("[hdns] query=%s type=%s class=%s%s\r\n",query_name.c_str(),type_name(query_type).c_str(),class_name(query_class).c_str(),(query_class&HDNS_CLASS_UNICAST_RESPONSE)?" qu":"");

    hdns_looker_t looker;
    hdns_looker_init(&looker,tool_send,tool_receive,tool_answer,tool_done,NULL);

    bool sent=false;
    if(use_mdns)
    {
        sent=hdns_looker_lookup_mdns_class(&looker,query_name.c_str(),query_type,query_class);
    }
    else
    {
        sent=hdns_looker_lookup(&looker,query_name.c_str(),query_type,query_class);
    }
    if(!sent)
    {
        hfprintf(stderr,"[hdns] send query error!\r\n");
        closesocket(hdns_fd);
        hdns_fd=INVALID_SOCKET;
        return -1;
    }

    bool got_response=false;
    std::chrono::steady_clock::time_point start=std::chrono::steady_clock::now();
    long remaining=wait_ms;
    while(remaining>0)
    {
        if(!wait_readable(hdns_fd,remaining))
        {
            break;
        }
        if(hdns_looker_loop(&looker,NULL,0))
        {
            got_response=true;
            if(!use_mdns)
            {
                break;
            }
        }
        long elapsed=(long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count();
        remaining=wait_ms-elapsed;
    }

    closesocket(hdns_fd);
    hdns_fd=INVALID_SOCKET;

    if(!got_response)
    {
        hfprintf(stderr,"[hdns] no response!\r\n");
        return -1;
    }
    return 0;
}

int main(int argc,char *argv[])
{
    check_args(argc,argv);

    show_banner();

    return hdns_main();
}
