/***************************************************************
 * Name:      native-lib.cpp
 * Purpose:   handroid-vterm的JNI接口。
 * Author:    HYH (hyhsystem.cn)
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include <jni.h>

#include <atomic>
#include <cstring>
#include <chrono>
#include <mutex>
#include <thread>

#include "android_hgui_driver.h"
#include "app_main.h"

namespace
{

std::mutex g_app_mutex;
std::atomic<bool> g_app_running(false);
std::thread g_app_thread;
bool g_app_inited=false;

void app_update_loop(void)
{
    while(g_app_running.load())
    {
        {
            std::lock_guard<std::mutex> lock(g_app_mutex);
            app_gui_update();
            /*
             * C++层的本次操作完成后才提交到显示缓冲区，避免闪烁。
             */
            android_hgui_driver_present();
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
}

void app_stop(void)
{
    g_app_running.store(false);
    if(g_app_thread.joinable())
    {
        g_app_thread.join();
    }
}

} // namespace

extern "C"
JNIEXPORT void JNICALL
Java_cn_hyhsystem_hcppbox_handroidvterm_Native_setHomeDir(JNIEnv *env, jclass clazz, jstring path)
{
    (void)clazz;
    if(path==NULL)
    {
        app_gui_set_home_dir(NULL);
        return;
    }
    const char *utf8=env->GetStringUTFChars(path,NULL);
    if(utf8==NULL)
    {
        return;
    }
    app_gui_set_home_dir(utf8);
    env->ReleaseStringUTFChars(path,utf8);
}

extern "C"
JNIEXPORT void JNICALL
Java_cn_hyhsystem_hcppbox_handroidvterm_Native_setToolsDir(JNIEnv *env, jclass clazz, jstring path)
{
    (void)clazz;
    if(path==NULL)
    {
        app_gui_set_tools_dir(NULL);
        return;
    }
    const char *utf8=env->GetStringUTFChars(path,NULL);
    if(utf8==NULL)
    {
        return;
    }
    app_gui_set_tools_dir(utf8);
    env->ReleaseStringUTFChars(path,utf8);
}

extern "C"
JNIEXPORT void JNICALL
Java_cn_hyhsystem_hcppbox_handroidvterm_Native_init(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    std::lock_guard<std::mutex> lock(g_app_mutex);
    if(g_app_inited)
    {
        return;
    }
    android_hgui_driver_register();
    if(!app_gui_init())
    {
        return;
    }
    android_hgui_driver_present();
    g_app_inited=true;
    g_app_running.store(true);
    g_app_thread=std::thread(app_update_loop);
}

extern "C"
JNIEXPORT void JNICALL
Java_cn_hyhsystem_hcppbox_handroidvterm_Native_deinit(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    app_stop();
    std::lock_guard<std::mutex> lock(g_app_mutex);
    if(g_app_inited)
    {
        app_gui_deinit();
        g_app_inited=false;
    }
}

extern "C"
JNIEXPORT jint JNICALL
Java_cn_hyhsystem_hcppbox_handroidvterm_Native_getWidth(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    return android_hgui_driver_width();
}

extern "C"
JNIEXPORT jint JNICALL
Java_cn_hyhsystem_hcppbox_handroidvterm_Native_getHeight(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    return android_hgui_driver_height();
}

extern "C"
JNIEXPORT jlong JNICALL
Java_cn_hyhsystem_hcppbox_handroidvterm_Native_getFrameId(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    return (jlong)android_hgui_driver_frame_id();
}

extern "C"
JNIEXPORT jint JNICALL
Java_cn_hyhsystem_hcppbox_handroidvterm_Native_copyFrame(JNIEnv *env, jclass clazz, jintArray pixels)
{
    (void)clazz;
    if(pixels==NULL)
    {
        return 0;
    }
    jsize length=env->GetArrayLength(pixels);
    if(length<=0)
    {
        return 0;
    }
    void *buffer=env->GetPrimitiveArrayCritical(pixels,NULL);
    if(buffer==NULL)
    {
        return 0;
    }
    size_t copied=android_hgui_driver_copy_frame((uint32_t *)buffer,(size_t)length);
    env->ReleasePrimitiveArrayCritical(pixels,buffer,0);
    return (jint)copied;
}

extern "C"
JNIEXPORT void JNICALL
Java_cn_hyhsystem_hcppbox_handroidvterm_Native_setViewSize(JNIEnv *env, jclass clazz, jint width, jint height)
{
    (void)env;
    (void)clazz;
    app_gui_set_view_size((int)width,(int)height);
}

extern "C"
JNIEXPORT void JNICALL
Java_cn_hyhsystem_hcppbox_handroidvterm_Native_keyboardText(JNIEnv *env, jclass clazz, jstring text)
{
    (void)clazz;
    if(text==NULL)
    {
        return;
    }
    const char *utf8=env->GetStringUTFChars(text,NULL);
    if(utf8==NULL)
    {
        return;
    }
    app_gui_keyboard_text(utf8,strlen(utf8));
    env->ReleaseStringUTFChars(text,utf8);
}

extern "C"
JNIEXPORT void JNICALL
Java_cn_hyhsystem_hcppbox_handroidvterm_Native_keyboardKey(JNIEnv *env, jclass clazz, jint key, jint mods)
{
    (void)env;
    (void)clazz;
    app_gui_keyboard_key((int)key,(int)mods);
}

extern "C"
JNIEXPORT void JNICALL
Java_cn_hyhsystem_hcppbox_handroidvterm_Native_keyboardUnicode(JNIEnv *env, jclass clazz, jint code_point, jint mods)
{
    (void)env;
    (void)clazz;
    app_gui_keyboard_unicode((int)code_point,(int)mods);
}
