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

HS_RISC_V_OPCODES_INSN_DECLARE(add);
HS_RISC_V_OPCODES_CSR_DECLARE(misa);
int risc_v_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    {
        //测试RISC-V opcodes组件
        hs_risc_v_opcodes_insn_t insn=HS_RISC_V_OPCODES_INSN_NAME(add);
        printf("hsimulator risc-v opcodes insn add name=%s,mask=%08X,match=%08X\r\n",insn.name,insn.mask,insn.match);

        hs_risc_v_opcodes_csr_t csr=HS_RISC_V_OPCODES_CSR_NAME(misa);
        printf("hsimulator risc-v opcodes csr misa name=%s,addr=%08X\r\n",csr.name,(int)csr.addr);
    }
    {
        //测试RISC-V Common组件
        uint8_t bytes[4]= {0x44,0x33,0x22,0x11};
        hs_risc_v_common_memory_word_t word;
        memcpy(word.bytes,bytes,sizeof(bytes));
        printf("hsimulator risc-v common value(before fix)=%08X!\r\n",(int)word.value);
        HS_RISC_V_COMMOM_MEMORY_BYTEORDER_FIX(word);
        printf("hsimulator risc-v common value(after  fix)=%08X!\r\n",(int)word.value);
        HS_RISC_V_COMMOM_MEMORY_BYTEORDER_FIX(word);
        printf("hsimulator risc-v common bytes=%02X%02X%02X%02X!\r\n",(int)word.bytes[0],(int)word.bytes[1],(int)word.bytes[2],(int)word.bytes[3]);
    }

    {
        // 打印hs_risc_v_core_rv32大小。
        printf("hsimulator hs_risc_v_core_rv32_size=%d,HS_RISC_V_CORE_RV32_SIZE=%d!\r\n",(int)hs_risc_v_core_rv32_size(),(int)HS_RISC_V_CORE_RV32_SIZE());
    }

    return 0;
}

int main(int argc,const char *argv[])
{
    return risc_v_test(argc,argv);
}
