/***************************************************************
 * Name:      h3rdparty_libvterm.c
 * Purpose:   引入第三方源代码文件
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-11-30
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/

#define H3RDPARTY_LIBVTERM_IMPLEMENTATION  1

#include "hdefaults.h"
#include "h3rdparty.h"

#include "h3rdparty/patch/heap.c"

#include "h3rdparty/patch/cfile.c"

#include "h3rdparty/patch/cstdlib.c"

#include "h3rdparty/patch/disable_armcc_gnuc_micro.c"


#include "stdarg.h"

/*
 * 修复armcc下的警告
 */
#ifdef __ARMCC_VERSION
#define LIBVTERM_DISABLE_DEPRECATE_WARNINGS 1
#endif // __ARMCC_VERSION

#ifndef  H3RDPARTY_USING_SYSTEM_LIBVTERM

#include "3rdparty/libvterm/encoding.c"

#endif // H3RDPARTY_USING_SYSTEM_LIBVTERM


