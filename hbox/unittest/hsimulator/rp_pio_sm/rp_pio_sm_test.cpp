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

int rp_pio_sm_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    {
        //测试PIO FIFO
        hs_rp_pio_sm_fifo_t fifo;
        hs_rp_pio_sm_fifo_init(&fifo);
        {
            //0个数据
            {
                uint32_t data=0;
                while(hs_rp_pio_sm_fifo_pull(&fifo,&data))
                {
                    printf("hsimulator hs_rp_pio_sm_fifo 5:data=%d\r\n",(int)data);
                }
            }
        }

        {
            //1个数据
            hs_rp_pio_sm_fifo_push(&fifo,1);
            {
                uint32_t data=0;
                while(hs_rp_pio_sm_fifo_pull(&fifo,&data))
                {
                    printf("hsimulator hs_rp_pio_sm_fifo 1:data=%d\r\n",(int)data);
                }
            }
        }

        {
            //2个数据
            hs_rp_pio_sm_fifo_push(&fifo,1);
            hs_rp_pio_sm_fifo_push(&fifo,2);
            {
                uint32_t data=0;
                while(hs_rp_pio_sm_fifo_pull(&fifo,&data))
                {
                    printf("hsimulator hs_rp_pio_sm_fifo 2:data=%d\r\n",(int)data);
                }
            }
        }

        {
            //3个数据
            hs_rp_pio_sm_fifo_push(&fifo,1);
            hs_rp_pio_sm_fifo_push(&fifo,2);
            hs_rp_pio_sm_fifo_push(&fifo,3);
            {
                uint32_t data=0;
                while(hs_rp_pio_sm_fifo_pull(&fifo,&data))
                {
                    printf("hsimulator hs_rp_pio_sm_fifo 3:data=%d\r\n",(int)data);
                }
            }
        }

        {
            //4个数据
            hs_rp_pio_sm_fifo_push(&fifo,1);
            hs_rp_pio_sm_fifo_push(&fifo,2);
            hs_rp_pio_sm_fifo_push(&fifo,3);
            hs_rp_pio_sm_fifo_push(&fifo,4);
            {
                uint32_t data=0;
                while(hs_rp_pio_sm_fifo_pull(&fifo,&data))
                {
                    printf("hsimulator hs_rp_pio_sm_fifo 4:data=%d\r\n",(int)data);
                }
            }
        }

        {
            //5个数据
            hs_rp_pio_sm_fifo_push(&fifo,1);
            hs_rp_pio_sm_fifo_push(&fifo,2);
            hs_rp_pio_sm_fifo_push(&fifo,3);
            hs_rp_pio_sm_fifo_push(&fifo,4);
            hs_rp_pio_sm_fifo_push(&fifo,5);
            {
                uint32_t data=0;
                while(hs_rp_pio_sm_fifo_pull(&fifo,&data))
                {
                    printf("hsimulator hs_rp_pio_sm_fifo 5:data=%d\r\n",(int)data);
                }
            }
        }

        {
            //6个数据
            hs_rp_pio_sm_fifo_push(&fifo,1);
            hs_rp_pio_sm_fifo_push(&fifo,2);
            hs_rp_pio_sm_fifo_push(&fifo,3);
            hs_rp_pio_sm_fifo_push(&fifo,4);
            hs_rp_pio_sm_fifo_push(&fifo,5);
            hs_rp_pio_sm_fifo_push(&fifo,6);
            {
                uint32_t data=0;
                while(hs_rp_pio_sm_fifo_pull(&fifo,&data))
                {
                    printf("hsimulator hs_rp_pio_sm_fifo 6:data=%d\r\n",(int)data);
                }
            }
        }

        {
            //6个数据(中间读取两个)
            hs_rp_pio_sm_fifo_push(&fifo,1);
            hs_rp_pio_sm_fifo_push(&fifo,2);
            hs_rp_pio_sm_fifo_push(&fifo,3);
            {
                uint32_t data=0;
                {
                    if(hs_rp_pio_sm_fifo_pull(&fifo,&data))
                    {
                        printf("hsimulator hs_rp_pio_sm_fifo 6(2):data=%d\r\n",(int)data);
                    }
                }
                {
                    if(hs_rp_pio_sm_fifo_pull(&fifo,&data))
                    {
                        printf("hsimulator hs_rp_pio_sm_fifo 6(2):data=%d\r\n",(int)data);
                    }
                }
            }
            hs_rp_pio_sm_fifo_push(&fifo,4);
            hs_rp_pio_sm_fifo_push(&fifo,5);
            hs_rp_pio_sm_fifo_push(&fifo,6);
            {
                uint32_t data=0;
                while(hs_rp_pio_sm_fifo_pull(&fifo,&data))
                {
                    printf("hsimulator hs_rp_pio_sm_fifo 6(2):data=%d\r\n",(int)data);
                }
            }
        }
    }
    {

        hs_rp_pio_t pio;
        printf("hsimulator hs_rp_pio sm_size=%d,pio_size=%d,pio_sm_size=%d\r\n",(int)hs_rp_pio_sm_size(),(int)sizeof(hs_rp_pio_t),(int)sizeof(pio.sm));
    }

    {
        printf("hsimulator hs_rp_pio_hello_pio start!\r\n");
        hs_rp_pio_hello_pio_t pio;
        hs_rp_pio_hello_pio_init(&pio,[](hs_rp_pio_hello_pio_t *sm,hs_rp_pio_sm_hello_pio_io_opt_t opt,uint32_t *val,void *usr)->bool
        {
            (void)sm;
            (void)usr;
            bool ret=true;
            switch(opt)
            {
            case HS_RP_PIO_SM_HELLO_PIO_IO_RESET://IO复位，无参数
            {
                printf("hsimulator hs_rp_pio_hello_pio reset!\r\n");
            }
            break;
            case HS_RP_PIO_SM_HELLO_PIO_IO_WRITE_PINS:
            {
                printf("hsimulator hs_rp_pio_hello_pio pins=%08X!\r\n",(int)(*val));
            }
            break;
            default:
            {

            }
            break;
            }
            return ret;
        },NULL);



        printf("hsimulator hs_rp_pio_hello_pio 40 ticks !\r\n");
        hs_rp_pio_hello_pio_tick(&pio,40);
        printf("hsimulator hs_rp_pio_hello_pio push tx_fifo 0xFFFFFFFF!\r\n");
        hs_rp_pio_hello_pio_push(&pio,0xFFFFFFFF);
        printf("hsimulator hs_rp_pio_hello_pio push tx_fifo 0xFFFFFFFF!\r\n");
        hs_rp_pio_hello_pio_push(&pio,0xFFFFFFFF);
        printf("hsimulator hs_rp_pio_hello_pio push tx_fifo 0x0!\r\n");
        hs_rp_pio_hello_pio_push(&pio,0x0);
        printf("hsimulator hs_rp_pio_hello_pio push tx_fifo 0xFFFFFFFF!\r\n");
        hs_rp_pio_hello_pio_push(&pio,0xFFFFFFFF);
        printf("hsimulator hs_rp_pio_hello_pio 40 ticks !\r\n");
        hs_rp_pio_hello_pio_tick(&pio,40);
        printf("hsimulator hs_rp_pio_hello_pio end!\r\n");
    }

    return 0;
}

int main(int argc,const char *argv[])
{
    return rp_pio_sm_test(argc,argv);
}
