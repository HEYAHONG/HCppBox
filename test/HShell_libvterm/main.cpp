#if defined(_WIN32) || defined(WIN32) || defined(_WIN64)
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef WINVER
#define WINVER 0x0A00
#endif
#ifndef NTDDI_VERSION
#define NTDDI_VERSION 0x0A000006
#endif
#endif

#include "HCPPBox.h"
#include "hbox.h"
#include "time.h"
#include <chrono>
#include <deque>
#include <string>
#include <thread>
#include <vector>

#if defined(__unix__)
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#elif defined(_WIN32) || defined(WIN32) || defined(_WIN64)
#include <windows.h>
#include <process.h>
#include <io.h>
#ifndef PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE
#define PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE ((DWORD_PTR)0x00020016)
#endif
#endif

namespace
{

const int CELL_WIDTH=6;
const int CELL_HEIGHT=8;
const uint32_t DEFAULT_FG=0xFFD0D0D0;
const uint32_t DEFAULT_BG=0xFF101010;
const int DEFAULT_ROWS=25;
const int DEFAULT_COLS=80;

hlibvterm_t *g_terminal=NULL;
int g_terminal_rows=DEFAULT_ROWS;
int g_terminal_cols=DEFAULT_COLS;
std::deque<unsigned char> g_input_queue;
bool g_redraw=true;
bool g_blink_on=true;
bool g_has_blink=false;
hdefaults_tick_t g_blink_tick=0;
uint32_t g_mod_keys=HGUI_GUI_EVENT_KEY_MODE_NONE;

struct cell_cache_t
{
    uint32_t c;
    uint32_t fg;
    uint32_t bg;
    uint8_t underline;
    uint8_t strike;
    bool valid;
};
std::vector<cell_cache_t> g_cell_cache;
int g_cache_rows=0;
int g_cache_cols=0;
int g_last_cursor_row=-1;
int g_last_cursor_col=-1;
bool g_last_cursor_visible=false;

void render_cache_invalidate(void)
{
    g_cell_cache.clear();
    g_cache_rows=0;
    g_cache_cols=0;
    g_last_cursor_row=-1;
    g_last_cursor_col=-1;
    g_last_cursor_visible=false;
}

#if defined(__unix__)
int g_pty_master=-1;
pid_t g_pty_child=-1;

void pty_write_data(const char *data,size_t length)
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
        else if(ret<0 && errno==EINTR)
        {
            continue;
        }
        else
        {
            break;
        }
    }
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
#elif defined(_WIN32) || defined(WIN32) || defined(_WIN64)
HANDLE g_win_pty_input=NULL;
HANDLE g_win_pty_output=NULL;
void *g_win_pty_console=NULL;

typedef HRESULT (WINAPI *win_create_pseudo_console_t)(COORD,HANDLE,HANDLE,DWORD,void **);
typedef void (WINAPI *win_close_pseudo_console_t)(void *);

win_close_pseudo_console_t g_win_close_pseudo_console=NULL;

void win_pty_write_data(const char *data,size_t length)
{
    if(g_win_pty_input==NULL || data==NULL || length==0)
    {
        return;
    }
    size_t offset=0;
    while(offset<length)
    {
        DWORD written=0;
        DWORD chunk=(DWORD)((length-offset)>0x10000?0x10000:(length-offset));
        if(!WriteFile(g_win_pty_input,data+offset,chunk,&written,NULL) || written==0)
        {
            break;
        }
        offset+=written;
    }
}
#endif

void terminal_output_callback(const char *data,size_t length,void *usr)
{
    (void)usr;
    if(data==NULL || length==0)
    {
        return;
    }
#if defined(__unix__)
    if(g_pty_master>=0)
    {
        pty_write_data(data,length);
        return;
    }
#elif defined(_WIN32) || defined(WIN32) || defined(_WIN64)
    if(g_win_pty_input!=NULL)
    {
        win_pty_write_data(data,length);
        return;
    }
#endif
    for(size_t i=0; i<length; i++)
    {
        g_input_queue.push_back((unsigned char)data[i]);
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
    if(c==0x2B1B)
    {
        //HShell banner中的黑块
        return '#';
    }
    if(c==0x2B1C)
    {
        //HShell banner中的白块
        return ' ';
    }
    if(c>=0x80)
    {
        return '?';
    }
    return c;
}

std::vector<uint32_t> g_framebuffer;
int g_framebuffer_width=0;
int g_framebuffer_height=0;
int g_dirty_x0=0;
int g_dirty_y0=0;
int g_dirty_x1=0;
int g_dirty_y1=0;
bool g_framebuffer_dirty=false;

void framebuffer_mark_dirty(int x,int y,int w,int h)
{
    if(g_framebuffer_width<=0 || g_framebuffer_height<=0 || w<=0 || h<=0)
    {
        return;
    }
    if(x<0)
    {
        w+=x;
        x=0;
    }
    if(y<0)
    {
        h+=y;
        y=0;
    }
    if(x+w>g_framebuffer_width)
    {
        w=g_framebuffer_width-x;
    }
    if(y+h>g_framebuffer_height)
    {
        h=g_framebuffer_height-y;
    }
    if(w<=0 || h<=0)
    {
        return;
    }
    int x1=x+w;
    int y1=y+h;
    if(!g_framebuffer_dirty)
    {
        g_dirty_x0=x;
        g_dirty_y0=y;
        g_dirty_x1=x1;
        g_dirty_y1=y1;
        g_framebuffer_dirty=true;
    }
    else
    {
        if(x<g_dirty_x0)
        {
            g_dirty_x0=x;
        }
        if(y<g_dirty_y0)
        {
            g_dirty_y0=y;
        }
        if(x1>g_dirty_x1)
        {
            g_dirty_x1=x1;
        }
        if(y1>g_dirty_y1)
        {
            g_dirty_y1=y1;
        }
    }
}

void framebuffer_resize(int width,int height)
{
    if(width<=0)
    {
        width=1;
    }
    if(height<=0)
    {
        height=1;
    }
    g_framebuffer_width=width;
    g_framebuffer_height=height;
    g_framebuffer.assign((size_t)width*(size_t)height,DEFAULT_BG);
    g_framebuffer_dirty=false;
    framebuffer_mark_dirty(0,0,width,height);
}

void framebuffer_fill_rectangle(size_t x,size_t y,size_t w,size_t h,uint32_t color)
{
    if(g_framebuffer.empty() || x>=(size_t)g_framebuffer_width || y>=(size_t)g_framebuffer_height)
    {
        return;
    }
    if(x+w>(size_t)g_framebuffer_width)
    {
        w=(size_t)g_framebuffer_width-x;
    }
    if(y+h>(size_t)g_framebuffer_height)
    {
        h=(size_t)g_framebuffer_height-y;
    }
    if(w==0 || h==0)
    {
        return;
    }
    for(size_t j=0; j<h; j++)
    {
        uint32_t *line=&g_framebuffer[(y+j)*(size_t)g_framebuffer_width+x];
        for(size_t i=0; i<w; i++)
        {
            line[i]=color;
        }
    }
    framebuffer_mark_dirty((int)x,(int)y,(int)w,(int)h);
}

void framebuffer_set_pixel(size_t x,size_t y,uint32_t color)
{
    if(g_framebuffer.empty() || x>=(size_t)g_framebuffer_width || y>=(size_t)g_framebuffer_height)
    {
        return;
    }
    g_framebuffer[y*(size_t)g_framebuffer_width+x]=color;
    framebuffer_mark_dirty((int)x,(int)y,1,1);
}

hgui_pixel_t framebuffer_pixel_callback(ssize_t x,ssize_t y)
{
    hgui_pixel_t ret;
    memset(&ret,0,sizeof(ret));
    ret.mode=HGUI_PIXEL_MODE_32_BITS;
    if(x>=0 && y>=0 && x<g_framebuffer_width && y<g_framebuffer_height)
    {
        ret.pixel_32_bits=g_framebuffer[(size_t)y*(size_t)g_framebuffer_width+(size_t)x];
    }
    else
    {
        ret.pixel_32_bits=DEFAULT_BG;
    }
    return ret;
}

void framebuffer_present(void)
{
    if(!g_framebuffer_dirty || g_framebuffer_width<=0 || g_framebuffer_height<=0)
    {
        return;
    }
    int x0=g_dirty_x0;
    int y0=g_dirty_y0;
    int x1=g_dirty_x1;
    int y1=g_dirty_y1;
    if(x0<0)
    {
        x0=0;
    }
    if(y0<0)
    {
        y0=0;
    }
    if(x1>g_framebuffer_width)
    {
        x1=g_framebuffer_width;
    }
    if(y1>g_framebuffer_height)
    {
        y1=g_framebuffer_height;
    }
    if(x1>x0 && y1>y0)
    {
        hgui_pixel_t pixel;
        memset(&pixel,0,sizeof(pixel));
        pixel.mode=HGUI_PIXEL_MODE_CALLBACK;
        pixel.pixel=framebuffer_pixel_callback;
        hgui_driver_fill_rectangle(NULL,(size_t)x0,(size_t)y0,(size_t)(x1-x0),(size_t)(y1-y0),pixel);
    }
    g_framebuffer_dirty=false;
}

bool dotfont_draw_pixel(const hgui_gui_dotfont_t *dotfont,size_t x,size_t y,bool point,void *usr)
{
    (void)dotfont;
    if(point)
    {
        uint32_t color=(uint32_t)(uintptr_t)usr;
        framebuffer_set_pixel(x,y,color);
    }
    return true;
}

void draw_char(uint32_t c,size_t x,size_t y,uint32_t color)
{
    hgui_gui_dotfont_show_char(&hgui_gui_dotfont_ascii_0806,c,x,y,dotfont_draw_pixel,(void *)(uintptr_t)color);
}

void fill_cell(size_t x,size_t y,uint32_t color)
{
    framebuffer_fill_rectangle(x,y,CELL_WIDTH,CELL_HEIGHT,color);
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
    if(rows!=g_cache_rows || cols!=g_cache_cols)
    {
        g_cache_rows=rows;
        g_cache_cols=cols;
        g_cell_cache.assign((size_t)rows*(size_t)cols,cell_cache_t{});
        g_last_cursor_row=-1;
        g_last_cursor_col=-1;
        g_last_cursor_visible=false;
        framebuffer_resize(cols*CELL_WIDTH,rows*CELL_HEIGHT);
    }

    int cursor_row=0;
    int cursor_col=0;
    bool cursor_visible=false;
    if(!hlibvterm_cursor_get(g_terminal,&cursor_row,&cursor_col,&cursor_visible))
    {
        cursor_visible=false;
    }
    bool cursor_in_range=(cursor_visible && cursor_row>=0 && cursor_row<rows && cursor_col>=0 && cursor_col<cols);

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
            uint32_t c=display_char(cell);
            uint8_t underline=(cell.attrs&HLIBVTERM_ATTR_UNDERLINE)?1:0;
            uint8_t strike=(cell.attrs&HLIBVTERM_ATTR_STRIKE)?1:0;

            size_t cache_index=(size_t)row*(size_t)cols+(size_t)col;
            cell_cache_t &cache=g_cell_cache[cache_index];
            bool is_old_cursor=(g_last_cursor_visible && row==g_last_cursor_row && col==g_last_cursor_col);
            bool is_new_cursor=(cursor_in_range && row==cursor_row && col==cursor_col);
            bool changed=(!cache.valid || cache.c!=c || cache.fg!=fg || cache.bg!=bg ||
                          cache.underline!=underline || cache.strike!=strike ||
                          is_old_cursor || is_new_cursor);
            if(!changed)
            {
                continue;
            }

            size_t x=(size_t)col*CELL_WIDTH;
            size_t y=(size_t)row*CELL_HEIGHT;
            fill_cell(x,y,bg);
            if(underline)
            {
                framebuffer_fill_rectangle(x,y+CELL_HEIGHT-1,CELL_WIDTH,1,fg);
            }
            if(strike)
            {
                framebuffer_fill_rectangle(x,y+CELL_HEIGHT/2,CELL_WIDTH,1,fg);
            }
            if(c!=' ')
            {
                draw_char(c,x,y,fg);
            }

            cache.c=c;
            cache.fg=fg;
            cache.bg=bg;
            cache.underline=underline;
            cache.strike=strike;
            cache.valid=true;
        }
    }

    if(cursor_in_range)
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

    g_last_cursor_row=cursor_in_range?cursor_row:-1;
    g_last_cursor_col=cursor_in_range?cursor_col:-1;
    g_last_cursor_visible=cursor_in_range;
    framebuffer_present();
}

bool process_gui(void)
{
    {
        hdefaults_tick_t current_tick=hdefaults_tick_get();
        if(g_has_blink && (current_tick-g_blink_tick)>=500)
        {
            g_blink_tick=current_tick;
            g_blink_on=!g_blink_on;
            render_cache_invalidate();
            g_redraw=true;
        }
    }
    if(g_terminal!=NULL && (g_redraw || hlibvterm_screen_need_redraw(g_terminal)))
    {
        render_terminal();
        hlibvterm_screen_redraw_clear(g_terminal);
        g_redraw=false;
    }
    return hgui_driver_update(NULL);
}

bool hgui_key_modifier_update(uint32_t value,bool press)
{
    uint32_t bit=0;
    switch(value)
    {
    case HGUI_GUI_EVENT_KEY_VALUE_LSHIFT:
        bit=HGUI_GUI_EVENT_KEY_MODE_LSHIFT;
        break;
    case HGUI_GUI_EVENT_KEY_VALUE_RSHIFT:
        bit=HGUI_GUI_EVENT_KEY_MODE_RSHIFT;
        break;
    case HGUI_GUI_EVENT_KEY_VALUE_LCTRL:
        bit=HGUI_GUI_EVENT_KEY_MODE_LCTRL;
        break;
    case HGUI_GUI_EVENT_KEY_VALUE_RCTRL:
        bit=HGUI_GUI_EVENT_KEY_MODE_RCTRL;
        break;
    case HGUI_GUI_EVENT_KEY_VALUE_LALT:
        bit=HGUI_GUI_EVENT_KEY_MODE_LALT;
        break;
    case HGUI_GUI_EVENT_KEY_VALUE_RALT:
        bit=HGUI_GUI_EVENT_KEY_MODE_RALT;
        break;
    default:
        break;
    }
    if(bit==0)
    {
        return false;
    }
    if(press)
    {
        g_mod_keys|=bit;
    }
    else
    {
        g_mod_keys&=(~bit);
    }
    return true;
}

uint32_t hgui_key_mods_get(uint32_t mode)
{
    mode|=g_mod_keys;
    uint32_t mods=HLIBVTERM_MOD_NONE;
    if((mode&HGUI_GUI_EVENT_KEY_MODE_SHIFT)!=0)
    {
        mods|=HLIBVTERM_MOD_SHIFT;
    }
    if((mode&HGUI_GUI_EVENT_KEY_MODE_CTRL)!=0)
    {
        mods|=HLIBVTERM_MOD_CTRL;
    }
    if((mode&HGUI_GUI_EVENT_KEY_MODE_ALT)!=0)
    {
        mods|=HLIBVTERM_MOD_ALT;
    }
    return mods;
}

uint32_t hgui_key_shift_char(uint32_t c)
{
    if(c>='a' && c<='z')
    {
        return c-'a'+'A';
    }
    switch(c)
    {
    case '1':
        return '!';
    case '2':
        return '@';
    case '3':
        return '#';
    case '4':
        return '$';
    case '5':
        return '%';
    case '6':
        return '^';
    case '7':
        return '&';
    case '8':
        return '*';
    case '9':
        return '(';
    case '0':
        return ')';
    case '-':
        return '_';
    case '=':
        return '+';
    case '[':
        return '{';
    case ']':
        return '}';
    case '\\':
        return '|';
    case ';':
        return ':';
    case '\'':
        return '"';
    case ',':
        return '<';
    case '.':
        return '>';
    case '/':
        return '?';
    case '`':
        return '~';
    default:
        break;
    }
    return c;
}

bool hgui_key_to_hlibvterm(uint32_t value,hlibvterm_key_t *key)
{
    if(key==NULL)
    {
        return false;
    }
    switch(value)
    {
    case HGUI_GUI_EVENT_KEY_VALUE_RETURN:
    case HGUI_GUI_EVENT_KEY_VALUE_KP_ENTER:
        *key=HLIBVTERM_KEY_ENTER;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_TAB:
        *key=HLIBVTERM_KEY_TAB;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_BACKSPACE:
        *key=HLIBVTERM_KEY_BACKSPACE;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_ESCAPE:
        *key=HLIBVTERM_KEY_ESCAPE;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_UP:
        *key=HLIBVTERM_KEY_UP;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_DOWN:
        *key=HLIBVTERM_KEY_DOWN;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_LEFT:
        *key=HLIBVTERM_KEY_LEFT;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_RIGHT:
        *key=HLIBVTERM_KEY_RIGHT;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_INSERT:
        *key=HLIBVTERM_KEY_INS;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_DELETE:
        *key=HLIBVTERM_KEY_DEL;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_HOME:
        *key=HLIBVTERM_KEY_HOME;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_END:
        *key=HLIBVTERM_KEY_END;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_PAGEUP:
        *key=HLIBVTERM_KEY_PAGEUP;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_PAGEDOWN:
        *key=HLIBVTERM_KEY_PAGEDOWN;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP0:
        *key=HLIBVTERM_KEY_KP_0;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP1:
        *key=HLIBVTERM_KEY_KP_1;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP2:
        *key=HLIBVTERM_KEY_KP_2;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP3:
        *key=HLIBVTERM_KEY_KP_3;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP4:
        *key=HLIBVTERM_KEY_KP_4;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP5:
        *key=HLIBVTERM_KEY_KP_5;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP6:
        *key=HLIBVTERM_KEY_KP_6;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP7:
        *key=HLIBVTERM_KEY_KP_7;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP8:
        *key=HLIBVTERM_KEY_KP_8;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP9:
        *key=HLIBVTERM_KEY_KP_9;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP_PERIOD:
        *key=HLIBVTERM_KEY_KP_PERIOD;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP_DIVIDE:
        *key=HLIBVTERM_KEY_KP_DIVIDE;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP_MULTIPLY:
        *key=HLIBVTERM_KEY_KP_MULT;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP_MINUS:
        *key=HLIBVTERM_KEY_KP_MINUS;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP_PLUS:
        *key=HLIBVTERM_KEY_KP_PLUS;
        return true;
    case HGUI_GUI_EVENT_KEY_VALUE_KP_EQUALS:
        *key=HLIBVTERM_KEY_KP_EQUAL;
        return true;
    default:
        break;
    }
    if(value>=HGUI_GUI_EVENT_KEY_VALUE_F1 && value<=HGUI_GUI_EVENT_KEY_VALUE_F15)
    {
        *key=(hlibvterm_key_t)HLIBVTERM_KEY_FUNCTION((uint32_t)(value-HGUI_GUI_EVENT_KEY_VALUE_F1+1));
        return true;
    }
    return false;
}

bool hgui_event_callback(uint8_t type,void *eventparam,size_t eventparam_length,void *usr)
{
    (void)usr;
    hgui_gui_event_key_t key;
    if(hgui_gui_event_key_get(&key,type,eventparam,eventparam_length,NULL)==NULL)
    {
        return true;
    }
    if(hgui_key_modifier_update(key.key_value,key.key_press_or_release!=0))
    {
        return true;
    }
    if(key.key_press_or_release==0 || g_terminal==NULL)
    {
        return true;
    }
    uint32_t mods=hgui_key_mods_get(key.key_mode);
    hlibvterm_key_t vterm_key=HLIBVTERM_KEY_NONE;
    if(hgui_key_to_hlibvterm(key.key_value,&vterm_key))
    {
        hlibvterm_keyboard_key(g_terminal,vterm_key,mods);
        return true;
    }
    if(key.key_value>=0x20 && key.key_value<0x7F)
    {
        uint32_t raw=key.key_value;
        bool shift=(mods&HLIBVTERM_MOD_SHIFT)!=0;
        bool ctrl=(mods&HLIBVTERM_MOD_CTRL)!=0;
        bool alt=(mods&HLIBVTERM_MOD_ALT)!=0;
        /*
         * HShell只支持C0控制码，不识别libvterm对部分Ctrl组合产生的CSI-u序列。
         * 此处直接将Ctrl+字母转换为C0控制码。
         */
        if(ctrl && raw>='a' && raw<='z')
        {
            uint32_t c0=raw-'a'+1;
            hlibvterm_keyboard_unichar(g_terminal,c0,alt?HLIBVTERM_MOD_ALT:HLIBVTERM_MOD_NONE);
            return true;
        }
        if(ctrl && raw=='[')
        {
            hlibvterm_keyboard_unichar(g_terminal,0x1b,alt?HLIBVTERM_MOD_ALT:HLIBVTERM_MOD_NONE);
            return true;
        }
        uint32_t c=raw;
        if(shift)
        {
            c=hgui_key_shift_char(c);
        }
        /*
         * libvterm的unichar接口会忽略SHIFT，Shift效果已经在上方处理。
         */
        uint32_t send_mods=mods&(~HLIBVTERM_MOD_SHIFT);
        hlibvterm_keyboard_unichar(g_terminal,c,send_mods);
    }
    return true;
}

int hshell_getchar_virtual(void)
{
    while(true)
    {
        bool gui_ok=process_gui();
        if(!g_input_queue.empty())
        {
            int ch=g_input_queue.front();
            g_input_queue.pop_front();
            return ch;
        }
        if(!gui_ok)
        {
            return EOF;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

int hshell_putchar_virtual(int ch)
{
    if(g_terminal!=NULL)
    {
        char c=(char)ch;
        hlibvterm_input_write(g_terminal,&c,1);
    }
    return ch;
}

#if defined(__unix__)
std::string find_program(const char *name)
{
    std::string ret=name!=NULL?std::string(name):std::string();
    if(ret.empty())
    {
        return ret;
    }
    if(ret.find('/')!=std::string::npos)
    {
        return ret;
    }
    const char *path_str=getenv("PATH");
    if(path_str!=NULL)
    {
        std::string path(path_str);
        size_t start=0;
        while(start<=path.size())
        {
            size_t pos=path.find(':',start);
            std::string dir=path.substr(start,(pos==std::string::npos)?std::string::npos:(pos-start));
            std::string candidate=(dir.empty()?"":(dir+"/"))+ret;
            if(access(candidate.c_str(),R_OK|X_OK)==0)
            {
                return candidate;
            }
            if(pos==std::string::npos)
            {
                break;
            }
            start=pos+1;
        }
    }
    if(access(ret.c_str(),R_OK|X_OK)==0)
    {
        return ret;
    }
    return "";
}

void pty_pump_output(void)
{
    if(g_pty_master<0)
    {
        return;
    }
    char buffer[4096];
    while(true)
    {
        ssize_t length=read(g_pty_master,buffer,sizeof(buffer));
        if(length>0)
        {
            if(g_terminal!=NULL)
            {
                hlibvterm_input_write(g_terminal,buffer,(size_t)length);
            }
            continue;
        }
        if(length<0 && errno==EINTR)
        {
            continue;
        }
        break;
    }
}

bool pty_start(const std::string &program,char *const argv[],int rows,int cols)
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

    setenv("TERM","xterm-256color",1);
    setenv("COLORTERM","truecolor",1);

    pid_t pid=fork();
    if(pid<0)
    {
        close(master);
        return false;
    }
    if(pid==0)
    {
        setsid();
        int slave=open(slave_path,O_RDWR);
        if(slave<0)
        {
            _exit(127);
        }
        ioctl(slave,TIOCSCTTY,0);
        {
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
        execv(program.c_str(),argv);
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
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        if(!reaped)
        {
            kill(g_pty_child,SIGKILL);
            waitpid(g_pty_child,NULL,0);
        }
        g_pty_child=-1;
    }
}

int invoke_command(int argc,const char *argv[])
{
    hshell_context_t *hshell_ctx=hshell_context_get_from_main_argv(argc,argv);
    if(argc<=0 || argv==NULL || argv[0]==NULL)
    {
        return -1;
    }
    std::string program=find_program(argv[0]);
    if(!pty_start(program,(char *const *)argv,g_terminal_rows,g_terminal_cols))
    {
        hshell_printf(hshell_ctx,"%s not found!\n",argv[0]);
        return -1;
    }
    int status=0;
    bool child_exited=false;
    while(!child_exited)
    {
        bool gui_ok=process_gui();
        pty_pump_output();
        pid_t ret=waitpid(g_pty_child,&status,WNOHANG);
        if(ret==g_pty_child)
        {
            child_exited=true;
        }
        if(!gui_ok)
        {
            kill(g_pty_child,SIGHUP);
            waitpid(g_pty_child,&status,0);
            child_exited=true;
        }
        if(!child_exited)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }
    //读取子进程退出前剩余的终端输出
    for(int i=0; i<10; i++)
    {
        pty_pump_output();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if(g_pty_master>=0)
    {
        close(g_pty_master);
        g_pty_master=-1;
    }
    g_pty_child=-1;
    g_redraw=true;
    return status;
}
#elif defined(_WIN32) || defined(WIN32) || defined(_WIN64)
std::vector<std::string> win_get_path(void)
{
    std::vector<std::string> ret;
    const char *path_str=getenv("PATH");
    if(path_str!=NULL)
    {
        std::string path(path_str);
        size_t start=0;
        while(start<=path.size())
        {
            size_t pos=path.find(';',start);
            std::string dir=path.substr(start,(pos==std::string::npos)?std::string::npos:(pos-start));
            if(!dir.empty())
            {
                ret.push_back(dir);
            }
            if(pos==std::string::npos)
            {
                break;
            }
            start=pos+1;
        }
    }
    ret.push_back("");
    ret.push_back(".");
    return ret;
}

std::string win_join_path(const std::string &dir,const std::string &name)
{
    if(dir.empty())
    {
        return name;
    }
    if(dir[dir.size()-1]=='\\' || dir[dir.size()-1]=='/')
    {
        return dir+name;
    }
    return dir+"\\"+name;
}

bool win_file_exists(const std::string &path)
{
    return _access(path.c_str(),0)==0;
}

std::string find_program(const char *name)
{
    if(name==NULL || name[0]=='\0')
    {
        return "";
    }
    static const char *extensions[]=
    {
        ".exe",
        ".bat",
        ".cmd"
    };
    std::string program(name);
    if(program.find('\\')!=std::string::npos || program.find('/')!=std::string::npos)
    {
        if(win_file_exists(program))
        {
            return program;
        }
        for(size_t i=0; i<sizeof(extensions)/sizeof(extensions[0]); i++)
        {
            std::string candidate=program+extensions[i];
            if(win_file_exists(candidate))
            {
                return candidate;
            }
        }
        return "";
    }
    std::vector<std::string> paths=win_get_path();
    for(size_t i=0; i<paths.size(); i++)
    {
        std::string base=win_join_path(paths[i],program);
        if(win_file_exists(base))
        {
            return base;
        }
        for(size_t j=0; j<sizeof(extensions)/sizeof(extensions[0]); j++)
        {
            std::string candidate=base+extensions[j];
            if(win_file_exists(candidate))
            {
                return candidate;
            }
        }
    }
    return "";
}

std::string win_quote_arg(const std::string &arg)
{
    if(arg.empty())
    {
        return "\"\"";
    }
    bool need_quote=false;
    for(size_t i=0; i<arg.size(); i++)
    {
        if(arg[i]==' ' || arg[i]=='\t' || arg[i]=='"')
        {
            need_quote=true;
            break;
        }
    }
    if(!need_quote)
    {
        return arg;
    }
    std::string ret="\"";
    for(size_t i=0; i<arg.size(); i++)
    {
        if(arg[i]=='"')
        {
            ret+="\\\"";
        }
        else
        {
            ret+=arg[i];
        }
    }
    ret+="\"";
    return ret;
}

std::string win_build_cmdline(const std::string &program,int argc,const char *argv[])
{
    std::string args;
    for(int i=1; i<argc; i++)
    {
        if(argv[i]==NULL)
        {
            continue;
        }
        if(!args.empty())
        {
            args+=" ";
        }
        args+=win_quote_arg(argv[i]);
    }
    std::string lower=program;
    for(size_t i=0; i<lower.size(); i++)
    {
        if(lower[i]>='A' && lower[i]<='Z')
        {
            lower[i]=(char)(lower[i]-'A'+'a');
        }
    }
    bool is_batch=(lower.size()>=4 && (lower.substr(lower.size()-4)==".bat" || lower.substr(lower.size()-4)==".cmd"));
    if(is_batch)
    {
        std::string script=win_quote_arg(program);
        std::string inner=script;
        if(!args.empty())
        {
            inner+=" "+args;
        }
        if(!script.empty() && script[0]=='"')
        {
            return "cmd.exe /c \""+inner+"\"";
        }
        return "cmd.exe /c "+inner;
    }
    std::string cmdline=win_quote_arg(program);
    if(!args.empty())
    {
        cmdline+=" "+args;
    }
    return cmdline;
}

void win_pty_pump_output(void)
{
    if(g_win_pty_output==NULL)
    {
        return;
    }
    char buffer[4096];
    while(true)
    {
        DWORD available=0;
        if(!PeekNamedPipe(g_win_pty_output,NULL,0,NULL,&available,NULL) || available==0)
        {
            break;
        }
        DWORD to_read=available>(DWORD)sizeof(buffer)?(DWORD)sizeof(buffer):available;
        DWORD read_length=0;
        if(!ReadFile(g_win_pty_output,buffer,to_read,&read_length,NULL) || read_length==0)
        {
            break;
        }
        if(g_terminal!=NULL)
        {
            hlibvterm_input_write(g_terminal,buffer,(size_t)read_length);
        }
    }
}

void win_pty_close(void)
{
    if(g_win_pty_console!=NULL)
    {
        if(g_win_close_pseudo_console!=NULL)
        {
            g_win_close_pseudo_console(g_win_pty_console);
        }
        g_win_pty_console=NULL;
    }
    if(g_win_pty_input!=NULL)
    {
        CloseHandle(g_win_pty_input);
        g_win_pty_input=NULL;
    }
    if(g_win_pty_output!=NULL)
    {
        CloseHandle(g_win_pty_output);
        g_win_pty_output=NULL;
    }
}

bool win_pty_start(const std::string &cmdline,int rows,int cols,PROCESS_INFORMATION *pi_out)
{
    if(pi_out==NULL)
    {
        return false;
    }
    HMODULE kernel=GetModuleHandleA("kernel32.dll");
    if(kernel==NULL)
    {
        return false;
    }
    win_create_pseudo_console_t create_pseudo_console=(win_create_pseudo_console_t)GetProcAddress(kernel,"CreatePseudoConsole");
    g_win_close_pseudo_console=(win_close_pseudo_console_t)GetProcAddress(kernel,"ClosePseudoConsole");
    if(create_pseudo_console==NULL || g_win_close_pseudo_console==NULL)
    {
        return false;
    }

    HANDLE pty_input=NULL;
    HANDLE client_input=NULL;
    HANDLE client_output=NULL;
    HANDLE pty_output=NULL;
    if(!CreatePipe(&pty_input,&client_input,NULL,0))
    {
        return false;
    }
    if(!CreatePipe(&client_output,&pty_output,NULL,0))
    {
        CloseHandle(pty_input);
        CloseHandle(client_input);
        return false;
    }

    void *pseudo_console=NULL;
    COORD size;
    size.X=(SHORT)cols;
    size.Y=(SHORT)rows;
    HRESULT hr=create_pseudo_console(size,pty_input,pty_output,0,&pseudo_console);
    CloseHandle(pty_input);
    CloseHandle(pty_output);
    if(FAILED(hr) || pseudo_console==NULL)
    {
        CloseHandle(client_input);
        CloseHandle(client_output);
        return false;
    }

    bool attr_initialized=false;
    LPPROC_THREAD_ATTRIBUTE_LIST attr_list=NULL;
    {
        SIZE_T attr_size=0;
        InitializeProcThreadAttributeList(NULL,1,0,&attr_size);
        if(attr_size==0)
        {
            g_win_close_pseudo_console(pseudo_console);
            CloseHandle(client_input);
            CloseHandle(client_output);
            return false;
        }
        attr_list=(LPPROC_THREAD_ATTRIBUTE_LIST)malloc(attr_size);
        if(attr_list==NULL || !InitializeProcThreadAttributeList(attr_list,1,0,&attr_size))
        {
            if(attr_list!=NULL)
            {
                free(attr_list);
            }
            g_win_close_pseudo_console(pseudo_console);
            CloseHandle(client_input);
            CloseHandle(client_output);
            return false;
        }
        attr_initialized=true;
        if(!UpdateProcThreadAttribute(attr_list,0,PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE,pseudo_console,sizeof(pseudo_console),NULL,NULL))
        {
            DeleteProcThreadAttributeList(attr_list);
            free(attr_list);
            g_win_close_pseudo_console(pseudo_console);
            CloseHandle(client_input);
            CloseHandle(client_output);
            return false;
        }
    }

    STARTUPINFOEXA si_ex;
    ZeroMemory(&si_ex,sizeof(si_ex));
    si_ex.StartupInfo.cb=sizeof(si_ex);
    si_ex.lpAttributeList=attr_list;
    PROCESS_INFORMATION pi;
    ZeroMemory(&pi,sizeof(pi));
    BOOL created=CreateProcessA(NULL,(LPSTR)cmdline.c_str(),NULL,NULL,FALSE,EXTENDED_STARTUPINFO_PRESENT,NULL,NULL,&si_ex.StartupInfo,&pi);
    if(attr_initialized)
    {
        DeleteProcThreadAttributeList(attr_list);
    }
    if(attr_list!=NULL)
    {
        free(attr_list);
    }
    if(!created)
    {
        g_win_close_pseudo_console(pseudo_console);
        CloseHandle(client_input);
        CloseHandle(client_output);
        return false;
    }

    g_win_pty_input=client_input;
    g_win_pty_output=client_output;
    g_win_pty_console=pseudo_console;
    *pi_out=pi;
    return true;
}

int invoke_command(int argc,const char *argv[])
{
    hshell_context_t *hshell_ctx=hshell_context_get_from_main_argv(argc,argv);
    if(argc<=0 || argv==NULL || argv[0]==NULL)
    {
        return -1;
    }
    std::string program=find_program(argv[0]);
    if(program.empty())
    {
        hshell_printf(hshell_ctx,"%s not found!\n",argv[0]);
        return -1;
    }
    std::string cmdline=win_build_cmdline(program,argc,argv);
    PROCESS_INFORMATION pi;
    ZeroMemory(&pi,sizeof(pi));
    if(!win_pty_start(cmdline,g_terminal_rows,g_terminal_cols,&pi))
    {
        hshell_printf(hshell_ctx,"%s not found or ConPTY unavailable!\n",argv[0]);
        return -1;
    }
    bool child_exited=false;
    while(!child_exited)
    {
        bool gui_ok=process_gui();
        win_pty_pump_output();
        if(WaitForSingleObject(pi.hProcess,0)==WAIT_OBJECT_0)
        {
            child_exited=true;
        }
        if(!gui_ok)
        {
            TerminateProcess(pi.hProcess,1);
            WaitForSingleObject(pi.hProcess,INFINITE);
            child_exited=true;
        }
        if(!child_exited)
        {
            Sleep(2);
        }
    }
    //读取子进程退出前剩余的终端输出
    for(int i=0; i<10; i++)
    {
        win_pty_pump_output();
        Sleep(1);
    }
    DWORD exit_code=0;
    GetExitCodeProcess(pi.hProcess,&exit_code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    win_pty_close();
    g_redraw=true;
    return (int)exit_code;
}
#endif

} // namespace

static int command_time_main(int argc,const char *argv[])
{
    hshell_context_t * hshell_ctx=hshell_context_get_from_main_argv(argc,argv);
    time_t time_now=time(NULL);
    htm_t time_tm={0};
    char time_str[64]={0};
    if(hlibc_localtime_r(&time_now,&time_tm)!=NULL && hlibc_asctime_r(&time_tm,time_str)!=NULL)
    {
        hshell_printf(hshell_ctx,"%s",time_str);
    }
    return 0;
};

extern "C" int command_simmcs51_main(int argc,const char *argv[]);
static hshell_command_t commands[]=
{
    {
        command_time_main,
        "datetime",
        "show date and time"
    },
    {
        command_simmcs51_main,
        "simmcs51",
        "simulator for mcs51"
    }
};

static void show_banner()
{
    std::string banner;
    {
        hlibqrencode_qrcode_t *qr=hlibqrencode_encode_string_8bit("http://hyhsystem.cn",0,HLIBQRENCODE_QR_ECLEVEL_M);
        if(qr!=NULL)
        {
            for(size_t i=0; i<qr->width; i++)
            {
                for(size_t j=0; j<qr->width; j++)
                {
                    if((qr->data[i*qr->width+j]&0x01)!=0)
                    {
                        if(hlocale_charset_is_utf8())
                        {
                            banner+="⬛";
                        }
                        else
                        {
                            banner+=" ";
                        }
                    }
                    else
                    {
                        if(hlocale_charset_is_utf8())
                        {
                            banner+="⬜";
                        }
                        else
                        {
                            banner+="*";
                        }
                    }
                }
                banner+="\r\n";
            }
            banner+="\r\n";
            hlibqrencode_free(qr);
        }
        banner+="https://hyhsystem.cn\r\n";
    }
    if(!banner.empty())
    {
        hshell_printf(NULL,banner.c_str());
    }
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    if(HCPPGuiInit()==NULL)
    {
        fprintf(stderr,"HShell_libvterm: HCppGui init failed!\r\n");
        return 1;
    }
    if(!hgui_driver_reset(NULL))
    {
        fprintf(stderr,"HShell_libvterm: hgui driver reset failed!\r\n");
        return 1;
    }
    {
        ssize_t driver_width=(ssize_t)DEFAULT_COLS*CELL_WIDTH;
        ssize_t driver_height=(ssize_t)DEFAULT_ROWS*CELL_HEIGHT;
        hgui_driver_resize(NULL,&driver_width,&driver_height);
    }
    hgui_driver_event_callback_set(NULL,hgui_event_callback);

    g_terminal=hlibvterm_new(DEFAULT_ROWS,DEFAULT_COLS);
    if(g_terminal==NULL)
    {
        fprintf(stderr,"HShell_libvterm: hlibvterm init failed!\r\n");
        return 1;
    }
    hlibvterm_set_output_callback(g_terminal,terminal_output_callback,NULL);
    g_blink_tick=hdefaults_tick_get();
    g_blink_on=true;
    g_redraw=true;

    hshell_command_array_set(NULL,commands,sizeof(commands)/sizeof(commands[0]));
    {
        hshell_context_external_api_t api=hshell_context_default_external_api();
        api.getchar=hshell_getchar_virtual;
        api.putchar=hshell_putchar_virtual;
#if defined(__unix__) || defined(_WIN32) || defined(WIN32) || defined(_WIN64)
        api.invoke_command=invoke_command;
#endif
        hshell_external_api_set(NULL,api);
    }
    show_banner();
    while(hshell_loop(NULL)==0)
    {
        std::this_thread::yield();
    }
    hshell_printf(NULL,"\rhshell exit!\r\n");
    process_gui();

#if defined(__unix__)
    pty_stop();
#endif
    hlibvterm_free(g_terminal);
    g_terminal=NULL;
    return 0;
}
