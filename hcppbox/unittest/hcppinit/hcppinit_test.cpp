/*
 * hcppbox 单元测试
 * 本文件参考 test/HCPPObjectTest/Init.cpp、Init_c.c、Init_cpp.cpp 中的测试内容。
 */
#include <stdio.h>
#include <string>
#include "HCPPBox.h"

static std::string g_init_order;

static void hcppinit_c_blank(void)
{
    g_init_order+="c_blank,";
}

static void hcppinit_c_0(void)
{
    g_init_order+="c_0,";
}

static void hcppinit_c_1(void)
{
    g_init_order+="c_1,";
}

int hcppinit_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;

    HCPPInitRegister(NULL,hcppinit_c_blank);
    HCPPInitRegister("0",hcppinit_c_0);
    HCPPInitRegister("1",hcppinit_c_1);
    HCPPInitRegister("",[]()
    {
        g_init_order+="cpp_blank,";
    });
    HCPPInitRegister("2",[]()
    {
        g_init_order+="cpp_2,";
    });
    HCPPInitRegister("0",[]()
    {
        g_init_order+="cpp_0,";
    });

    HCPPInit();

    printf("hcppinit:order=%s\r\n",g_init_order.c_str());
    /*
     * tag 为空的初始化函数最先执行，其余按 tag 字符串升序执行；
     * 同一个 tag 内按注册顺序执行。
     */
    const char *expected="c_blank,cpp_blank,c_0,cpp_0,c_1,cpp_2,";
    bool ok=(g_init_order==expected);
    printf("hcppinit_test:%s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcppinit_test(argc,argv);
}
