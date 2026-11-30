/***************************************************************
 * Name:      app_main.cpp
 * Purpose:   handroid-vterm应用实现（基于hlibvterm与hgui）。
 * Author:    HYH (hyhsystem.cn)
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hgui.h"
#include "hdefaults.h"
#include "hlibvterm.h"
#include "android_hgui_driver.h"
#include "app_main.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

namespace
{

const int CELL_WIDTH=6;
const int CELL_HEIGHT=8;
const uint32_t DEFAULT_FG=0xFFD0D0D0;
const uint32_t DEFAULT_BG=0xFF101010;
const int DEFAULT_ROWS=24;
const int DEFAULT_COLS=80;

std::mutex g_terminal_mutex;
hlibvterm_t *g_terminal=NULL;
int g_terminal_rows=DEFAULT_ROWS;
int g_terminal_cols=DEFAULT_COLS;

int g_pty_master=-1;
pid_t g_pty_child=-1;
std::atomic<bool> g_reader_running(false);
std::thread g_reader_thread;

std::string g_home_dir;
std::string g_tools_dir;
bool g_shell_env_pending=false;
hdefaults_tick_t g_shell_env_tick=0;
bool g_redraw=true;
bool g_blink_on=true;
bool g_has_blink=false;
hdefaults_tick_t g_blink_tick=0;

void pty_write(const char *data,size_t length)
{
    if(g_pty_master<0 || data==NULL || length==0)
    {
        return;
    }
    size_t offset=0;
    while(offset<length)
    {
        ssize_t ret=write(g_pty_master,data+offset,length-offset);
        if(ret>0)
        {
            offset+=(size_t)ret;
        }
        else if(ret<0 && (errno==EINTR))
        {
            continue;
        }
        else
        {
            break;
        }
    }
}

void terminal_output_callback(const char *data,size_t length,void *usr)
{
    (void)usr;
    pty_write(data,length);
}

void send_shell_env_script(void)
{
    std::string init;
    if(!g_home_dir.empty())
    {
        init+="cd '"+g_home_dir+"'\n";
        init+="export HOME='"+g_home_dir+"'\n";
        init+="export PATH='"+ (g_tools_dir.empty()?std::string(""):(g_tools_dir+":")) + "/sbin:/system/sbin:/system/bin:/system/xbin:/vendor/bin:/vendor/xbin'\n";
        /*
         * Android mksh的默认PS1使用完整PWD，不显示~。
         * 这里用mksh的${|...}命令替换，将HOME前缀显示为~。
         */
        init+="export PS1='${HOSTNAME:-android}:${| case \"$PWD\" in \"$HOME\") REPLY=\"~\";; \"$HOME\"/*) REPLY=\"~${PWD#$HOME}\";; *) REPLY=\"$PWD\";; esac } $ '\n";
    }
    init+="printf '\\033[2J\\033[H'\n";
    pty_write(init.c_str(),init.size());
}

void pty_set_size(int rows,int cols)
{
    if(g_pty_master<0)
    {
        return;
    }
    struct winsize ws;
    memset(&ws,0,sizeof(ws));
    ws.ws_row=(unsigned short)rows;
    ws.ws_col=(unsigned short)cols;
    ioctl(g_pty_master,TIOCSWINSZ,&ws);
}

bool pty_start(int rows,int cols)
{
    int master=posix_openpt(O_RDWR|O_NOCTTY);
    if(master<0)
    {
        return false;
    }
    if(grantpt(master)!=0 || unlockpt(master)!=0)
    {
        close(master);
        return false;
    }
    const char *slave_name=ptsname(master);
    if(slave_name==NULL)
    {
        close(master);
        return false;
    }
    char slave_path[256];
    strncpy(slave_path,slave_name,sizeof(slave_path)-1);
    slave_path[sizeof(slave_path)-1]='\0';

    /*
     * 在fork前设置环境变量，避免在子进程中使用setenv等非异步信号安全函数。
     * 注意：不要清空其它环境变量，部分系统工具依赖ANDROID_ROOT等变量。
     */
    setenv("TERM","xterm-256color",1);
    setenv("COLORTERM","truecolor",1);
    {
        std::string path;
        if(!g_home_dir.empty())
        {
            setenv("HOME",g_home_dir.c_str(),1);
        }
        if(!g_tools_dir.empty())
        {
            path=g_tools_dir+":";
        }
        path+="/sbin:/system/sbin:/system/bin:/system/xbin:/vendor/bin:/vendor/xbin";
        setenv("PATH",path.c_str(),1);
    }

    pid_t pid=fork();
    if(pid<0)
    {
        close(master);
        return false;
    }
    if(pid==0)
    {
        setsid();
        /*
         * Android应用进程可能屏蔽了某些信号，子进程需要恢复默认信号掩码，
         * 否则top等工具用于定时采样的信号可能无法送达。
         */
        {
            sigset_t empty_mask;
            sigemptyset(&empty_mask);
            sigprocmask(SIG_SETMASK,&empty_mask,NULL);
        }
        if(!g_home_dir.empty())
        {
            chdir(g_home_dir.c_str());
        }
        int slave=open(slave_path,O_RDWR);
        if(slave<0)
        {
            _exit(127);
        }
        ioctl(slave,TIOCSCTTY,0);
        {
            /*
             * 在从端设置窗口大小，确保top等工具获取到有效的行列数。
             */
            struct winsize ws;
            memset(&ws,0,sizeof(ws));
            ws.ws_row=(unsigned short)rows;
            ws.ws_col=(unsigned short)cols;
            ioctl(slave,TIOCSWINSZ,&ws);
        }
        dup2(slave,STDIN_FILENO);
        dup2(slave,STDOUT_FILENO);
        dup2(slave,STDERR_FILENO);
        if(slave>STDERR_FILENO)
        {
            close(slave);
        }
        close(master);
        execl("/system/bin/sh","sh","-i",(char *)NULL);
        _exit(127);
    }

    int flags=fcntl(master,F_GETFL,0);
    if(flags>=0)
    {
        fcntl(master,F_SETFL,flags|O_NONBLOCK);
    }
    fcntl(master,F_SETFD,FD_CLOEXEC);

    g_pty_master=master;
    g_pty_child=pid;
    pty_set_size(rows,cols);
    /*
     * Android的mksh会重置HOME/PATH，这里在shell启动后重新设置。
     * 命令会先被终端回显，随后用清屏序列清除。
     * 由于mksh可能在启动完成后再次重置PATH，稍后还会再发送一次。
     */
    send_shell_env_script();
    g_shell_env_pending=true;
    g_shell_env_tick=hdefaults_tick_get();
    return true;
}

void pty_stop(void)
{
    if(g_pty_master>=0)
    {
        close(g_pty_master);
        g_pty_master=-1;
    }
    if(g_pty_child>0)
    {
        kill(g_pty_child,SIGHUP);
        bool reaped=false;
        for(int i=0; i<50; i++)
        {
            pid_t ret=waitpid(g_pty_child,NULL,WNOHANG);
            if(ret==g_pty_child)
            {
                reaped=true;
                break;
            }
            usleep(10000);
        }
        if(!reaped)
        {
            kill(g_pty_child,SIGKILL);
            waitpid(g_pty_child,NULL,0);
        }
        g_pty_child=-1;
    }
}

void pty_reader(void)
{
    char buffer[4096];
    while(g_reader_running.load())
    {
        if(g_pty_master<0)
        {
            break;
        }
        struct pollfd pfd;
        memset(&pfd,0,sizeof(pfd));
        pfd.fd=g_pty_master;
        pfd.events=POLLIN;
        int ret=poll(&pfd,1,100);
        if(ret<=0)
        {
            continue;
        }
        if((pfd.revents&POLLIN)==0)
        {
            continue;
        }
        ssize_t length=read(g_pty_master,buffer,sizeof(buffer));
        if(length>0)
        {
            std::lock_guard<std::mutex> lock(g_terminal_mutex);
            if(g_terminal!=NULL)
            {
                hlibvterm_input_write(g_terminal,buffer,(size_t)length);
                g_redraw=true;
            }
        }
        else if(length==0)
        {
            break;
        }
        else if(errno!=EAGAIN && errno!=EINTR)
        {
            break;
        }
    }
}

uint32_t display_char(const hlibvterm_cell_t &cell)
{
    uint32_t c=cell.chars[0];
    if(c==0 || c==0xFFFFFFFF)
    {
        return ' ';
    }
    if(c<0x20)
    {
        return ' ';
    }
    if(c>=0x80)
    {
        return '?';
    }
    return c;
}

bool dotfont_draw_pixel(const hgui_gui_dotfont_t *dotfont,size_t x,size_t y,bool point,void *usr)
{
    (void)dotfont;
    if(point)
    {
        uint32_t color=(uint32_t)(uintptr_t)usr;
        hgui_pixel_t pixel;
        memset(&pixel,0,sizeof(pixel));
        pixel.mode=HGUI_PIXEL_MODE_32_BITS;
        pixel.pixel_32_bits=color;
        hgui_driver_fill_rectangle(NULL,x,y,1,1,pixel);
    }
    return true;
}

void draw_char(uint32_t c,size_t x,size_t y,uint32_t color)
{
    hgui_gui_dotfont_show_char(&hgui_gui_dotfont_ascii_0806,c,x,y,dotfont_draw_pixel,(void *)(uintptr_t)color);
}

void fill_cell(size_t x,size_t y,uint32_t color)
{
    hgui_pixel_t pixel;
    memset(&pixel,0,sizeof(pixel));
    pixel.mode=HGUI_PIXEL_MODE_32_BITS;
    pixel.pixel_32_bits=color;
    hgui_driver_fill_rectangle(NULL,x,y,CELL_WIDTH,CELL_HEIGHT,pixel);
}

void render_terminal(void)
{
    if(g_terminal==NULL)
    {
        return;
    }
    int rows=0;
    int cols=0;
    hlibvterm_get_size(g_terminal,&rows,&cols);
    if(rows<=0 || cols<=0)
    {
        return;
    }
    g_terminal_rows=rows;
    g_terminal_cols=cols;

    {
        hgui_pixel_t pixel;
        memset(&pixel,0,sizeof(pixel));
        pixel.mode=HGUI_PIXEL_MODE_32_BITS;
        pixel.pixel_32_bits=DEFAULT_BG;
        hgui_driver_fill_rectangle(NULL,0,0,(size_t)cols*CELL_WIDTH,(size_t)rows*CELL_HEIGHT,pixel);
    }

    g_has_blink=false;
    for(int row=0; row<rows; row++)
    {
        for(int col=0; col<cols; col++)
        {
            hlibvterm_cell_t cell;
            if(!hlibvterm_cell_get(g_terminal,row,col,&cell))
            {
                continue;
            }
            uint32_t fg=cell.fg;
            uint32_t bg=cell.bg;
            if(cell.attrs&HLIBVTERM_ATTR_REVERSE)
            {
                uint32_t tmp=fg;
                fg=bg;
                bg=tmp;
            }
            if(cell.attrs&HLIBVTERM_ATTR_CONCEAL)
            {
                fg=bg;
            }
            if(cell.attrs&HLIBVTERM_ATTR_BLINK)
            {
                g_has_blink=true;
                if(!g_blink_on)
                {
                    fg=bg;
                }
            }
            size_t x=(size_t)col*CELL_WIDTH;
            size_t y=(size_t)row*CELL_HEIGHT;
            if(bg!=DEFAULT_BG)
            {
                fill_cell(x,y,bg);
            }
            if(cell.attrs&HLIBVTERM_ATTR_UNDERLINE)
            {
                hgui_pixel_t pixel;
                memset(&pixel,0,sizeof(pixel));
                pixel.mode=HGUI_PIXEL_MODE_32_BITS;
                pixel.pixel_32_bits=fg;
                hgui_driver_fill_rectangle(NULL,x,y+CELL_HEIGHT-1,CELL_WIDTH,1,pixel);
            }
            uint32_t c=display_char(cell);
            if(c!=' ')
            {
                draw_char(c,x,y,fg);
            }
        }
    }

    {
        int cursor_row=0;
        int cursor_col=0;
        bool cursor_visible=false;
        if(hlibvterm_cursor_get(g_terminal,&cursor_row,&cursor_col,&cursor_visible) && cursor_visible)
        {
            if(cursor_row>=0 && cursor_row<rows && cursor_col>=0 && cursor_col<cols)
            {
                size_t x=(size_t)cursor_col*CELL_WIDTH;
                size_t y=(size_t)cursor_row*CELL_HEIGHT;
                hlibvterm_cell_t cell;
                uint32_t fg=DEFAULT_FG;
                uint32_t bg=DEFAULT_BG;
                if(hlibvterm_cell_get(g_terminal,cursor_row,cursor_col,&cell))
                {
                    fg=cell.fg;
                    bg=cell.bg;
                    if(cell.attrs&HLIBVTERM_ATTR_REVERSE)
                    {
                        uint32_t tmp=fg;
                        fg=bg;
                        bg=tmp;
                    }
                }
                fill_cell(x,y,fg);
                {
                    uint32_t c=' ';
                    if(hlibvterm_cell_get(g_terminal,cursor_row,cursor_col,&cell))
                    {
                        c=display_char(cell);
                    }
                    if(c!=' ')
                    {
                        draw_char(c,x,y,bg);
                    }
                }
            }
        }
    }
}

void terminal_resize_locked(int view_width,int view_height)
{
    if(g_terminal==NULL)
    {
        return;
    }
    if(view_width<64)
    {
        view_width=64;
    }
    if(view_height<64)
    {
        view_height=64;
    }
    /*
     * 根据画布宽高比与字符宽高比计算行列数，并保持总字符数大致不变。
     * 屏幕旋转或软键盘导致画布大小改变时会自动重新分配行列。
     */
    const double target_cells=2200.0;
    double ratio=((double)view_width/(double)view_height)*((double)CELL_HEIGHT/(double)CELL_WIDTH);
    int rows=(int)(std::sqrt(target_cells/ratio)+0.5);
    int cols=(int)(rows*ratio+0.5);
    if(rows<8)
    {
        rows=8;
    }
    if(cols<16)
    {
        cols=16;
    }
    if(rows>200)
    {
        rows=200;
    }
    if(cols>400)
    {
        cols=400;
    }
    if(rows==g_terminal_rows && cols==g_terminal_cols)
    {
        return;
    }
    g_terminal_rows=rows;
    g_terminal_cols=cols;

    ssize_t driver_width=(ssize_t)cols*CELL_WIDTH;
    ssize_t driver_height=(ssize_t)rows*CELL_HEIGHT;
    hgui_driver_resize(NULL,&driver_width,&driver_height);

    hlibvterm_set_size(g_terminal,rows,cols);
    pty_set_size(rows,cols);
    g_redraw=true;
}

} // namespace

extern "C" bool app_gui_init(void)
{
    std::lock_guard<std::mutex> lock(g_terminal_mutex);
    if(g_terminal!=NULL)
    {
        return true;
    }
    g_terminal=hlibvterm_new(DEFAULT_ROWS,DEFAULT_COLS);
    if(g_terminal==NULL)
    {
        return false;
    }
    hlibvterm_set_output_callback(g_terminal,terminal_output_callback,NULL);
    {
        ssize_t driver_width=(ssize_t)DEFAULT_COLS*CELL_WIDTH;
        ssize_t driver_height=(ssize_t)DEFAULT_ROWS*CELL_HEIGHT;
        hgui_driver_resize(NULL,&driver_width,&driver_height);
    }
    if(!pty_start(DEFAULT_ROWS,DEFAULT_COLS))
    {
        const char *error_message="\r\nUnable to start PTY/shell.\r\n";
        hlibvterm_input_write(g_terminal,error_message,strlen(error_message));
    }
    g_reader_running.store(true);
    g_reader_thread=std::thread(pty_reader);
    g_blink_tick=hdefaults_tick_get();
    g_blink_on=true;
    g_redraw=true;
    return true;
}

extern "C" void app_gui_update(void)
{
    std::lock_guard<std::mutex> lock(g_terminal_mutex);
    if(g_terminal==NULL)
    {
        return;
    }
    if(g_shell_env_pending && (hdefaults_tick_get()-g_shell_env_tick)>600)
    {
        send_shell_env_script();
        g_shell_env_pending=false;
    }
    {
        hdefaults_tick_t current_tick=hdefaults_tick_get();
        if(g_has_blink && (current_tick-g_blink_tick)>=500)
        {
            g_blink_tick=current_tick;
            g_blink_on=!g_blink_on;
            g_redraw=true;
        }
    }
    if(g_redraw || hlibvterm_screen_need_redraw(g_terminal))
    {
        render_terminal();
        hlibvterm_screen_redraw_clear(g_terminal);
        g_redraw=false;
    }
}

extern "C" void app_gui_deinit(void)
{
    g_reader_running.store(false);
    if(g_reader_thread.joinable())
    {
        g_reader_thread.join();
    }
    pty_stop();
    std::lock_guard<std::mutex> lock(g_terminal_mutex);
    if(g_terminal!=NULL)
    {
        hlibvterm_free(g_terminal);
        g_terminal=NULL;
    }
}

extern "C" void app_gui_set_home_dir(const char *path)
{
    std::lock_guard<std::mutex> lock(g_terminal_mutex);
    if(path!=NULL)
    {
        g_home_dir=path;
    }
    else
    {
        g_home_dir.clear();
    }
}

extern "C" void app_gui_set_tools_dir(const char *path)
{
    std::lock_guard<std::mutex> lock(g_terminal_mutex);
    if(path!=NULL)
    {
        g_tools_dir=path;
    }
    else
    {
        g_tools_dir.clear();
    }
}

extern "C" void app_gui_set_view_size(int width,int height)
{
    std::lock_guard<std::mutex> lock(g_terminal_mutex);
    terminal_resize_locked(width,height);
}

extern "C" void app_gui_keyboard_text(const char *text,size_t length)
{
    if(text==NULL || length==0)
    {
        return;
    }
    std::lock_guard<std::mutex> lock(g_terminal_mutex);
    if(g_terminal==NULL)
    {
        return;
    }
    size_t offset=0;
    while(offset<length)
    {
        if(text[offset]=='\n' || text[offset]=='\r')
        {
            hlibvterm_keyboard_key(g_terminal,HLIBVTERM_KEY_ENTER,0);
            if(text[offset]=='\r' && offset+1<length && text[offset+1]=='\n')
            {
                offset++;
            }
            offset++;
        }
        else
        {
            size_t start=offset;
            while(offset<length && text[offset]!='\n' && text[offset]!='\r')
            {
                offset++;
            }
            hlibvterm_keyboard_text(g_terminal,text+start,offset-start,0);
        }
    }
}

extern "C" void app_gui_keyboard_key(int key,int mods)
{
    std::lock_guard<std::mutex> lock(g_terminal_mutex);
    if(g_terminal==NULL)
    {
        return;
    }
    hlibvterm_keyboard_key(g_terminal,(hlibvterm_key_t)key,(uint32_t)mods);
}

extern "C" void app_gui_keyboard_unicode(int code_point,int mods)
{
    std::lock_guard<std::mutex> lock(g_terminal_mutex);
    if(g_terminal==NULL)
    {
        return;
    }
    hlibvterm_keyboard_unichar(g_terminal,(uint32_t)code_point,(uint32_t)mods);
}
