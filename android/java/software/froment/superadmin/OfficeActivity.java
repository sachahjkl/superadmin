package software.froment.superadmin;

import android.app.AlertDialog;
import android.app.NativeActivity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Intent;
import android.os.Build;
import android.os.Bundle;
import android.text.InputType;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;

import static java.nio.charset.StandardCharsets.UTF_8;

public final class OfficeActivity extends NativeActivity {
    static { System.loadLibrary("superadmin"); }

    private volatile Launcher.Launch launch;
    private OfficeConnection connection;
    private AlertDialog editor;
    private EditText recoverable;
    private boolean wantsMouse;

    private static native boolean take(long key, byte[][] fields, long[] numbers, int timeout);
    private static native void post(long key, byte[][] fields, long[] numbers);
    private static native void edited(long id, byte[] text);
    private static native void mouseCaptureLost();

    private void immersive(Window window) {
        View decor = window.getDecorView();
        if (Build.VERSION.SDK_INT >= 30) {
            // The window queues requests before Android attaches the decor view.
            WindowInsetsController controller = window.getInsetsController();
            if (controller != null) {
                controller.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                controller.hide(WindowInsets.Type.systemBars());
            }
            return;
        }
        int flags = View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_FULLSCREEN;
        if (window == getWindow()) flags |= View.SYSTEM_UI_FLAG_LAYOUT_STABLE |
            View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN;
        decor.setSystemUiVisibility(flags);
    }

    @Override protected void onCreate(Bundle state) {
        launch = Launcher.Launch.restore(Launcher.active, getIntent().getLongExtra(Launcher.LAUNCH_ID, -1));
        super.onCreate(state);
        if (launch == null) {
            startActivity(new Intent(this, Launcher.class)
                .addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP | Intent.FLAG_ACTIVITY_SINGLE_TOP));
            finish();
            return;
        }
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (Build.VERSION.SDK_INT >= 30) getWindow().setDecorFitsSystemWindows(false);
        immersive(getWindow());
        String recovery = launch.takeDraft();
        if (recovery != null) showRecovery(recovery, false);
    }

    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused) immersive(getWindow());
        if (wantsMouse) updateMouseCapture(focused);
    }

    @Override public void onPointerCaptureChanged(boolean captured) {
        if (!captured) mouseCaptureLost();
        else if (!wantsMouse || !hasWindowFocus()) getWindow().getDecorView().releasePointerCapture();
    }

    private void updateMouseCapture(boolean focused) {
        View decor = getWindow().getDecorView();
        if (wantsMouse && focused) decor.requestPointerCapture();
        else decor.releasePointerCapture();
    }

    private void desktopMouse(boolean capture) {
        runOnUiThread(() -> {
            if (isFinishing() || isDestroyed()) return;
            wantsMouse = capture;
            updateMouseCapture(hasWindowFocus());
        });
    }

    // The native activity thread invokes these methods.
    private boolean configured() {
        return launch != null;
    }

    private boolean training() {
        return launch.origin.isEmpty();
    }

    private void connect(long key) {
        Launcher.Launch current = launch;
        connection = new OfficeConnection(current.origin, current.password, new OfficeConnection.Mailbox() {
            @Override public void authenticated() {
                if (launch != current) return;
                Servers.save(getApplicationContext(), current.origin, current.password, current.remember, saved -> {
                    if (saved || launch != current || isFinishing() || isDestroyed()) return;
                    android.widget.Toast.makeText(OfficeActivity.this, "Could not save this sign-in.",
                            android.widget.Toast.LENGTH_LONG).show();
                });
            }
            @Override public void refused() {
                runOnUiThread(() -> {
                    if (isFinishing() || isDestroyed() || launch != current || Launcher.active != current) return;
                    if (recoverable != null && recoverable.length() > 0) {
                        showRecovery(recoverable.getText().toString(), true);
                    } else returnToSignIn();
                });
            }
            @Override public boolean take(byte[][] fields, long[] numbers, int timeout) {
                return OfficeActivity.take(key, fields, numbers, timeout);
            }
            @Override public void post(byte[][] fields, long[] numbers) {
                OfficeActivity.post(key, fields, numbers);
            }
        });
        connection.start();
    }

    private void disconnect() {
        if (connection != null) connection.close();
        connection = null;
    }
    private void enterTraining() {
        disconnect();
        Launcher.Launch previous = launch;
        launch = new Launcher.Launch(previous.id, "", "", false);
        runOnUiThread(() -> {
            if (Launcher.active == previous) Launcher.active = launch;
        });
    }

    private void showEditor(AlertDialog dialog, EditText draft) {
        if (editor != null) editor.dismiss();
        editor = dialog;
        recoverable = draft;
        dialog.setOnDismissListener(closed -> {
            if (editor != closed) return;
            editor = null;
            recoverable = null;
        });
        dialog.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        // Install the dialog decor before it takes focus and requests the keyboard.
        dialog.create();
        immersive(dialog.getWindow());
        dialog.show();
    }

    private void returnToSignIn() {
        if (Launcher.active == launch) Launcher.refused = launch.origin;
        finish();
    }

    // A new connection cannot prove that the original request is still current.
    private void showRecovery(String text, boolean refused) {
        EditText field = new Launcher.PrivateField(this);
        field.setKeyListener(null);
        field.setTextIsSelectable(true);
        field.setMaxLines(5);
        field.setText(text);
        AlertDialog dialog = new AlertDialog.Builder(this)
            .setTitle(refused ? "Sign-in failed · Unsent draft" : "Unsent draft")
            .setView(field).setCancelable(false).setPositiveButton(refused ? "Return to sign-in" : "Discard",
                (view, which) -> { if (refused) returnToSignIn(); }).create();
        showEditor(dialog, field);
    }

    private void closeEditor(AlertDialog dialog, EditText field) {
        if (editor != dialog || !dialog.isShowing()) return;
        recoverable = null;
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsets insets = field.getRootWindowInsets();
            WindowInsetsController controller = field.getWindowInsetsController();
            if (controller != null && insets != null && insets.isVisible(WindowInsets.Type.ime())) {
                // Leave control of the navigation bar with the window that opened the keyboard.
                dialog.getButton(AlertDialog.BUTTON_POSITIVE).setEnabled(false);
                dialog.getButton(AlertDialog.BUTTON_NEGATIVE).setEnabled(false);
                dialog.setCancelable(false);
                Runnable close = () -> {
                    field.setOnApplyWindowInsetsListener(null);
                    if (editor == dialog && dialog.isShowing()) dialog.dismiss();
                };
                field.setOnApplyWindowInsetsListener((view, current) -> {
                    if (!current.isVisible(WindowInsets.Type.ime())) {
                        view.removeCallbacks(close);
                        view.postOnAnimation(close);
                    }
                    return view.onApplyWindowInsets(current);
                });
                // A disconnected input method can disappear without reporting another inset.
                field.postDelayed(close, 1200);
                controller.hide(WindowInsets.Type.ime() | WindowInsets.Type.systemBars());
                return;
            }
        }
        dialog.dismiss();
    }

    private void edit(long id, byte[] value, byte[] hint, boolean multiline, long limit, boolean allowRecovery) {
        String text = new String(value, UTF_8);
        String label = new String(hint, UTF_8);
        runOnUiThread(() -> {
            if (isFinishing() || isDestroyed()) return;
            EditText field = new Launcher.PrivateField(this);
            field.setInputType(InputType.TYPE_CLASS_TEXT |
                (multiline ? InputType.TYPE_TEXT_FLAG_MULTI_LINE : InputType.TYPE_TEXT_VARIATION_NORMAL));
            field.setImeOptions(EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING);
            field.setMaxLines(multiline ? 4 : 1);
            field.setHint(label);
            field.setText(text);
            field.setSelection(text.length());
            AlertDialog dialog = new AlertDialog.Builder(this).setView(field)
                .setPositiveButton("Done", null)
                .setNegativeButton("Cancel", null).create();
            dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE |
                WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
            field.requestFocus();
            showEditor(dialog, allowRecovery ? field : null);
            dialog.setCanceledOnTouchOutside(false);
            dialog.getButton(AlertDialog.BUTTON_NEGATIVE).setOnClickListener(button -> closeEditor(dialog, field));
            // The default positive button dismisses the dialog even when validation fails.
            dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(button -> {
                if (editor != dialog || isFinishing() || isDestroyed()) return;
                byte[] result = field.getText().toString().getBytes(UTF_8);
                String warning = Launcher.PrivateField.byteWarning(result.length, limit);
                if (warning != null) {
                    field.setError(warning);
                    field.requestFocus();
                    return;
                }
                edited(id, result);
                closeEditor(dialog, field);
            });
        });
    }

    private void copy(byte[] text) {
        String value = new String(text, UTF_8);
        runOnUiThread(() -> {
            if (isFinishing() || isDestroyed()) return;
            ClipboardManager clipboard = getSystemService(ClipboardManager.class);
            clipboard.setPrimaryClip(ClipData.newPlainText("Superadmin", value));
        });
    }

    @Override protected void onDestroy() {
        if (wantsMouse) {
            wantsMouse = false;
            updateMouseCapture(false);
        }
        if (isFinishing()) {
            if (Launcher.active == launch) Launcher.active = null;
        } else if (recoverable != null && editor.isShowing() && recoverable.length() > 0) {
            launch.remember(recoverable.getText().toString());
        }
        if (editor != null) {
            editor.setOnDismissListener(null);
            editor.dismiss();
            editor = null;
        }
        super.onDestroy();
    }
}
