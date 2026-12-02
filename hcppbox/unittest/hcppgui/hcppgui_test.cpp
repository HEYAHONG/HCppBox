/*
 * hcppbox 单元测试
 * 本文件参考 test/HCPPGuiTest/main.cpp 中的 HCPPGui 初始化相关内容。
 * 为避免依赖显示设备，仅测试后端类型查询，不实际创建窗口。
 */
#include <stdio.h>
#include "HCPPBox.h"

int hcppgui_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;

    HCPPGuiBackend backend=HCPPGuiBackendType();
    printf("hcppgui:backend=%d\r\n",(int)backend);

    switch(backend)
    {
    case HCPPGUI_BACKEND_NONE:
        printf("hcppgui:no gui backend\r\n");
        break;
    case HCPPGUI_BACKEND_WIN32:
        printf("hcppgui:win32 backend\r\n");
        break;
    case HCPPGUI_BACKEND_SDL1:
        printf("hcppgui:sdl1 backend\r\n");
        break;
    case HCPPGUI_BACKEND_SDL2:
        printf("hcppgui:sdl2 backend\r\n");
        break;
    case HCPPGUI_BACKEND_SDL3:
        printf("hcppgui:sdl3 backend\r\n");
        break;
    default:
        printf("hcppgui:unknown backend\r\n");
        break;
    }

    return 0;
}

int main(int argc,const char *argv[])
{
    return hcppgui_test(argc,argv);
}
