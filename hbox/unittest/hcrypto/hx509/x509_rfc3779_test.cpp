/*
 * hbox 单元测试
 * X.509 RFC 3779 IPAddrBlocks/ASIdentifiers解析与证书扩展测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "hbox.h"

/* 规范DER样本：IPv4前缀/范围、SAFI 1/2、IPv6前缀。 */
static const uint8_t rfc3779_ip_v1[]=
{
    0x30,0x46,0x30,0x13,0x04,0x02,0x00,0x01,0x30,0x0D,0x03,0x04,0x00,0xC0,0x00,0x02,
    0x03,0x05,0x07,0xC6,0x33,0x64,0x80,0x30,0x17,0x04,0x03,0x00,0x01,0x01,0x30,0x10,
    0x30,0x0E,0x03,0x05,0x00,0xC0,0xA8,0x00,0x01,0x03,0x05,0x00,0xC0,0xA8,0x00,0xFE,
    0x30,0x07,0x04,0x03,0x00,0x01,0x02,0x05,0x00,0x30,0x0D,0x04,0x02,0x00,0x02,0x30,
    0x07,0x03,0x05,0x00,0x20,0x01,0x0D,0xB8,
};
static const size_t rfc3779_ip_v1_length=sizeof(rfc3779_ip_v1);

/* 规范DER样本：IPv6前缀与IPv6 SAFI=3范围。 */
static const uint8_t rfc3779_ip_v2[]=
{
    0x30,0x40,0x30,0x0D,0x04,0x02,0x00,0x02,0x30,0x07,0x03,0x05,0x00,0x20,0x01,0x06,
    0x70,0x30,0x2F,0x04,0x03,0x00,0x02,0x03,0x30,0x28,0x30,0x26,0x03,0x11,0x00,0x20,
    0x01,0x0D,0xB8,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x03,
    0x11,0x00,0x20,0x01,0x0D,0xB8,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0xFE,
};
static const size_t rfc3779_ip_v2_length=sizeof(rfc3779_ip_v2);

/* 规范DER样本：ASNum id+range与RDI inherit。 */
static const uint8_t rfc3779_as_v1[]=
{
    0x30,0x19,0xA0,0x13,0x30,0x11,0x02,0x03,0x00,0xFB,0xF0,0x30,0x0A,0x02,0x03,0x00,
    0xFB,0xF4,0x02,0x03,0x00,0xFB,0xFE,0xA1,0x02,0x05,0x00,
};
static const size_t rfc3779_as_v1_length=sizeof(rfc3779_as_v1);

/* 规范DER样本：ASNum最大32位值与RDI id/range/id。 */
static const uint8_t rfc3779_as_v2[]=
{
    0x30,0x20,0xA0,0x09,0x30,0x07,0x02,0x05,0x00,0xFF,0xFF,0xFF,0xFF,0xA1,0x13,0x30,
    0x11,0x02,0x01,0x64,0x30,0x08,0x02,0x02,0x00,0xC8,0x02,0x02,0x00,0xFA,0x02,0x02,
    0x01,0x2C,
};
static const size_t rfc3779_as_v2_length=sizeof(rfc3779_as_v2);

static void rfc3779_push_length(std::vector<uint8_t> &out,size_t length)
{
    if(length<128)
    {
        out.push_back((uint8_t)length);
        return;
    }
    size_t bytes=0;
    size_t value=length;
    while(value>0)
    {
        value>>=8;
        bytes++;
    }
    out.push_back((uint8_t)(0x80|bytes));
    for(size_t i=0; i<bytes; i++)
    {
        out.push_back((uint8_t)(length>>(8*(bytes-1-i))));
    }
}

static std::vector<uint8_t> rfc3779_tlv(uint8_t tag,const std::vector<uint8_t> &content)
{
    std::vector<uint8_t> out;
    out.push_back(tag);
    rfc3779_push_length(out,content.size());
    out.insert(out.end(),content.begin(),content.end());
    return out;
}

static std::vector<uint8_t> rfc3779_concat(const std::vector<uint8_t> &left,const std::vector<uint8_t> &right)
{
    std::vector<uint8_t> out=left;
    out.insert(out.end(),right.begin(),right.end());
    return out;
}

static std::vector<uint8_t> rfc3779_bitstring(const std::vector<uint8_t> &data,uint8_t unused)
{
    std::vector<uint8_t> content;
    content.push_back(unused);
    content.insert(content.end(),data.begin(),data.end());
    return rfc3779_tlv(0x03,content);
}

static std::vector<uint8_t> rfc3779_prefix_v4(uint8_t a,uint8_t b,uint8_t c,uint8_t d,unsigned int bits)
{
    uint8_t address[4]={a,b,c,d};
    size_t bytes=(bits+7)/8;
    std::vector<uint8_t> data(address,address+bytes);
    uint8_t unused=(uint8_t)((8-(bits%8))%8);
    if(unused!=0 && !data.empty())
    {
        data.back()&=(uint8_t)(0xFFu<<unused);
    }
    return rfc3779_bitstring(data,unused);
}

static std::vector<uint8_t> rfc3779_prefix_v6(const uint8_t address[16],unsigned int bits)
{
    size_t bytes=(bits+7)/8;
    std::vector<uint8_t> data(address,address+bytes);
    uint8_t unused=(uint8_t)((8-(bits%8))%8);
    if(unused!=0 && !data.empty())
    {
        data.back()&=(uint8_t)(0xFFu<<unused);
    }
    return rfc3779_bitstring(data,unused);
}

static std::vector<uint8_t> rfc3779_range_v4(const uint8_t min[4],const uint8_t max[4])
{
    return rfc3779_tlv(0x30,rfc3779_concat(rfc3779_bitstring(std::vector<uint8_t>(min,min+4),0),
                                           rfc3779_bitstring(std::vector<uint8_t>(max,max+4),0)));
}

static std::vector<uint8_t> rfc3779_inherit(void)
{
    return rfc3779_tlv(0x05,{});
}

static std::vector<uint8_t> rfc3779_family(uint16_t afi,int safi,const std::vector<uint8_t> &choice)
{
    std::vector<uint8_t> family_bytes;
    family_bytes.push_back((uint8_t)(afi>>8));
    family_bytes.push_back((uint8_t)afi);
    if(safi>=0)
    {
        family_bytes.push_back((uint8_t)safi);
    }
    return rfc3779_tlv(0x30,rfc3779_concat(rfc3779_tlv(0x04,family_bytes),choice));
}

static std::vector<uint8_t> rfc3779_family_ranges(uint16_t afi,int safi,const std::vector<uint8_t> &ranges)
{
    return rfc3779_family(afi,safi,rfc3779_tlv(0x30,ranges));
}

static std::vector<uint8_t> rfc3779_outer(const std::vector<uint8_t> &content)
{
    return rfc3779_tlv(0x30,content);
}

static std::vector<uint8_t> rfc3779_as_integer(uint32_t value)
{
    std::vector<uint8_t> out;
    bool started=false;
    for(int shift=24; shift>=0; shift-=8)
    {
        uint8_t byte=(uint8_t)(value>>shift);
        if(!started && (byte==0) && (shift!=0))
        {
            continue;
        }
        started=true;
        out.push_back(byte);
    }
    if(((out.size()>0) && ((out[0]&0x80)!=0)) || out.empty())
    {
        out.insert(out.begin(),0);
    }
    return rfc3779_tlv(0x02,out);
}

static std::vector<uint8_t> rfc3779_as_choice(const std::vector<uint8_t> &content)
{
    return rfc3779_tlv(0xA0,content);
}

static bool rfc3779_parse_ip(const std::vector<uint8_t> &der,hx509_rfc3779_status_t expected_status,bool expected_ok,const char *label)
{
    hx509_ip_addr_blocks_t *blocks=NULL;
    hx509_rfc3779_status_t status=HX509_RFC3779_STATUS_ERROR;
    bool parsed=hx509_ip_addr_blocks_parse(der.data(),der.size(),&blocks,&status);
    bool ok=(parsed==expected_ok);
    if(parsed && (status!=HX509_RFC3779_STATUS_OK))
    {
        ok=false;
    }
    if(!expected_ok && (status!=expected_status))
    {
        printf("hcrypto x509 rfc3779 ip %s: status=%d expected=%d\r\n",label,(int)status,(int)expected_status);
        ok=false;
    }
    if(!parsed && (blocks!=NULL))
    {
        ok=false;
    }
    if(!ok)
    {
        printf("hcrypto x509 rfc3779 ip %s: %s\r\n",label,ok?"ok":"failed");
    }
    hx509_ip_addr_blocks_free(blocks);
    return ok;
}

static bool rfc3779_parse_as(const std::vector<uint8_t> &der,hx509_rfc3779_status_t expected_status,bool expected_ok,const char *label)
{
    hx509_as_identifiers_t *identifiers=NULL;
    hx509_rfc3779_status_t status=HX509_RFC3779_STATUS_ERROR;
    bool parsed=hx509_as_identifiers_parse(der.data(),der.size(),&identifiers,&status);
    bool ok=(parsed==expected_ok);
    if(expected_ok && (status!=HX509_RFC3779_STATUS_OK))
    {
        ok=false;
    }
    if(!expected_ok && (status!=expected_status))
    {
        printf("hcrypto x509 rfc3779 as %s: status=%d expected=%d\r\n",label,(int)status,(int)expected_status);
        ok=false;
    }
    if(!parsed && (identifiers!=NULL))
    {
        ok=false;
    }
    if(!ok)
    {
        printf("hcrypto x509 rfc3779 as %s: failed\r\n",label);
    }
    hx509_as_identifiers_free(identifiers);
    return ok;
}

static bool rfc3779_test_ip_vectors(void)
{
    bool ok=true;
    {
        hx509_ip_addr_blocks_t *blocks=NULL;
        hx509_rfc3779_status_t status=HX509_RFC3779_STATUS_ERROR;
        bool parsed=hx509_ip_addr_blocks_parse(rfc3779_ip_v1,rfc3779_ip_v1_length,&blocks,&status);
        ok=ok && parsed && (status==HX509_RFC3779_STATUS_OK) && (blocks!=NULL);
        if(parsed)
        {
            hx509_ip_addr_family_t family;
            hx509_ip_addr_range_t range;
            ok=ok && (hx509_ip_addr_blocks_family_count(blocks)==4);
            ok=ok && hx509_ip_addr_blocks_family_get(blocks,0,&family);
            ok=ok && (family.afi==HX509_RFC3779_AFI_IPV4) && !family.safi_present
                   && !family.inherit && (family.range_count==2)
                   && (hx509_ip_addr_family_get_afi(&family)==1)
                   && (hx509_ip_addr_family_get_safi(&family)==0);
            ok=ok && hx509_ip_addr_blocks_range_get(blocks,0,0,&range);
            ok=ok && range.is_prefix && (range.prefix_length==24)
                   && (range.min[0]==192) && (range.min[1]==0) && (range.min[2]==2) && (range.min[3]==0)
                   && (range.max[0]==192) && (range.max[1]==0) && (range.max[2]==2) && (range.max[3]==255);
            ok=ok && hx509_ip_addr_blocks_range_get(blocks,0,1,&range);
            ok=ok && range.is_prefix && (range.prefix_length==25)
                   && (range.min[3]==128) && (range.max[3]==255);
            ok=ok && !hx509_ip_addr_blocks_range_get(blocks,0,2,&range);

            ok=ok && hx509_ip_addr_blocks_family_get(blocks,1,&family);
            ok=ok && (family.afi==1) && family.safi_present && (family.safi==1)
                   && (hx509_ip_addr_family_get_safi(&family)==1)
                   && !family.inherit && (family.range_count==1);
            ok=ok && hx509_ip_addr_blocks_range_get(blocks,1,0,&range);
            ok=ok && !range.is_prefix
                   && (range.min[0]==192) && (range.min[1]==168) && (range.min[2]==0) && (range.min[3]==1)
                   && (range.max[0]==192) && (range.max[1]==168) && (range.max[2]==0) && (range.max[3]==254);

            ok=ok && hx509_ip_addr_blocks_family_get(blocks,2,&family);
            ok=ok && (family.afi==1) && family.safi_present && (family.safi==2)
                   && family.inherit && (family.range_count==0)
                   && !hx509_ip_addr_blocks_range_get(blocks,2,0,&range);

            ok=ok && hx509_ip_addr_blocks_family_get(blocks,3,&family);
            ok=ok && (family.afi==2) && !family.safi_present && !family.inherit
                   && (family.range_count==1);
            ok=ok && hx509_ip_addr_blocks_range_get(blocks,3,0,&range);
            ok=ok && range.is_prefix && (range.prefix_length==32)
                   && (range.min[0]==0x20) && (range.min[1]==0x01) && (range.min[2]==0x0D) && (range.min[3]==0xB8)
                   && (range.max[0]==0x20) && (range.max[1]==0x01) && (range.max[2]==0x0D) && (range.max[3]==0xB8)
                   && (range.max[5]==0xFF);
            ok=ok && hx509_ip_addr_blocks_is_canonical(blocks)
                   && hx509_ip_addr_blocks_inherits(blocks);
        }
        printf("hcrypto x509 rfc3779 ip vector1: %s\r\n",ok?"ok":"failed");
        hx509_ip_addr_blocks_free(blocks);
    }
    {
        hx509_ip_addr_blocks_t *blocks=NULL;
        hx509_rfc3779_status_t status=HX509_RFC3779_STATUS_ERROR;
        bool parsed=hx509_ip_addr_blocks_parse(rfc3779_ip_v2,rfc3779_ip_v2_length,&blocks,&status);
        bool valid=parsed && (status==HX509_RFC3779_STATUS_OK)
                   && (hx509_ip_addr_blocks_family_count(blocks)==2);
        if(valid)
        {
            hx509_ip_addr_family_t family;
            hx509_ip_addr_range_t range;
            valid=valid && hx509_ip_addr_blocks_family_get(blocks,0,&family)
                  && (family.afi==HX509_RFC3779_AFI_IPV6) && !family.inherit
                  && hx509_ip_addr_blocks_range_get(blocks,0,0,&range)
                  && range.is_prefix && (range.prefix_length==32)
                  && (range.min[0]==0x20) && (range.min[2]==0x06) && (range.min[3]==0x70);
            valid=valid && hx509_ip_addr_blocks_family_get(blocks,1,&family)
                  && family.safi_present && (family.safi==HX509_RFC3779_SAFI_UNICAST_MULTICAST)
                  && (hx509_ip_addr_family_get_safi(&family)==3)
                  && hx509_ip_addr_blocks_range_get(blocks,1,0,&range)
                  && !range.is_prefix && (range.min[15]==1) && (range.max[15]==0xFE)
                  && !hx509_ip_addr_blocks_inherits(blocks);
        }
        printf("hcrypto x509 rfc3779 ip vector2: %s\r\n",valid?"ok":"failed");
        ok=valid && ok;
        hx509_ip_addr_blocks_free(blocks);
    }
    return ok;
}

static bool rfc3779_test_as_vectors(void)
{
    bool ok=true;
    {
        hx509_as_identifiers_t *identifiers=NULL;
        hx509_rfc3779_status_t status=HX509_RFC3779_STATUS_ERROR;
        bool parsed=hx509_as_identifiers_parse(rfc3779_as_v1,rfc3779_as_v1_length,&identifiers,&status);
        bool valid=parsed && (status==HX509_RFC3779_STATUS_OK) && (identifiers!=NULL);
        if(valid)
        {
            hx509_as_identifier_choice_t choice;
            hx509_as_range_t range;
            valid=valid && hx509_as_identifiers_choice_get(identifiers,HX509_RFC3779_ASNUM,&choice)
                  && choice.present && !choice.inherit && (choice.range_count==2)
                  && hx509_as_identifiers_range_get(identifiers,HX509_RFC3779_ASNUM,0,&range)
                  && !range.is_range && (range.min==64496) && (range.max==64496)
                  && hx509_as_identifiers_range_get(identifiers,HX509_RFC3779_ASNUM,1,&range)
                  && range.is_range && (range.min==64500) && (range.max==64510)
                  && !hx509_as_identifiers_range_get(identifiers,HX509_RFC3779_ASNUM,2,&range);
            valid=valid && hx509_as_identifiers_choice_get(identifiers,HX509_RFC3779_RDI,&choice)
                  && choice.present && choice.inherit && (choice.range_count==0)
                  && hx509_as_identifiers_is_canonical(identifiers)
                  && hx509_as_identifiers_inherits(identifiers)
                  && !hx509_as_identifiers_choice_get(identifiers,2,&choice)
                  && !hx509_as_identifiers_range_get(identifiers,HX509_RFC3779_RDI,0,&range);
        }
        printf("hcrypto x509 rfc3779 as vector1: %s\r\n",valid?"ok":"failed");
        ok=valid && ok;
        hx509_as_identifiers_free(identifiers);
    }
    {
        hx509_as_identifiers_t *identifiers=NULL;
        hx509_rfc3779_status_t status=HX509_RFC3779_STATUS_ERROR;
        bool parsed=hx509_as_identifiers_parse(rfc3779_as_v2,rfc3779_as_v2_length,&identifiers,&status);
        bool valid=parsed && (status==HX509_RFC3779_STATUS_OK);
        if(valid)
        {
            hx509_as_identifier_choice_t choice;
            hx509_as_range_t range;
            valid=valid && hx509_as_identifiers_choice_get(identifiers,HX509_RFC3779_ASNUM,&choice)
                  && choice.present && !choice.inherit && (choice.range_count==1)
                  && hx509_as_identifiers_range_get(identifiers,HX509_RFC3779_ASNUM,0,&range)
                  && !range.is_range && (range.min==0xFFFFFFFFu) && (range.max==0xFFFFFFFFu);
            valid=valid && hx509_as_identifiers_choice_get(identifiers,HX509_RFC3779_RDI,&choice)
                  && choice.present && !choice.inherit && (choice.range_count==3)
                  && hx509_as_identifiers_range_get(identifiers,HX509_RFC3779_RDI,0,&range)
                  && !range.is_range && (range.min==100)
                  && hx509_as_identifiers_range_get(identifiers,HX509_RFC3779_RDI,1,&range)
                  && range.is_range && (range.min==200) && (range.max==250)
                  && hx509_as_identifiers_range_get(identifiers,HX509_RFC3779_RDI,2,&range)
                  && !range.is_range && (range.min==300)
                  && hx509_as_identifiers_is_canonical(identifiers)
                  && !hx509_as_identifiers_inherits(identifiers);
        }
        printf("hcrypto x509 rfc3779 as vector2: %s\r\n",valid?"ok":"failed");
        ok=valid && ok;
        hx509_as_identifiers_free(identifiers);
    }
    return ok;
}

static bool rfc3779_test_subset(void)
{
    bool ok=true;
    {
        std::vector<uint8_t> child_ranges=rfc3779_concat(
            rfc3779_prefix_v4(192,0,2,0,24),
            rfc3779_prefix_v4(198,51,100,128,25));
        std::vector<uint8_t> child= rfc3779_outer(rfc3779_family_ranges(1,-1,child_ranges));
        std::vector<uint8_t> parent_ranges=rfc3779_concat(
            rfc3779_prefix_v4(192,0,0,0,16),
            rfc3779_prefix_v4(198,51,100,0,24));
        std::vector<uint8_t> parent=rfc3779_outer(rfc3779_family_ranges(1,-1,parent_ranges));
        std::vector<uint8_t> inherit_child=rfc3779_outer(rfc3779_family(1,-1,rfc3779_inherit()));
        hx509_ip_addr_blocks_t *child_blocks=NULL,*parent_blocks=NULL,*inherit_blocks=NULL;
        hx509_rfc3779_status_t status=HX509_RFC3779_STATUS_ERROR;
        bool parsed=hx509_ip_addr_blocks_parse(child.data(),child.size(),&child_blocks,&status)
                    && hx509_ip_addr_blocks_parse(parent.data(),parent.size(),&parent_blocks,&status)
                    && hx509_ip_addr_blocks_parse(inherit_child.data(),inherit_child.size(),&inherit_blocks,&status);
        bool subset_ok=parsed
                       && hx509_ip_addr_blocks_subset(child_blocks,parent_blocks)
                       && !hx509_ip_addr_blocks_subset(parent_blocks,child_blocks)
                       && hx509_ip_addr_blocks_subset(child_blocks,child_blocks)
                       && hx509_ip_addr_blocks_subset(NULL,parent_blocks)
                       && hx509_ip_addr_blocks_subset(NULL,NULL)
                       && !hx509_ip_addr_blocks_subset(parent_blocks,NULL)
                       && !hx509_ip_addr_blocks_subset(inherit_blocks,parent_blocks)
                       && !hx509_ip_addr_blocks_subset(child_blocks,inherit_blocks);
        printf("hcrypto x509 rfc3779 ip subset: %s\r\n",subset_ok?"ok":"failed");
        ok=subset_ok && ok;
        hx509_ip_addr_blocks_free(child_blocks);
        hx509_ip_addr_blocks_free(parent_blocks);
        hx509_ip_addr_blocks_free(inherit_blocks);
    }
    {
        std::vector<uint8_t> child_asnum=rfc3779_concat(
            rfc3779_as_integer(64496),
            rfc3779_tlv(0x30,rfc3779_concat(rfc3779_as_integer(64500),rfc3779_as_integer(64510))));
        std::vector<uint8_t> child=rfc3779_outer(rfc3779_as_choice(rfc3779_tlv(0x30,child_asnum)));
        std::vector<uint8_t> parent_range=rfc3779_tlv(0x30,rfc3779_concat(rfc3779_as_integer(64496),rfc3779_as_integer(64510)));
        std::vector<uint8_t> parent=rfc3779_outer(rfc3779_as_choice(rfc3779_tlv(0x30,parent_range)));
        std::vector<uint8_t> inherit_as=rfc3779_outer(rfc3779_as_choice(rfc3779_inherit()));
        hx509_as_identifiers_t *child_ids=NULL,*parent_ids=NULL,*inherit_ids=NULL;
        hx509_rfc3779_status_t status=HX509_RFC3779_STATUS_ERROR;
        bool parsed=hx509_as_identifiers_parse(child.data(),child.size(),&child_ids,&status)
                    && hx509_as_identifiers_parse(parent.data(),parent.size(),&parent_ids,&status)
                    && hx509_as_identifiers_parse(inherit_as.data(),inherit_as.size(),&inherit_ids,&status);
        bool subset_ok=parsed
                       && hx509_as_identifiers_subset(child_ids,parent_ids)
                       && !hx509_as_identifiers_subset(parent_ids,child_ids)
                       && hx509_as_identifiers_subset(child_ids,child_ids)
                       && hx509_as_identifiers_subset(NULL,parent_ids)
                       && hx509_as_identifiers_subset(NULL,NULL)
                       && !hx509_as_identifiers_subset(parent_ids,NULL)
                       && !hx509_as_identifiers_subset(inherit_ids,parent_ids)
                       && !hx509_as_identifiers_subset(child_ids,inherit_ids);
        printf("hcrypto x509 rfc3779 as subset: %s\r\n",subset_ok?"ok":"failed");
        ok=subset_ok && ok;
        hx509_as_identifiers_free(child_ids);
        hx509_as_identifiers_free(parent_ids);
        hx509_as_identifiers_free(inherit_ids);
    }
    return ok;
}

static bool rfc3779_test_ip_malformed(void)
{
    bool ok=true;
    std::vector<uint8_t> prefix=rfc3779_prefix_v4(192,0,2,0,24);
    std::vector<uint8_t> family=rfc3779_family_ranges(1,-1,prefix);
    std::vector<uint8_t> good=rfc3779_outer(family);
    {
        std::vector<uint8_t> trailing=good;
        trailing.push_back(0x00);
        ok=rfc3779_parse_ip(trailing,HX509_RFC3779_STATUS_MALFORMED,false,"trailing") && ok;
    }
    {
        std::vector<uint8_t> bad_family=rfc3779_family_ranges(1,-1,prefix);
        bad_family[3]=0x01;
        ok=rfc3779_parse_ip(rfc3779_outer(bad_family),HX509_RFC3779_STATUS_MALFORMED,false,"family-len") && ok;
    }
    {
        std::vector<uint8_t> bad_afi=rfc3779_outer(rfc3779_family(3,-1,rfc3779_tlv(0x30,prefix)));
        ok=rfc3779_parse_ip(bad_afi,HX509_RFC3779_STATUS_UNSUPPORTED_AFI,false,"unsupported-afi") && ok;
    }
    {
        std::vector<uint8_t> duplicate=rfc3779_outer(rfc3779_concat(family,family));
        ok=rfc3779_parse_ip(duplicate,HX509_RFC3779_STATUS_NON_CANONICAL,false,"duplicate-family") && ok;
    }
    {
        uint8_t address[16]={0};
        std::vector<uint8_t> v6_prefix=rfc3779_prefix_v6(address,32);
        std::vector<uint8_t> outoforder=rfc3779_outer(rfc3779_concat(
            rfc3779_family_ranges(2,-1,v6_prefix),family));
        ok=rfc3779_parse_ip(outoforder,HX509_RFC3779_STATUS_NON_CANONICAL,false,"family-order") && ok;
    }
    {
        std::vector<uint8_t> empty_choice=rfc3779_outer(rfc3779_family_ranges(1,-1,{}));
        ok=rfc3779_parse_ip(empty_choice,HX509_RFC3779_STATUS_NON_CANONICAL,false,"empty-ranges") && ok;
    }
    {
        std::vector<uint8_t> bad_null=rfc3779_outer(rfc3779_family(1,-1,rfc3779_tlv(0x05,{0x00})));
        ok=rfc3779_parse_ip(bad_null,HX509_RFC3779_STATUS_MALFORMED,false,"bad-null") && ok;
    }
    {
        std::vector<uint8_t> bad_unused= rfc3779_outer(rfc3779_family_ranges(1,-1,
            rfc3779_tlv(0x03,{0x08,0xC0,0x00,0x02,0x01})));
        ok=rfc3779_parse_ip(bad_unused,HX509_RFC3779_STATUS_MALFORMED,false,"unused-8") && ok;
    }
    {
        std::vector<uint8_t> too_long=rfc3779_outer(rfc3779_family_ranges(1,-1,
            rfc3779_tlv(0x03,{0x00,0xC0,0x00,0x02,0x00,0x00})));
        ok=rfc3779_parse_ip(too_long,HX509_RFC3779_STATUS_MALFORMED,false,"prefix-too-long") && ok;
    }
    {
        std::vector<uint8_t> nonzero_unused=rfc3779_outer(rfc3779_family_ranges(1,-1,
            rfc3779_tlv(0x03,{0x07,0xC6,0x33,0x64,0x81})));
        ok=rfc3779_parse_ip(nonzero_unused,HX509_RFC3779_STATUS_MALFORMED,false,"nonzero-unused") && ok;
    }
    {
        uint8_t min[4]={192,168,0,255};
        uint8_t max[4]={192,168,0,0};
        std::vector<uint8_t> inverted=rfc3779_outer(rfc3779_family_ranges(1,-1,rfc3779_range_v4(min,max)));
        ok=rfc3779_parse_ip(inverted,HX509_RFC3779_STATUS_NON_CANONICAL,false,"inverted-range") && ok;
    }
    {
        uint8_t min[4]={192,168,0,0};
        uint8_t max[4]={192,168,0,255};
        std::vector<uint8_t> as_prefix=rfc3779_outer(rfc3779_family_ranges(1,-1,rfc3779_range_v4(min,max)));
        ok=rfc3779_parse_ip(as_prefix,HX509_RFC3779_STATUS_NON_CANONICAL,false,"range-as-prefix") && ok;
    }
    {
        std::vector<uint8_t> adjacent_prefixes=rfc3779_concat(
            rfc3779_prefix_v4(192,168,0,0,25),rfc3779_prefix_v4(192,168,0,128,25));
        std::vector<uint8_t> adjacent=rfc3779_outer(rfc3779_family_ranges(1,-1,adjacent_prefixes));
        ok=rfc3779_parse_ip(adjacent,HX509_RFC3779_STATUS_NON_CANONICAL,false,"adjacent-prefixes") && ok;
    }
    {
        std::vector<uint8_t> duplicate_prefixes=rfc3779_concat(prefix,prefix);
        std::vector<uint8_t> duplicate=rfc3779_outer(rfc3779_family_ranges(1,-1,duplicate_prefixes));
        ok=rfc3779_parse_ip(duplicate,HX509_RFC3779_STATUS_NON_CANONICAL,false,"duplicate-prefix") && ok;
    }
    {
        std::vector<uint8_t> unsorted_prefixes=rfc3779_concat(
            rfc3779_prefix_v4(192,0,2,128,25),rfc3779_prefix_v4(192,0,2,0,24));
        std::vector<uint8_t> unsorted=rfc3779_outer(rfc3779_family_ranges(1,-1,unsorted_prefixes));
        ok=rfc3779_parse_ip(unsorted,HX509_RFC3779_STATUS_NON_CANONICAL,false,"unsorted-prefixes") && ok;
    }
    {
        std::vector<uint8_t> too_many_v6= rfc3779_outer(rfc3779_family_ranges(2,-1,
            rfc3779_tlv(0x03,{0x00,0x20,0x01,0x0D,0xB8,0,0,0,0,0,0,0,0,0,0,0,0,0})));
        ok=rfc3779_parse_ip(too_many_v6,HX509_RFC3779_STATUS_MALFORMED,false,"v6-prefix-too-long") && ok;
    }
    {
        std::vector<uint8_t> families;
        for(int safi=0; safi<=HX509_RFC3779_MAX_FAMILIES; safi++)
        {
            families=rfc3779_concat(families,rfc3779_family(1,safi,rfc3779_inherit()));
        }
        ok=rfc3779_parse_ip(rfc3779_outer(families),HX509_RFC3779_STATUS_TOO_MANY_ENTRIES,false,"too-many-families") && ok;
    }
    {
        std::vector<uint8_t> ranges;
        for(size_t i=0; i<=(size_t)HX509_RFC3779_MAX_ADDRESS_RANGES; i++)
        {
            uint32_t address=(uint32_t)(i*2);
            ranges=rfc3779_concat(ranges,rfc3779_prefix_v4((uint8_t)(address>>24),(uint8_t)(address>>16),(uint8_t)(address>>8),(uint8_t)address,32));
        }
        ok=rfc3779_parse_ip(rfc3779_outer(rfc3779_family_ranges(1,-1,ranges)),HX509_RFC3779_STATUS_TOO_MANY_ENTRIES,false,"too-many-ranges") && ok;
    }
    return ok;
}

static bool rfc3779_test_as_malformed(void)
{
    bool ok=true;
    std::vector<uint8_t> good_id=rfc3779_as_integer(7);
    std::vector<uint8_t> good=rfc3779_outer(rfc3779_as_choice(rfc3779_tlv(0x30,good_id)));
    {
        std::vector<uint8_t> trailing=good;
        trailing.push_back(0x00);
        ok=rfc3779_parse_as(trailing,HX509_RFC3779_STATUS_MALFORMED,false,"trailing") && ok;
    }
    {
        std::vector<uint8_t> negative=rfc3779_outer(rfc3779_as_choice(rfc3779_tlv(0x30,rfc3779_tlv(0x02,{0x80}))));
        ok=rfc3779_parse_as(negative,HX509_RFC3779_STATUS_MALFORMED,false,"negative") && ok;
    }
    {
        std::vector<uint8_t> nonminimal=rfc3779_outer(rfc3779_as_choice(rfc3779_tlv(0x30,rfc3779_tlv(0x02,{0x00,0x01}))));
        ok=rfc3779_parse_as(nonminimal,HX509_RFC3779_STATUS_MALFORMED,false,"nonminimal") && ok;
    }
    {
        std::vector<uint8_t> overflow=rfc3779_outer(rfc3779_as_choice(rfc3779_tlv(0x30,rfc3779_tlv(0x02,{0x01,0x00,0x00,0x00,0x00}))));
        ok=rfc3779_parse_as(overflow,HX509_RFC3779_STATUS_RANGE_OVERFLOW,false,"overflow") && ok;
    }
    {
        std::vector<uint8_t> range=rfc3779_tlv(0x30,rfc3779_concat(rfc3779_as_integer(10),rfc3779_as_integer(9)));
        ok=rfc3779_parse_as(rfc3779_outer(rfc3779_as_choice(rfc3779_tlv(0x30,range))),HX509_RFC3779_STATUS_NON_CANONICAL,false,"inverted-range") && ok;
    }
    {
        std::vector<uint8_t> range=rfc3779_tlv(0x30,rfc3779_concat(rfc3779_as_integer(10),rfc3779_as_integer(10)));
        ok=rfc3779_parse_as(rfc3779_outer(rfc3779_as_choice(rfc3779_tlv(0x30,range))),HX509_RFC3779_STATUS_NON_CANONICAL,false,"single-range") && ok;
    }
    {
        std::vector<uint8_t> ids=rfc3779_concat(rfc3779_as_integer(5),rfc3779_as_integer(6));
        ok=rfc3779_parse_as(rfc3779_outer(rfc3779_as_choice(rfc3779_tlv(0x30,ids))),HX509_RFC3779_STATUS_NON_CANONICAL,false,"adjacent") && ok;
    }
    {
        std::vector<uint8_t> ids=rfc3779_concat(rfc3779_as_integer(6),rfc3779_as_integer(5));
        ok=rfc3779_parse_as(rfc3779_outer(rfc3779_as_choice(rfc3779_tlv(0x30,ids))),HX509_RFC3779_STATUS_NON_CANONICAL,false,"unsorted") && ok;
    }
    {
        std::vector<uint8_t> dup=rfc3779_concat(rfc3779_as_integer(5),rfc3779_as_integer(5));
        ok=rfc3779_parse_as(rfc3779_outer(rfc3779_as_choice(rfc3779_tlv(0x30,dup))),HX509_RFC3779_STATUS_NON_CANONICAL,false,"duplicate") && ok;
    }
    {
        std::vector<uint8_t> empty=rfc3779_outer(rfc3779_as_choice(rfc3779_tlv(0x30,{})));
        ok=rfc3779_parse_as(empty,HX509_RFC3779_STATUS_NON_CANONICAL,false,"empty-ranges") && ok;
    }
    {
        std::vector<uint8_t> dup_choice=rfc3779_outer(rfc3779_concat(
            rfc3779_as_choice(rfc3779_tlv(0x30,good_id)),rfc3779_as_choice(rfc3779_tlv(0x30,good_id))));
        ok=rfc3779_parse_as(dup_choice,HX509_RFC3779_STATUS_NON_CANONICAL,false,"duplicate-asnum") && ok;
    }
    {
        std::vector<uint8_t> reverse=rfc3779_outer(rfc3779_concat(
            rfc3779_tlv(0xA1,rfc3779_tlv(0x30,good_id)),rfc3779_as_choice(rfc3779_tlv(0x30,good_id))));
        ok=rfc3779_parse_as(reverse,HX509_RFC3779_STATUS_NON_CANONICAL,false,"choice-order") && ok;
    }
    {
        std::vector<uint8_t> unknown=rfc3779_outer(rfc3779_tlv(0xA2,rfc3779_tlv(0x30,good_id)));
        ok=rfc3779_parse_as(unknown,HX509_RFC3779_STATUS_MALFORMED,false,"unknown-choice") && ok;
    }
    {
        std::vector<uint8_t> bad_choice=rfc3779_outer(rfc3779_as_choice(rfc3779_tlv(0x04,{0x00})));
        ok=rfc3779_parse_as(bad_choice,HX509_RFC3779_STATUS_MALFORMED,false,"bad-choice-tag") && ok;
    }
    {
        std::vector<uint8_t> ids;
        for(size_t i=0; i<=(size_t)HX509_RFC3779_MAX_AS_RANGES; i++)
        {
            ids=rfc3779_concat(ids,rfc3779_as_integer((uint32_t)(i*2)));
        }
        ok=rfc3779_parse_as(rfc3779_outer(rfc3779_as_choice(rfc3779_tlv(0x30,ids))),HX509_RFC3779_STATUS_TOO_MANY_ENTRIES,false,"too-many-as") && ok;
    }
    return ok;
}

static std::vector<uint8_t> rfc3779_extension(const std::vector<uint8_t> &oid,const std::vector<uint8_t> &value,bool critical=false)
{
    std::vector<uint8_t> content=rfc3779_concat(rfc3779_tlv(0x06,oid),rfc3779_tlv(0x04,value));
    if(critical)
    {
        content=rfc3779_concat(rfc3779_tlv(0x06,oid),rfc3779_concat(rfc3779_tlv(0x01,{0xFF}),rfc3779_tlv(0x04,value)));
    }
    return rfc3779_tlv(0x30,content);
}

static std::vector<uint8_t> rfc3779_certificate(const std::vector<uint8_t> &extensions_content,bool include_extensions)
{
    std::vector<uint8_t> algorithm=rfc3779_tlv(0x30,rfc3779_concat(
        rfc3779_tlv(0x06,{0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0B}),rfc3779_tlv(0x05,{})));
    std::vector<uint8_t> validity=rfc3779_tlv(0x30,rfc3779_concat(
        rfc3779_tlv(0x17,{'2','0','0','1','0','1','0','0','0','0','0','0','Z'}),
        rfc3779_tlv(0x17,{'4','0','0','1','0','1','0','0','0','0','0','0','Z'})));
    std::vector<uint8_t> tbs_content=rfc3779_concat(
        rfc3779_tlv(0xA0,rfc3779_tlv(0x02,{0x02})),
        rfc3779_tlv(0x02,{0x01}));
    tbs_content=rfc3779_concat(tbs_content,algorithm);
    tbs_content=rfc3779_concat(tbs_content,rfc3779_tlv(0x30,{}));
    tbs_content=rfc3779_concat(tbs_content,validity);
    tbs_content=rfc3779_concat(tbs_content,rfc3779_tlv(0x30,{}));
    tbs_content=rfc3779_concat(tbs_content,rfc3779_tlv(0x30,{}));
    if(include_extensions)
    {
        tbs_content=rfc3779_concat(tbs_content,rfc3779_tlv(0xA3,rfc3779_tlv(0x30,extensions_content)));
    }
    std::vector<uint8_t> tbs=rfc3779_tlv(0x30,tbs_content);
    return rfc3779_tlv(0x30,rfc3779_concat(tbs,rfc3779_concat(algorithm,rfc3779_tlv(0x03,{0x00}))));
}

static bool rfc3779_test_certificate(void)
{
    bool ok=true;
    static const std::vector<uint8_t> oid_ip={0x2B,0x06,0x01,0x05,0x05,0x07,0x01,0x07};
    static const std::vector<uint8_t> oid_as={0x2B,0x06,0x01,0x05,0x05,0x07,0x01,0x08};
    std::vector<uint8_t> ip_der(rfc3779_ip_v1,rfc3779_ip_v1+rfc3779_ip_v1_length);
    std::vector<uint8_t> as_der(rfc3779_as_v1,rfc3779_as_v1+rfc3779_as_v1_length);
    {
        std::vector<uint8_t> extensions=rfc3779_concat(
            rfc3779_extension(oid_ip,ip_der,true),rfc3779_extension(oid_as,as_der));
        std::vector<uint8_t> cert=rfc3779_certificate(extensions,true);
        hx509_ip_addr_blocks_t *blocks=NULL;
        hx509_as_identifiers_t *identifiers=NULL;
        hx509_rfc3779_status_t status=HX509_RFC3779_STATUS_ERROR;
        bool parsed=hx509_certificate_ip_addr_blocks_get(cert.data(),cert.size(),&blocks,&status)
                    && (status==HX509_RFC3779_STATUS_OK) && (blocks!=NULL)
                    && (hx509_ip_addr_blocks_family_count(blocks)==4)
                    && hx509_certificate_as_identifiers_get(cert.data(),cert.size(),&identifiers,&status)
                    && (status==HX509_RFC3779_STATUS_OK) && (identifiers!=NULL);
        if(parsed)
        {
            hx509_as_identifier_choice_t choice;
            parsed=hx509_as_identifiers_choice_get(identifiers,HX509_RFC3779_ASNUM,&choice)
                   && choice.present && (choice.range_count==2);
        }
        printf("hcrypto x509 rfc3779 certificate valid: %s\r\n",parsed?"ok":"failed");
        ok=parsed && ok;
        hx509_ip_addr_blocks_free(blocks);
        hx509_as_identifiers_free(identifiers);
    }
    {
        std::vector<uint8_t> cert=rfc3779_certificate({},false);
        hx509_ip_addr_blocks_t *blocks=NULL;
        hx509_as_identifiers_t *identifiers=NULL;
        hx509_rfc3779_status_t status=HX509_RFC3779_STATUS_OK;
        bool not_found=(!hx509_certificate_ip_addr_blocks_get(cert.data(),cert.size(),&blocks,&status))
                       && (status==HX509_RFC3779_STATUS_EXTENSION_NOT_FOUND) && (blocks==NULL);
        status=HX509_RFC3779_STATUS_OK;
        not_found=not_found && (!hx509_certificate_as_identifiers_get(cert.data(),cert.size(),&identifiers,&status))
                   && (status==HX509_RFC3779_STATUS_EXTENSION_NOT_FOUND) && (identifiers==NULL);
        printf("hcrypto x509 rfc3779 certificate absent: %s\r\n",not_found?"ok":"failed");
        ok=not_found && ok;
    }
    {
        std::vector<uint8_t> extensions=rfc3779_concat(rfc3779_extension(oid_ip,ip_der),rfc3779_extension(oid_ip,ip_der));
        std::vector<uint8_t> cert=rfc3779_certificate(extensions,true);
        hx509_ip_addr_blocks_t *blocks=(hx509_ip_addr_blocks_t *)1;
        hx509_rfc3779_status_t status=HX509_RFC3779_STATUS_OK;
        bool rejected=(!hx509_certificate_ip_addr_blocks_get(cert.data(),cert.size(),&blocks,&status))
                      && (status==HX509_RFC3779_STATUS_ERROR) && (blocks==NULL);
        printf("hcrypto x509 rfc3779 certificate duplicate-ext: %s\r\n",rejected?"ok":"failed");
        ok=rejected && ok;
    }
    {
        std::vector<uint8_t> malformed=ip_der;
        malformed.push_back(0x00);
        std::vector<uint8_t> cert=rfc3779_certificate(rfc3779_extension(oid_ip,malformed),true);
        hx509_ip_addr_blocks_t *blocks=NULL;
        hx509_rfc3779_status_t status=HX509_RFC3779_STATUS_OK;
        bool rejected=(!hx509_certificate_ip_addr_blocks_get(cert.data(),cert.size(),&blocks,&status))
                      && (status==HX509_RFC3779_STATUS_MALFORMED) && (blocks==NULL);
        printf("hcrypto x509 rfc3779 certificate malformed-ext: %s\r\n",rejected?"ok":"failed");
        ok=rejected && ok;
    }
    {
        hx509_ip_addr_blocks_t *blocks=NULL;
        hx509_as_identifiers_t *identifiers=NULL;
        hx509_rfc3779_status_t status=HX509_RFC3779_STATUS_OK;
        bool invalid=(!hx509_ip_addr_blocks_parse(NULL,0,&blocks,&status)) && (status==HX509_RFC3779_STATUS_INVALID_ARGUMENT)
                     && (!hx509_ip_addr_blocks_parse(rfc3779_ip_v1,rfc3779_ip_v1_length,NULL,&status))
                     && (!hx509_as_identifiers_parse(NULL,1,&identifiers,&status))
                     && (!hx509_certificate_ip_addr_blocks_get(NULL,0,&blocks,&status))
                     && (!hx509_certificate_as_identifiers_get(NULL,0,&identifiers,&status))
                     && (hx509_ip_addr_blocks_family_count(NULL)==0)
                     && !hx509_ip_addr_blocks_family_get(NULL,0,NULL)
                     && (hx509_ip_addr_family_get_afi(NULL)==0)
                     && (hx509_ip_addr_family_get_safi(NULL)==0)
                     && !hx509_as_identifiers_choice_get(NULL,0,NULL)
                     && !hx509_as_identifiers_range_get(NULL,0,0,NULL)
                     && hx509_ip_addr_blocks_is_canonical(NULL)
                     && hx509_as_identifiers_is_canonical(NULL)
                     && !hx509_ip_addr_blocks_inherits(NULL)
                     && !hx509_as_identifiers_inherits(NULL);
        hx509_ip_addr_blocks_free(NULL);
        hx509_as_identifiers_free(NULL);
        printf("hcrypto x509 rfc3779 invalid-args: %s\r\n",invalid?"ok":"failed");
        ok=invalid && ok;
    }
    return ok;
}

int x509_rfc3779_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=rfc3779_test_ip_vectors() && ok;
    ok=rfc3779_test_as_vectors() && ok;
    ok=rfc3779_test_subset() && ok;
    ok=rfc3779_test_ip_malformed() && ok;
    ok=rfc3779_test_as_malformed() && ok;
    ok=rfc3779_test_certificate() && ok;
    printf("hcrypto x509 rfc3779: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return x509_rfc3779_test(argc,argv);
}
