/***************************************************************
 * Name:      hdns_test.c
 * Purpose:   hdns单元测试
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hbox.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int test_failed=0;
static int test_passed=0;

#define TEST_CHECK(condition) do { \
    if(condition) { test_passed++; } \
    else { test_failed++; printf("FAIL %s:%d: %s\n",__FILE__,__LINE__,#condition); } \
} while(0)

static void test_header(void)
{
    uint8_t buffer[HDNS_HEADER_LEN];
    hdns_header_t header;
    memset(&header,0,sizeof(header));
    header.id=0x1234;
    header.flags.qr=1;
    header.flags.opcode=HDNS_OPCODE_QUERY;
    header.flags.aa=1;
    header.flags.rd=1;
    header.flags.ra=1;
    header.flags.rcode=HDNS_RCODE_NOERROR;
    header.qdcount=1;
    header.ancount=2;
    header.nscount=3;
    header.arcount=4;

    TEST_CHECK(hdns_header_encode(&header,buffer,sizeof(buffer)));
    TEST_CHECK(buffer[0]==0x12 && buffer[1]==0x34);
    TEST_CHECK(buffer[2]==0x85 && buffer[3]==0x80);
    TEST_CHECK(buffer[4]==0x00 && buffer[5]==0x01);
    TEST_CHECK(buffer[6]==0x00 && buffer[7]==0x02);
    TEST_CHECK(buffer[8]==0x00 && buffer[9]==0x03);
    TEST_CHECK(buffer[10]==0x00 && buffer[11]==0x04);

    hdns_header_t decoded;
    TEST_CHECK(hdns_header_decode(&decoded,buffer,sizeof(buffer)));
    TEST_CHECK(decoded.id==0x1234);
    TEST_CHECK(decoded.flags.qr==1);
    TEST_CHECK(decoded.flags.aa==1);
    TEST_CHECK(decoded.flags.rd==1);
    TEST_CHECK(decoded.flags.ra==1);
    TEST_CHECK(decoded.qdcount==1);
    TEST_CHECK(decoded.ancount==2);
    TEST_CHECK(decoded.nscount==3);
    TEST_CHECK(decoded.arcount==4);

    TEST_CHECK(!hdns_header_decode(&decoded,buffer,sizeof(buffer)-1));
}

static void test_name(void)
{
    uint8_t buffer[512];
    size_t offset=0;
    char name[256];

    TEST_CHECK(hdns_name_encode(buffer,sizeof(buffer),&offset,"www.example.com"));
    TEST_CHECK(offset==17);
    TEST_CHECK(buffer[0]==3 && memcmp(buffer+1,"www",3)==0);
    TEST_CHECK(buffer[4]==7 && memcmp(buffer+5,"example",7)==0);
    TEST_CHECK(buffer[12]==3 && memcmp(buffer+13,"com",3)==0);
    TEST_CHECK(buffer[16]==0);

    offset=0;
    TEST_CHECK(hdns_name_decode(buffer,sizeof(buffer),&offset,name,sizeof(name)));
    TEST_CHECK(strcmp(name,"www.example.com")==0);

    offset=0;
    TEST_CHECK(hdns_name_encode(buffer,sizeof(buffer),&offset,"."));
    TEST_CHECK(offset==1 && buffer[0]==0);
    offset=0;
    TEST_CHECK(hdns_name_decode(buffer,sizeof(buffer),&offset,name,sizeof(name)));
    TEST_CHECK(strcmp(name,"")==0);

    offset=0;
    TEST_CHECK(hdns_name_encode(buffer,sizeof(buffer),&offset,"example.com."));
    TEST_CHECK(offset==13);

    TEST_CHECK(hdns_name_is_equal("Example.COM.","example.com"));
    TEST_CHECK(hdns_name_is_equal("","."));
    TEST_CHECK(!hdns_name_is_equal("example.com","example.net"));

    /*
     * 非法域名
     */
    char long_label[65];
    memset(long_label,'a',sizeof(long_label)-1);
    long_label[sizeof(long_label)-1]=0;
    offset=0;
    TEST_CHECK(!hdns_name_encode(buffer,sizeof(buffer),&offset,long_label));
    offset=0;
    TEST_CHECK(!hdns_name_encode(buffer,sizeof(buffer),&offset,"a..b"));
    offset=0;
    TEST_CHECK(!hdns_name_encode(buffer,sizeof(buffer),&offset,".a"));
}

static const uint8_t query_www_example_com[]=
{
    0x12,0x34,0x01,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,
    0x03,'w','w','w',0x07,'e','x','a','m','p','l','e',0x03,'c','o','m',0x00,
    0x00,0x01,0x00,0x01
};

static const uint8_t response_www_example_com[]=
{
    0x12,0x34,0x81,0x80,0x00,0x01,0x00,0x01,0x00,0x00,0x00,0x00,
    0x03,'w','w','w',0x07,'e','x','a','m','p','l','e',0x03,'c','o','m',0x00,
    0x00,0x01,0x00,0x01,
    0xC0,0x0C,
    0x00,0x01,0x00,0x01,
    0x00,0x00,0x00,0x3C,
    0x00,0x04,0x5D,0xB8,0xD8,0x22
};

static void test_pack_parse(void)
{
    uint8_t packet[512];
    size_t packet_len=0;

    hdns_header_t header;
    memset(&header,0,sizeof(header));
    header.id=0x1234;
    header.flags.rd=1;

    hdns_question_t question;
    memset(&question,0,sizeof(question));
    strcpy(question.name,"www.example.com");
    question.type=HDNS_TYPE_A;
    question.class_code=HDNS_CLASS_IN;

    TEST_CHECK(hdns_packet_pack(packet,sizeof(packet),&packet_len,&header,&question,1,NULL,0,NULL,0,NULL,0));
    TEST_CHECK(packet_len==sizeof(query_www_example_com));
    TEST_CHECK(memcmp(packet,query_www_example_com,sizeof(query_www_example_com))==0);

    hdns_header_t parsed_header;
    hdns_question_t parsed_question;
    hdns_record_t parsed_record;
    size_t offset=HDNS_HEADER_LEN;

    TEST_CHECK(hdns_header_decode(&parsed_header,response_www_example_com,sizeof(response_www_example_com)));
    TEST_CHECK(parsed_header.ancount==1);
    TEST_CHECK(hdns_question_parse(&parsed_question,response_www_example_com,sizeof(response_www_example_com),&offset));
    TEST_CHECK(strcmp(parsed_question.name,"www.example.com")==0);
    TEST_CHECK(hdns_record_parse(&parsed_record,response_www_example_com,sizeof(response_www_example_com),&offset));
    TEST_CHECK(strcmp(parsed_record.name,"www.example.com")==0);
    TEST_CHECK(parsed_record.type==HDNS_TYPE_A);
    TEST_CHECK(parsed_record.ttl==60);
    hdns_address_t address;
    TEST_CHECK(hdns_record_address_get(&parsed_record,&address));
    TEST_CHECK(address.family==HDNS_ADDRESS_FAMILY_IPV4);
    TEST_CHECK(address.address.v4[0]==93 && address.address.v4[1]==184 && address.address.v4[2]==216 && address.address.v4[3]==34);

    /*
     * 报文级解析
     */
    TEST_CHECK(hdns_packet_parse(response_www_example_com,sizeof(response_www_example_com),&parsed_header,NULL,NULL,NULL));
}

typedef struct
{
    int question_count;
    int answer_count;
    int authority_count;
    int additional_count;
} parse_counter_t;

static bool count_question(void *usr,const hdns_question_t *question)
{
    parse_counter_t *counter=(parse_counter_t *)usr;
    (void)question;
    counter->question_count++;
    return true;
}

static bool count_record(void *usr,const hdns_record_t *record,hdns_section_t section)
{
    parse_counter_t *counter=(parse_counter_t *)usr;
    (void)record;
    switch(section)
    {
    case HDNS_SECTION_ANSWER:
        counter->answer_count++;
        break;
    case HDNS_SECTION_AUTHORITY:
        counter->authority_count++;
        break;
    default:
        counter->additional_count++;
        break;
    }
    return true;
}

static void test_packet_parse(void)
{
    parse_counter_t counter;
    memset(&counter,0,sizeof(counter));
    hdns_header_t header;
    TEST_CHECK(hdns_packet_parse(response_www_example_com,sizeof(response_www_example_com),&header,count_question,count_record,&counter));
    TEST_CHECK(counter.question_count==1);
    TEST_CHECK(counter.answer_count==1);
    TEST_CHECK(counter.authority_count==0);
    TEST_CHECK(counter.additional_count==0);

    /*
     * 任意截断均不应崩溃，且未完整时解析失败。
     */
    for(size_t len=0; len<sizeof(response_www_example_com); len++)
    {
        TEST_CHECK(!hdns_packet_parse(response_www_example_com,len,NULL,count_question,count_record,&counter));
    }
    TEST_CHECK(hdns_packet_parse(response_www_example_com,sizeof(response_www_example_com),NULL,count_question,count_record,&counter));

    /*
     * 压缩指针循环
     */
    uint8_t loop_packet[HDNS_HEADER_LEN+2];
    memset(loop_packet,0,sizeof(loop_packet));
    loop_packet[5]=1;
    loop_packet[12]=0xC0;
    loop_packet[13]=0x0C;
    size_t offset=HDNS_HEADER_LEN;
    char name[256];
    TEST_CHECK(!hdns_name_decode(loop_packet,sizeof(loop_packet),&offset,name,sizeof(name)));

    /*
     * 前向指针
     */
    memset(loop_packet,0,sizeof(loop_packet));
    loop_packet[5]=1;
    loop_packet[12]=0xC0;
    loop_packet[13]=0x12;
    offset=HDNS_HEADER_LEN;
    TEST_CHECK(!hdns_name_decode(loop_packet,sizeof(loop_packet),&offset,name,sizeof(name)));
}

static void test_builder(void)
{
    uint8_t packet[512];
    hdns_header_t header;
    memset(&header,0,sizeof(header));
    header.id=0x0001;
    header.flags.qr=1;
    header.flags.aa=1;

    hdns_packet_builder_t builder;
    TEST_CHECK(hdns_packet_builder_init(&builder,packet,sizeof(packet),&header));
    TEST_CHECK(builder.header.qdcount==0);

    hdns_question_t question;
    memset(&question,0,sizeof(question));
    strcpy(question.name,"example.com");
    question.type=HDNS_TYPE_A;
    question.class_code=HDNS_CLASS_IN;
    TEST_CHECK(hdns_packet_builder_add_question(&builder,&question));
    TEST_CHECK(builder.header.qdcount==1);

    uint8_t ipv4[4]= {192,0,2,1};
    hdns_record_t record;
    memset(&record,0,sizeof(record));
    strcpy(record.name,"example.com");
    record.type=HDNS_TYPE_A;
    record.class_code=HDNS_CLASS_IN;
    record.ttl=120;
    record.rdata=ipv4;
    record.rdlength=sizeof(ipv4);
    TEST_CHECK(hdns_packet_builder_add_record(&builder,HDNS_SECTION_ANSWER,&record));
    TEST_CHECK(builder.header.ancount==1);

    uint8_t ipv6[16]= {0x20,0x01,0x0d,0xb8,0,0,0,0,0,0,0,0,0,0,0,1};
    memset(&record,0,sizeof(record));
    strcpy(record.name,"example.com");
    record.type=HDNS_TYPE_AAAA;
    record.class_code=HDNS_CLASS_IN;
    record.ttl=120;
    record.rdata=ipv6;
    record.rdlength=sizeof(ipv6);
    TEST_CHECK(hdns_packet_builder_add_record(&builder,HDNS_SECTION_ADDITIONAL,&record));
    TEST_CHECK(builder.header.arcount==1);

    size_t packet_len=hdns_packet_builder_finish(&builder);
    TEST_CHECK(packet_len>HDNS_HEADER_LEN);

    hdns_header_t parsed_header;
    TEST_CHECK(hdns_header_decode(&parsed_header,packet,packet_len));
    TEST_CHECK(parsed_header.qdcount==1);
    TEST_CHECK(parsed_header.ancount==1);
    TEST_CHECK(parsed_header.arcount==1);

    hdns_record_t parsed_record;
    size_t offset=HDNS_HEADER_LEN;
    hdns_question_t parsed_question;
    TEST_CHECK(hdns_question_parse(&parsed_question,packet,packet_len,&offset));
    TEST_CHECK(hdns_record_parse(&parsed_record,packet,packet_len,&offset));
    hdns_address_t address;
    TEST_CHECK(hdns_record_address_get(&parsed_record,&address));
    TEST_CHECK(address.address.v4[0]==192 && address.address.v4[3]==1);
    TEST_CHECK(hdns_record_parse(&parsed_record,packet,packet_len,&offset));
    TEST_CHECK(hdns_record_address_get(&parsed_record,&address));
    TEST_CHECK(address.family==HDNS_ADDRESS_FAMILY_IPV6);
    TEST_CHECK(address.address.v6[0]==0x20 && address.address.v6[15]==1);
    TEST_CHECK(offset==packet_len);
}

static void test_record_name(void)
{
    /*
     * 手工构造带压缩指针的PTR记录。
     */
    const uint8_t packet[]=
    {
        0x00,0x00,0x81,0x80,0x00,0x01,0x00,0x01,0x00,0x00,0x00,0x00,
        0x07,'e','x','a','m','p','l','e',0x03,'c','o','m',0x00,
        0x00,0x0C,0x00,0x01,
        0xC0,0x0C,
        0x00,0x0C,0x00,0x01,
        0x00,0x00,0x00,0x3C,
        0x00,0x02,0xC0,0x0C
    };
    size_t offset=HDNS_HEADER_LEN;
    hdns_question_t question;
    TEST_CHECK(hdns_question_parse(&question,packet,sizeof(packet),&offset));
    TEST_CHECK(strcmp(question.name,"example.com")==0);
    hdns_record_t record;
    TEST_CHECK(hdns_record_parse(&record,packet,sizeof(packet),&offset));
    TEST_CHECK(strcmp(record.name,"example.com")==0);
    TEST_CHECK(record.type==HDNS_TYPE_PTR);
    char name[256];
    TEST_CHECK(hdns_record_name_get(&record,packet,sizeof(packet),name,sizeof(name)));
    TEST_CHECK(strcmp(name,"example.com")==0);
    TEST_CHECK(offset==sizeof(packet));
}

typedef struct
{
    uint8_t query[HDNS_MAX_PACKET_LEN];
    size_t query_len;
    int send_count;
} looker_context_t;

typedef struct
{
    int answer_count;
    hdns_record_t last_record;
    hdns_address_t last_address;
    size_t last_response_count;
    int done_count;
    size_t done_response_count;
    uint8_t rcode;
    bool truncated;
} looker_result_t;

typedef struct
{
    looker_context_t transport;
    looker_result_t result;
} looker_test_context_t;

static void looker_send(const hdns_looker_t *looker,const uint8_t *packet,size_t packet_size)
{
    looker_test_context_t *ctx=(looker_test_context_t *)looker->usr;
    ctx->transport.send_count++;
    memcpy(ctx->transport.query,packet,packet_size);
    ctx->transport.query_len=packet_size;
}

static void looker_answer(const hdns_looker_t *looker,size_t response_count,const hdns_record_t *record,hdns_section_t section)
{
    (void)section;
    looker_test_context_t *ctx=(looker_test_context_t *)looker->usr;
    ctx->result.answer_count++;
    ctx->result.last_response_count=response_count;
    ctx->result.last_record=*record;
    hdns_record_address_get(record,&ctx->result.last_address);
}

static void looker_done(const hdns_looker_t *looker,size_t response_count,uint8_t rcode,bool truncated)
{
    looker_test_context_t *ctx=(looker_test_context_t *)looker->usr;
    ctx->result.done_count++;
    ctx->result.done_response_count=response_count;
    ctx->result.rcode=rcode;
    ctx->result.truncated=truncated;
}

static looker_test_context_t looker_context;

static void looker_test_reset(void)
{
    memset(&looker_context,0,sizeof(looker_context));
}

static void test_looker(void)
{
    looker_test_reset();
    hdns_looker_t looker;
    hdns_looker_init(&looker,looker_send,NULL,looker_answer,looker_done,&looker_context);

    TEST_CHECK(hdns_looker_lookup(&looker,"example.com",HDNS_TYPE_A,HDNS_CLASS_IN));
    TEST_CHECK(looker_context.transport.send_count==1);
    TEST_CHECK(looker_context.transport.query_len>HDNS_HEADER_LEN);

    hdns_header_t query_header;
    TEST_CHECK(hdns_header_decode(&query_header,looker_context.transport.query,looker_context.transport.query_len));
    TEST_CHECK(query_header.flags.qr==0);
    TEST_CHECK(query_header.flags.rd==1);
    TEST_CHECK(query_header.qdcount==1);

    /*
     * 构造响应
     */
    uint8_t response[512];
    size_t response_len=0;
    hdns_header_t answer_header;
    memset(&answer_header,0,sizeof(answer_header));
    answer_header.id=query_header.id;
    answer_header.flags.qr=1;
    answer_header.flags.rd=1;
    answer_header.flags.ra=1;
    hdns_question_t question;
    memset(&question,0,sizeof(question));
    strcpy(question.name,"example.com");
    question.type=HDNS_TYPE_A;
    question.class_code=HDNS_CLASS_IN;
    uint8_t ipv4[4]= {203,0,113,7};
    hdns_record_t record;
    memset(&record,0,sizeof(record));
    strcpy(record.name,"example.com");
    record.type=HDNS_TYPE_A;
    record.class_code=HDNS_CLASS_IN;
    record.ttl=30;
    record.rdata=ipv4;
    record.rdlength=sizeof(ipv4);
    TEST_CHECK(hdns_packet_pack(response,sizeof(response),&response_len,&answer_header,&question,1,&record,1,NULL,0,NULL,0));

    TEST_CHECK(hdns_looker_loop(&looker,response,response_len));
    TEST_CHECK(looker_context.result.answer_count==1);
    TEST_CHECK(looker_context.result.last_response_count==1);
    TEST_CHECK(looker_context.result.last_address.family==HDNS_ADDRESS_FAMILY_IPV4);
    TEST_CHECK(looker_context.result.last_address.address.v4[3]==7);
    TEST_CHECK(looker_context.result.done_count==1);
    TEST_CHECK(looker_context.result.done_response_count==1);
    TEST_CHECK(looker_context.result.rcode==HDNS_RCODE_NOERROR);
    /*
     * 普通DNS响应后查询结束
     */
    TEST_CHECK(!hdns_looker_loop(&looker,response,response_len));

    /*
     * ID不匹配
     */
    TEST_CHECK(hdns_looker_lookup(&looker,"example.com",HDNS_TYPE_A,HDNS_CLASS_IN));
    hdns_header_t second_query_header;
    TEST_CHECK(hdns_header_decode(&second_query_header,looker_context.transport.query,looker_context.transport.query_len));
    answer_header.id=(uint16_t)(second_query_header.id+1);
    TEST_CHECK(hdns_packet_pack(response,sizeof(response),&response_len,&answer_header,&question,1,&record,1,NULL,0,NULL,0));
    TEST_CHECK(!hdns_looker_loop(&looker,response,response_len));
    TEST_CHECK(looker_context.result.answer_count==1);
    hdns_looker_cancel(&looker);

    /*
     * mDNS查询
     */
    looker_test_reset();
    hdns_looker_init(&looker,looker_send,NULL,looker_answer,looker_done,&looker_context);
    TEST_CHECK(hdns_looker_lookup_mdns(&looker,"_http._tcp.local",HDNS_TYPE_PTR));
    TEST_CHECK(hdns_header_decode(&query_header,looker_context.transport.query,looker_context.transport.query_len));
    TEST_CHECK(query_header.id==0);
    TEST_CHECK(query_header.flags.rd==0);
    TEST_CHECK(query_header.qdcount==1);

    memset(&answer_header,0,sizeof(answer_header));
    answer_header.id=0;
    answer_header.flags.qr=1;
    answer_header.flags.aa=1;
    memset(&question,0,sizeof(question));
    strcpy(question.name,"_http._tcp.local");
    question.type=HDNS_TYPE_PTR;
    question.class_code=HDNS_CLASS_IN;
    TEST_CHECK(hdns_packet_pack(response,sizeof(response),&response_len,&answer_header,NULL,0,&record,1,NULL,0,NULL,0));
    TEST_CHECK(hdns_looker_loop(&looker,response,response_len));
    TEST_CHECK(looker_context.result.answer_count==1);
    TEST_CHECK(looker_context.result.last_response_count==1);
    TEST_CHECK(looker_context.result.done_count==1);
    TEST_CHECK(looker_context.result.done_response_count==1);
    /*
     * mDNS响应后查询保持，允许后续响应
     */
    TEST_CHECK(hdns_looker_loop(&looker,response,response_len));
    TEST_CHECK(looker_context.result.answer_count==2);
    TEST_CHECK(looker_context.result.last_response_count==2);
    TEST_CHECK(looker_context.result.done_count==2);
    TEST_CHECK(looker_context.result.done_response_count==2);
    hdns_looker_cancel(&looker);
    TEST_CHECK(!hdns_looker_loop(&looker,response,response_len));
}

typedef struct
{
    uint8_t response[HDNS_MAX_PACKET_LEN];
    size_t response_len;
    int send_count;
    int answer_count;
    bool multi_answer;
} server_context_t;

static server_context_t server_context;

static bool server_answer(const hdns_server_t *server,const hdns_question_t *question,hdns_packet_builder_t *response)
{
    server_context_t *ctx=(server_context_t *)server->usr;
    ctx->answer_count++;
    if(question->type==HDNS_TYPE_A)
    {
        if(ctx->multi_answer)
        {
            uint8_t ipv4_multi[2][4]= {{198,51,100,9},{198,51,100,10}};
            hdns_record_t records[2];
            memset(records,0,sizeof(records));
            for(size_t i=0; i<2; i++)
            {
                strcpy(records[i].name,question->name);
                records[i].type=HDNS_TYPE_A;
                records[i].class_code=HDNS_CLASS_IN;
                records[i].ttl=60;
                records[i].rdata=ipv4_multi[i];
                records[i].rdlength=sizeof(ipv4_multi[i]);
            }
            return hdns_packet_builder_add_records(response,HDNS_SECTION_ANSWER,records,2);
        }
        uint8_t ipv4[4]= {198,51,100,9};
        hdns_record_t record;
        memset(&record,0,sizeof(record));
        strcpy(record.name,question->name);
        record.type=HDNS_TYPE_A;
        record.class_code=HDNS_CLASS_IN;
        record.ttl=60;
        record.rdata=ipv4;
        record.rdlength=sizeof(ipv4);
        return hdns_packet_builder_add_record(response,HDNS_SECTION_ANSWER,&record);
    }
    else if(question->type==HDNS_TYPE_AAAA)
    {
        uint8_t ipv6[16]= {0x20,0x01,0x0d,0xb8,0,0,0,0,0,0,0,0,0,0,0,2};
        hdns_record_t record;
        memset(&record,0,sizeof(record));
        strcpy(record.name,question->name);
        record.type=HDNS_TYPE_AAAA;
        record.class_code=HDNS_CLASS_IN;
        record.ttl=60;
        record.rdata=ipv6;
        record.rdlength=sizeof(ipv6);
        return hdns_packet_builder_add_record(response,HDNS_SECTION_ANSWER,&record);
    }
    return true;
}

static void server_send(const hdns_server_t *server,const uint8_t *packet,size_t packet_size,const void *addr,size_t addr_size)
{
    (void)addr;
    (void)addr_size;
    server_context_t *ctx=(server_context_t *)server->usr;
    ctx->send_count++;
    memcpy(ctx->response,packet,packet_size);
    ctx->response_len=packet_size;
}

static void test_mdns_interfaces(void)
{
    looker_test_reset();
    hdns_looker_t looker;
    hdns_looker_init(&looker,looker_send,NULL,looker_answer,looker_done,&looker_context);

    hdns_header_t header;
    hdns_question_t question;
    size_t offset=HDNS_HEADER_LEN;

    /*
     * qtype ANY + qclass ANY
     */
    TEST_CHECK(hdns_looker_lookup_mdns_any(&looker,"_http._tcp.local"));
    TEST_CHECK(hdns_header_decode(&header,looker_context.transport.query,looker_context.transport.query_len));
    TEST_CHECK(header.id==0);
    TEST_CHECK(header.qdcount==1);
    TEST_CHECK(hdns_question_parse(&question,looker_context.transport.query,looker_context.transport.query_len,&offset));
    TEST_CHECK(strcmp(question.name,"_http._tcp.local")==0);
    TEST_CHECK(question.type==HDNS_TYPE_ANY);
    TEST_CHECK(question.class_code==HDNS_CLASS_ANY);
    hdns_looker_cancel(&looker);

    /*
     * 指定类与QU位
     */
    TEST_CHECK(hdns_looker_lookup_mdns_class(&looker,"_http._tcp.local",HDNS_TYPE_PTR,HDNS_CLASS_IN|HDNS_CLASS_UNICAST_RESPONSE));
    offset=HDNS_HEADER_LEN;
    TEST_CHECK(hdns_header_decode(&header,looker_context.transport.query,looker_context.transport.query_len));
    TEST_CHECK(hdns_question_parse(&question,looker_context.transport.query,looker_context.transport.query_len,&offset));
    TEST_CHECK(question.type==HDNS_TYPE_PTR);
    TEST_CHECK(question.class_code==(HDNS_CLASS_IN|HDNS_CLASS_UNICAST_RESPONSE));
    hdns_looker_cancel(&looker);

    /*
     * 服务类型枚举
     */
    TEST_CHECK(hdns_looker_lookup_mdns_services(&looker,NULL));
    offset=HDNS_HEADER_LEN;
    TEST_CHECK(hdns_header_decode(&header,looker_context.transport.query,looker_context.transport.query_len));
    TEST_CHECK(hdns_question_parse(&question,looker_context.transport.query,looker_context.transport.query_len,&offset));
    TEST_CHECK(strcmp(question.name,HDNS_MDNS_SERVICES_NAME)==0);
    TEST_CHECK(question.type==HDNS_TYPE_PTR);
    TEST_CHECK(question.class_code==HDNS_CLASS_IN);
    hdns_looker_cancel(&looker);

    TEST_CHECK(hdns_looker_lookup_mdns_services(&looker,"example.com"));
    offset=HDNS_HEADER_LEN;
    TEST_CHECK(hdns_header_decode(&header,looker_context.transport.query,looker_context.transport.query_len));
    TEST_CHECK(hdns_question_parse(&question,looker_context.transport.query,looker_context.transport.query_len,&offset));
    TEST_CHECK(strcmp(question.name,"_services._dns-sd._udp.example.com")==0);
    hdns_looker_cancel(&looker);

    /*
     * 通配匹配
     */
    hdns_record_t record;
    memset(&record,0,sizeof(record));
    strcpy(record.name,"example.com");
    record.type=HDNS_TYPE_A;
    record.class_code=HDNS_CLASS_IN;

    memset(&question,0,sizeof(question));
    strcpy(question.name,"example.com");
    question.type=HDNS_TYPE_ANY;
    question.class_code=HDNS_CLASS_ANY;
    TEST_CHECK(hdns_question_match_record(&question,&record));

    question.type=HDNS_TYPE_A;
    question.class_code=HDNS_CLASS_ANY;
    TEST_CHECK(hdns_question_match_record(&question,&record));

    question.type=HDNS_TYPE_ANY;
    question.class_code=HDNS_CLASS_IN;
    TEST_CHECK(hdns_question_match_record(&question,&record));

    question.type=HDNS_TYPE_A;
    question.class_code=HDNS_CLASS_IN|HDNS_CLASS_UNICAST_RESPONSE;
    TEST_CHECK(hdns_question_match_record(&question,&record));

    question.type=HDNS_TYPE_AAAA;
    question.class_code=HDNS_CLASS_IN;
    TEST_CHECK(!hdns_question_match_record(&question,&record));

    question.type=HDNS_TYPE_A;
    question.class_code=HDNS_CLASS_CH;
    TEST_CHECK(!hdns_question_match_record(&question,&record));

    strcpy(question.name,"example.net");
    question.type=HDNS_TYPE_ANY;
    question.class_code=HDNS_CLASS_ANY;
    TEST_CHECK(!hdns_question_match_record(&question,&record));
}

static void test_server(void)
{
    memset(&server_context,0,sizeof(server_context));
    hdns_server_t server;
    hdns_server_init(&server,server_send,NULL,server_answer,&server_context);

    TEST_CHECK(hdns_server_loop(&server,query_www_example_com,sizeof(query_www_example_com),NULL,0));
    TEST_CHECK(server_context.send_count==1);

    hdns_header_t response_header;
    TEST_CHECK(hdns_header_decode(&response_header,server_context.response,server_context.response_len));
    TEST_CHECK(response_header.id==0x1234);
    TEST_CHECK(response_header.flags.qr==1);
    TEST_CHECK(response_header.flags.aa==1);
    TEST_CHECK(response_header.flags.rcode==HDNS_RCODE_NOERROR);
    TEST_CHECK(response_header.qdcount==1);
    TEST_CHECK(response_header.ancount==1);

    size_t offset=HDNS_HEADER_LEN;
    hdns_question_t question;
    hdns_record_t record;
    TEST_CHECK(hdns_question_parse(&question,server_context.response,server_context.response_len,&offset));
    TEST_CHECK(strcmp(question.name,"www.example.com")==0);
    TEST_CHECK(hdns_record_parse(&record,server_context.response,server_context.response_len,&offset));
    hdns_address_t address;
    TEST_CHECK(hdns_record_address_get(&record,&address));
    TEST_CHECK(address.address.v4[0]==198 && address.address.v4[3]==9);
    TEST_CHECK(offset==server_context.response_len);

    /*
     * 不支持的请求类型
     */
    hdns_header_t request_header;
    memset(&request_header,0,sizeof(request_header));
    request_header.id=2;
    request_header.flags.opcode=HDNS_OPCODE_STATUS;
    uint8_t packet[512];
    size_t packet_len=0;
    TEST_CHECK(hdns_packet_pack(packet,sizeof(packet),&packet_len,&request_header,NULL,0,NULL,0,NULL,0,NULL,0));
    TEST_CHECK(hdns_server_loop(&server,packet,packet_len,NULL,0));
    TEST_CHECK(hdns_header_decode(&response_header,server_context.response,server_context.response_len));
    TEST_CHECK(response_header.flags.rcode==HDNS_RCODE_NOTIMP);

    /*
     * 没有问题
     */
    memset(&request_header,0,sizeof(request_header));
    request_header.id=3;
    TEST_CHECK(hdns_packet_pack(packet,sizeof(packet),&packet_len,&request_header,NULL,0,NULL,0,NULL,0,NULL,0));
    TEST_CHECK(hdns_server_loop(&server,packet,packet_len,NULL,0));
    TEST_CHECK(hdns_header_decode(&response_header,server_context.response,server_context.response_len));
    TEST_CHECK(response_header.flags.rcode==HDNS_RCODE_FORMERR);

    /*
     * 响应包不应再次响应
     */
    int send_count=server_context.send_count;
    TEST_CHECK(!hdns_server_loop(&server,server_context.response,server_context.response_len,NULL,0));
    TEST_CHECK(server_context.send_count==send_count);
}

static void test_server_multi_answer(void)
{
    memset(&server_context,0,sizeof(server_context));
    server_context.multi_answer=true;
    hdns_server_t server;
    hdns_server_init(&server,server_send,NULL,server_answer,&server_context);

    TEST_CHECK(hdns_server_loop(&server,query_www_example_com,sizeof(query_www_example_com),NULL,0));
    TEST_CHECK(server_context.send_count==1);

    hdns_header_t response_header;
    TEST_CHECK(hdns_header_decode(&response_header,server_context.response,server_context.response_len));
    TEST_CHECK(response_header.ancount==2);

    size_t offset=HDNS_HEADER_LEN;
    hdns_question_t question;
    TEST_CHECK(hdns_question_parse(&question,server_context.response,server_context.response_len,&offset));
    for(size_t i=0; i<2; i++)
    {
        hdns_record_t record;
        hdns_address_t address;
        TEST_CHECK(hdns_record_parse(&record,server_context.response,server_context.response_len,&offset));
        TEST_CHECK(hdns_record_address_get(&record,&address));
        TEST_CHECK(address.address.v4[3]==(uint8_t)(9+i));
    }
    TEST_CHECK(offset==server_context.response_len);
}

static bool server_answer_wildcard(const hdns_server_t *server,const hdns_question_t *question,hdns_packet_builder_t *response)
{
    (void)server;
    uint8_t ipv4[4]= {203,0,113,20};
    uint8_t ipv6[16]= {0x20,0x01,0x0d,0xb8,0,0,0,0,0,0,0,0,0,0,0,0x20};
    hdns_record_t records[2];
    memset(records,0,sizeof(records));
    for(size_t i=0; i<2; i++)
    {
        strcpy(records[i].name,"example.com");
        records[i].class_code=HDNS_CLASS_IN;
        records[i].ttl=60;
    }
    records[0].type=HDNS_TYPE_A;
    records[0].rdata=ipv4;
    records[0].rdlength=sizeof(ipv4);
    records[1].type=HDNS_TYPE_AAAA;
    records[1].rdata=ipv6;
    records[1].rdlength=sizeof(ipv6);

    for(size_t i=0; i<2; i++)
    {
        if(hdns_question_match_record(question,&records[i]))
        {
            if(!hdns_packet_builder_add_record(response,HDNS_SECTION_ANSWER,&records[i]))
            {
                return false;
            }
        }
    }
    return true;
}

static void test_server_wildcard(void)
{
    memset(&server_context,0,sizeof(server_context));
    hdns_server_t server;
    hdns_server_init(&server,server_send,NULL,server_answer_wildcard,&server_context);
    hdns_server_set_mdns(&server,true);

    hdns_header_t request_header;
    memset(&request_header,0,sizeof(request_header));
    hdns_question_t question;
    memset(&question,0,sizeof(question));
    strcpy(question.name,"example.com");
    question.type=HDNS_TYPE_ANY;
    question.class_code=HDNS_CLASS_ANY;

    uint8_t packet[512];
    size_t packet_len=0;
    TEST_CHECK(hdns_packet_pack(packet,sizeof(packet),&packet_len,&request_header,&question,1,NULL,0,NULL,0,NULL,0));
    TEST_CHECK(hdns_server_loop(&server,packet,packet_len,NULL,0));

    hdns_header_t response_header;
    TEST_CHECK(hdns_header_decode(&response_header,server_context.response,server_context.response_len));
    TEST_CHECK(response_header.qdcount==0);
    TEST_CHECK(response_header.ancount==2);

    question.type=HDNS_TYPE_A;
    question.class_code=HDNS_CLASS_ANY;
    TEST_CHECK(hdns_packet_pack(packet,sizeof(packet),&packet_len,&request_header,&question,1,NULL,0,NULL,0,NULL,0));
    TEST_CHECK(hdns_server_loop(&server,packet,packet_len,NULL,0));
    TEST_CHECK(hdns_header_decode(&response_header,server_context.response,server_context.response_len));
    TEST_CHECK(response_header.ancount==1);
}

static void test_server_mdns(void)
{
    memset(&server_context,0,sizeof(server_context));
    hdns_server_t server;
    hdns_server_init(&server,server_send,NULL,server_answer,&server_context);
    hdns_server_set_mdns(&server,true);

    hdns_header_t request_header;
    memset(&request_header,0,sizeof(request_header));
    request_header.id=0;
    request_header.flags.rd=0;

    hdns_question_t question;
    memset(&question,0,sizeof(question));
    strcpy(question.name,"example.com");
    question.type=HDNS_TYPE_A;
    question.class_code=HDNS_CLASS_IN;

    uint8_t packet[512];
    size_t packet_len=0;
    TEST_CHECK(hdns_packet_pack(packet,sizeof(packet),&packet_len,&request_header,&question,1,NULL,0,NULL,0,NULL,0));
    TEST_CHECK(hdns_server_loop(&server,packet,packet_len,NULL,0));
    TEST_CHECK(server_context.send_count==1);

    hdns_header_t response_header;
    TEST_CHECK(hdns_header_decode(&response_header,server_context.response,server_context.response_len));
    TEST_CHECK(response_header.id==0);
    TEST_CHECK(response_header.flags.qr==1);
    TEST_CHECK(response_header.flags.aa==1);
    TEST_CHECK(response_header.flags.rd==0);
    TEST_CHECK(response_header.qdcount==0);
    TEST_CHECK(response_header.ancount==1);

    size_t offset=HDNS_HEADER_LEN;
    hdns_record_t record;
    TEST_CHECK(hdns_record_parse(&record,server_context.response,server_context.response_len,&offset));
    hdns_address_t address;
    TEST_CHECK(hdns_record_address_get(&record,&address));
    TEST_CHECK(address.address.v4[0]==198 && address.address.v4[3]==9);
    TEST_CHECK(offset==server_context.response_len);

    /*
     * 没有可回答的记录时不发送mDNS响应。
     */
    int send_count=server_context.send_count;
    question.type=HDNS_TYPE_MX;
    TEST_CHECK(hdns_packet_pack(packet,sizeof(packet),&packet_len,&request_header,&question,1,NULL,0,NULL,0,NULL,0));
    TEST_CHECK(!hdns_server_loop(&server,packet,packet_len,NULL,0));
    TEST_CHECK(server_context.send_count==send_count);

    /*
     * 非零响应码的mDNS查询应忽略。
     */
    request_header.flags.rcode=HDNS_RCODE_SERVFAIL;
    TEST_CHECK(hdns_packet_pack(packet,sizeof(packet),&packet_len,&request_header,&question,1,NULL,0,NULL,0,NULL,0));
    TEST_CHECK(!hdns_server_loop(&server,packet,packet_len,NULL,0));
    TEST_CHECK(server_context.send_count==send_count);
}

int main(void)
{
    test_header();
    test_name();
    test_pack_parse();
    test_packet_parse();
    test_builder();
    test_record_name();
    test_looker();
    test_mdns_interfaces();
    test_server();
    test_server_multi_answer();
    test_server_wildcard();
    test_server_mdns();

    printf("hdns tests: %d passed, %d failed\n",test_passed,test_failed);
    return (test_failed==0)?0:1;
}
