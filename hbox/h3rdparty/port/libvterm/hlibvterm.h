/***************************************************************
 * Name:      hlibvterm.h
 * Purpose:   声明hlibvterm接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-11-30
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HLIBVTERM_H_INCLUDE__
#define __HLIBVTERM_H_INCLUDE__
#include "h3rdparty_port_libvterm.h"
#include "stdbool.h"
#include "stdint.h"
#include "stddef.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HLIBVTERM_MAX_CHARS_PER_CELL    6

/*
 * 单元格属性
 */
#define HLIBVTERM_ATTR_BOLD     0x0001
#define HLIBVTERM_ATTR_ITALIC   0x0002
#define HLIBVTERM_ATTR_UNDERLINE 0x0004
#define HLIBVTERM_ATTR_BLINK    0x0008
#define HLIBVTERM_ATTR_REVERSE  0x0010
#define HLIBVTERM_ATTR_CONCEAL  0x0020
#define HLIBVTERM_ATTR_STRIKE   0x0040

/*
 * 按键定义，数值与libvterm保持一致。
 */
typedef enum
{
    HLIBVTERM_KEY_NONE = 0,

    HLIBVTERM_KEY_ENTER,
    HLIBVTERM_KEY_TAB,
    HLIBVTERM_KEY_BACKSPACE,
    HLIBVTERM_KEY_ESCAPE,

    HLIBVTERM_KEY_UP,
    HLIBVTERM_KEY_DOWN,
    HLIBVTERM_KEY_LEFT,
    HLIBVTERM_KEY_RIGHT,

    HLIBVTERM_KEY_INS,
    HLIBVTERM_KEY_DEL,
    HLIBVTERM_KEY_HOME,
    HLIBVTERM_KEY_END,
    HLIBVTERM_KEY_PAGEUP,
    HLIBVTERM_KEY_PAGEDOWN,

    HLIBVTERM_KEY_FUNCTION_0 = 256,
    HLIBVTERM_KEY_FUNCTION_MAX = HLIBVTERM_KEY_FUNCTION_0 + 255,

    HLIBVTERM_KEY_KP_0,
    HLIBVTERM_KEY_KP_1,
    HLIBVTERM_KEY_KP_2,
    HLIBVTERM_KEY_KP_3,
    HLIBVTERM_KEY_KP_4,
    HLIBVTERM_KEY_KP_5,
    HLIBVTERM_KEY_KP_6,
    HLIBVTERM_KEY_KP_7,
    HLIBVTERM_KEY_KP_8,
    HLIBVTERM_KEY_KP_9,
    HLIBVTERM_KEY_KP_MULT,
    HLIBVTERM_KEY_KP_PLUS,
    HLIBVTERM_KEY_KP_COMMA,
    HLIBVTERM_KEY_KP_MINUS,
    HLIBVTERM_KEY_KP_PERIOD,
    HLIBVTERM_KEY_KP_DIVIDE,
    HLIBVTERM_KEY_KP_ENTER,
    HLIBVTERM_KEY_KP_EQUAL,

    HLIBVTERM_KEY_MAX
} hlibvterm_key_t;

#define HLIBVTERM_KEY_FUNCTION(n) (HLIBVTERM_KEY_FUNCTION_0+(n))

/*
 * 按键修饰键
 */
#define HLIBVTERM_MOD_NONE  0x00
#define HLIBVTERM_MOD_SHIFT 0x01
#define HLIBVTERM_MOD_ALT   0x02
#define HLIBVTERM_MOD_CTRL  0x04

struct hlibvterm;
typedef struct hlibvterm hlibvterm_t;

/** \brief 终端单元格
 *
 */
typedef struct
{
    uint32_t chars[HLIBVTERM_MAX_CHARS_PER_CELL];   /**< Unicode字符，可能包含多个组合字符 */
    uint8_t  width;                                 /**< 字符宽度，一般为1或2 */
    uint8_t  attrs;                                 /**< 属性，见HLIBVTERM_ATTR_* */
    uint32_t fg;                                    /**< 前景色，ARGB8888 */
    uint32_t bg;                                    /**< 背景色，ARGB8888 */
} hlibvterm_cell_t;

/** \brief 终端输出回调（通常用于将终端响应发送到PTY）
 *
 */
typedef void (*hlibvterm_output_callback_t)(const char *data,size_t length,void *usr);

/** \brief 终端响铃回调
 *
 */
typedef void (*hlibvterm_bell_callback_t)(void *usr);

/** \brief 创建终端
 *
 * \param rows int 行数
 * \param cols int 列数
 * \return hlibvterm_t* 终端指针，失败返回NULL
 *
 */
hlibvterm_t *hlibvterm_new(int rows,int cols);

/** \brief 释放终端
 *
 * \param vt hlibvterm_t* 终端指针
 *
 */
void hlibvterm_free(hlibvterm_t *vt);

/** \brief 设置终端大小
 *
 * \param vt hlibvterm_t* 终端指针
 * \param rows int 行数
 * \param cols int 列数
 *
 */
void hlibvterm_set_size(hlibvterm_t *vt,int rows,int cols);

/** \brief 获取终端大小
 *
 * \param vt hlibvterm_t* 终端指针
 * \param rows int* 行数，可为NULL
 * \param cols int* 列数，可为NULL
 *
 */
void hlibvterm_get_size(hlibvterm_t *vt,int *rows,int *cols);

/** \brief 设置UTF-8模式
 *
 * \param vt hlibvterm_t* 终端指针
 * \param enable bool 是否启用
 *
 */
void hlibvterm_set_utf8(hlibvterm_t *vt,bool enable);

/** \brief 写入终端数据（通常是PTY输出）
 *
 * \param vt hlibvterm_t* 终端指针
 * \param data const char* 数据
 * \param length size_t 数据长度
 * \return size_t 已处理的数据长度
 *
 */
size_t hlibvterm_input_write(hlibvterm_t *vt,const char *data,size_t length);

/** \brief 设置终端输出回调
 *
 * \param vt hlibvterm_t* 终端指针
 * \param callback hlibvterm_output_callback_t 回调
 * \param usr void* 用户参数
 *
 */
void hlibvterm_set_output_callback(hlibvterm_t *vt,hlibvterm_output_callback_t callback,void *usr);

/** \brief 设置响铃回调
 *
 * \param vt hlibvterm_t* 终端指针
 * \param callback hlibvterm_bell_callback_t 回调
 * \param usr void* 用户参数
 *
 */
void hlibvterm_set_bell_callback(hlibvterm_t *vt,hlibvterm_bell_callback_t callback,void *usr);

/** \brief 发送Unicode字符
 *
 * \param vt hlibvterm_t* 终端指针
 * \param c uint32_t Unicode字符
 * \param mod uint32_t 修饰键
 *
 */
void hlibvterm_keyboard_unichar(hlibvterm_t *vt,uint32_t c,uint32_t mod);

/** \brief 发送UTF-8字符串
 *
 * \param vt hlibvterm_t* 终端指针
 * \param text const char* UTF-8字符串
 * \param length size_t 字符串长度
 * \param mod uint32_t 修饰键
 *
 */
void hlibvterm_keyboard_text(hlibvterm_t *vt,const char *text,size_t length,uint32_t mod);

/** \brief 发送按键
 *
 * \param vt hlibvterm_t* 终端指针
 * \param key hlibvterm_key_t 按键
 * \param mod uint32_t 修饰键
 *
 */
void hlibvterm_keyboard_key(hlibvterm_t *vt,hlibvterm_key_t key,uint32_t mod);

/** \brief 开始粘贴
 *
 * \param vt hlibvterm_t* 终端指针
 *
 */
void hlibvterm_keyboard_start_paste(hlibvterm_t *vt);

/** \brief 结束粘贴
 *
 * \param vt hlibvterm_t* 终端指针
 *
 */
void hlibvterm_keyboard_end_paste(hlibvterm_t *vt);

/** \brief 获取光标位置
 *
 * \param vt hlibvterm_t* 终端指针
 * \param row int* 行，可为NULL
 * \param col int* 列，可为NULL
 * \param visible bool* 是否可见，可为NULL
 * \return bool 是否成功
 *
 */
bool hlibvterm_cursor_get(hlibvterm_t *vt,int *row,int *col,bool *visible);

/** \brief 获取单元格
 *
 * \param vt hlibvterm_t* 终端指针
 * \param row int 行
 * \param col int 列
 * \param cell hlibvterm_cell_t* 单元格
 * \return bool 是否成功
 *
 */
bool hlibvterm_cell_get(hlibvterm_t *vt,int row,int col,hlibvterm_cell_t *cell);

/** \brief 是否需要重绘
 *
 * \param vt hlibvterm_t* 终端指针
 * \return bool 是否需要重绘
 *
 */
bool hlibvterm_screen_need_redraw(hlibvterm_t *vt);

/** \brief 清除重绘标志
 *
 * \param vt hlibvterm_t* 终端指针
 *
 */
void hlibvterm_screen_redraw_clear(hlibvterm_t *vt);

/** \brief 复位屏幕
 *
 * \param vt hlibvterm_t* 终端指针
 * \param hard bool 是否硬复位
 *
 */
void hlibvterm_screen_reset(hlibvterm_t *vt,bool hard);

/** \brief 刷新屏幕damage
 *
 * \param vt hlibvterm_t* 终端指针
 *
 */
void hlibvterm_screen_flush_damage(hlibvterm_t *vt);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HLIBVTERM_H_INCLUDE__
