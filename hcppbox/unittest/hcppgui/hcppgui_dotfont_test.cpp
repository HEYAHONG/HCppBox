/*
 * hcppbox 单元测试
 * 本文件参考 test/HCPPGuiTest/main.cpp 中的点阵字体测试内容。
 */
#include <stdio.h>
#include <string.h>
#include "HCPPBox.h"

static const size_t hcppgui_dotfont_width=64;
static const size_t hcppgui_dotfont_height=64;
static uint8_t hcppgui_dotfont_vram[hcppgui_dotfont_width*hcppgui_dotfont_height]= {0};

static bool hcppgui_dotfont_draw_pixel(const hgui_gui_dotfont_t *dotfont,size_t x,size_t y,bool point,void *usr)
{
    (void)dotfont;
    (void)usr;
    if(x<hcppgui_dotfont_width && y<hcppgui_dotfont_height)
    {
        hcppgui_dotfont_vram[y*hcppgui_dotfont_width+x]=point?1:0;
    }
    return true;
}

static size_t hcppgui_dotfont_point_count(void)
{
    size_t count=0;
    for(size_t i=0; i<sizeof(hcppgui_dotfont_vram); i++)
    {
        if(hcppgui_dotfont_vram[i]!=0)
        {
            count++;
        }
    }
    return count;
}

int hcppgui_dotfont_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    memset(hcppgui_dotfont_vram,0,sizeof(hcppgui_dotfont_vram));
    if(!hgui_gui_dotfont_show_ascii_string(&hgui_gui_dotfont_ascii_0806,"Booting",0,0,hcppgui_dotfont_width,hcppgui_dotfont_draw_pixel,NULL))
    {
        ok=false;
    }
    size_t count_0806=hcppgui_dotfont_point_count();
    printf("hcppgui dotfont ascii 0806 point_count=%d\r\n",(int)count_0806);
    if(count_0806==0)
    {
        ok=false;
    }

    memset(hcppgui_dotfont_vram,0,sizeof(hcppgui_dotfont_vram));
    if(!hgui_gui_dotfont_show_ascii_string(&hgui_gui_dotfont_ascii_1206,"Booting",0,0,hcppgui_dotfont_width,hcppgui_dotfont_draw_pixel,NULL))
    {
        ok=false;
    }
    count_0806=hcppgui_dotfont_point_count();
    printf("hcppgui dotfont ascii 1206 point_count=%d\r\n",(int)count_0806);
    if(count_0806==0)
    {
        ok=false;
    }

    memset(hcppgui_dotfont_vram,0,sizeof(hcppgui_dotfont_vram));
    if(!hgui_gui_dotfont_show_unicode_string(&hgui_gui_dotfont_unicode_dummy_1616,L"启动中",0,0,hcppgui_dotfont_width,hcppgui_dotfont_draw_pixel,NULL))
    {
        ok=false;
    }
    count_0806=hcppgui_dotfont_point_count();
    printf("hcppgui dotfont unicode dummy 1616 point_count=%d\r\n",(int)count_0806);
    if(count_0806==0)
    {
        ok=false;
    }

    {
        hgui_gui_dotfont_t dummy=hgui_gui_dotfont_add_dummy(&hgui_gui_dotfont_ascii_0806);
        printf("hcppgui dotfont dummy font=%p,w=%d,h=%d\r\n",(void *)dummy.font,(int)dummy.w,(int)dummy.h);
        if(dummy.font==NULL || dummy.w==0 || dummy.h==0)
        {
            ok=false;
        }
    }

    printf("hcppgui_dotfont_test:%s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcppgui_dotfont_test(argc,argv);
}
