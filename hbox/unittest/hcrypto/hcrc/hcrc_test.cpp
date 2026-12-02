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

/* 不依赖hrc资源组件:缺少资源时返回NULL */
static const uint8_t *hbox_unittest_resource_get(const char *name)
{
    (void)name;
    return NULL;
}

int hcrc_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    bool same=false;
    {

        uint8_t data[]="1234567890ABC";
        //CRC8校验测试(不含末尾\0字符)
        same=hcrc_crc8_check(NULL,data,sizeof(data)-1,0xA0);
        printf("hcrypto crc8:data=%s,crc8=%02X,check %s\r\n",(char *)data,hcrc_crc8_calculate(NULL,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc8_check(&hcrc_crc8_itu,data,sizeof(data)-1,0xF5);
        printf("hcrypto crc8/itu:data=%s,crc8=%02X,check %s\r\n",(char *)data,hcrc_crc8_calculate(&hcrc_crc8_itu,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc8_check(&hcrc_crc8_rohc,data,sizeof(data)-1,0x71);
        printf("hcrypto crc8/rohc:data=%s,crc8=%02X,check %s\r\n",(char *)data,hcrc_crc8_calculate(&hcrc_crc8_rohc,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc8_check(&hcrc_crc8_maxim,data,sizeof(data)-1,0x5A);
        printf("hcrypto crc8/maxim:data=%s,crc8=%02X,check %s\r\n",(char *)data,hcrc_crc8_calculate(&hcrc_crc8_maxim,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        //CRC16校验测试(不含末尾\0字符)
        same=hcrc_crc16_check(&hcrc_crc16_ibm,data,sizeof(data)-1,0xCC53);
        printf("hcrypto crc16/ibm:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_calculate(&hcrc_crc16_ibm,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc16_check(&hcrc_crc16_maxim,data,sizeof(data)-1,0x33AC);
        printf("hcrypto crc16/maxim:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_calculate(&hcrc_crc16_maxim,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc16_check(&hcrc_crc16_usb,data,sizeof(data)-1,0xD8AF);
        printf("hcrypto crc16/usb:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_calculate(&hcrc_crc16_usb,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc16_check(&hcrc_crc16_modbus,data,sizeof(data)-1,0x2750);
        printf("hcrypto crc16/modbus:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_calculate(&hcrc_crc16_modbus,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc16_check(&hcrc_crc16_ccitt,data,sizeof(data)-1,0x98FB);
        printf("hcrypto crc16/ccitt:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_calculate(&hcrc_crc16_ccitt,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc16_check(&hcrc_crc16_ccitt_false,data,sizeof(data)-1,0x188B);
        printf("hcrypto crc16/ccitt_false:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_calculate(&hcrc_crc16_ccitt_false,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc16_check(&hcrc_crc16_x25,data,sizeof(data)-1,0x5710);
        printf("hcrypto crc16/x25:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_calculate(&hcrc_crc16_x25,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc16_check(&hcrc_crc16_xmodem,data,sizeof(data)-1,0x3087);
        printf("hcrypto crc16/xmodem:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_calculate(&hcrc_crc16_xmodem,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc16_check(&hcrc_crc16_dnp,data,sizeof(data)-1,0x9779);
        printf("hcrypto crc16/dnp:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_calculate(&hcrc_crc16_dnp,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        //CRC32校验测试(不含末尾\0字符)
        same=hcrc_crc32_check(NULL,data,sizeof(data)-1,0x5F28EC9B);
        printf("hcrypto crc32:data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_crc32_calculate(NULL,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc32_check(&hcrc_crc32_mpeg_2,data,sizeof(data)-1,0x5B3E29FC);
        printf("hcrypto crc32/mpeg-2:data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_crc32_calculate(&hcrc_crc32_mpeg_2,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc32_check(&hcrc_crc32_bzip2,data,sizeof(data)-1,0xA4C1D603);
        printf("hcrypto crc32/bzip2:data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_crc32_calculate(&hcrc_crc32_bzip2,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        {
            /*
             * cksum需要将长度(小端模式，高位的0省略)附在末尾
             */
            uint32_t cksum_datalen=sizeof(data)-1;
            uint8_t cksum_data[(sizeof(data)-1)+1];
            memset(cksum_data,0,sizeof(cksum_data));
            memcpy(cksum_data,data,cksum_datalen);
            cksum_data[cksum_datalen+0]=((cksum_datalen>>0)&0xFF);
            same=hcrc_crc32_check(&hcrc_crc32_cksum,cksum_data,sizeof(cksum_data),3215378238);
            printf("hcrypto crc32/cksum:data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_crc32_calculate(&hcrc_crc32_cksum,cksum_data,sizeof(cksum_data)),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
        }
        same=hcrc_crc32_check(&hcrc_crc32_32c,data,sizeof(data)-1,0x83BCF66A);
        printf("hcrypto crc32/32c:data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_crc32_calculate(&hcrc_crc32_32c,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc32_check(&hcrc_crc32_32d,data,sizeof(data)-1,0xF5CD04A9);
        printf("hcrypto crc32/32d:data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_crc32_calculate(&hcrc_crc32_32d,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc32_check(&hcrc_crc32_32q,data,sizeof(data)-1,0x9A4D8BCF);
        printf("hcrypto crc32/32q:data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_crc32_calculate(&hcrc_crc32_32q,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        //CRC64 校验测试
        same=hcrc_crc64_check(NULL,data,sizeof(data)-1,0xCE9D6E1C1BF60864);
        printf("hcrypto crc64:data=%s,crc=%016" PRIx64 ",check %s\r\n",(char *)data,hcrc_crc64_calculate(NULL,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc64_check(&hcrc_crc64_we,data,sizeof(data)-1,0xBBEE2D6E4B37C965);
        printf("hcrypto crc64/we:data=%s,crc=%016" PRIx64 ",check %s\r\n",(char *)data,hcrc_crc64_calculate(&hcrc_crc64_we,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc64_check(&hcrc_crc64_wev2,data,sizeof(data)-1,0xD6F5D2691C7AFDB2);
        printf("hcrypto crc64/wev2:data=%s,crc=%016" PRIx64 ",check %s\r\n",(char *)data,hcrc_crc64_calculate(&hcrc_crc64_wev2,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_crc64_check(&hcrc_crc64_iso,data,sizeof(data)-1,0x47D82963990956C7);
        printf("hcrypto crc64/iso:data=%s,crc=%016" PRIx64 ",check %s\r\n",(char *)data,hcrc_crc64_calculate(&hcrc_crc64_iso,data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        same=hcrc_cksum_check(data,sizeof(data)-1,3215378238);
        printf("hcrypto cksum:data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_cksum_calculate(data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        //CRC8 查表法
        same=hcrc_crc8_fast_check(data,sizeof(data)-1,0xA0);
        printf("hcrypto crc8(fast):data=%s,crc8=%02X,check %s\r\n",(char *)data,hcrc_crc8_fast_calculate(data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        //CRC16 Modbus 查表法
        same=hcrc_crc16_modbus_check(data,sizeof(data)-1,0x2750);
        printf("hcrypto crc16/modbus(fast):data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_modbus_calculate(data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        //CRC32 查表法
        same=hcrc_crc32_fast_check(data,sizeof(data)-1,0x5F28EC9B);
        printf("hcrypto crc32(fast):data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_crc32_fast_calculate(data,sizeof(data)-1),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        {
            /*
             *使用hcrctablegenerate生成的代码测试
             */
            printf("hcrypto crc table start!\r\n");
            //CRC8校验测试(不含末尾\0字符)
            same=hcrc_crc8_default_table_check(data,sizeof(data)-1,0xA0);
            printf("hcrypto crc8:data=%s,crc8=%02X,check %s\r\n",(char *)data,hcrc_crc8_default_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc8_itu_table_check(data,sizeof(data)-1,0xF5);
            printf("hcrypto crc8/itu:data=%s,crc8=%02X,check %s\r\n",(char *)data,hcrc_crc8_itu_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc8_rohc_table_check(data,sizeof(data)-1,0x71);
            printf("hcrypto crc8/rohc:data=%s,crc8=%02X,check %s\r\n",(char *)data,hcrc_crc8_rohc_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc8_maxim_table_check(data,sizeof(data)-1,0x5A);
            printf("hcrypto crc8/maxim:data=%s,crc8=%02X,check %s\r\n",(char *)data,hcrc_crc8_maxim_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            //CRC16校验测试(不含末尾\0字符)
            same=hcrc_crc16_ibm_table_check(data,sizeof(data)-1,0xCC53);
            printf("hcrypto crc16/ibm:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_ibm_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc16_maxim_table_check(data,sizeof(data)-1,0x33AC);
            printf("hcrypto crc16/maxim:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_maxim_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc16_usb_table_check(data,sizeof(data)-1,0xD8AF);
            printf("hcrypto crc16/usb:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_usb_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc16_modbus_table_check(data,sizeof(data)-1,0x2750);
            printf("hcrypto crc16/modbus:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_modbus_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc16_ccitt_table_check(data,sizeof(data)-1,0x98FB);
            printf("hcrypto crc16/ccitt:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_ccitt_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc16_ccitt_false_table_check(data,sizeof(data)-1,0x188B);
            printf("hcrypto crc16/ccitt_false:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_ccitt_false_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc16_x25_table_check(data,sizeof(data)-1,0x5710);
            printf("hcrypto crc16/x25:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_x25_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc16_xmodem_table_check(data,sizeof(data)-1,0x3087);
            printf("hcrypto crc16/xmodem:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_xmodem_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc16_dnp_table_check(data,sizeof(data)-1,0x9779);
            printf("hcrypto crc16/dnp:data=%s,crc=%04X,check %s\r\n",(char *)data,hcrc_crc16_dnp_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            //CRC32校验测试(不含末尾\0字符)
            same=hcrc_crc32_default_table_check(data,sizeof(data)-1,0x5F28EC9B);
            printf("hcrypto crc32:data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_crc32_default_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc32_mpeg_2_table_check(data,sizeof(data)-1,0x5B3E29FC);
            printf("hcrypto crc32/mpeg-2:data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_crc32_mpeg_2_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc32_bzip2_table_check(data,sizeof(data)-1,0xA4C1D603);
            printf("hcrypto crc32/bzip2:data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_crc32_bzip2_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            {
                /*
                 * cksum需要将长度(小端模式，高位的0省略)附在末尾
                 */
                uint32_t cksum_datalen=sizeof(data)-1;
                uint8_t cksum_data[(sizeof(data)-1)+1];
                memset(cksum_data,0,sizeof(cksum_data));
                memcpy(cksum_data,data,cksum_datalen);
                cksum_data[cksum_datalen+0]=((cksum_datalen>>0)&0xFF);
                same=hcrc_crc32_cksum_table_check(cksum_data,sizeof(cksum_data),3215378238);
                printf("hcrypto crc32/cksum:data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_crc32_cksum_table_calculate(cksum_data,sizeof(cksum_data)),same?"ok":"failed");
                if(!same)
                {
                    ok=false;
                }
            }
            same=hcrc_crc32_32c_table_check(data,sizeof(data)-1,0x83BCF66A);
            printf("hcrypto crc32/32c:data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_crc32_32c_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc32_32d_table_check(data,sizeof(data)-1,0xF5CD04A9);
            printf("hcrypto crc32/32d:data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_crc32_32d_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc32_32q_table_check(data,sizeof(data)-1,0x9A4D8BCF);
            printf("hcrypto crc32/32q:data=%s,crc=%08X,check %s\r\n",(char *)data,hcrc_crc32_32q_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            //CRC64 校验测试
            same=hcrc_crc64_default_table_check(data,sizeof(data)-1,0xCE9D6E1C1BF60864);
            printf("hcrypto crc64:data=%s,crc=%016" PRIx64 ",check %s\r\n",(char *)data,hcrc_crc64_default_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc64_we_table_check(data,sizeof(data)-1,0xBBEE2D6E4B37C965);
            printf("hcrypto crc64/we:data=%s,crc=%016" PRIx64 ",check %s\r\n",(char *)data,hcrc_crc64_we_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc64_wev2_table_check(data,sizeof(data)-1,0xD6F5D2691C7AFDB2);
            printf("hcrypto crc64/wev2:data=%s,crc=%016" PRIx64 ",check %s\r\n",(char *)data,hcrc_crc64_wev2_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            same=hcrc_crc64_iso_table_check(data,sizeof(data)-1,0x47D82963990956C7);
            printf("hcrypto crc64/iso:data=%s,crc=%016" PRIx64 ",check %s\r\n",(char *)data,hcrc_crc64_iso_table_calculate(data,sizeof(data)-1),same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }

        }

    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcrc_test(argc,argv);
}
