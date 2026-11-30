package cn.hyhsystem.hcppbox.handroidvterm;

import android.content.res.ColorStateList;
import android.os.Bundle;
import android.view.View;
import android.view.WindowManager;
import android.view.inputmethod.InputMethodManager;

import androidx.appcompat.app.AppCompatActivity;

public class MainActivity extends AppCompatActivity {

    private TerminalInputView terminalInput;
    private ScreenCanvasView screenCanvas;
    private View ctrlButton;
    private View altButton;
    private View shiftButton;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        Native.setHomeDir(getFilesDir().getAbsolutePath());
        String toolsDir = ToolsExtractor.extractTools(this);
        Native.setToolsDir(toolsDir);
        Native.init();

        getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN
                | WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);

        setContentView(R.layout.activity_main);

        screenCanvas = findViewById(R.id.screen_canvas);
        terminalInput = findViewById(R.id.terminal_input);
        ctrlButton = findViewById(R.id.button_ctrl);
        altButton = findViewById(R.id.button_alt);
        shiftButton = findViewById(R.id.button_shift);

        findViewById(R.id.button_exit).setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                finish();
            }
        });

        bindModButton(ctrlButton, Native.MOD_CTRL);
        bindModButton(altButton, Native.MOD_ALT);
        bindModButton(shiftButton, Native.MOD_SHIFT);
        terminalInput.setOnModsChangedListener(new Runnable() {
            @Override
            public void run() {
                updateModButtons();
            }
        });
        updateModButtons();

        screenCanvas.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                showSoftKeyboard();
            }
        });

        //先获得焦点但隐藏软键盘，以便硬件键盘可以直接输入
        terminalInput.requestFocus();
    }

    private void bindModButton(View button, final int mod) {
        if (button == null) {
            return;
        }
        button.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                terminalInput.toggleMod(mod);
            }
        });
    }

    private void updateModButtons() {
        if (terminalInput == null) {
            return;
        }
        int mods = terminalInput.getPendingMods();
        setModButtonState(ctrlButton, (mods & Native.MOD_CTRL) != 0);
        setModButtonState(altButton, (mods & Native.MOD_ALT) != 0);
        setModButtonState(shiftButton, (mods & Native.MOD_SHIFT) != 0);
    }

    private void setModButtonState(View button, boolean active) {
        if (button == null) {
            return;
        }
        int color = active ? 0xFF2E7D32 : 0xFF555555;
        button.setBackgroundTintList(ColorStateList.valueOf(color));
    }

    private void showSoftKeyboard() {
        if (terminalInput == null) {
            return;
        }
        terminalInput.requestFocus();
        terminalInput.post(new Runnable() {
            @Override
            public void run() {
                InputMethodManager imm = (InputMethodManager) getSystemService(INPUT_METHOD_SERVICE);
                if (imm != null) {
                    imm.showSoftInput(terminalInput, InputMethodManager.SHOW_IMPLICIT);
                }
            }
        });
    }

    @Override
    protected void onDestroy() {
        InputMethodManager imm = (InputMethodManager) getSystemService(INPUT_METHOD_SERVICE);
        if (imm != null && terminalInput != null) {
            imm.hideSoftInputFromWindow(terminalInput.getWindowToken(), 0);
        }
        Native.deinit();
        super.onDestroy();
    }
}
