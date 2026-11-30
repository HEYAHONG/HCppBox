package cn.hyhsystem.hcppbox.handroidvterm;

/**
 * 与native层交互的接口。
 */
public final class Native {

    static {
        System.loadLibrary("handroid_vterm");
    }

    /*
     * hlibvterm按键值，与hlibvterm_key_t保持一致。
     */
    public static final int KEY_ENTER = 1;
    public static final int KEY_TAB = 2;
    public static final int KEY_BACKSPACE = 3;
    public static final int KEY_ESCAPE = 4;
    public static final int KEY_UP = 5;
    public static final int KEY_DOWN = 6;
    public static final int KEY_LEFT = 7;
    public static final int KEY_RIGHT = 8;
    public static final int KEY_INS = 9;
    public static final int KEY_DEL = 10;
    public static final int KEY_HOME = 11;
    public static final int KEY_END = 12;
    public static final int KEY_PAGEUP = 13;
    public static final int KEY_PAGEDOWN = 14;
    public static final int KEY_F1 = 256 + 1;
    public static final int KEY_F2 = 256 + 2;
    public static final int KEY_F3 = 256 + 3;
    public static final int KEY_F4 = 256 + 4;
    public static final int KEY_F5 = 256 + 5;
    public static final int KEY_F6 = 256 + 6;
    public static final int KEY_F7 = 256 + 7;
    public static final int KEY_F8 = 256 + 8;
    public static final int KEY_F9 = 256 + 9;
    public static final int KEY_F10 = 256 + 10;
    public static final int KEY_F11 = 256 + 11;
    public static final int KEY_F12 = 256 + 12;

    public static final int MOD_NONE = 0;
    public static final int MOD_SHIFT = 0x01;
    public static final int MOD_ALT = 0x02;
    public static final int MOD_CTRL = 0x04;

    private Native() {
    }

    public static native void setHomeDir(String path);

    public static native void setToolsDir(String path);

    public static native void init();

    public static native void deinit();

    public static native int getWidth();

    public static native int getHeight();

    public static native long getFrameId();

    /**
     * 拷贝当前帧缓冲区（ARGB8888）。
     *
     * @param pixels 目标数组
     * @return 实际拷贝的像素数
     */
    public static native int copyFrame(int[] pixels);

    /**
     * 设置画布大小，native层会根据该大小自动调整终端行列。
     */
    public static native void setViewSize(int width, int height);

    /**
     * 输入文本。
     */
    public static native void keyboardText(String text);

    /**
     * 输入带修饰键的Unicode字符。
     *
     * @param codePoint Unicode码点
     * @param mods      修饰键
     */
    public static native void keyboardUnicode(int codePoint, int mods);

    /**
     * 输入按键。
     *
     * @param key  hlibvterm按键值
     * @param mods 修饰键
     */
    public static native void keyboardKey(int key, int mods);
}
