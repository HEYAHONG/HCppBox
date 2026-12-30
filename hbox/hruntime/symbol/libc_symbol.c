#include "hbox.h"
#include "stdlib.h"
#include "stdio.h"
#include "string.h"
#include "setjmp.h"
#include "ctype.h"
#include "time.h"
#ifdef _MSC_VER
static const int hruntime_libc_symbol_is_msvc=1;
#endif // _MSC_VER
HDEFAULTS_ZI_ATTRIBUTE
static const hruntime_symbol_t hruntime_libc_symbol[]=
{
#ifdef _MSC_VER
    {hdefaults_str(hruntime_libc_symbol_is_msvc),(uintptr_t)&hruntime_libc_symbol_is_msvc},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(abort),(uintptr_t)&abort},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(clock),(uintptr_t)&clock},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(exit),(uintptr_t)&exit},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(fclose),(uintptr_t)&fclose},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(ferror),(uintptr_t)&ferror},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(fopen),(uintptr_t)&fopen},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(fputs),(uintptr_t)&fputs},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(fread),(uintptr_t)&fread},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(free),(uintptr_t)&free},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(fseek),(uintptr_t)&fseek},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(fwrite),(uintptr_t)&fwrite},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(getchar),(uintptr_t)&getchar},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(getenv),(uintptr_t)&getenv},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(malloc),(uintptr_t)&malloc},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(memchr),(uintptr_t)&memchr},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(memcmp),(uintptr_t)&memcmp},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(memcpy),(uintptr_t)&memcpy},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(memmove),(uintptr_t)&memmove},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(memset),(uintptr_t)&memset},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(putchar),(uintptr_t)&putchar},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(puts),(uintptr_t)&puts},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(snprintf),(uintptr_t)&snprintf},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(sprintf),(uintptr_t)&sprintf},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strcat),(uintptr_t)&strcat},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strchr),(uintptr_t)&strchr},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strcmp),(uintptr_t)&strcmp},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strcpy),(uintptr_t)&strcpy},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strcspn),(uintptr_t)&strcspn},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strerror),(uintptr_t)&strerror},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strftime),(uintptr_t)&strftime},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strlen),(uintptr_t)&strlen},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strncat),(uintptr_t)&strncat},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strncmp),(uintptr_t)&strncmp},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strncpy),(uintptr_t)&strncpy},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strrchr),(uintptr_t)&strrchr},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strstr),(uintptr_t)&strstr},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strtod),(uintptr_t)&strtod},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strtol),(uintptr_t)&strtol},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strtoul),(uintptr_t)&strtoul},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strtoull),(uintptr_t)&strtoull},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(time),(uintptr_t)&time},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(tolower),(uintptr_t)&tolower},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(toupper),(uintptr_t)&toupper},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(vfprintf),(uintptr_t)&vfprintf},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(vsnprintf),(uintptr_t)&vsnprintf},
#endif // _MSC_VER
};
