/*
 * hbox 单元测试
 * 本文件参考 test/HBoxTest 中的测试内容，按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"

/*
 * Intel HEX 写入后读取，验证数据一致。
 */
int hexecutableloader_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    const uint8_t data[]= {0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,
                           0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,
                           0x21,0x22,0x23,0x24,0x25,0x26,0x27,0x28
                          };
    char hex_buffer[2048]= {0};
    size_t hex_length=0;

    hintelhex_writer_t writer;
    hintelhex_writer_init(&writer,[](hintelhex_writer_t *writer,const char *line,size_t line_length)
    {
        char *buffer=(char *)writer->usr;
        size_t *length=(size_t *)(buffer+1024);
        memcpy(&buffer[*length],line,line_length);
        *length+=line_length;
        buffer[(*length)++]='\n';
        buffer[*length]='\0';
    },hex_buffer);
    /*
     * 将长度存储于缓冲区尾部(与上面回调的约定一致)。
     */
    size_t *hex_length_ptr=(size_t *)(hex_buffer+1024);
    *hex_length_ptr=0;
    hintelhex_writer_write_data(&writer,0,data,sizeof(data));
    hintelhex_writer_write_end_of_file(&writer);
    hex_length=*hex_length_ptr;

    uint8_t read_buffer[64]= {0};
    hintelhex_reader_t reader;
    hintelhex_reader_init(&reader,[](hintelhex_reader_t *reader,hintelhex_reader_operate_t op,uint32_t address,const uint8_t *data,size_t data_len)
    {
        uint8_t *buffer=(uint8_t *)reader->usr;
        if(op==HINTELHEX_READER_OPERATE_DATA)
        {
            if(address+data_len <= 0x40)
            {
                memcpy(&buffer[address],data,data_len);
            }
        }
    },read_buffer);
    hintelhex_reader_input(&reader,hex_buffer,hex_length);

    printf("hexecutableloader_test:intelhex lines=%d\r\n",(int)hex_length);
    bool ok=(memcmp(&read_buffer[0x00],data,sizeof(data))==0);
    printf("hexecutableloader_test:intelhex convert %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hexecutableloader_test(argc,argv);
}
