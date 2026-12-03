/***************************************************************
 * Name:      hdns.c
 * Purpose:   实现hdns接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hdns.h"

/*
 * 报文头部字段采用大端序，此处直接按字节读写，避免对齐与字节序问题。
 */
static uint16_t hdns_read_u16(const uint8_t *data)
{
    return (uint16_t)(((uint16_t)data[0]<<8)|data[1]);
}

static uint32_t hdns_read_u32(const uint8_t *data)
{
    return ((uint32_t)data[0]<<24)|((uint32_t)data[1]<<16)|((uint32_t)data[2]<<8)|data[3];
}

static void hdns_write_u16(uint8_t *data,uint16_t value)
{
    data[0]=(uint8_t)(value>>8);
    data[1]=(uint8_t)(value&0xFF);
}

static void hdns_write_u32(uint8_t *data,uint32_t value)
{
    data[0]=(uint8_t)(value>>24);
    data[1]=(uint8_t)(value>>16);
    data[2]=(uint8_t)(value>>8);
    data[3]=(uint8_t)(value&0xFF);
}

hdns_flags_t hdns_flags_decode(uint16_t flags)
{
    hdns_flags_t ret;
    ret.qr     = (flags>>15)&0x1;
    ret.opcode = (flags>>11)&0xF;
    ret.aa     = (flags>>10)&0x1;
    ret.tc     = (flags>>9)&0x1;
    ret.rd     = (flags>>8)&0x1;
    ret.ra     = (flags>>7)&0x1;
    ret.z      = (flags>>6)&0x1;
    ret.ad     = (flags>>5)&0x1;
    ret.cd     = (flags>>4)&0x1;
    ret.rcode  = (flags>>0)&0xF;
    return ret;
}

uint16_t hdns_flags_encode(hdns_flags_t flags)
{
    uint16_t ret=0;
    ret|=((uint16_t)(flags.qr&0x1))<<15;
    ret|=((uint16_t)(flags.opcode&0xF))<<11;
    ret|=((uint16_t)(flags.aa&0x1))<<10;
    ret|=((uint16_t)(flags.tc&0x1))<<9;
    ret|=((uint16_t)(flags.rd&0x1))<<8;
    ret|=((uint16_t)(flags.ra&0x1))<<7;
    ret|=((uint16_t)(flags.z&0x1))<<6;
    ret|=((uint16_t)(flags.ad&0x1))<<5;
    ret|=((uint16_t)(flags.cd&0x1))<<4;
    ret|=((uint16_t)(flags.rcode&0xF))<<0;
    return ret;
}

bool hdns_header_decode(hdns_header_t *header,const uint8_t *data,size_t data_len)
{
    if(header==NULL || data==NULL || data_len<HDNS_HEADER_LEN)
    {
        return false;
    }

    header->id=hdns_read_u16(data);
    header->flags=hdns_flags_decode(hdns_read_u16(data+2));
    header->qdcount=hdns_read_u16(data+4);
    header->ancount=hdns_read_u16(data+6);
    header->nscount=hdns_read_u16(data+8);
    header->arcount=hdns_read_u16(data+10);
    return true;
}

bool hdns_header_encode(const hdns_header_t *header,uint8_t *data,size_t data_len)
{
    if(header==NULL || data==NULL || data_len<HDNS_HEADER_LEN)
    {
        return false;
    }

    hdns_write_u16(data,header->id);
    hdns_write_u16(data+2,hdns_flags_encode(header->flags));
    hdns_write_u16(data+4,header->qdcount);
    hdns_write_u16(data+6,header->ancount);
    hdns_write_u16(data+8,header->nscount);
    hdns_write_u16(data+10,header->arcount);
    return true;
}

bool hdns_name_decode(const uint8_t *packet,size_t packet_len,size_t *offset,char *name,size_t name_size)
{
    if(packet==NULL || offset==NULL || name==NULL || name_size==0)
    {
        return false;
    }

    size_t pos=*offset;
    size_t name_len=0;
    size_t end_offset=0;
    bool jumped=false;

    for(;;)
    {
        if(pos>=packet_len)
        {
            return false;
        }

        uint8_t label_len=packet[pos];
        if(label_len==0)
        {
            pos++;
            if(!jumped)
            {
                end_offset=pos;
            }
            break;
        }
        else if((label_len&0xC0)==0xC0)
        {
            if(pos+1>=packet_len)
            {
                return false;
            }
            size_t pointer=((size_t)(label_len&0x3F)<<8)|packet[pos+1];
            if(!jumped)
            {
                end_offset=pos+2;
            }
            /*
             * 压缩指针必须指向之前的位置，这样可避免循环引用。
             */
            if(pointer>=pos)
            {
                return false;
            }
            pos=pointer;
            jumped=true;
        }
        else if((label_len&0xC0)!=0 || label_len>63)
        {
            return false;
        }
        else
        {
            if(pos+1+label_len>packet_len)
            {
                return false;
            }
            if(name_len+(name_len!=0?1:0)+label_len+1>name_size)
            {
                return false;
            }
            if(name_len!=0)
            {
                name[name_len++]='.';
            }
            memcpy(name+name_len,packet+pos+1,label_len);
            name_len+=label_len;
            pos+=1+label_len;
        }
    }

    name[name_len]=0;
    *offset=end_offset;
    return true;
}

bool hdns_name_encode(uint8_t *packet,size_t packet_len,size_t *offset,const char *name)
{
    if(packet==NULL || offset==NULL || name==NULL)
    {
        return false;
    }

    size_t pos=*offset;
    size_t total_len=0;

    if(name[0]==0 || (name[0]=='.' && name[1]==0))
    {
        if(pos>=packet_len)
        {
            return false;
        }
        packet[pos++]=0;
        *offset=pos;
        return true;
    }

    const char *label=name;
    for(;;)
    {
        const char *dot=strchr(label,'.');
        size_t label_len=(dot!=NULL)?(size_t)(dot-label):strlen(label);
        if(label_len==0 || label_len>63)
        {
            return false;
        }
        if(total_len+1+label_len+1>255)
        {
            return false;
        }
        if(pos+1+label_len+1>packet_len)
        {
            return false;
        }
        packet[pos++]=(uint8_t)label_len;
        memcpy(packet+pos,label,label_len);
        pos+=label_len;
        total_len+=1+label_len;

        if(dot==NULL)
        {
            break;
        }
        label=dot+1;
        if(label[0]==0)
        {
            /*
             * 忽略末尾的点。
             */
            break;
        }
    }

    if(pos>=packet_len)
    {
        return false;
    }
    packet[pos++]=0;
    *offset=pos;
    return true;
}

bool hdns_name_is_equal(const char *a,const char *b)
{
    if(a==NULL || b==NULL)
    {
        return false;
    }

    size_t a_len=strlen(a);
    size_t b_len=strlen(b);
    if(a_len!=0 && a[a_len-1]=='.')
    {
        a_len--;
    }
    if(b_len!=0 && b[b_len-1]=='.')
    {
        b_len--;
    }
    if(a_len!=b_len)
    {
        return false;
    }
    for(size_t i=0; i<a_len; i++)
    {
        char ca=a[i];
        char cb=b[i];
        if(ca>='A' && ca<='Z')
        {
            ca=(char)(ca-'A'+'a');
        }
        if(cb>='A' && cb<='Z')
        {
            cb=(char)(cb-'A'+'a');
        }
        if(ca!=cb)
        {
            return false;
        }
    }
    return true;
}

bool hdns_question_parse(hdns_question_t *question,const uint8_t *packet,size_t packet_len,size_t *offset)
{
    if(question==NULL || offset==NULL)
    {
        return false;
    }

    if(!hdns_name_decode(packet,packet_len,offset,question->name,sizeof(question->name)))
    {
        return false;
    }
    if(*offset+4>packet_len)
    {
        return false;
    }
    question->type=hdns_read_u16(packet+*offset);
    question->class_code=hdns_read_u16(packet+*offset+2);
    *offset+=4;
    return true;
}

bool hdns_question_pack(const hdns_question_t *question,uint8_t *packet,size_t packet_len,size_t *offset)
{
    if(question==NULL || offset==NULL)
    {
        return false;
    }

    if(!hdns_name_encode(packet,packet_len,offset,question->name))
    {
        return false;
    }
    if(*offset+4>packet_len)
    {
        return false;
    }
    hdns_write_u16(packet+*offset,question->type);
    hdns_write_u16(packet+*offset+2,question->class_code);
    *offset+=4;
    return true;
}

bool hdns_record_parse(hdns_record_t *record,const uint8_t *packet,size_t packet_len,size_t *offset)
{
    if(record==NULL || offset==NULL)
    {
        return false;
    }

    if(!hdns_name_decode(packet,packet_len,offset,record->name,sizeof(record->name)))
    {
        return false;
    }
    if(*offset+10>packet_len)
    {
        return false;
    }
    record->type=hdns_read_u16(packet+*offset);
    record->class_code=hdns_read_u16(packet+*offset+2);
    record->ttl=hdns_read_u32(packet+*offset+4);
    record->rdlength=hdns_read_u16(packet+*offset+8);
    *offset+=10;
    if(*offset+record->rdlength>packet_len)
    {
        return false;
    }
    record->rdata_offset=*offset;
    record->rdata=packet+*offset;
    *offset+=record->rdlength;
    return true;
}

bool hdns_record_pack(const hdns_record_t *record,uint8_t *packet,size_t packet_len,size_t *offset)
{
    if(record==NULL || offset==NULL)
    {
        return false;
    }

    if(!hdns_name_encode(packet,packet_len,offset,record->name))
    {
        return false;
    }
    if(*offset+10+record->rdlength>packet_len)
    {
        return false;
    }
    if(record->rdlength!=0 && record->rdata==NULL)
    {
        return false;
    }
    hdns_write_u16(packet+*offset,record->type);
    hdns_write_u16(packet+*offset+2,record->class_code);
    hdns_write_u32(packet+*offset+4,record->ttl);
    hdns_write_u16(packet+*offset+8,record->rdlength);
    *offset+=10;
    if(record->rdlength!=0)
    {
        memcpy(packet+*offset,record->rdata,record->rdlength);
    }
    *offset+=record->rdlength;
    return true;
}

bool hdns_record_name_get(const hdns_record_t *record,const uint8_t *packet,size_t packet_len,char *name,size_t name_size)
{
    if(record==NULL || packet==NULL)
    {
        return false;
    }

    size_t offset=record->rdata_offset;
    return hdns_name_decode(packet,packet_len,&offset,name,name_size);
}

bool hdns_record_address_get(const hdns_record_t *record,hdns_address_t *address)
{
    if(record==NULL || address==NULL)
    {
        return false;
    }

    if(record->type==HDNS_TYPE_A && record->rdlength==4 && record->rdata!=NULL)
    {
        address->family=HDNS_ADDRESS_FAMILY_IPV4;
        memcpy(address->address.v4,record->rdata,4);
        return true;
    }
    else if(record->type==HDNS_TYPE_AAAA && record->rdlength==16 && record->rdata!=NULL)
    {
        address->family=HDNS_ADDRESS_FAMILY_IPV6;
        memcpy(address->address.v6,record->rdata,16);
        return true;
    }
    return false;
}

bool hdns_question_match_record(const hdns_question_t *question,const hdns_record_t *record)
{
    if(question==NULL || record==NULL)
    {
        return false;
    }

    uint16_t question_class=question->class_code&HDNS_CLASS_MASK;
    uint16_t record_class=record->class_code&HDNS_CLASS_MASK;
    if(question_class!=HDNS_CLASS_ANY && question_class!=record_class)
    {
        return false;
    }
    if(question->type!=HDNS_TYPE_ANY && question->type!=record->type)
    {
        return false;
    }
    return hdns_name_is_equal(question->name,record->name);
}

bool hdns_packet_parse(const uint8_t *packet,size_t packet_len,hdns_header_t *header,hdns_question_parse_callback_t question_cb,hdns_record_parse_callback_t record_cb,void *usr)
{
    hdns_header_t msg_header;
    if(!hdns_header_decode(&msg_header,packet,packet_len))
    {
        return false;
    }
    if(header!=NULL)
    {
        *header=msg_header;
    }

    size_t offset=HDNS_HEADER_LEN;

    hdns_question_t question;
    for(uint16_t i=0; i<msg_header.qdcount; i++)
    {
        if(!hdns_question_parse(&question,packet,packet_len,&offset))
        {
            return false;
        }
        if(question_cb!=NULL && !question_cb(usr,&question))
        {
            return false;
        }
    }

    hdns_record_t record;
    for(uint8_t section=HDNS_SECTION_ANSWER; section<=HDNS_SECTION_ADDITIONAL; section++)
    {
        uint16_t count=0;
        switch(section)
        {
        case HDNS_SECTION_ANSWER:
            count=msg_header.ancount;
            break;
        case HDNS_SECTION_AUTHORITY:
            count=msg_header.nscount;
            break;
        default:
            count=msg_header.arcount;
            break;
        }
        for(uint16_t i=0; i<count; i++)
        {
            if(!hdns_record_parse(&record,packet,packet_len,&offset))
            {
                return false;
            }
            if(record_cb!=NULL && !record_cb(usr,&record,(hdns_section_t)section))
            {
                return false;
            }
        }
    }

    return true;
}

bool hdns_packet_builder_init(hdns_packet_builder_t *builder,uint8_t *packet,size_t packet_size,const hdns_header_t *header)
{
    if(builder==NULL || packet==NULL || packet_size<HDNS_HEADER_LEN || header==NULL)
    {
        return false;
    }

    builder->packet=packet;
    builder->packet_size=packet_size;
    builder->offset=HDNS_HEADER_LEN;
    builder->header=*header;
    builder->header.qdcount=0;
    builder->header.ancount=0;
    builder->header.nscount=0;
    builder->header.arcount=0;
    return hdns_header_encode(&builder->header,packet,packet_size);
}

bool hdns_packet_builder_add_question(hdns_packet_builder_t *builder,const hdns_question_t *question)
{
    if(builder==NULL || question==NULL)
    {
        return false;
    }

    size_t offset=builder->offset;
    if(!hdns_question_pack(question,builder->packet,builder->packet_size,&offset))
    {
        return false;
    }
    builder->offset=offset;
    builder->header.qdcount++;
    return true;
}

bool hdns_packet_builder_add_record(hdns_packet_builder_t *builder,hdns_section_t section,const hdns_record_t *record)
{
    if(builder==NULL || record==NULL)
    {
        return false;
    }
    if(section!=HDNS_SECTION_ANSWER && section!=HDNS_SECTION_AUTHORITY && section!=HDNS_SECTION_ADDITIONAL)
    {
        return false;
    }

    size_t offset=builder->offset;
    if(!hdns_record_pack(record,builder->packet,builder->packet_size,&offset))
    {
        return false;
    }
    builder->offset=offset;

    switch(section)
    {
    case HDNS_SECTION_ANSWER:
        builder->header.ancount++;
        break;
    case HDNS_SECTION_AUTHORITY:
        builder->header.nscount++;
        break;
    case HDNS_SECTION_ADDITIONAL:
        builder->header.arcount++;
        break;
    default:
        return false;
    }
    return true;
}

bool hdns_packet_builder_add_records(hdns_packet_builder_t *builder,hdns_section_t section,const hdns_record_t *record,size_t count)
{
    if(builder==NULL || (count!=0 && record==NULL))
    {
        return false;
    }

    size_t offset=builder->offset;
    hdns_header_t header=builder->header;
    for(size_t i=0; i<count; i++)
    {
        if(!hdns_packet_builder_add_record(builder,section,&record[i]))
        {
            builder->offset=offset;
            builder->header=header;
            return false;
        }
    }
    return true;
}

size_t hdns_packet_builder_finish(hdns_packet_builder_t *builder)
{
    if(builder==NULL)
    {
        return 0;
    }

    if(!hdns_header_encode(&builder->header,builder->packet,builder->packet_size))
    {
        return 0;
    }
    return builder->offset;
}

bool hdns_packet_pack(uint8_t *packet,size_t packet_size,size_t *packet_len,const hdns_header_t *header,const hdns_question_t *question,size_t question_count,const hdns_record_t *answer,size_t answer_count,const hdns_record_t *authority,size_t authority_count,const hdns_record_t *additional,size_t additional_count)
{
    if(packet_len==NULL)
    {
        return false;
    }

    hdns_packet_builder_t builder;
    if(!hdns_packet_builder_init(&builder,packet,packet_size,header))
    {
        return false;
    }

    for(size_t i=0; i<question_count; i++)
    {
        if(!hdns_packet_builder_add_question(&builder,&question[i]))
        {
            return false;
        }
    }
    for(size_t i=0; i<answer_count; i++)
    {
        if(!hdns_packet_builder_add_record(&builder,HDNS_SECTION_ANSWER,&answer[i]))
        {
            return false;
        }
    }
    for(size_t i=0; i<authority_count; i++)
    {
        if(!hdns_packet_builder_add_record(&builder,HDNS_SECTION_AUTHORITY,&authority[i]))
        {
            return false;
        }
    }
    for(size_t i=0; i<additional_count; i++)
    {
        if(!hdns_packet_builder_add_record(&builder,HDNS_SECTION_ADDITIONAL,&additional[i]))
        {
            return false;
        }
    }

    *packet_len=hdns_packet_builder_finish(&builder);
    return (*packet_len!=0);
}

HDEFAULTS_ZI_ATTRIBUTE
static uint16_t hdns_looker_id=1;

static uint16_t hdns_looker_next_id(void)
{
    uint16_t ret=hdns_looker_id;
    hdns_looker_id++;
    if(hdns_looker_id==0)
    {
        hdns_looker_id=1;
    }
    return ret;
}

void hdns_looker_init(hdns_looker_t *looker,hdns_looker_sendpacket_t sendpacket,hdns_looker_receivepacket_t receivepacket,hdns_looker_answer_t answer,hdns_looker_done_t done,void *usr)
{
    if(looker==NULL)
    {
        return;
    }

    memset(looker,0,sizeof(*looker));
    looker->sendpacket=sendpacket;
    looker->receivepacket=receivepacket;
    looker->answer=answer;
    looker->done=done;
    looker->usr=(uintptr_t)usr;
}

static bool hdns_looker_lookup_internal(hdns_looker_t *looker,const char *name,uint16_t type,uint16_t class_code,uint16_t id,bool mdns,bool rd)
{
    if(looker==NULL || looker->sendpacket==NULL || name==NULL)
    {
        return false;
    }
    if(strlen(name)>HDNS_MAX_NAME_LEN)
    {
        return false;
    }

    hdns_header_t header;
    memset(&header,0,sizeof(header));
    header.id=id;
    header.flags.opcode=HDNS_OPCODE_QUERY;
    header.flags.rd=rd?1:0;

    hdns_question_t question;
    memset(&question,0,sizeof(question));
    strcpy(question.name,name);
    question.type=type;
    question.class_code=class_code;

    uint8_t packet[HDNS_MAX_PACKET_LEN];
    size_t packet_len=0;
    if(!hdns_packet_pack(packet,sizeof(packet),&packet_len,&header,&question,1,NULL,0,NULL,0,NULL,0))
    {
        return false;
    }

    looker->query.pending=true;
    looker->query.mdns=mdns;
    looker->query.id=id;
    strcpy(looker->query.name,name);
    looker->query.type=type;
    looker->query.class_code=class_code;
    looker->query.response_count=0;

    looker->sendpacket(looker,packet,packet_len);
    return true;
}

bool hdns_looker_lookup(hdns_looker_t *looker,const char *name,uint16_t type,uint16_t class_code)
{
    return hdns_looker_lookup_internal(looker,name,type,class_code,hdns_looker_next_id(),false,true);
}

bool hdns_looker_lookup_mdns(hdns_looker_t *looker,const char *name,uint16_t type)
{
    return hdns_looker_lookup_mdns_class(looker,name,type,HDNS_CLASS_IN);
}

bool hdns_looker_lookup_mdns_class(hdns_looker_t *looker,const char *name,uint16_t type,uint16_t class_code)
{
    return hdns_looker_lookup_internal(looker,name,type,class_code,0,true,false);
}

bool hdns_looker_lookup_mdns_any(hdns_looker_t *looker,const char *name)
{
    return hdns_looker_lookup_mdns_class(looker,name,HDNS_TYPE_ANY,HDNS_CLASS_ANY);
}

bool hdns_looker_lookup_mdns_services(hdns_looker_t *looker,const char *domain)
{
    static const char prefix[]="_services._dns-sd._udp.";
    if(domain==NULL || domain[0]==0)
    {
        domain="local";
    }
    size_t prefix_len=sizeof(prefix)-1;
    size_t domain_len=strlen(domain);
    if(prefix_len+domain_len>HDNS_MAX_NAME_LEN)
    {
        return false;
    }

    char name[HDNS_MAX_NAME_LEN+1];
    memcpy(name,prefix,prefix_len);
    memcpy(name+prefix_len,domain,domain_len);
    name[prefix_len+domain_len]=0;
    return hdns_looker_lookup_mdns(looker,name,HDNS_TYPE_PTR);
}

void hdns_looker_cancel(hdns_looker_t *looker)
{
    if(looker==NULL)
    {
        return;
    }
    looker->query.pending=false;
}

static bool hdns_looker_record_callback(void *usr,const hdns_record_t *record,hdns_section_t section)
{
    hdns_looker_t *looker=(hdns_looker_t *)usr;
    if(looker!=NULL && looker->answer!=NULL)
    {
        looker->answer(looker,looker->query.response_count,record,section);
    }
    return true;
}

bool hdns_looker_loop(hdns_looker_t *looker,const uint8_t *packet,size_t packet_size)
{
    if(looker==NULL || !looker->query.pending)
    {
        return false;
    }

    uint8_t buffer[HDNS_MAX_PACKET_LEN];
    const uint8_t *data=packet;
    size_t data_len=packet_size;

    if(data==NULL)
    {
        if(looker->receivepacket==NULL)
        {
            return false;
        }
        data_len=looker->receivepacket(looker,buffer,sizeof(buffer));
        if(data_len==0)
        {
            return false;
        }
        data=buffer;
    }

    hdns_header_t header;
    if(!hdns_header_decode(&header,data,data_len))
    {
        return false;
    }
    if(header.flags.qr==0)
    {
        return false;
    }
    if(looker->query.mdns)
    {
        if(header.id!=0)
        {
            return false;
        }
    }
    else if(header.id!=looker->query.id)
    {
        return false;
    }

    /*
     * 响应通常回显查询问题，存在问题时进行校验。mDNS响应不包含问题段。
     */
    if(!looker->query.mdns && header.qdcount>0)
    {
        size_t offset=HDNS_HEADER_LEN;
        hdns_question_t question;
        if(!hdns_question_parse(&question,data,data_len,&offset))
        {
            return false;
        }
        if((question.type!=looker->query.type) || ((question.class_code&HDNS_CLASS_MASK)!=(looker->query.class_code&HDNS_CLASS_MASK)) || !hdns_name_is_equal(question.name,looker->query.name))
        {
            return false;
        }
    }

    if(looker->query.mdns && header.flags.rcode!=HDNS_RCODE_NOERROR)
    {
        return false;
    }

    /*
     * 先完整校验报文，避免部分回调后才发现报文损坏。
     */
    if(!hdns_packet_parse(data,data_len,NULL,NULL,NULL,NULL))
    {
        return false;
    }

    size_t response_count=looker->query.response_count+1;
    size_t old_response_count=looker->query.response_count;
    looker->query.response_count=response_count;

    looker->packet=data;
    looker->packet_len=data_len;
    if(!hdns_packet_parse(data,data_len,&header,NULL,hdns_looker_record_callback,looker))
    {
        looker->query.response_count=old_response_count;
        looker->packet=NULL;
        looker->packet_len=0;
        return false;
    }
    looker->packet=NULL;
    looker->packet_len=0;

    if(looker->done!=NULL)
    {
        looker->done(looker,response_count,header.flags.rcode,header.flags.tc?true:false);
    }

    /*
     * mDNS可能多次响应，保留查询状态直到用户取消。
     */
    if(!looker->query.mdns)
    {
        looker->query.pending=false;
    }
    return true;
}

void hdns_server_init(hdns_server_t *server,hdns_server_sendpacket_t sendpacket,hdns_server_receivepacket_t receivepacket,hdns_server_answer_t answer,void *usr)
{
    if(server==NULL)
    {
        return;
    }

    memset(server,0,sizeof(*server));
    server->sendpacket=sendpacket;
    server->receivepacket=receivepacket;
    server->answer=answer;
    server->usr=(uintptr_t)usr;
}

void hdns_server_set_mdns(hdns_server_t *server,bool mdns)
{
    if(server==NULL)
    {
        return;
    }
    server->mdns=mdns;
}

bool hdns_server_loop(hdns_server_t *server,const uint8_t *packet,size_t packet_size,const void *addr,size_t addr_size)
{
    if(server==NULL)
    {
        return false;
    }

    uint8_t buffer[HDNS_MAX_PACKET_LEN];
    uint64_t addr_buffer[64/sizeof(uint64_t)]= {0};
    const uint8_t *data=packet;
    size_t data_len=packet_size;

    if(data==NULL)
    {
        if(server->receivepacket==NULL)
        {
            return false;
        }
        addr_size=sizeof(addr_buffer);
        data_len=server->receivepacket(server,buffer,sizeof(buffer),addr_buffer,&addr_size);
        if(data_len==0)
        {
            return false;
        }
        data=buffer;
        addr=addr_buffer;
    }

    hdns_header_t request;
    if(!hdns_header_decode(&request,data,data_len))
    {
        return false;
    }
    if(request.flags.qr!=0)
    {
        return false;
    }

    hdns_header_t response_header;
    memset(&response_header,0,sizeof(response_header));
    response_header.id=server->mdns?0:request.id;
    response_header.flags.qr=1;
    response_header.flags.opcode=request.flags.opcode;
    response_header.flags.aa=1;
    if(!server->mdns)
    {
        response_header.flags.rd=request.flags.rd;
        response_header.flags.cd=request.flags.cd;
    }

    uint8_t response[HDNS_MAX_PACKET_LEN];
    hdns_packet_builder_t builder;
    if(!hdns_packet_builder_init(&builder,response,sizeof(response),&response_header))
    {
        return false;
    }

    bool questions_ok=(request.qdcount<=HDNS_SERVER_MAX_QUESTIONS);
    if(server->mdns)
    {
        /*
         * mDNS响应不包含问题段，且只处理标准查询。
         */
        if(request.flags.opcode!=HDNS_OPCODE_QUERY || request.flags.rcode!=HDNS_RCODE_NOERROR || request.qdcount==0 || !questions_ok)
        {
            return false;
        }
    }
    else if(request.flags.opcode!=HDNS_OPCODE_QUERY)
    {
        builder.header.flags.rcode=HDNS_RCODE_NOTIMP;
    }
    else if(request.qdcount==0 || !questions_ok)
    {
        builder.header.flags.rcode=HDNS_RCODE_FORMERR;
    }

    if(questions_ok && !server->mdns)
    {
        size_t offset=HDNS_HEADER_LEN;
        for(uint16_t i=0; i<request.qdcount; i++)
        {
            hdns_question_t question;
            if(!hdns_question_parse(&question,data,data_len,&offset))
            {
                return false;
            }
            if(!hdns_packet_builder_add_question(&builder,&question))
            {
                return false;
            }
        }
    }

    if(builder.header.flags.rcode==HDNS_RCODE_NOERROR && questions_ok && server->answer!=NULL)
    {
        size_t offset=HDNS_HEADER_LEN;
        for(uint16_t i=0; i<request.qdcount; i++)
        {
            hdns_question_t question;
            if(!hdns_question_parse(&question,data,data_len,&offset))
            {
                return false;
            }
            if(!server->answer(server,&question,&builder))
            {
                break;
            }
        }
    }

    /*
     * mDNS对共享记录无回答时不应发送空响应。
     */
    if(server->mdns && builder.header.ancount==0 && builder.header.nscount==0 && builder.header.arcount==0)
    {
        return false;
    }

    size_t response_len=hdns_packet_builder_finish(&builder);
    if(response_len==0)
    {
        return false;
    }
    if(server->sendpacket==NULL)
    {
        return false;
    }
    server->sendpacket(server,response,response_len,addr,addr_size);
    return true;
}
