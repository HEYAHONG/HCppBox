package cn.hyhsystem.hcppbox.handroidvterm;

import android.os.Bundle;
import android.view.View;
import android.view.WindowManager;
import android.view.inputmethod.InputMethodManager;

import androidx.appcompat.app.AppCompatActivity;

public class MainActivity extends AppCompatActivity {

    private TerminalInputView terminalInput;
    private ScreenCanvasView screenCanvas;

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
        findViewById(R.id.button_exit).setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                finish();
            }
        });

        screenCanvas.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                showSoftKeyboard();
            }
        });

        //先获得焦点但隐藏软键盘，以便硬件键盘可以直接输入
        terminalInput.requestFocus();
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
