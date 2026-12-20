/***************************************************************
 * Name:      hx509_addr.h
 * Purpose:   声明hx509 RFC 3779 IPAddrBlocks/ASIdentifiers接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX509_ADDR_H__
#define __HX509_ADDR_H__
#include "../../hdefaults.h"
#include "hx509_types.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/** \brief IANA地址族(AFI) */
#define HX509_RFC3779_AFI_IPV4 1
#define HX509_RFC3779_AFI_IPV6 2

/** \brief 子地址族(SAFI)规范值 */
#define HX509_RFC3779_SAFI_UNICAST 1
#define HX509_RFC3779_SAFI_MULTICAST 2
#define HX509_RFC3779_SAFI_UNICAST_MULTICAST 3

/** \brief 扩展解析OID(DER内容) */
#define HX509_RFC3779_OID_IP_ADDR_BLOCKS {0x2B,0x06,0x01,0x05,0x05,0x07,0x01,0x07}
#define HX509_RFC3779_OID_AS_IDENTIFIERS {0x2B,0x06,0x01,0x05,0x05,0x07,0x01,0x08}

#ifndef HX509_RFC3779_MAX_FAMILIES
#define HX509_RFC3779_MAX_FAMILIES 32
#endif
#ifndef HX509_RFC3779_MAX_ADDRESS_RANGES
#define HX509_RFC3779_MAX_ADDRESS_RANGES 256
#endif
#ifndef HX509_RFC3779_MAX_AS_RANGES
#define HX509_RFC3779_MAX_AS_RANGES 256
#endif

/** \brief RFC 3779解析状态
 */
typedef enum
{
    HX509_RFC3779_STATUS_OK                 = 0,    /**< 成功 */
    HX509_RFC3779_STATUS_ERROR              = 1,    /**< 通用错误/内存分配失败 */
    HX509_RFC3779_STATUS_INVALID_ARGUMENT   = 2,    /**< 参数非法 */
    HX509_RFC3779_STATUS_MALFORMED          = 3,    /**< DER/ASN.1畸形或尾随数据 */
    HX509_RFC3779_STATUS_NON_CANONICAL      = 4,    /**< 非规范编码(重复/乱序/重叠/相邻/可合并) */
    HX509_RFC3779_STATUS_UNSUPPORTED_AFI    = 5,    /**< 不支持的AFI */
    HX509_RFC3779_STATUS_RANGE_OVERFLOW     = 6,    /**< AS号超出32位无符号范围 */
    HX509_RFC3779_STATUS_TOO_MANY_ENTRIES   = 7,    /**< 条目数量超过上限 */
    HX509_RFC3779_STATUS_EXTENSION_NOT_FOUND = 8    /**< 证书不含目标扩展 */
} hx509_rfc3779_status_t;

/** \brief IP地址族条目
 */
typedef struct
{
    uint16_t afi;               /**< AFI(1=IPv4,2=IPv6) */
    uint8_t safi;               /**< SAFI(仅safi_present为true时有效) */
    bool safi_present;          /**< addressFamily是否携带SAFI字节 */
    bool inherit;               /**< 是否inherit */
    size_t range_count;         /**< 地址前缀/范围数量(inherit时为0) */
} hx509_ip_addr_family_t;

/** \brief IP地址前缀或范围
 *
 * min/max均为原始网络序地址(IPv4使用min[0..3]/max[0..3],其余为0;
 * IPv6使用完整16字节)。is_prefix为true时prefix_length为前缀位数(0..32/128),
 * min/max为对应前缀的起止地址;is_prefix为false时min/max为范围起止地址。
 */
typedef struct
{
    uint8_t min[16];
    uint8_t max[16];
    uint8_t prefix_length;
    bool is_prefix;
} hx509_ip_addr_range_t;

/** \brief AS号/RDI范围
 */
typedef struct
{
    uint32_t min;
    uint32_t max;
    bool is_range;              /**< false表示单个AS号(min==max) */
} hx509_as_range_t;

/** \brief ASIdentifierChoice条目
 */
typedef struct
{
    bool present;               /**< 是否提供该choice */
    bool inherit;               /**< 是否inherit */
    size_t range_count;         /**< AS号/范围数量(inherit或未提供时为0) */
} hx509_as_identifier_choice_t;

/** \brief ASIdentifiers choice索引 */
typedef enum
{
    HX509_RFC3779_ASNUM = 0,
    HX509_RFC3779_RDI   = 1
} hx509_rfc3779_as_choice_t;

typedef struct hx509_ip_addr_blocks hx509_ip_addr_blocks_t;
typedef struct hx509_as_identifiers hx509_as_identifiers_t;

/** \brief 解析IPAddrBlocks DER
 *
 * 严格校验DER编码与规范形式：拒绝尾随/畸形TLV、非法bit length与非零unused bits、
 * 重复/乱序/重叠/相邻条目、可表示为前缀的地址范围、未知AFI、数量超限。
 * 成功时返回由blocks持有、通过hx509_ip_addr_blocks_free释放的对象。
 */
bool hx509_ip_addr_blocks_parse(const uint8_t *der,size_t der_length,hx509_ip_addr_blocks_t **blocks,hx509_rfc3779_status_t *status);

/** \brief 释放IPAddrBlocks
 */
void hx509_ip_addr_blocks_free(hx509_ip_addr_blocks_t *blocks);

/** \brief 获取地址族数量
 */
size_t hx509_ip_addr_blocks_family_count(const hx509_ip_addr_blocks_t *blocks);

/** \brief 获取指定地址族信息
 */
bool hx509_ip_addr_blocks_family_get(const hx509_ip_addr_blocks_t *blocks,size_t index,hx509_ip_addr_family_t *family);

/** \brief 获取指定地址族下的前缀/范围
 */
bool hx509_ip_addr_blocks_range_get(const hx509_ip_addr_blocks_t *blocks,size_t family_index,size_t range_index,hx509_ip_addr_range_t *range);

/** \brief 获取地址族AFI(X509v3_addr_get_afi等价接口)
 */
uint16_t hx509_ip_addr_family_get_afi(const hx509_ip_addr_family_t *family);

/** \brief 获取地址族SAFI(X509v3_addr_get_safi等价接口)
 *
 * 未携带SAFI或参数为NULL时返回0。
 */
uint8_t hx509_ip_addr_family_get_safi(const hx509_ip_addr_family_t *family);

/** \brief 判断IPAddrBlocks是否为规范形式
 *
 * NULL视为空集合返回true。
 */
bool hx509_ip_addr_blocks_is_canonical(const hx509_ip_addr_blocks_t *blocks);

/** \brief 判断IPAddrBlocks是否使用inherit
 */
bool hx509_ip_addr_blocks_inherits(const hx509_ip_addr_blocks_t *blocks);

/** \brief 判断IPAddrBlocks a是否包含于b(X509v3_addr_subset等价接口)
 *
 * NULL视为空集合；任一方使用inherit时非空子集判断返回false。
 */
bool hx509_ip_addr_blocks_subset(const hx509_ip_addr_blocks_t *a,const hx509_ip_addr_blocks_t *b);

/** \brief 解析ASIdentifiers DER
 *
 * 严格校验DER编码与规范形式：拒绝尾随/畸形TLV、负数/非最小整数、AS号溢出32位、
 * 重复/乱序/重叠/相邻范围、单元素ASRange、数量超限。
 */
bool hx509_as_identifiers_parse(const uint8_t *der,size_t der_length,hx509_as_identifiers_t **identifiers,hx509_rfc3779_status_t *status);

/** \brief 释放ASIdentifiers
 */
void hx509_as_identifiers_free(hx509_as_identifiers_t *identifiers);

/** \brief 获取ASNum/RDI choice信息
 */
bool hx509_as_identifiers_choice_get(const hx509_as_identifiers_t *identifiers,unsigned int which,hx509_as_identifier_choice_t *choice);

/** \brief 获取ASNum/RDI下的范围条目
 */
bool hx509_as_identifiers_range_get(const hx509_as_identifiers_t *identifiers,unsigned int which,size_t index,hx509_as_range_t *range);

/** \brief 判断ASIdentifiers是否为规范形式(NULL返回true)
 */
bool hx509_as_identifiers_is_canonical(const hx509_as_identifiers_t *identifiers);

/** \brief 判断ASIdentifiers是否使用inherit
 */
bool hx509_as_identifiers_inherits(const hx509_as_identifiers_t *identifiers);

/** \brief 判断ASIdentifiers a是否包含于b(X509v3_asid_subset等价接口) */
bool hx509_as_identifiers_subset(const hx509_as_identifiers_t *a,const hx509_as_identifiers_t *b);

/** \brief 从证书扩展id-pe-ipAddrBlocks提取并解析IPAddrBlocks */
bool hx509_certificate_ip_addr_blocks_get(const uint8_t *cert_der,size_t cert_length,hx509_ip_addr_blocks_t **blocks,hx509_rfc3779_status_t *status);

/** \brief 从证书扩展id-pe-autonomousSysIds提取并解析ASIdentifiers */
bool hx509_certificate_as_identifiers_get(const uint8_t *cert_der,size_t cert_length,hx509_as_identifiers_t **identifiers,hx509_rfc3779_status_t *status);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX509_ADDR_H__
