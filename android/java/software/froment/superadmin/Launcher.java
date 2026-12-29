package software.froment.superadmin;

import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.content.res.ColorStateList;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.BitmapShader;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Matrix;
import android.graphics.Paint;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.graphics.drawable.BitmapDrawable;
import android.graphics.drawable.ClipDrawable;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.LayerDrawable;
import android.graphics.drawable.StateListDrawable;
import android.os.Bundle;
import android.os.SystemClock;
import android.text.Editable;
import android.text.InputType;
import android.text.TextWatcher;
import android.view.ActionMode;
import android.view.Gravity;
import android.view.Menu;
import android.view.MenuItem;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.view.inputmethod.EditorInfo;
import android.widget.BaseAdapter;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ListView;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.IOException;
import java.io.InputStream;
import java.util.List;

public final class Launcher extends Activity {
    // The activity handoff stays in this process. Android persists intents across process death.
    static final String LAUNCH_ID = "software.froment.superadmin.LAUNCH_ID";
    static final class Launch {
        final long id;
        final String origin, password;
        final boolean remember;
        private String recovery;

        Launch(long id, String origin, String password, boolean remember) {
            this.id = id;
            this.origin = origin;
            this.password = password;
            this.remember = remember;
        }

        static Launch restore(Launch active, long id) {
            return active != null && active.id == id ? active : null;
        }

        void remember(String draft) {
            recovery = draft;
        }

        String takeDraft() {
            String text = recovery;
            recovery = null;
            return text;
        }
    }

    // Only the UI thread changes the active launch. A stale activity cannot claim a later launch.
    static Launch active;
    static String refused;
    private boolean launching;

    static final class PrivateField extends EditText implements ActionMode.Callback {
        PrivateField(Activity owner) {
            super(owner);
            setSaveEnabled(false);
            setImportantForAutofill(View.IMPORTANT_FOR_AUTOFILL_NO);
            if (android.os.Build.VERSION.SDK_INT >= 29)
                setImportantForContentCapture(View.IMPORTANT_FOR_CONTENT_CAPTURE_NO);
            setTextClassifier(android.view.textclassifier.TextClassifier.NO_OP);
            setCustomSelectionActionModeCallback(this);
            setCustomInsertionActionModeCallback(this);
        }

        static String byteWarning(int bytes, long limit) {
            return bytes > limit ? bytes + " UTF-8 bytes. The limit is " + limit + " bytes." : null;
        }

        // Android can add third-party text actions each time it prepares the menu.
        @Override public boolean onPrepareActionMode(ActionMode mode, Menu menu) {
            boolean changed = false;
            for (int i = menu.size() - 1; i >= 0; --i) {
                MenuItem item = menu.getItem(i);
                int id = item.getItemId();
                if (item.isVisible() && (exportsText(id) || item.getIntent() != null)) {
                    item.setVisible(false);
                    changed = true;
                }
            }
            return changed;
        }

        @Override public boolean onCreateActionMode(ActionMode mode, Menu menu) {
            onPrepareActionMode(mode, menu);
            return true;
        }

        @Override public boolean onActionItemClicked(ActionMode mode, MenuItem item) { return false; }
        @Override public void onDestroyActionMode(ActionMode mode) {}

        private static boolean exportsText(int id) {
            return id == android.R.id.copy || id == android.R.id.cut || id == android.R.id.shareText;
        }

        @Override public boolean onTextContextMenuItem(int id) {
            return !exportsText(id) && super.onTextContextMenuItem(id);
        }
    }

    private static final int PAPER = 0xfffafafa, INK = 0xff191a1c;
    private static final Typeface BOLD = Typeface.create("sans-serif-condensed", Typeface.BOLD);
    private Panorama scene;
    private LinearLayout choices, history;
    private ScrollView menu, editor;
    private boolean narrow;
    private boolean lastRemember = true;
    private EditText server, password;
    private CheckBox remember;
    private TextView message;
    private Button forget;
    private String selected;
    private int request;
    private boolean resumed;
    private Updater updater;

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    private final class Panorama extends View {
        final Paint image = new Paint(Paint.FILTER_BITMAP_FLAG);
        final Paint shade = new Paint();
        final Matrix transform = new Matrix();
        Bitmap office;

        Panorama() { super(Launcher.this); }

        @Override protected void onSizeChanged(int w, int h, int oldWidth, int oldHeight) {
            shade.setShader(new LinearGradient(0, 0, w, 0, 0xc4090a0d, 0x19090a0d, Shader.TileMode.CLAMP));
        }

        @Override protected void onDraw(Canvas canvas) {
            if (office == null) return;
            float scale = Math.max((float)getHeight() / office.getHeight(), (float)getWidth() / office.getWidth());
            float turn = (SystemClock.uptimeMillis() % 95000L) / 95000f;
            transform.setScale(scale, scale);
            transform.postTranslate(-turn * scale * office.getWidth(), (getHeight() - scale * office.getHeight()) / 2);
            image.getShader().setLocalMatrix(transform);
            canvas.drawPaint(image);
            canvas.drawPaint(shade);
            if (resumed) postInvalidateOnAnimation();
        }
    }

    private Bitmap asset(String name) {
        try (InputStream stream = getAssets().open("office/" + name)) {
            return BitmapFactory.decodeStream(stream);
        } catch (IOException missing) {
            return null;
        }
    }

    private String installedVersion() {
        try {
            return "v" + getPackageManager().getPackageInfo(getPackageName(), 0).versionName;
        } catch (PackageManager.NameNotFoundException missing) {
            return "";
        }
    }

    private void artwork(ImageView brand, Button connect, Button training, TextView version) {
        new Thread(() -> {
            String installed = installedVersion();
            Bitmap panorama = asset("panorama.jpg");
            Bitmap logo = asset("neon.png");
            Drawable mark = logo == null ? getApplicationInfo().loadIcon(getPackageManager()) : null;
            Bitmap atlas = asset("actions.png");
            int cell = atlas == null ? 0 : atlas.getWidth() / 6;
            // Dispatch and Tools are the first two cells in native/icons.hpp.
            Bitmap dispatch = cell == 0 ? null : Bitmap.createBitmap(atlas, 0, 0, cell, cell);
            Bitmap tools = cell == 0 ? null : Bitmap.createBitmap(atlas, cell, 0, cell, cell);
            runOnUiThread(() -> {
                if (isDestroyed() || isFinishing()) return;
                if (panorama != null) {
                    scene.office = panorama;
                    scene.image.setShader(new BitmapShader(panorama, Shader.TileMode.REPEAT, Shader.TileMode.CLAMP));
                    scene.invalidate();
                }
                if (logo != null) brand.setImageBitmap(logo);
                else brand.setImageDrawable(mark);
                version.setText(installed);
                icon(connect, dispatch);
                icon(training, tools);
            });
        }, "Launcher artwork").start();
    }

    private void icon(Button button, Bitmap image) {
        if (image == null) return;
        BitmapDrawable icon = new BitmapDrawable(getResources(), image);
        int size = dp(narrow ? 24 : 36);
        icon.setBounds(0, 0, size, size);
        button.setCompoundDrawables(icon, null, null, null);
        button.setCompoundDrawablePadding(dp(narrow ? 4 : 9));
    }

    private TextView title() {
        TextView word = new TextView(this) {
            @Override protected void onDraw(Canvas canvas) {
                Paint paint = getPaint();
                float size = getTextSize();
                float baseline = getBaseline();
                paint.setColor(0xff38393c);
                paint.setShadowLayer(size * .12f, 0, size * .05f, 0xdd000000);
                canvas.drawText("SUPERADMIN", 0, baseline + size * .06f, paint);
                paint.clearShadowLayer();
                paint.setColor(0xff848589);
                canvas.drawText("SUPERADMIN", 0, baseline + size * .038f, paint);
                paint.setColor(0xffbabbbd);
                canvas.drawText("SUPERADMIN", 0, baseline + size * .018f, paint);
                super.onDraw(canvas);
            }
        };
        word.setText("SUPERADMIN");
        word.setTextColor(0xffffffff);
        word.setTypeface(Typeface.create("sans-serif-black", Typeface.NORMAL));
        word.setTextScaleX(.81f);
        word.setLetterSpacing(-.025f);
        word.setSingleLine();
        word.setHorizontallyScrolling(false);
        word.setAutoSizeTextTypeUniformWithConfiguration(16, 86, 1, android.util.TypedValue.COMPLEX_UNIT_DIP);
        return word;
    }

    private GradientDrawable finish(boolean inset, int top, int bottom) {
        GradientDrawable face = new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM, new int[]{top, bottom});
        face.setStroke(1, inset ? 0xff101113 : 0xff929397);
        return face;
    }

    private LayerDrawable surface(boolean inset, int top, int bottom) {
        GradientDrawable edge = new GradientDrawable();
        edge.setColor(inset ? 0xff68696d : 0xff101113);
        LayerDrawable layers = new LayerDrawable(new Drawable[]{edge, finish(inset, top, bottom)});
        layers.setLayerInset(1, 1, 1, 2, 2);
        return layers;
    }

    private LinearLayout column() {
        LinearLayout group = new LinearLayout(this);
        group.setOrientation(LinearLayout.VERTICAL);
        return group;
    }

    private TextView caption(int size) {
        TextView text = new TextView(this);
        text.setTextColor(PAPER);
        text.setTextSize(size);
        text.setShadowLayer(dp(3), 0, dp(1), 0xff000000);
        return text;
    }

    private Button button(String text, View.OnClickListener click) {
        Button button = new Button(this);
        button.setStateListAnimator(null);
        button.setBackgroundTintList(null);
        StateListDrawable states = new StateListDrawable();
        states.addState(new int[]{android.R.attr.state_pressed}, surface(true, 0xff191a1c, 0xff37383b));
        states.addState(new int[]{android.R.attr.state_focused}, surface(false, 0xff707176, 0xff535459));
        states.addState(new int[0], surface(false, 0xff505155, 0xff393a3e));
        button.setBackground(states);
        button.setPadding(dp(10), 0, dp(10), 0);
        button.setMinWidth(0);
        button.setAllCaps(false);
        button.setTextColor(PAPER);
        button.setTextSize(narrow ? 16 : 18);
        button.setTypeface(BOLD);
        button.setShadowLayer(2, 0, 2, 0xcc000000);
        button.setText(text);
        button.setOnClickListener(click);
        return button;
    }

    private EditText field(String hint, boolean secret) {
        EditText text = new PrivateField(this);
        text.setInputType(InputType.TYPE_CLASS_TEXT | (secret ?
                InputType.TYPE_TEXT_VARIATION_PASSWORD : InputType.TYPE_TEXT_VARIATION_URI));
        text.setSingleLine();
        text.setTextSize(16);
        text.setTextColor(PAPER);
        text.setHintTextColor(0xffbcbec2);
        text.setHint(hint);
        text.setBackgroundTintList(null);
        text.setBackground(surface(true, 0xff141517, 0xff242528));
        text.setPadding(dp(10), 0, dp(10), 0);
        text.setImeOptions(EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING | EditorInfo.IME_FLAG_NO_EXTRACT_UI |
                (secret ? EditorInfo.IME_ACTION_DONE : EditorInfo.IME_ACTION_NEXT));
        return text;
    }

    private void add(LinearLayout parent, View child, int height, int gap) {
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(-1, dp(height));
        params.topMargin = dp(gap);
        parent.addView(child, params);
    }

    private Updater buildUpdater(Bundle state, boolean beside) {
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(beside ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
        row.setGravity(Gravity.TOP);
        Button action = button("Update", null);
        action.setTextSize(15);
        TextView status = caption(14);
        status.setTypeface(BOLD);
        status.setMinLines(2);
        status.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        TextView amount = caption(12);
        amount.setMinLines(beside ? 2 : 1);

        ProgressBar progress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        GradientDrawable track = finish(true, 0xff191a1c, 0xff222326);
        GradientDrawable fill = finish(false, 0xff91d5b9, 0xff65b899);
        track.setCornerRadius(dp(3));
        fill.setCornerRadius(dp(3));
        LayerDrawable meter = new LayerDrawable(new Drawable[]{track,
                new ClipDrawable(fill, Gravity.START, ClipDrawable.HORIZONTAL)});
        meter.setId(0, android.R.id.background);
        meter.setId(1, android.R.id.progress);
        progress.setProgressDrawable(meter);
        progress.setMax(100);
        progress.setContentDescription("Update download progress");

        LinearLayout details = column();
        details.addView(status);
        add(details, progress, 7, 3);
        details.addView(amount);
        if (beside) {
            row.addView(action, new LinearLayout.LayoutParams(0, dp(48), .43f));
            LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(0, -2, .57f);
            params.setMarginStart(dp(8));
            row.addView(details, params);
        } else {
            add(row, action, 48, 0);
            row.addView(details, -1, -2);
        }
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(-1, -2);
        params.topMargin = dp(6);
        choices.addView(row, params);
        return new Updater(this, row, action, status, progress, amount, state);
    }

    private void buildEditor() {
        editor = new ScrollView(this);
        LinearLayout form = column();
        form.setBackground(surface(false, 0xf237383b, 0xf2232426));
        form.setPadding(dp(8), dp(8), dp(8), dp(8));
        form.setElevation(dp(6));
        editor.addView(form);
        message = new TextView(this);
        message.setTextColor(PAPER);
        message.setTextSize(16);
        message.setTypeface(BOLD);
        message.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        form.addView(message);
        server = field("http://server:4096", false);
        password = field("Password (optional)", true);
        add(form, server, 48, 5);
        add(form, password, 48, 5);
        server.addTextChangedListener(new TextWatcher() {
            @Override public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
            @Override public void onTextChanged(CharSequence s, int start, int before, int count) {
                password.setText("");
                forget.setVisibility(s.toString().equals(selected) ? View.VISIBLE : View.GONE);
            }
            @Override public void afterTextChanged(Editable s) {}
        });
        password.setOnEditorActionListener((view, action, event) -> {
            if (action != EditorInfo.IME_ACTION_DONE) return false;
            submit();
            return true;
        });
        remember = new CheckBox(this);
        remember.setText("Remember password");
        remember.setTextColor(PAPER);
        remember.setTextSize(16);
        remember.setButtonTintList(ColorStateList.valueOf(PAPER));
        remember.setSaveEnabled(false);
        add(form, remember, 48, 0);
        LinearLayout buttons = new LinearLayout(this);
        buttons.addView(button("Back", v -> home()), new LinearLayout.LayoutParams(0, -1, 1));
        forget = button("Forget", v -> forget());
        buttons.addView(forget, new LinearLayout.LayoutParams(0, -1, 1.15f));
        buttons.addView(button("Connect", v -> submit()), new LinearLayout.LayoutParams(0, -1, 1.35f));
        add(form, buttons, 50, 0);
        editor.setVisibility(View.GONE);
    }

    private void edit(String address, boolean save, String notice) {
        updater.cancel();
        ++request;
        selected = address;
        if (narrow) menu.setVisibility(View.GONE);
        choices.setVisibility(View.GONE);
        history.setVisibility(View.GONE);
        editor.setVisibility(View.VISIBLE);
        message.setText(notice);
        server.setText(address);
        server.setError(null);
        password.setText("");
        remember.setChecked(save);
        forget.setEnabled(true);
        editor.scrollTo(0, 0);
    }

    private void submit() {
        String origin = OfficeConnection.origin(server.getText().toString().trim());
        if (origin.isEmpty()) {
            server.setError("Enter an HTTP or HTTPS server address.");
            server.requestFocus();
            return;
        }
        launch(origin, password.getText().toString(), remember.isChecked());
    }

    private void launch(String origin, String secret, boolean save) {
        if (!resumed || launching) return;
        updater.cancel();
        ++request;
        launching = true;
        lastRemember = save;
        active = new Launch(SystemClock.elapsedRealtimeNanos(), origin, secret, save);
        password.setText("");
        startActivity(new Intent(this, OfficeActivity.class).putExtra(LAUNCH_ID, active.id));
    }

    private boolean current(int ticket) {
        return resumed && request == ticket && !launching && !isFinishing() && !isDestroyed();
    }

    private void open(Servers.Entry entry) {
        updater.cancel();
        if (!entry.saved) {
            edit(entry.origin, false, "OpenCode server");
            return;
        }
        int ticket = ++request;
        Servers.open(this, entry.origin, secret -> {
            if (!current(ticket)) return;
            if (secret == null) edit(entry.origin, true, "Saved password unavailable. Enter it again.");
            else launch(entry.origin, secret, true);
        });
    }

    private void forget() {
        int ticket = ++request;
        forget.setEnabled(false);
        Servers.forget(this, selected, removed -> {
            if (!current(ticket)) return;
            if (removed) home();
            else {
                forget.setEnabled(true);
                message.setText("Cannot remove this server. Try again.");
            }
        });
    }

    private final class Recent extends BaseAdapter {
        final List<Servers.Entry> entries;
        Recent(List<Servers.Entry> entries) { this.entries = entries; }
        @Override public int getCount() { return entries.size(); }
        @Override public Servers.Entry getItem(int position) { return entries.get(position); }
        @Override public long getItemId(int position) { return position; }

        @Override public View getView(int position, View recycled, ViewGroup parent) {
            LinearLayout row = (LinearLayout)recycled;
            if (row == null) {
                row = new LinearLayout(Launcher.this);
                Button address = button("", null);
                address.setTextSize(16);
                address.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
                address.setSingleLine();
                address.setEllipsize(android.text.TextUtils.TruncateAt.MIDDLE);
                row.addView(address, new LinearLayout.LayoutParams(0, dp(54), 1));
                row.addView(button("Edit", null), dp(60), dp(54));
            }
            Servers.Entry entry = getItem(position);
            Button address = (Button)row.getChildAt(0);
            address.setText(entry.origin);
            address.setOnClickListener(v -> open(entry));
            View edit = row.getChildAt(1);
            edit.setContentDescription("Edit " + entry.origin);
            edit.setOnClickListener(v -> edit(entry.origin, entry.saved, "OpenCode server"));
            return row;
        }
    }

    private void home() {
        int ticket = ++request;
        password.setText("");
        editor.setVisibility(View.GONE);
        menu.setVisibility(View.VISIBLE);
        choices.setVisibility(View.VISIBLE);
        history.setVisibility(View.GONE);
        Servers.list(this, entries -> {
            if (!current(ticket) || entries.isEmpty()) return;
            ListView list = (ListView)history.getChildAt(1);
            list.setAdapter(new Recent(entries));
            history.setVisibility(View.VISIBLE);
        });
    }

    @Override public void onBackPressed() {
        if (editor.getVisibility() == View.VISIBLE) home();
        else super.onBackPressed();
    }

    boolean canUpdate() {
        return resumed && !launching && !isFinishing() && !isDestroyed() && choices.isShown();
    }

    @Override protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        updater.save(state);
    }

    @Override protected void onActivityResult(int code, int result, Intent data) {
        super.onActivityResult(code, result, data);
        if (code == Updater.SETTINGS) updater.permissionReturned();
    }

    @Override protected void onDestroy() {
        updater.destroy();
        super.onDestroy();
    }

    @Override protected void onPause() {
        resumed = false;
        ++request;
        super.onPause();
    }

    @Override protected void onResume() {
        super.onResume();
        resumed = true;
        scene.invalidate();
        boolean returned = launching;
        launching = false;
        if (refused != null) {
            String origin = refused;
            refused = null;
            edit(origin, lastRemember, "Sign-in failed. Check the password.");
        } else if (returned || editor.getVisibility() != View.VISIBLE || !forget.isEnabled()) {
            home();
        }
        updater.resume();
    }

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        getWindow().setNavigationBarColor(INK);
        getWindow().setStatusBarColor(INK);
        FrameLayout root = new FrameLayout(this);
        scene = new Panorama();
        scene.setBackgroundColor(INK);
        root.addView(scene);
        int width = getResources().getConfiguration().screenWidthDp;
        int height = getResources().getConfiguration().screenHeightDp;
        narrow = width < 540;
        boolean compact = height < 350 || width < 700;
        LinearLayout columns = new LinearLayout(this);
        columns.setGravity(Gravity.CENTER_VERTICAL);
        int side = Math.max(dp(compact ? 14 : 28), (dp(width) - dp(1000)) / 2);
        columns.setPadding(side, dp(8), side, dp(8));
        root.addView(columns);
        LinearLayout left = column();
        ImageView brand = new ImageView(this);
        brand.setContentDescription("Froment Software");
        brand.setScaleType(ImageView.ScaleType.FIT_START);
        if (height >= 220) add(left, brand, compact ? 34 : 50, 0);
        add(left, title(), narrow ? 38 : compact ? 58 : 78, 0);
        choices = column();
        Button connect = button(narrow ? "Connect" : "Connect to OpenCode", v -> edit(null, true, "OpenCode server"));
        Button training = button(narrow ? "Training" : "Training office", v -> launch("", "", false));
        add(choices, connect, compact ? 54 : 62, 0);
        add(choices, training, compact ? 54 : 62, 6);
        updater = buildUpdater(state, !narrow);
        TextView version = caption(13);
        version.setTypeface(Typeface.MONOSPACE);
        add(choices, version, 22, 6);
        left.addView(choices);
        menu = new ScrollView(this);
        menu.addView(left);
        columns.addView(menu, new LinearLayout.LayoutParams(0, -2, .46f));
        FrameLayout right = new FrameLayout(this);
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(0, -2, .54f);
        params.leftMargin = dp(narrow ? 6 : compact ? 16 : 36);
        columns.addView(right, params);
        history = column();
        TextView heading = caption(18);
        heading.setText("Recent servers");
        heading.setTypeface(BOLD);
        add(history, heading, 32, 0);
        ListView list = new ListView(this);
        list.setDivider(null);
        list.setDividerHeight(dp(4));
        history.addView(list, -1, -2);
        history.setVisibility(View.GONE);
        right.addView(history);
        buildEditor();
        right.addView(editor);
        setContentView(root);
        artwork(brand, connect, training, version);
    }
}
