/*
 * Windows下使用SDL1时，SDL库会提供WinMain并调用SDL_main。
 * 当工具本身保留标准main（例如HCPPGui.h取消main宏重定义）时，
 * 需要在公共库中提供一个空的SDL_main以满足链接。
 *
 * 除HAVE_SDL/HCPPGUI_HAVE_SDL外，若命令行传入-Dmain=SDL_main
 * （SDL1在Windows下常见的编译选项），也视为使用SDL1。
 */
#if (defined(_WIN32) || defined(__WIN32__) || defined(__WIN32) || defined(WIN32) || defined(HDEFAULTS_OS_WINDOWS)) && \
    (defined(HAVE_SDL) || defined(HCPPGUI_HAVE_SDL) || defined(main))
#ifdef main
#undef main
#endif // main

int SDL_main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    return 0;
}
#endif
