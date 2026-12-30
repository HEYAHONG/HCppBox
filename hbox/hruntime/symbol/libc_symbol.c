#include "hbox.h"
#include "stdlib.h"
#include "stdio.h"
#include "string.h"
#include "setjmp.h"
#include "ctype.h"
#include "time.h"
HDEFAULTS_ZI_ATTRIBUTE
static const hruntime_symbol_t hruntime_libc_symbol[]=
{
    {hdefaults_str(abort),(uintptr_t)&abort},
    {hdefaults_str(clock),(uintptr_t)&clock},
    {hdefaults_str(exit),(uintptr_t)&exit},
#ifndef _MSC_VER
    {hdefaults_str(fclose),(uintptr_t)&fclose},
#endif // _MSC_VER
    {hdefaults_str(ferror),(uintptr_t)&ferror},
    {hdefaults_str(fopen),(uintptr_t)&fopen},
    {hdefaults_str(fputs),(uintptr_t)&fputs},
#ifndef _MSC_VER
    {hdefaults_str(fread),(uintptr_t)&fread},
#endif // _MSC_VER
    {hdefaults_str(free),(uintptr_t)&free},
#ifndef _MSC_VER
    {hdefaults_str(fseek),(uintptr_t)&fseek},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(fwrite),(uintptr_t)&fwrite},
#endif // _MSC_VER
    {hdefaults_str(getchar),(uintptr_t)&getchar},
    {hdefaults_str(getenv),(uintptr_t)&getenv},
    {hdefaults_str(malloc),(uintptr_t)&malloc},
#ifndef _MSC_VER
    {hdefaults_str(memchr),(uintptr_t)&memchr},
#endif // _MSC_VER
    {hdefaults_str(memcmp),(uintptr_t)&memcmp},
    {hdefaults_str(memcpy),(uintptr_t)&memcpy},
    {hdefaults_str(memmove),(uintptr_t)&memmove},
    {hdefaults_str(memset),(uintptr_t)&memset},
    {hdefaults_str(putchar),(uintptr_t)&putchar},
    {hdefaults_str(puts),(uintptr_t)&puts},
#ifndef _MSC_VER
    {hdefaults_str(snprintf),(uintptr_t)&snprintf},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(sprintf),(uintptr_t)&sprintf},
#endif // _MSC_VER
    {hdefaults_str(strcat),(uintptr_t)&strcat},
#ifndef _MSC_VER
    {hdefaults_str(strchr),(uintptr_t)&strchr},
#endif // _MSC_VER
    {hdefaults_str(strcmp),(uintptr_t)&strcmp},
    {hdefaults_str(strcpy),(uintptr_t)&strcpy},
    {hdefaults_str(strcspn),(uintptr_t)&strcspn},
    {hdefaults_str(strerror),(uintptr_t)&strerror},
    {hdefaults_str(strftime),(uintptr_t)&strftime},
    {hdefaults_str(strlen),(uintptr_t)&strlen},
    {hdefaults_str(strncat),(uintptr_t)&strncat},
    {hdefaults_str(strncmp),(uintptr_t)&strncmp},
    {hdefaults_str(strncpy),(uintptr_t)&strncpy},
#ifndef _MSC_VER
    {hdefaults_str(strrchr),(uintptr_t)&strrchr},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(strstr),(uintptr_t)&strstr},
#endif // _MSC_VER
    {hdefaults_str(strtod),(uintptr_t)&strtod},
    {hdefaults_str(strtol),(uintptr_t)&strtol},
    {hdefaults_str(strtoul),(uintptr_t)&strtoul},
    {hdefaults_str(strtoull),(uintptr_t)&strtoull},
#ifndef _MSC_VER
    {hdefaults_str(time),(uintptr_t)&time},
#endif // _MSC_VER
    {hdefaults_str(tolower),(uintptr_t)&tolower},
    {hdefaults_str(toupper),(uintptr_t)&toupper},
#ifndef _MSC_VER
    {hdefaults_str(vfprintf),(uintptr_t)&vfprintf},
#endif // _MSC_VER
#ifndef _MSC_VER
    {hdefaults_str(vsnprintf),(uintptr_t)&vsnprintf},
#endif // _MSC_VER
};
