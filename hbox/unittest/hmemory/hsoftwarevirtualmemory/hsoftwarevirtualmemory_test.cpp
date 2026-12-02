/*
 * hbox 单元测试
 * 本文件参考 test/HBoxTest 中的测试内容，按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <thread>
#include <chrono>
#include <functional>
#include <string>
#include <random>
#include <vector>
#include "hbox.h"

int hsoftwarevirtualmemory_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        uint8_t buffer[256]= {0};
        hsoftwarevirtualmemory_ringbuf_t ring=hsoftwarevirtualmemory_ringbuf_get(NULL,(uintptr_t)buffer,sizeof(buffer));
        {
            uint8_t buff[256]= {0};
            printf("hsoftwarevirtualmemory_ringbuf_test:test 1\r\n");
            hsoftwarevirtualmemory_ringbuf_input(ring,(uint8_t *)"Hello",strlen("Hello"));
            hsoftwarevirtualmemory_ringbuf_output_no_clear(ring,buff,sizeof(buff));
            printf("hsoftwarevirtualmemory_ringbuf_test(no_clear):%s\r\n",buff);
            if(strcmp((char *)buff,"Hello")!=0) ok=false;
            hsoftwarevirtualmemory_ringbuf_output(ring,buff,sizeof(buff));
            printf("hsoftwarevirtualmemory_ringbuf_test:%s\r\n",buff);
            if(strcmp((char *)buff,"Hello")!=0) ok=false;
            hsoftwarevirtualmemory_ringbuf_input(ring,(uint8_t *)"ringbuf",strlen("ringbuf"));
            hsoftwarevirtualmemory_ringbuf_output_no_clear(ring,buff,sizeof(buff));
            printf("hsoftwarevirtualmemory_ringbuf_test(no_clear):%s\r\n",buff);
            if(strcmp((char *)buff,"ringbuf")!=0) ok=false;
            hsoftwarevirtualmemory_ringbuf_output(ring,buff,sizeof(buff));
            printf("hsoftwarevirtualmemory_ringbuf_test:%s\r\n",buff);
            if(strcmp((char *)buff,"ringbuf")!=0) ok=false;
        }
        {
            uint8_t buff[256]= {0};
            printf("hsoftwarevirtualmemory_ringbuf_test:test 2\r\n");
            hsoftwarevirtualmemory_ringbuf_input(ring,(uint8_t *)"Hello",strlen("Hello"));
            hsoftwarevirtualmemory_ringbuf_input(ring,(uint8_t *)" ",strlen(" "));
            hsoftwarevirtualmemory_ringbuf_input(ring,(uint8_t *)"ringbuf",strlen("ringbuf"));
            hsoftwarevirtualmemory_ringbuf_output(ring,buff,sizeof(buff));
            printf("hsoftwarevirtualmemory_ringbuf_test:%s\r\n",buff);
            if(strcmp((char *)buff,"Hello ringbuf")!=0) ok=false;
        }
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hsoftwarevirtualmemory_test(argc,argv);
}
