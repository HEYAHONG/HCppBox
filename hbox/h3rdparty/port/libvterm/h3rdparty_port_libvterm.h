/***************************************************************
 * Name:      h3rdparty_port_libvterm.h
 * Purpose:   声明h3rdparty接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-11-30
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __H3RDPARTY_PORT_LIBVTERM_H_INCLUDE__
#define __H3RDPARTY_PORT_LIBVTERM_H_INCLUDE__

/*
 * 引入libvterm库,用户需要手动引入相应头文件
 */
#ifdef  H3RDPARTY_USING_SYSTEM_LIBVTERM
#ifndef H3RDPARTY_LIBVTERM_HEADER
#define H3RDPARTY_LIBVTERM_HEADER "vterm.h"
#endif
#ifndef H3RDPARTY_LIBVTERM_KEYCODES_HEADER
#define H3RDPARTY_LIBVTERM_KEYCODES_HEADER "vterm_keycodes.h"
#endif
#else
#ifndef H3RDPARTY_LIBVTERM_HEADER
#define H3RDPARTY_LIBVTERM_HEADER "h3rdparty/3rdparty/libvterm/vterm.h"
#endif
#ifndef H3RDPARTY_LIBVTERM_KEYCODES_HEADER
#define H3RDPARTY_LIBVTERM_KEYCODES_HEADER "h3rdparty/3rdparty/libvterm/vterm_keycodes.h"
#endif
#endif


#include "hlibvterm.h"

#endif // __H3RDPARTY_PORT_LIBVTERM_H_INCLUDE__
