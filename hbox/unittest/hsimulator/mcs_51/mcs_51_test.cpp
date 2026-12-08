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
#ifdef HBOX_UNITTEST_WITH_RC
#include "hrc.h"
#define hbox_unittest_resource_get RCGetHandle
#define hbox_unittest_resource_size RCGetSize
#else
/* 不依赖hrc资源组件:缺少资源时返回NULL */
static const uint8_t *hbox_unittest_resource_get(const char *name)
{
    (void)name;
    return NULL;
}
static size_t hbox_unittest_resource_size(const char *name)
{
    (void)name;
    return 0;
}
#endif

int mcs_51_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        // 打印mcs_51_core大小。
        printf("hsimulator hs_mcs_51_core_size=%d,HS_MCS_51_CORE_SIZE=%d!\r\n",(int)hs_mcs_51_core_size(),(int)HS_MCS_51_CORE_SIZE());
    }

    {
        //测试MCS-51 Core,足够存下hs_mcs_51_core_t
        uint8_t mcs_51[4096]= {0};
        static hs_mcs_51_serial_t   mcs_51_uart;
        static hs_mcs_51_rom_v2_t   mcs_51_rom=HS_MCS_51_ROM_V2_INITIALIZER;
        static hs_mcs_51_ram_model_huge_t mcs_51_ram;
        static hs_mcs_51_pin_t    mcs_51_pin;
        static hs_mcs_51_timer_t  mcs_51_timer;
        hs_mcs_51_serial_init(&mcs_51_uart,[](hs_mcs_51_serial_t *serial,hs_mcs_51_serial_io_t io_type,uint16_t *data) -> bool
        {
            (void)serial;
            if(io_type==HS_MCS_51_SERIAL_IO_TRANSMIT)
            {
                putchar((uint8_t)(*data));
            }
            return true;
        },NULL);
        hs_mcs_51_pin_init(&mcs_51_pin,[](hs_mcs_51_pin_t *pin,hs_mcs_51_pin_io_t io_type,hs_mcs_51_pin_port_t port,uint8_t pinnum) -> void
        {
            if(io_type==HS_MCS_51_PIN_IO_PIN_CHANGE)
            {
                bool value=hs_mcs_51_pin_port_pin_get((hs_mcs_51_core_t *)pin->usr,pin,port,pinnum);
                printf("hsimulator mcs_51_pin port=%d pinnum=%d value=%s\r\n",static_cast<int>(port),(int)pinnum,value?"HIGH":"LOW");
            }
        },mcs_51);
        hs_mcs_51_timer_init(&mcs_51_timer);
        hs_mcs_51_core_t *core=hs_mcs_51_core_init(mcs_51,[](hs_mcs_51_core_t *core,hs_mcs_51_io_opt_t opt,uint16_t address,uint8_t *data,uint16_t length,void *usr)->bool
        {
            //RAM操作(注意：此操作前不应当有外设操作)
            hs_mcs_51_ram_model_huge_bus_io(core,opt,address,data,length,usr,&mcs_51_ram);
            //ROM操作
            hs_mcs_51_rom_v2_bus_io(core,opt,address,data,length,usr,&mcs_51_rom);
            //处理串口外设
            hs_mcs_51_serial_bus_io(core,opt,address,data,length,usr,&mcs_51_uart);
            //处理PIN
            hs_mcs_51_pin_bus_io(core,opt,address,data,length,usr,&mcs_51_pin);
            //处理定时器
            hs_mcs_51_timer_bus_io(core,opt,address,data,length,usr,&mcs_51_timer);
            return true;
        }
        ,mcs_51);

        {
            printf("hsimulator mcs_51_core(helloworld) loading!\r\n");
            mcs_51_rom=hs_mcs_51_rom_v2_helloworld;
            printf("hsimulator mcs_51_core(helloworld) instruction_count=%d,instruction_type_count=%d!\r\n",(int)hs_mcs_51_disassembly_code_instruction_count(hs_mcs_51_rom_helloworld.code,hs_mcs_51_rom_helloworld.len),(int)hs_mcs_51_disassembly_code_instruction_type_count(hs_mcs_51_rom_helloworld.code,hs_mcs_51_rom_helloworld.len));
            printf("hsimulator mcs_51_core(helloworld) start!\r\n");
            hs_mcs_51_core_tick(core,10000);
            {
                const char * serialport_str="SerialPort Ok!\n";
                while((*serialport_str)!='\0')
                {
                    if(hs_mcs_51_serial_status_dataready_set(core,&mcs_51_uart,((*serialport_str))))
                    {
                        //等待内核处理数据
                        hs_mcs_51_core_tick(core,100);
                        serialport_str++;
                    }
                    else
                    {
                        //等待内核处理数据
                        hs_mcs_51_core_tick(core,1);
                    }
                }
                //内核处理最后一个数据
                hs_mcs_51_core_tick(core,10000);
            }
            printf("hsimulator mcs_51_core(helloworld) end!\r\n");
            printf("hsimulator mcs_51_serial mode=%d,baud=%d!\r\n",(int)hs_mcs_51_serial_config_mode_get(core,&mcs_51_uart),(int)hs_mcs_51_serial_config_baud_get(core,&mcs_51_uart));

        }

        {
            printf("hsimulator mcs_51_core(helloworld_stdio) loading!\r\n");
            hs_mcs_51_core_reset(core);
            mcs_51_rom=hs_mcs_51_rom_v2_helloworld_stdio;
            printf("hsimulator mcs_51_core(helloworld_stdio) instruction_count=%d,instruction_type_count=%d!\r\n",(int)hs_mcs_51_disassembly_code_instruction_count(hs_mcs_51_rom_helloworld_stdio.code,hs_mcs_51_rom_helloworld_stdio.len),(int)hs_mcs_51_disassembly_code_instruction_type_count(hs_mcs_51_rom_helloworld_stdio.code,hs_mcs_51_rom_helloworld_stdio.len));
            printf("hsimulator mcs_51_core(helloworld_stdio) start!\r\n");
            hs_mcs_51_core_tick(core,10000);
            {
                const char * serialport_str="SerialPort Ok!\n";
                while((*serialport_str)!='\0')
                {
                    if(hs_mcs_51_serial_status_dataready_set(core,&mcs_51_uart,((*serialport_str))))
                    {
                        //等待内核处理数据
                        hs_mcs_51_core_tick(core,100);
                        serialport_str++;
                    }
                    else
                    {
                        //等待内核处理数据
                        hs_mcs_51_core_tick(core,1);
                    }
                }
                //内核处理最后一个数据
                hs_mcs_51_core_tick(core,10000);
            }
            printf("hsimulator mcs_51_core(helloworld_stdio) end!\r\n");
            printf("hsimulator mcs_51_serial mode=%d,baud=%d!\r\n",(int)hs_mcs_51_serial_config_mode_get(core,&mcs_51_uart),(int)hs_mcs_51_serial_config_baud_get(core,&mcs_51_uart));

        }

        {
            //测试intelhex读取
            const uint8_t *helloworld_ihx=hbox_unittest_resource_get("simulator/mcs_51/rom/helloworld/helloworld.ihx");
            size_t helloworld_ihx_len=hbox_unittest_resource_size("simulator/mcs_51/rom/helloworld/helloworld.ihx");
            if(helloworld_ihx!=NULL)
            {
                hintelhex_reader_t reader;
                uint8_t code[64*1024];
                memset(code,0xFF,sizeof(code));
                hintelhex_reader_init(&reader,[](hintelhex_reader_t *reader,hintelhex_reader_operate_t op,uint32_t address,const uint8_t *data,size_t data_len)
                {
                    uint8_t *code=(uint8_t *)reader->usr;
                    if(op==HINTELHEX_READER_OPERATE_DATA)
                    {
                        if(address+data_len < 0x10000)
                        {
                            memcpy(&code[address],data,data_len);
                        }
                    }
                    if(op==HINTELHEX_READER_OPERATE_END_OF_FILE)
                    {
                        printf("hsimulator mcs51 ihx(helloworld.ihx) load:end of file!\r\n");
                        if(memcmp(hs_mcs_51_rom_helloworld.code,code,hs_mcs_51_rom_helloworld.len)==0)
                        {
                            printf("hsimulator mcs51 ihx(helloworld.ihx) load:ok\r\n");
                        }
                    }
                },code);
                printf("hsimulator mcs51 ihx(helloworld.ihx) load:start!\r\n");
                hintelhex_reader_input(&reader,(const char *)helloworld_ihx,helloworld_ihx_len);
                if(memcmp(code,hs_mcs_51_rom_helloworld.code,hs_mcs_51_rom_helloworld.len)!=0)
                {
                    ok=false;
                }
                printf("hsimulator mcs51 ihx(helloworld.ihx) load:end!\r\n");
            }
        }
        {
            //测试intelhex写入
            hintelhex_writer_t writer;
            hintelhex_writer_init(&writer,[](hintelhex_writer_t *writer,const char *line,size_t line_length)
            {
                (void)line_length;
                (void)writer;
                printf("hsimulator mcs51 ihx(helloworld.ihx) store:%s\r\n",line);
            },NULL);
            printf("hsimulator mcs51 ihx(helloworld.ihx) store:start!\r\n");
            hintelhex_writer_write_data(&writer,0,(const uint8_t *)hs_mcs_51_rom_helloworld.code,hs_mcs_51_rom_helloworld.len);
            hintelhex_writer_write_end_of_file(&writer);
            printf("hsimulator mcs51 ihx(helloworld.ihx) store:end!\r\n");
        }
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return mcs_51_test(argc,argv);
}
