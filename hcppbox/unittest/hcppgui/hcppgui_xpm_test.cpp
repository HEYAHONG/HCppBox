/*
 * hcppbox 单元测试
 * 本文件参考 test/HCPPGuiTest/main.cpp 中的 XPM 测试内容。
 */
#include <stdio.h>
#include <stdint.h>
#include "HCPPBox.h"

int hcppgui_xpm_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    hgui_gui_xpm_header_t header=hgui_gui_xpm_header_get(hgui_gui_xpm_xpm_xpm);
    printf("hcppgui xpm:width=%d,height=%d,ncolors=%d,cpp=%d,x_hotspot=%d,y_hotspot=%d,XPMEXT=%s\r\n",
           (int)header.width,
           (int)header.height,
           (int)header.ncolors,
           (int)header.cpp,
           (int)header.x_hotspot,
           (int)header.y_hotspot,
           header.XPMEXT?"true":"false");
    if(header.width==0 || header.height==0 || header.ncolors==0 || header.cpp==0)
    {
        ok=false;
    }

    size_t pixel_count=0;
    if(!hgui_gui_xpm_draw_color(hgui_gui_xpm_xpm_xpm,0,0,[](size_t x,size_t y,uint32_t color,void *usr)->bool
    {
        (void)x;
        (void)y;
        (void)color;
        size_t *count=(size_t *)usr;
        (*count)++;
        return true;
    },&pixel_count))
    {
        ok=false;
    }
    printf("hcppgui xpm:draw pixel count=%d\r\n",(int)pixel_count);
    if(pixel_count!=header.width*header.height)
    {
        ok=false;
    }

    printf("hcppgui_xpm_test:%s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcppgui_xpm_test(argc,argv);
}
