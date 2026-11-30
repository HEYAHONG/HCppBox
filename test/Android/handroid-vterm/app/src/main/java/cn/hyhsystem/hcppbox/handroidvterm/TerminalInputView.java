package cn.hyhsystem.hcppbox.handroidvterm;

import android.content.Context;
import android.graphics.Color;
import android.graphics.Rect;
import android.util.AttributeSet;
import android.view.KeyEvent;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputConnectionWrapper;

import androidx.appcompat.widget.AppCompatEditText;

/**
 * 终端输入框。本身不显示内容，只用于接收软键盘与硬件键盘输入并转发给native层。
 */
public class TerminalInputView extends AppCompatEditText {

    /** 待发送的粘滞修饰键，见Native.MOD_* */
    private int pendingMods = Native.MOD_NONE;
    private Runnable stateChanged = null;

    public TerminalInputView(Context context) {
        super(context);
        init();
    }

    public TerminalInputView(Context context, AttributeSet attrs) {
        super(context, attrs);
        init();
    }

    public TerminalInputView(Context context, AttributeSet attrs, int defStyleAttr) {
        super(context, attrs, defStyleAttr);
        init();
    }

    private void init() {
        setBackgroundColor(Color.TRANSPARENT);
        setTextColor(Color.TRANSPARENT);
        setCursorVisible(false);
        setSingleLine(false);
        setHorizontallyScrolling(false);
        setInputType(android.text.InputType.TYPE_CLASS_TEXT
                | android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
                | android.text.InputType.TYPE_TEXT_FLAG_MULTI_LINE
                | android.text.InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD);
        setImeOptions(EditorInfo.IME_FLAG_NO_EXTRACT_UI
                | EditorInfo.IME_FLAG_NO_FULLSCREEN
                | EditorInfo.IME_ACTION_NONE);
    }

    public int getPendingMods() {
        return pendingMods;
    }

    /** 切换一个修饰键的粘滞状态。 */
    public void toggleMod(int mod) {
        pendingMods ^= mod;
        notifyStateChanged();
    }

    public void clearMods() {
        if (pendingMods != Native.MOD_NONE) {
            pendingMods = Native.MOD_NONE;
            notifyStateChanged();
        }
    }

    public void setOnModsChangedListener(Runnable listener) {
        stateChanged = listener;
    }

    private void notifyStateChanged() {
        if (stateChanged != null) {
            post(stateChanged);
        }
    }

    /** 取走并清空待发送的修饰键。 */
    private int takeMods() {
        int mods = pendingMods;
        if (mods != Native.MOD_NONE) {
            pendingMods = Native.MOD_NONE;
            notifyStateChanged();
        }
        return mods;
    }

    private static int modifierState(KeyEvent event) {
        int mods = Native.MOD_NONE;
        if (event.isShiftPressed()) {
            mods |= Native.MOD_SHIFT;
        }
        if (event.isAltPressed()) {
            mods |= Native.MOD_ALT;
        }
        if (event.isCtrlPressed()) {
            mods |= Native.MOD_CTRL;
        }
        return mods;
    }

    private static int specialKey(int keyCode) {
        switch (keyCode) {
            case KeyEvent.KEYCODE_ENTER:
            case KeyEvent.KEYCODE_NUMPAD_ENTER:
            case KeyEvent.KEYCODE_DPAD_CENTER:
                return Native.KEY_ENTER;
            case KeyEvent.KEYCODE_TAB:
                return Native.KEY_TAB;
            case KeyEvent.KEYCODE_DEL:
                return Native.KEY_BACKSPACE;
            case KeyEvent.KEYCODE_FORWARD_DEL:
                return Native.KEY_DEL;
            case KeyEvent.KEYCODE_ESCAPE:
            case KeyEvent.KEYCODE_BACK:
                return Native.KEY_ESCAPE;
            case KeyEvent.KEYCODE_DPAD_UP:
                return Native.KEY_UP;
            case KeyEvent.KEYCODE_DPAD_DOWN:
                return Native.KEY_DOWN;
            case KeyEvent.KEYCODE_DPAD_LEFT:
                return Native.KEY_LEFT;
            case KeyEvent.KEYCODE_DPAD_RIGHT:
                return Native.KEY_RIGHT;
            case KeyEvent.KEYCODE_INSERT:
                return Native.KEY_INS;
            case KeyEvent.KEYCODE_MOVE_HOME:
                return Native.KEY_HOME;
            case KeyEvent.KEYCODE_MOVE_END:
                return Native.KEY_END;
            case KeyEvent.KEYCODE_PAGE_UP:
                return Native.KEY_PAGEUP;
            case KeyEvent.KEYCODE_PAGE_DOWN:
                return Native.KEY_PAGEDOWN;
            case KeyEvent.KEYCODE_F1:
                return Native.KEY_F1;
            case KeyEvent.KEYCODE_F2:
                return Native.KEY_F2;
            case KeyEvent.KEYCODE_F3:
                return Native.KEY_F3;
            case KeyEvent.KEYCODE_F4:
                return Native.KEY_F4;
            case KeyEvent.KEYCODE_F5:
                return Native.KEY_F5;
            case KeyEvent.KEYCODE_F6:
                return Native.KEY_F6;
            case KeyEvent.KEYCODE_F7:
                return Native.KEY_F7;
            case KeyEvent.KEYCODE_F8:
                return Native.KEY_F8;
            case KeyEvent.KEYCODE_F9:
                return Native.KEY_F9;
            case KeyEvent.KEYCODE_F10:
                return Native.KEY_F10;
            case KeyEvent.KEYCODE_F11:
                return Native.KEY_F11;
            case KeyEvent.KEYCODE_F12:
                return Native.KEY_F12;
            default:
                return -1;
        }
    }

    private boolean handleKeyEvent(KeyEvent event) {
        if (event.getAction() == KeyEvent.ACTION_UP) {
            return specialKey(event.getKeyCode()) >= 0;
        }
        if (event.getAction() != KeyEvent.ACTION_DOWN) {
            return false;
        }
        int mods = modifierState(event) | pendingMods;
        int key = specialKey(event.getKeyCode());
        if (key >= 0) {
            Native.keyboardKey(key, mods);
            takeMods();
            return true;
        }
        /*
         * 去掉CTRL修饰后再取基础字符，避免Ctrl+C被取成0x03而无法得到'c'。
         * SHIFT不传给libvterm，因为unicode本身已包含大小写。
         */
        int meta = event.getMetaState() & ~(KeyEvent.META_CTRL_ON
                | KeyEvent.META_CTRL_LEFT_ON | KeyEvent.META_CTRL_RIGHT_ON);
        int unicode = event.getUnicodeChar(meta);
        if (unicode == 0) {
            unicode = event.getUnicodeChar(0);
        }
        if (unicode == 0) {
            int keyCode = event.getKeyCode();
            if (keyCode >= KeyEvent.KEYCODE_A && keyCode <= KeyEvent.KEYCODE_Z) {
                unicode = 'a' + (keyCode - KeyEvent.KEYCODE_A);
            }
        }
        if (unicode >= 0x20 && unicode != 0x7F) {
            int sendMods = mods & ~Native.MOD_SHIFT;
            /*
             * libvterm的unichar接口会忽略SHIFT，Shift效果需要在这里完成。
             */
            if ((mods & Native.MOD_SHIFT) != 0) {
                unicode = Character.toUpperCase(unicode);
            }
            if (sendMods != Native.MOD_NONE) {
                Native.keyboardUnicode(unicode, sendMods);
            } else {
                Native.keyboardText(new String(Character.toChars(unicode)));
            }
            takeMods();
            return true;
        }
        return false;
    }

    private void sendText(CharSequence text) {
        if (text == null) {
            return;
        }
        String value = text.toString();
        if (value.isEmpty()) {
            return;
        }
        int mods = pendingMods;
        if (mods != Native.MOD_NONE) {
            int codePoint = value.codePointAt(0);
            if ((mods & Native.MOD_SHIFT) != 0) {
                /* libvterm的unichar接口会忽略SHIFT，Shift效果需要在这里完成。 */
                codePoint = Character.toUpperCase(codePoint);
            }
            /*
             * 多字符输入（如输入法一次提交）只把修饰键作用在第一个字符上。
             */
            Native.keyboardUnicode(codePoint, mods);
            takeMods();
            int consumed = Character.charCount(value.codePointAt(0));
            if (consumed < value.length()) {
                Native.keyboardText(value.substring(consumed));
            }
        } else {
            Native.keyboardText(value);
        }
    }

    private boolean isImeVisible() {
        Rect visibleFrame = new Rect();
        getRootView().getWindowVisibleDisplayFrame(visibleFrame);
        int screenHeight = getRootView().getHeight();
        return (screenHeight - visibleFrame.bottom) > screenHeight / 4;
    }

    @Override
    public boolean onKeyPreIme(int keyCode, KeyEvent event) {
        if (keyCode == KeyEvent.KEYCODE_BACK) {
            if (event.getAction() == KeyEvent.ACTION_DOWN) {
                /*
                 * 返回键作为ESC使用。软键盘显示时返回false，让系统同时隐藏软键盘；
                 * 软键盘未显示时返回true，避免返回键退出应用。
                 */
                Native.keyboardKey(Native.KEY_ESCAPE, modifierState(event));
            }
            return !isImeVisible();
        }
        return super.onKeyPreIme(keyCode, event);
    }

    @Override
    public boolean onKeyDown(int keyCode, KeyEvent event) {
        if (handleKeyEvent(event)) {
            return true;
        }
        return super.onKeyDown(keyCode, event);
    }

    @Override
    public boolean onKeyUp(int keyCode, KeyEvent event) {
        if (handleKeyEvent(event)) {
            return true;
        }
        return super.onKeyUp(keyCode, event);
    }

    @Override
    public InputConnection onCreateInputConnection(EditorInfo outAttrs) {
        InputConnection connection = super.onCreateInputConnection(outAttrs);
        outAttrs.inputType = android.text.InputType.TYPE_CLASS_TEXT
                | android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
                | android.text.InputType.TYPE_TEXT_FLAG_MULTI_LINE
                | android.text.InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD;
        outAttrs.imeOptions |= EditorInfo.IME_FLAG_NO_EXTRACT_UI
                | EditorInfo.IME_FLAG_NO_FULLSCREEN
                | EditorInfo.IME_ACTION_NONE;
        if (connection == null) {
            return null;
        }
        return new InputConnectionWrapper(connection, true) {
            private String composingText = "";

            @Override
            public boolean commitText(CharSequence text, int newCursorPosition) {
                String value = text == null ? "" : text.toString();
                if (!value.isEmpty()) {
                    if (value.startsWith(composingText)) {
                        sendText(value.substring(composingText.length()));
                    } else {
                        sendText(value);
                    }
                }
                composingText = "";
                return true;
            }

            @Override
            public boolean setComposingText(CharSequence text, int newCursorPosition) {
                String value = text == null ? "" : text.toString();
                /*
                 * 输入法正在组合文本。为了像终端一样即时回显，只发送新增的部分。
                 * 终端输入一般为英文，组合文本通常逐字符增长。
                 */
                if (value.startsWith(composingText)) {
                    sendText(value.substring(composingText.length()));
                } else {
                    int common = 0;
                    int max = Math.min(value.length(), composingText.length());
                    while (common < max && value.charAt(common) == composingText.charAt(common)) {
                        common++;
                    }
                    if (value.length() > common) {
                        sendText(value.substring(common));
                    }
                }
                composingText = value;
                return true;
            }

            @Override
            public boolean finishComposingText() {
                composingText = "";
                return true;
            }

            @Override
            public boolean deleteSurroundingText(int beforeLength, int afterLength) {
                composingText = "";
                clearMods();
                for (int i = 0; i < beforeLength; i++) {
                    Native.keyboardKey(Native.KEY_BACKSPACE, Native.MOD_NONE);
                }
                for (int i = 0; i < afterLength; i++) {
                    Native.keyboardKey(Native.KEY_DEL, Native.MOD_NONE);
                }
                return true;
            }

            @Override
            public boolean sendKeyEvent(KeyEvent event) {
                if (handleKeyEvent(event)) {
                    return true;
                }
                return super.sendKeyEvent(event);
            }
        };
    }
}
