/***************************************************************
 * Name:      hdns.h
 * Purpose:   声明hdns接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HDNS_H__
#define __HDNS_H__
#include "stdbool.h"
#include "stdint.h"
#include "stdlib.h"
#include "hdefaults.h"

/*
 * 参考标准:RFC1035、RFC3596、RFC6891、RFC6762、RFC6763
 *
 * DNS与mDNS使用相同的报文格式，mDNS主要使用组播地址与5353端口。
 */

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HDNS_PORT                                       53          /**< DNS端口 */
#define HDNS_MDNS_PORT                                  5353        /**< mDNS端口 */
#define HDNS_MDNS_IPV4_ADDR                             "224.0.0.251"
#define HDNS_MDNS_IPV6_ADDR                             "ff02::fb"
#define HDNS_MDNS_SERVICES_NAME                         "_services._dns-sd._udp.local"

#define HDNS_HEADER_LEN                                 12          /**< 报文头部长度 */

#ifndef HDNS_MAX_NAME_LEN
#define HDNS_MAX_NAME_LEN                               255         /**< 域名最大文本长度 */
#endif

#ifndef HDNS_MAX_PACKET_LEN
#define HDNS_MAX_PACKET_LEN                             1500        /**< 内部收发缓冲区长度 */
#endif

#ifndef HDNS_SERVER_MAX_QUESTIONS
#define HDNS_SERVER_MAX_QUESTIONS                       8           /**< 服务端单次处理的最大问题数 */
#endif

/*
 * 资源记录类型
 */
typedef enum
{
    HDNS_TYPE_A                                     = 1,
    HDNS_TYPE_NS                                    = 2,
    HDNS_TYPE_CNAME                                 = 5,
    HDNS_TYPE_SOA                                   = 6,
    HDNS_TYPE_PTR                                   = 12,
    HDNS_TYPE_MX                                    = 15,
    HDNS_TYPE_TXT                                   = 16,
    HDNS_TYPE_AAAA                                  = 28,
    HDNS_TYPE_SRV                                   = 33,
    HDNS_TYPE_OPT                                   = 41,
    HDNS_TYPE_ANY                                   = 255,
} hdns_type_t;

/*
 * 资源记录类
 */
typedef enum
{
    HDNS_CLASS_IN                                   = 1,
    HDNS_CLASS_CH                                   = 3,
    HDNS_CLASS_HS                                   = 4,
    HDNS_CLASS_NONE                                 = 254,
    HDNS_CLASS_ANY                                  = 255,
} hdns_class_t;

#define HDNS_CLASS_MASK                                 0x7FFF      /**< 类掩码 */
#define HDNS_CLASS_CACHE_FLUSH                          0x8000      /**< mDNS响应中清除缓存标志 */
#define HDNS_CLASS_UNICAST_RESPONSE                     0x8000      /**< mDNS查询中单播响应标志 */

/*
 * 操作码
 */
typedef enum
{
    HDNS_OPCODE_QUERY                               = 0,
    HDNS_OPCODE_IQUERY                              = 1,
    HDNS_OPCODE_STATUS                              = 2,
    HDNS_OPCODE_NOTIFY                              = 4,
    HDNS_OPCODE_UPDATE                              = 5,
} hdns_opcode_t;

/*
 * 响应码
 */
typedef enum
{
    HDNS_RCODE_NOERROR                              = 0,
    HDNS_RCODE_FORMERR                              = 1,
    HDNS_RCODE_SERVFAIL                             = 2,
    HDNS_RCODE_NXDOMAIN                             = 3,
    HDNS_RCODE_NOTIMP                               = 4,
    HDNS_RCODE_REFUSED                              = 5,
} hdns_rcode_t;

/*
 * 报文分段
 */
typedef enum
{
    HDNS_SECTION_ANSWER                             = 0,
    HDNS_SECTION_AUTHORITY                          = 1,
    HDNS_SECTION_ADDITIONAL                         = 2,
} hdns_section_t;

/*
 * 报文标志,与RFC1035一致的逻辑位。
 */
struct hdns_flags;
typedef struct hdns_flags hdns_flags_t;
struct hdns_flags
{
    uint16_t qr:1;                                  /**< 0:查询 1:响应 */
    uint16_t opcode:4;
    uint16_t aa:1;                                  /**< 权威回答 */
    uint16_t tc:1;                                  /**< 截断 */
    uint16_t rd:1;                                  /**< 期望递归 */
    uint16_t ra:1;                                  /**< 支持递归 */
    uint16_t z:1;                                   /**< 保留 */
    uint16_t ad:1;                                  /**< 认证数据 */
    uint16_t cd:1;                                  /**< 禁止检查 */
    uint16_t rcode:4;
};

/** \brief 标志解码(网络序->逻辑位)
 *
 * \param flags uint16_t 网络序标志
 * \return hdns_flags_t 逻辑标志
 *
 */
hdns_flags_t hdns_flags_decode(uint16_t flags);

/** \brief 标志编码(逻辑位->网络序)
 *
 * \param flags hdns_flags_t 逻辑标志
 * \return uint16_t 网络序标志
 *
 */
uint16_t hdns_flags_encode(hdns_flags_t flags);

struct hdns_header;
typedef struct hdns_header hdns_header_t;
struct hdns_header
{
    uint16_t id;
    hdns_flags_t flags;
    uint16_t qdcount;
    uint16_t ancount;
    uint16_t nscount;
    uint16_t arcount;
};

/** \brief 报文头部解码
 *
 * \param header hdns_header_t* 头部
 * \param data const uint8_t* 数据
 * \param data_len size_t 数据长度
 * \return bool 是否成功
 *
 */
bool hdns_header_decode(hdns_header_t *header,const uint8_t *data,size_t data_len);

/** \brief 报文头部编码
 *
 * \param header const hdns_header_t* 头部
 * \param data uint8_t* 数据
 * \param data_len size_t 数据长度
 * \return bool 是否成功
 *
 */
bool hdns_header_encode(const hdns_header_t *header,uint8_t *data,size_t data_len);

/** \brief 域名解码(支持压缩指针)
 *
 * \param packet const uint8_t* 报文
 * \param packet_len size_t 报文长度
 * \param offset size_t* 偏移，传入名称起始位置，传出名称之后的位置
 * \param name char* 域名缓冲区,不包含末尾的点
 * \param name_size size_t 域名缓冲区长度
 * \return bool 是否成功
 *
 */
bool hdns_name_decode(const uint8_t *packet,size_t packet_len,size_t *offset,char *name,size_t name_size);

/** \brief 域名编码(不使用压缩)
 *
 * \param packet uint8_t* 报文
 * \param packet_len size_t 报文长度
 * \param offset size_t* 偏移，传入写入位置，传出写入之后的位置
 * \param name const char* 域名，不包含末尾的点，根为"."或""
 * \return bool 是否成功
 *
 */
bool hdns_name_encode(uint8_t *packet,size_t packet_len,size_t *offset,const char *name);

/** \brief 域名比较(忽略大小写与末尾的点)
 *
 * \param a const char* 域名
 * \param b const char* 域名
 * \return bool 是否相等
 *
 */
bool hdns_name_is_equal(const char *a,const char *b);

struct hdns_question;
typedef struct hdns_question hdns_question_t;
struct hdns_question
{
    char name[HDNS_MAX_NAME_LEN+1];
    uint16_t type;
    uint16_t class_code;
};

/** \brief 问题解析
 *
 * \param question hdns_question_t* 问题
 * \param packet const uint8_t* 报文
 * \param packet_len size_t 报文长度
 * \param offset size_t* 偏移
 * \return bool 是否成功
 *
 */
bool hdns_question_parse(hdns_question_t *question,const uint8_t *packet,size_t packet_len,size_t *offset);

/** \brief 问题打包
 *
 * \param question const hdns_question_t* 问题
 * \param packet uint8_t* 报文
 * \param packet_len size_t 报文长度
 * \param offset size_t* 偏移
 * \return bool 是否成功
 *
 */
bool hdns_question_pack(const hdns_question_t *question,uint8_t *packet,size_t packet_len,size_t *offset);

struct hdns_record;
typedef struct hdns_record hdns_record_t;
struct hdns_record
{
    char name[HDNS_MAX_NAME_LEN+1];
    uint16_t type;
    uint16_t class_code;
    uint32_t ttl;
    const uint8_t *rdata;                           /**< 资源数据，指向报文内部 */
    uint16_t rdlength;
    size_t rdata_offset;                            /**< 资源数据相对报文起始位置的偏移 */
};

/** \brief 资源记录解析
 *
 * \param record hdns_record_t* 资源记录
 * \param packet const uint8_t* 报文
 * \param packet_len size_t 报文长度
 * \param offset size_t* 偏移
 * \return bool 是否成功
 *
 */
bool hdns_record_parse(hdns_record_t *record,const uint8_t *packet,size_t packet_len,size_t *offset);

/** \brief 资源记录打包(不使用压缩)
 *
 * \param record const hdns_record_t* 资源记录
 * \param packet uint8_t* 报文
 * \param packet_len size_t 报文长度
 * \param offset size_t* 偏移
 * \return bool 是否成功
 *
 */
bool hdns_record_pack(const hdns_record_t *record,uint8_t *packet,size_t packet_len,size_t *offset);

/** \brief 获取名称类资源记录(CNAME、NS、PTR等)的目标域名
 *
 * \param record const hdns_record_t* 资源记录
 * \param packet const uint8_t* 报文
 * \param packet_len size_t 报文长度
 * \param name char* 域名缓冲区
 * \param name_size size_t 域名缓冲区长度
 * \return bool 是否成功
 *
 */
bool hdns_record_name_get(const hdns_record_t *record,const uint8_t *packet,size_t packet_len,char *name,size_t name_size);

#define HDNS_ADDRESS_FAMILY_IPV4                        4
#define HDNS_ADDRESS_FAMILY_IPV6                        6
struct hdns_address;
typedef struct hdns_address hdns_address_t;
struct hdns_address
{
    uint8_t family;                                 /**< 4:IPv4 6:IPv6 */
    union
    {
        uint8_t v4[4];
        uint8_t v6[16];
    } address;
};

/** \brief 获取A或AAAA资源记录的地址
 *
 * \param record const hdns_record_t* 资源记录
 * \param address hdns_address_t* 地址
 * \return bool 是否成功
 *
 */
bool hdns_record_address_get(const hdns_record_t *record,hdns_address_t *address);

/** \brief 判断资源记录是否匹配问题
 *
 * 支持mDNS通配查询:qtype为ANY时不限类型，qclass为ANY时不限类。
 *
 * \param question const hdns_question_t* 问题
 * \param record const hdns_record_t* 资源记录
 * \return bool 是否匹配
 *
 */
bool hdns_question_match_record(const hdns_question_t *question,const hdns_record_t *record);

typedef bool (*hdns_question_parse_callback_t)(void *usr,const hdns_question_t *question);
typedef bool (*hdns_record_parse_callback_t)(void *usr,const hdns_record_t *record,hdns_section_t section);

/** \brief 报文解析
 *
 * \param packet const uint8_t* 报文
 * \param packet_len size_t 报文长度
 * \param header hdns_header_t* 头部，可为NULL
 * \param question_cb hdns_question_parse_callback_t 问题回调，可为NULL，返回false终止解析
 * \param record_cb hdns_record_parse_callback_t 资源记录回调，可为NULL，返回false终止解析
 * \param usr void* 用户参数
 * \return bool 是否成功
 *
 */
bool hdns_packet_parse(const uint8_t *packet,size_t packet_len,hdns_header_t *header,hdns_question_parse_callback_t question_cb,hdns_record_parse_callback_t record_cb,void *usr);

struct hdns_packet_builder;
typedef struct hdns_packet_builder hdns_packet_builder_t;
struct hdns_packet_builder
{
    uint8_t *packet;
    size_t packet_size;
    size_t offset;
    hdns_header_t header;                           /**< 头部，计数由添加函数自动维护 */
};

/** \brief 报文打包器初始化
 *
 * \param builder hdns_packet_builder_t* 打包器
 * \param packet uint8_t* 报文缓冲区
 * \param packet_size size_t 报文缓冲区长度
 * \param header const hdns_header_t* 头部(计数会被清零)
 * \return bool 是否成功
 *
 */
bool hdns_packet_builder_init(hdns_packet_builder_t *builder,uint8_t *packet,size_t packet_size,const hdns_header_t *header);

/** \brief 添加问题
 *
 * \param builder hdns_packet_builder_t* 打包器
 * \param question const hdns_question_t* 问题
 * \return bool 是否成功
 *
 */
bool hdns_packet_builder_add_question(hdns_packet_builder_t *builder,const hdns_question_t *question);

/** \brief 添加资源记录
 *
 * \param builder hdns_packet_builder_t* 打包器
 * \param section hdns_section_t 分段
 * \param record const hdns_record_t* 资源记录
 * \return bool 是否成功
 *
 */
bool hdns_packet_builder_add_record(hdns_packet_builder_t *builder,hdns_section_t section,const hdns_record_t *record);

/** \brief 批量添加资源记录
 *
 * \param builder hdns_packet_builder_t* 打包器
 * \param section hdns_section_t 分段
 * \param record const hdns_record_t* 资源记录数组
 * \param count size_t 资源记录数量
 * \return bool 是否成功,失败时本次添加的记录全部回滚
 *
 */
bool hdns_packet_builder_add_records(hdns_packet_builder_t *builder,hdns_section_t section,const hdns_record_t *record,size_t count);

/** \brief 完成打包
 *
 * \param builder hdns_packet_builder_t* 打包器
 * \return size_t 报文长度,0表示失败
 *
 */
size_t hdns_packet_builder_finish(hdns_packet_builder_t *builder);

/** \brief 一次性打包报文
 *
 * \param packet uint8_t* 报文缓冲区
 * \param packet_size size_t 报文缓冲区长度
 * \param packet_len size_t* 报文长度
 * \param header const hdns_header_t* 头部
 * \param question const hdns_question_t* 问题数组
 * \param question_count size_t 问题数量
 * \param answer const hdns_record_t* 回答数组
 * \param answer_count size_t 回答数量
 * \param authority const hdns_record_t* 权威数组
 * \param authority_count size_t 权威数量
 * \param additional const hdns_record_t* 附加数组
 * \param additional_count size_t 附加数量
 * \return bool 是否成功
 *
 */
bool hdns_packet_pack(uint8_t *packet,size_t packet_size,size_t *packet_len,const hdns_header_t *header,const hdns_question_t *question,size_t question_count,const hdns_record_t *answer,size_t answer_count,const hdns_record_t *authority,size_t authority_count,const hdns_record_t *additional,size_t additional_count);

struct hdns_looker;
typedef struct hdns_looker hdns_looker_t;
typedef void (*hdns_looker_sendpacket_t)(const hdns_looker_t *looker,const uint8_t *packet,size_t packet_size);
typedef size_t (*hdns_looker_receivepacket_t)(const hdns_looker_t *looker,uint8_t *packet,size_t packet_size);
typedef void (*hdns_looker_answer_t)(const hdns_looker_t *looker,size_t response_count,const hdns_record_t *record,hdns_section_t section);
typedef void (*hdns_looker_done_t)(const hdns_looker_t *looker,size_t response_count,uint8_t rcode,bool truncated);
struct hdns_looker
{
    hdns_looker_sendpacket_t sendpacket;
    hdns_looker_receivepacket_t receivepacket;
    hdns_looker_answer_t answer;
    hdns_looker_done_t done;
    uintptr_t usr;
    const uint8_t *packet;                          /**< 当前处理的报文，仅在回调中有效 */
    size_t packet_len;                              /**< 当前处理的报文长度 */
    struct
    {
        bool pending;
        bool mdns;
        uint16_t id;
        char name[HDNS_MAX_NAME_LEN+1];
        uint16_t type;
        uint16_t class_code;
        size_t response_count;                      /**< 当前查询已处理的响应数量，从1开始 */
    } query;
};

/** \brief 初始化DNS查询器
 *
 * \param looker hdns_looker_t* 查询器
 * \param sendpacket hdns_looker_sendpacket_t 发送数据包
 * \param receivepacket hdns_looker_receivepacket_t 接收数据包,可为NULL
 * \param answer hdns_looker_answer_t 资源记录回调,可为NULL,response_count表示当前响应序号（从1开始）
 * \param done hdns_looker_done_t 响应完成回调,可为NULL,response_count表示当前响应序号（从1开始）
 * \param usr void* 用户参数
 *
 */
void hdns_looker_init(hdns_looker_t *looker,hdns_looker_sendpacket_t sendpacket,hdns_looker_receivepacket_t receivepacket,hdns_looker_answer_t answer,hdns_looker_done_t done,void *usr);

/** \brief 发起DNS查询
 *
 * \param looker hdns_looker_t* 查询器
 * \param name const char* 域名
 * \param type uint16_t 类型
 * \param class_code uint16_t 类
 * \return bool 是否成功
 *
 */
bool hdns_looker_lookup(hdns_looker_t *looker,const char *name,uint16_t type,uint16_t class_code);

/** \brief 发起mDNS查询
 *
 * \param looker hdns_looker_t* 查询器
 * \param name const char* 域名
 * \param type uint16_t 类型
 * \return bool 是否成功
 *
 */
bool hdns_looker_lookup_mdns(hdns_looker_t *looker,const char *name,uint16_t type);

/** \brief 发起mDNS查询(指定类)
 *
 * \param looker hdns_looker_t* 查询器
 * \param name const char* 域名
 * \param type uint16_t 类型,可为HDNS_TYPE_ANY
 * \param class_code uint16_t 类,可为HDNS_CLASS_ANY,可或上HDNS_CLASS_UNICAST_RESPONSE请求单播响应
 * \return bool 是否成功
 *
 */
bool hdns_looker_lookup_mdns_class(hdns_looker_t *looker,const char *name,uint16_t type,uint16_t class_code);

/** \brief 发起mDNS通配查询(qtype ANY、qclass ANY)
 *
 * \param looker hdns_looker_t* 查询器
 * \param name const char* 域名
 * \return bool 是否成功
 *
 */
bool hdns_looker_lookup_mdns_any(hdns_looker_t *looker,const char *name);

/** \brief 发起mDNS服务类型枚举查询(PTR _services._dns-sd._udp.<domain>)
 *
 * \param looker hdns_looker_t* 查询器
 * \param domain const char* 域名，为NULL或空字符串时使用local
 * \return bool 是否成功
 *
 */
bool hdns_looker_lookup_mdns_services(hdns_looker_t *looker,const char *domain);

/** \brief 取消查询
 *
 * \param looker hdns_looker_t* 查询器
 *
 */
void hdns_looker_cancel(hdns_looker_t *looker);

/** \brief 查询器循环
 *
 * \param looker hdns_looker_t* 查询器
 * \param packet const uint8_t* 数据包,为NULL时调用内部函数接收
 * \param packet_size size_t 数据包长度
 * \return bool 是否正确处理
 *
 */
bool hdns_looker_loop(hdns_looker_t *looker,const uint8_t *packet,size_t packet_size);

struct hdns_server;
typedef struct hdns_server hdns_server_t;
typedef void (*hdns_server_sendpacket_t)(const hdns_server_t *server,const uint8_t *packet,size_t packet_size,const void *addr,size_t addr_size);
typedef size_t (*hdns_server_receivepacket_t)(const hdns_server_t *server,uint8_t *packet,size_t packet_size,void *addr,size_t *addr_size);
typedef bool (*hdns_server_answer_t)(const hdns_server_t *server,const hdns_question_t *question,hdns_packet_builder_t *response);
struct hdns_server
{
    hdns_server_sendpacket_t sendpacket;
    hdns_server_receivepacket_t receivepacket;
    hdns_server_answer_t answer;
    uintptr_t usr;
    bool mdns;                                      /**< mDNS模式，响应不包含问题段且ID为0 */
};

/** \brief 初始化DNS服务端
 *
 * \param server hdns_server_t* 服务端
 * \param sendpacket hdns_server_sendpacket_t 发送数据包
 * \param receivepacket hdns_server_receivepacket_t 接收数据包,可为NULL
 * \param answer hdns_server_answer_t 回答回调,可为NULL，返回false终止后续问题的处理
 * \param usr void* 用户参数
 *
 */
void hdns_server_init(hdns_server_t *server,hdns_server_sendpacket_t sendpacket,hdns_server_receivepacket_t receivepacket,hdns_server_answer_t answer,void *usr);

/** \brief 设置服务端为mDNS模式
 *
 * \param server hdns_server_t* 服务端
 * \param mdns bool 是否为mDNS模式
 *
 */
void hdns_server_set_mdns(hdns_server_t *server,bool mdns);

/** \brief DNS服务端循环
 *
 * \param server hdns_server_t* 服务端
 * \param packet const uint8_t* 数据包,为NULL时调用内部函数接收
 * \param packet_size size_t 数据包长度
 * \param addr const void * 客户端地址
 * \param addr_size size_t 客户端地址大小
 * \return bool 是否正常运行
 *
 */
bool hdns_server_loop(hdns_server_t *server,const uint8_t *packet,size_t packet_size,const void *addr,size_t addr_size);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HDNS_H__
