/***************************************************************
 * Name:      hlibvterm.c
 * Purpose:   实现hlibvterm接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-11-30
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hdefaults.h"
#include "hlibvterm.h"
#include H3RDPARTY_LIBVTERM_HEADER

struct hlibvterm
{
    VTerm *vt;
    VTermScreen *screen;
    int rows;
    int cols;
    int cursor_row;
    int cursor_col;
    bool cursor_visible;
    bool need_redraw;
    hlibvterm_output_callback_t output_cb;
    void *output_usr;
    hlibvterm_bell_callback_t bell_cb;
    void *bell_usr;
};

static void hlibvterm_output(const char *s,size_t len,void *user)
{
    hlibvterm_t *vt=(hlibvterm_t *)user;
    if(vt!=NULL && vt->output_cb!=NULL)
    {
        vt->output_cb(s,len,vt->output_usr);
    }
}

static int hlibvterm_screen_damage(VTermRect rect,void *user)
{
    hlibvterm_t *vt=(hlibvterm_t *)user;
    if(vt!=NULL)
    {
        vt->need_redraw=true;
    }
    return 1;
}

static int hlibvterm_screen_moverect(VTermRect dest,VTermRect src,void *user)
{
    return hlibvterm_screen_damage(dest,user);
}

static int hlibvterm_screen_movecursor(VTermPos pos,VTermPos oldpos,int visible,void *user)
{
    hlibvterm_t *vt=(hlibvterm_t *)user;
    if(vt!=NULL)
    {
        vt->cursor_row=pos.row;
        vt->cursor_col=pos.col;
        vt->cursor_visible=(visible!=0);
        vt->need_redraw=true;
    }
    return 1;
}

static int hlibvterm_screen_settermprop(VTermProp prop,VTermValue *val,void *user)
{
    hlibvterm_t *vt=(hlibvterm_t *)user;
    if(vt!=NULL)
    {
        if(prop==VTERM_PROP_CURSORVISIBLE && val!=NULL)
        {
            vt->cursor_visible=(val->boolean!=0);
        }
        vt->need_redraw=true;
    }
    return 1;
}

static int hlibvterm_screen_bell(void *user)
{
    hlibvterm_t *vt=(hlibvterm_t *)user;
    if(vt!=NULL && vt->bell_cb!=NULL)
    {
        vt->bell_cb(vt->bell_usr);
    }
    return 1;
}

static int hlibvterm_screen_resize(int rows,int cols,void *user)
{
    hlibvterm_t *vt=(hlibvterm_t *)user;
    if(vt!=NULL)
    {
        vt->rows=rows;
        vt->cols=cols;
        vt->need_redraw=true;
    }
    return 1;
}

static int hlibvterm_screen_sb_pushline(int cols,const VTermScreenCell *cells,void *user)
{
    (void)cols;
    (void)cells;
    VTermRect rect;
    memset(&rect,0,sizeof(rect));
    return hlibvterm_screen_damage(rect,user);
}

static int hlibvterm_screen_sb_popline(int cols,VTermScreenCell *cells,void *user)
{
    (void)cols;
    (void)cells;
    (void)user;
    /*
     * 本组件不维护回滚缓冲区，必须返回0表示没有可弹出的行，
     * 否则libvterm在调整大小时会认为始终有回滚数据而进入死循环。
     */
    return 0;
}

static int hlibvterm_screen_sb_clear(void *user)
{
    VTermRect rect;
    memset(&rect,0,sizeof(rect));
    return hlibvterm_screen_damage(rect,user);
}

static const VTermScreenCallbacks hlibvterm_screen_callbacks=
{
    hlibvterm_screen_damage,
    hlibvterm_screen_moverect,
    hlibvterm_screen_movecursor,
    hlibvterm_screen_settermprop,
    hlibvterm_screen_bell,
    hlibvterm_screen_resize,
    hlibvterm_screen_sb_pushline,
    hlibvterm_screen_sb_popline,
    hlibvterm_screen_sb_clear,
};

hlibvterm_t *hlibvterm_new(int rows,int cols)
{
    if(rows<=0 || cols<=0)
    {
        return NULL;
    }
    hlibvterm_t *vt=(hlibvterm_t *)calloc(1,sizeof(hlibvterm_t));
    if(vt==NULL)
    {
        return NULL;
    }
    vt->vt=vterm_new(rows,cols);
    if(vt->vt==NULL)
    {
        free(vt);
        return NULL;
    }
    vt->rows=rows;
    vt->cols=cols;
    vt->cursor_visible=true;
    vt->need_redraw=true;
    vterm_set_utf8(vt->vt,1);
    vterm_output_set_callback(vt->vt,hlibvterm_output,vt);
    {
        VTermColor default_fg;
        VTermColor default_bg;
        vterm_color_rgb(&default_fg,0xD0,0xD0,0xD0);
        vterm_color_rgb(&default_bg,0x10,0x10,0x10);
        vt->screen=vterm_obtain_screen(vt->vt);
        if(vt->screen==NULL)
        {
            vterm_free(vt->vt);
            free(vt);
            return NULL;
        }
        vterm_screen_set_callbacks(vt->screen,&hlibvterm_screen_callbacks,vt);
        vterm_screen_set_damage_merge(vt->screen,VTERM_DAMAGE_SCROLL);
        vterm_screen_enable_altscreen(vt->screen,1);
        vterm_screen_enable_reflow(vt->screen,true);
        vterm_screen_set_default_colors(vt->screen,&default_fg,&default_bg);
        vterm_screen_reset(vt->screen,1);
    }
    return vt;
}

void hlibvterm_free(hlibvterm_t *vt)
{
    if(vt==NULL)
    {
        return;
    }
    if(vt->vt!=NULL)
    {
        vterm_free(vt->vt);
    }
    free(vt);
}

void hlibvterm_set_size(hlibvterm_t *vt,int rows,int cols)
{
    if(vt==NULL || vt->vt==NULL || rows<=0 || cols<=0)
    {
        return;
    }
    vterm_set_size(vt->vt,rows,cols);
    vt->rows=rows;
    vt->cols=cols;
    vt->need_redraw=true;
}

void hlibvterm_get_size(hlibvterm_t *vt,int *rows,int *cols)
{
    if(vt==NULL)
    {
        if(rows!=NULL)
        {
            (*rows)=0;
        }
        if(cols!=NULL)
        {
            (*cols)=0;
        }
        return;
    }
    if(rows!=NULL)
    {
        (*rows)=vt->rows;
    }
    if(cols!=NULL)
    {
        (*cols)=vt->cols;
    }
}

void hlibvterm_set_utf8(hlibvterm_t *vt,bool enable)
{
    if(vt==NULL || vt->vt==NULL)
    {
        return;
    }
    vterm_set_utf8(vt->vt,enable?1:0);
}

size_t hlibvterm_input_write(hlibvterm_t *vt,const char *data,size_t length)
{
    if(vt==NULL || vt->vt==NULL || data==NULL || length==0)
    {
        return 0;
    }
    size_t ret=vterm_input_write(vt->vt,data,length);
    hlibvterm_screen_flush_damage(vt);
    return ret;
}

void hlibvterm_set_output_callback(hlibvterm_t *vt,hlibvterm_output_callback_t callback,void *usr)
{
    if(vt==NULL)
    {
        return;
    }
    vt->output_cb=callback;
    vt->output_usr=usr;
}

void hlibvterm_set_bell_callback(hlibvterm_t *vt,hlibvterm_bell_callback_t callback,void *usr)
{
    if(vt==NULL)
    {
        return;
    }
    vt->bell_cb=callback;
    vt->bell_usr=usr;
}

void hlibvterm_keyboard_unichar(hlibvterm_t *vt,uint32_t c,uint32_t mod)
{
    if(vt==NULL || vt->vt==NULL)
    {
        return;
    }
    vterm_keyboard_unichar(vt->vt,c,(VTermModifier)mod);
}

static size_t hlibvterm_utf8_decode(const char *text,size_t length,uint32_t *c)
{
    if(text==NULL || length==0 || c==NULL)
    {
        return 0;
    }
    const uint8_t *s=(const uint8_t *)text;
    if(s[0]<0x80)
    {
        (*c)=s[0];
        return 1;
    }
    else if((s[0]&0xE0)==0xC0 && length>=2)
    {
        (*c)=((uint32_t)(s[0]&0x1F)<<6)|(s[1]&0x3F);
        return 2;
    }
    else if((s[0]&0xF0)==0xE0 && length>=3)
    {
        (*c)=((uint32_t)(s[0]&0x0F)<<12)|((uint32_t)(s[1]&0x3F)<<6)|(s[2]&0x3F);
        return 3;
    }
    else if((s[0]&0xF8)==0xF0 && length>=4)
    {
        (*c)=((uint32_t)(s[0]&0x07)<<18)|((uint32_t)(s[1]&0x3F)<<12)|((uint32_t)(s[2]&0x3F)<<6)|(s[3]&0x3F);
        return 4;
    }
    (*c)=0xFFFD;
    return 1;
}

void hlibvterm_keyboard_text(hlibvterm_t *vt,const char *text,size_t length,uint32_t mod)
{
    if(vt==NULL || vt->vt==NULL || text==NULL)
    {
        return;
    }
    size_t offset=0;
    while(offset<length)
    {
        uint32_t c=0;
        size_t step=hlibvterm_utf8_decode(text+offset,length-offset,&c);
        if(step==0)
        {
            break;
        }
        offset+=step;
        vterm_keyboard_unichar(vt->vt,c,(VTermModifier)mod);
    }
}

void hlibvterm_keyboard_key(hlibvterm_t *vt,hlibvterm_key_t key,uint32_t mod)
{
    if(vt==NULL || vt->vt==NULL)
    {
        return;
    }
    vterm_keyboard_key(vt->vt,(VTermKey)key,(VTermModifier)mod);
}

void hlibvterm_keyboard_start_paste(hlibvterm_t *vt)
{
    if(vt==NULL || vt->vt==NULL)
    {
        return;
    }
    vterm_keyboard_start_paste(vt->vt);
}

void hlibvterm_keyboard_end_paste(hlibvterm_t *vt)
{
    if(vt==NULL || vt->vt==NULL)
    {
        return;
    }
    vterm_keyboard_end_paste(vt->vt);
}

bool hlibvterm_cursor_get(hlibvterm_t *vt,int *row,int *col,bool *visible)
{
    if(vt==NULL)
    {
        return false;
    }
    if(row!=NULL)
    {
        (*row)=vt->cursor_row;
    }
    if(col!=NULL)
    {
        (*col)=vt->cursor_col;
    }
    if(visible!=NULL)
    {
        (*visible)=vt->cursor_visible;
    }
    return true;
}

bool hlibvterm_cell_get(hlibvterm_t *vt,int row,int col,hlibvterm_cell_t *cell)
{
    if(vt==NULL || vt->screen==NULL || cell==NULL)
    {
        return false;
    }
    VTermPos pos;
    pos.row=row;
    pos.col=col;
    VTermScreenCell vcell;
    memset(&vcell,0,sizeof(vcell));
    if(!vterm_screen_get_cell(vt->screen,pos,&vcell))
    {
        return false;
    }
    memset(cell,0,sizeof(*cell));
    for(size_t i=0; i<HLIBVTERM_MAX_CHARS_PER_CELL && i<VTERM_MAX_CHARS_PER_CELL; i++)
    {
        cell->chars[i]=vcell.chars[i];
    }
    cell->width=(uint8_t)vcell.width;
    if(vcell.attrs.bold)
    {
        cell->attrs|=HLIBVTERM_ATTR_BOLD;
    }
    if(vcell.attrs.italic)
    {
        cell->attrs|=HLIBVTERM_ATTR_ITALIC;
    }
    if(vcell.attrs.underline)
    {
        cell->attrs|=HLIBVTERM_ATTR_UNDERLINE;
    }
    if(vcell.attrs.blink)
    {
        cell->attrs|=HLIBVTERM_ATTR_BLINK;
    }
    if(vcell.attrs.reverse)
    {
        cell->attrs|=HLIBVTERM_ATTR_REVERSE;
    }
    if(vcell.attrs.conceal)
    {
        cell->attrs|=HLIBVTERM_ATTR_CONCEAL;
    }
    if(vcell.attrs.strike)
    {
        cell->attrs|=HLIBVTERM_ATTR_STRIKE;
    }
    {
        VTermColor fg=vcell.fg;
        VTermColor bg=vcell.bg;
        vterm_screen_convert_color_to_rgb(vt->screen,&fg);
        vterm_screen_convert_color_to_rgb(vt->screen,&bg);
        cell->fg=0xFF000000|(((uint32_t)fg.rgb.red)<<16)|(((uint32_t)fg.rgb.green)<<8)|fg.rgb.blue;
        cell->bg=0xFF000000|(((uint32_t)bg.rgb.red)<<16)|(((uint32_t)bg.rgb.green)<<8)|bg.rgb.blue;
    }
    return true;
}

bool hlibvterm_screen_need_redraw(hlibvterm_t *vt)
{
    if(vt==NULL)
    {
        return false;
    }
    return vt->need_redraw;
}

void hlibvterm_screen_redraw_clear(hlibvterm_t *vt)
{
    if(vt==NULL)
    {
        return;
    }
    vt->need_redraw=false;
}

void hlibvterm_screen_reset(hlibvterm_t *vt,bool hard)
{
    if(vt==NULL || vt->screen==NULL)
    {
        return;
    }
    vterm_screen_reset(vt->screen,hard?1:0);
    hlibvterm_screen_flush_damage(vt);
    vt->need_redraw=true;
}

void hlibvterm_screen_flush_damage(hlibvterm_t *vt)
{
    if(vt==NULL || vt->screen==NULL)
    {
        return;
    }
    vterm_screen_flush_damage(vt->screen);
}
