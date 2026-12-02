/*
 * hcppbox 单元测试
 * 本文件参考 test/HCPPGuiTest/input_hrawimage.c 与 main.cpp 中的原始图像测试内容。
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "HCPPBox.h"

struct hcppgui_rawimage_test_context
{
    uint8_t color[4][4][3];
    size_t width;
    size_t height;
    size_t count;
};

static bool hcppgui_rawimage_draw_pixel(const hgui_gui_rawimage_t *rawimage,size_t x,size_t y,const uint8_t *color,void *usr)
{
    struct hcppgui_rawimage_test_context *ctx=(struct hcppgui_rawimage_test_context *)usr;
    if(rawimage==NULL || color==NULL || ctx==NULL)
    {
        return false;
    }
    if(x>=4 || y>=4)
    {
        return false;
    }
    memcpy(ctx->color[y][x],color,rawimage->cpp);
    ctx->width=rawimage->width;
    ctx->height=rawimage->height;
    ctx->count++;
    return true;
}

int hcppgui_rawimage_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    {
        static const uint8_t rgb_data[2*2*3]=
        {
            0xFF,0x00,0x00, 0x00,0xFF,0x00,
            0x00,0x00,0xFF, 0xFF,0xFF,0xFF
        };
        const hgui_gui_rawimage_t rawimage= {2,2,3,rgb_data};
        struct hcppgui_rawimage_test_context ctx;
        memset(&ctx,0,sizeof(ctx));
        if(!hgui_gui_rawimage_draw_color(&rawimage,0,0,hcppgui_rawimage_draw_pixel,&ctx))
        {
            ok=false;
        }
        printf("hcppgui rawimage rgb:width=%d,height=%d,count=%d\r\n",
               (int)ctx.width,(int)ctx.height,(int)ctx.count);
        if(ctx.width!=2 || ctx.height!=2 || ctx.count!=4)
        {
            ok=false;
        }
        if(ctx.color[0][0][0]!=0xFF || ctx.color[0][0][1]!=0x00 || ctx.color[0][0][2]!=0x00)
        {
            ok=false;
        }
        if(ctx.color[0][1][0]!=0x00 || ctx.color[0][1][1]!=0xFF || ctx.color[0][1][2]!=0x00)
        {
            ok=false;
        }
        if(ctx.color[1][0][0]!=0x00 || ctx.color[1][0][1]!=0x00 || ctx.color[1][0][2]!=0xFF)
        {
            ok=false;
        }
        if(ctx.color[1][1][0]!=0xFF || ctx.color[1][1][1]!=0xFF || ctx.color[1][1][2]!=0xFF)
        {
            ok=false;
        }
    }

    {
        static const uint8_t gray_data[2*2*1]=
        {
            0x00,0x55,
            0xAA,0xFF
        };
        const hgui_gui_rawimage_t rawimage= {2,2,1,gray_data};
        struct hcppgui_rawimage_test_context ctx;
        memset(&ctx,0,sizeof(ctx));
        if(!hgui_gui_rawimage_draw_color(&rawimage,0,0,hcppgui_rawimage_draw_pixel,&ctx))
        {
            ok=false;
        }
        printf("hcppgui rawimage gray:width=%d,height=%d,count=%d\r\n",
               (int)ctx.width,(int)ctx.height,(int)ctx.count);
        if(ctx.width!=2 || ctx.height!=2 || ctx.count!=4)
        {
            ok=false;
        }
        if(ctx.color[0][0][0]!=0x00 || ctx.color[0][1][0]!=0x55 ||
                ctx.color[1][0][0]!=0xAA || ctx.color[1][1][0]!=0xFF)
        {
            ok=false;
        }
    }

    printf("hcppgui_rawimage_test:%s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcppgui_rawimage_test(argc,argv);
}
