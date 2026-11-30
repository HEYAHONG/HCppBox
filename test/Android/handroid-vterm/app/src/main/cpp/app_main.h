/***************************************************************
 * Name:      app_main.h
 * Purpose:   Android应用入口（由Java层调用）。
 * Author:    HYH (hyhsystem.cn)
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __APP_MAIN_H__
#define __APP_MAIN_H__

#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/** \brief 应用初始化（在GUI线程调用）
 *
 * \return bool 是否初始化成功
 *
 */
bool app_gui_init(void);

/** \brief 应用更新一次（在GUI线程调用）
 *
 */
void app_gui_update(void);

/** \brief 应用释放（在GUI线程调用）
 *
 */
void app_gui_deinit(void);

/** \brief 设置终端HOME目录（同时加入PATH）
 *
 * \param path const char* 目录路径，可为NULL
 *
 */
void app_gui_set_home_dir(const char *path);

/** \brief 设置从assets解压出来的工具目录
 *
 * \param path const char* 目录路径，可为NULL
 *
 */
void app_gui_set_tools_dir(const char *path);

/** \brief 设置画布大小，并自动重新分配终端行列
 *
 * \param width int 画布宽度（像素）
 * \param height int 画布高度（像素）
 *
 */
void app_gui_set_view_size(int width,int height);

/** \brief 输入文本
 *
 * \param text const char* UTF-8文本
 * \param length size_t 文本长度
 *
 */
void app_gui_keyboard_text(const char *text,size_t length);

/** \brief 输入按键
 *
 * \param key int 按键，见hlibvterm_key_t
 * \param mods int 修饰键
 *
 */
void app_gui_keyboard_key(int key,int mods);

/** \brief 输入带修饰键的Unicode字符
 *
 * \param code_point int Unicode码点
 * \param mods int 修饰键
 *
 */
void app_gui_keyboard_unicode(int code_point,int mods);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __APP_MAIN_H__
