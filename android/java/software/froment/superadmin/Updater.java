package software.froment.superadmin;

import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageManager;
import android.graphics.Rect;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import android.text.format.Formatter;
import android.view.View;
import android.widget.Button;
import android.widget.ProgressBar;
import android.widget.TextView;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.security.NoSuchAlgorithmException;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.function.Consumer;

final class Updater {
    static final int SETTINGS = 51;
    private static final String PERMISSION_BUILD = "updatePermissionBuild";
    // Serialize access to the private cache file across launcher recreations.
    private static final ExecutorService worker = Executors.newSingleThreadExecutor();
    private static final Handler ui = new Handler(Looper.getMainLooper());
    private static boolean firstCheck = true;
    // The main thread owns the active attempt and the installer handoff.
    private static Attempt active;

    private enum Stage {
        PERMISSION("Checking install permission"),
        DOWNLOAD("Downloading update"),
        VERIFY("Verifying update"),
        PREPARE("Preparing installer"),
        CONFIRM("Waiting for confirmation");

        final String text;

        Stage(String text) {
            this.text = text;
        }
    }

    private final Launcher launcher;
    private final Context app;
    private final View row;
    private final Button button;
    private final TextView status, amount;
    private final ProgressBar progress;
    private Update update;
    private int permissionBuild;
    private boolean returned;
    private boolean retry;
    private String notice = "";

    Updater(Launcher launcher, View row, Button button, TextView status, ProgressBar progress, TextView amount,
            Bundle state) {
        this.launcher = launcher;
        app = launcher.getApplicationContext();
        this.row = row;
        this.button = button;
        this.status = status;
        this.progress = progress;
        this.amount = amount;
        if (state != null) permissionBuild = state.getInt(PERMISSION_BUILD);
        button.setOnClickListener(v -> {
            if (active == null) start(true);
            else cancel();
        });
        if (active != null && active.handedOff) {
            active.owner = this;
            update = active.update;
            render();
            return;
        }
        if (active != null) active.finish("Update cancelled", false);
        render();
        worker.execute(this::check);
    }

    private void check() {
        try {
            file(app).delete();
            PackageManager manager = app.getPackageManager();
            if (firstCheck) {
                firstCheck = false;
                // A killed process cannot continue a previous confirmation.
                PackageInstaller installer = manager.getPackageInstaller();
                for (PackageInstaller.SessionInfo info : installer.getMySessions()) {
                    abandon(installer, info.getSessionId());
                }
            }
            Update found = Update.check(installed(app, manager).getLongVersionCode());
            ui.post(() -> {
                if (launcher.isDestroyed() || launcher.isFinishing()) return;
                update = found;
                render();
                if (returned) permissionReturned();
            });
        } catch (Exception unavailable) {
            // The channel is private and often unreachable away from the office.
        }
    }

    private static File file(Context app) {
        return new File(app.getCacheDir(), "Superadmin.apk");
    }

    private static PackageInfo installed(Context app, PackageManager manager)
            throws PackageManager.NameNotFoundException {
        return manager.getPackageInfo(app.getPackageName(), PackageManager.GET_SIGNING_CERTIFICATES);
    }

    private static void abandon(PackageInstaller installer, int id) {
        try {
            installer.abandonSession(id);
        } catch (RuntimeException finished) {
            // Android can already have removed the session.
        }
    }

    private void render() {
        row.setVisibility(update == null ? View.GONE : View.VISIBLE);
        Attempt attempt = active != null && active.owner == this ? active : null;
        button.setText(attempt == null ? (retry ? "Retry update" : "Update") : "Cancel update");
        button.setEnabled(attempt == null || !attempt.handedOff);
        button.setVisibility(attempt != null && attempt.handedOff ? View.INVISIBLE : View.VISIBLE);
        status.setText(attempt == null ? notice : attempt.stage.text);
        boolean showProgress = attempt != null && attempt.stage != Stage.PERMISSION && attempt.stage != Stage.CONFIRM;
        progress.setVisibility(showProgress ? View.VISIBLE : View.INVISIBLE);
        amount.setVisibility(showProgress ? View.VISIBLE : View.INVISIBLE);
        if (showProgress) renderProgress(attempt);
        else {
            progress.setProgress(0);
            amount.setText("");
            amount.setContentDescription(null);
        }
    }

    private void renderProgress(Attempt attempt) {
        int percent = Update.percent(attempt.received, attempt.update.size);
        progress.setProgress(percent);
        String received = Formatter.formatShortFileSize(launcher, attempt.received);
        String total = Formatter.formatShortFileSize(launcher, attempt.update.size);
        amount.setText(received + " of " + total + " · " + percent + "%");
        amount.setContentDescription(received + " received of " + total);
    }

    private void start(boolean askPermission) {
        if (update == null || !launcher.canUpdate()) return;
        Attempt attempt = new Attempt(this);
        active = attempt;
        retry = false;
        notice = "";
        render();
        row.requestRectangleOnScreen(new Rect(0, 0, row.getWidth(), row.getHeight()), true);
        worker.execute(() -> attempt.run(askPermission));
    }

    void save(Bundle state) {
        state.putInt(PERMISSION_BUILD, permissionBuild);
    }

    void permissionReturned() {
        if (permissionBuild == 0) return;
        returned = true;
        resume();
    }

    void resume() {
        if (returned && update != null && launcher.canUpdate()) {
            if (permissionBuild == update.build && active == null) start(false);
            permissionBuild = 0;
            returned = false;
        }
        if (active != null && active.owner == this) active.confirm();
    }

    void cancel() {
        permissionBuild = 0;
        returned = false;
        if (active != null && active.owner == this && !active.handedOff) {
            active.finish("Update cancelled", false);
        }
    }

    void destroy() {
        cancel();
        if (active != null && active.owner == this) active.owner = null;
    }

    private void requestPermission(boolean askPermission) {
        if (!askPermission || !launcher.canUpdate()) return;
        try {
            permissionBuild = update.build;
            launcher.startActivityForResult(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                    Uri.parse("package:" + app.getPackageName())), SETTINGS);
        } catch (RuntimeException unavailable) {
            permissionBuild = 0;
            retry = true;
            render();
        }
    }

    static void result(Intent intent) {
        Attempt attempt = active;
        int id = intent.getIntExtra(PackageInstaller.EXTRA_SESSION_ID, -1);
        if (attempt == null || id < 0 || id != attempt.id) return;
        int status = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
        if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
            if (attempt.handedOff) return;
            attempt.confirmation = intent.getParcelableExtra(Intent.EXTRA_INTENT);
            if (attempt.confirmation == null) attempt.finish("Cannot open installer", true);
            else attempt.confirm();
        } else if (status == PackageInstaller.STATUS_SUCCESS) {
            active = null;
            if (attempt.owner != null) {
                attempt.owner.update = null;
                attempt.owner.render();
            }
        } else if (status == PackageInstaller.STATUS_FAILURE_ABORTED) {
            attempt.finish("Update cancelled", false);
        } else {
            attempt.finish("Installation failed", true);
        }
    }

    private static final class Attempt {
        final Context app;
        final Update update;
        volatile boolean cancelled;
        volatile int id = -1;
        PackageInstaller installer;
        Updater owner;
        Stage stage = Stage.PERMISSION;
        long received;
        Intent confirmation;
        boolean handedOff;

        Attempt(Updater owner) {
            this.owner = owner;
            app = owner.app;
            update = owner.update;
        }

        void post(Consumer<Updater> change) {
            ui.post(() -> {
                if (active == this && owner != null) change.accept(owner);
            });
        }

        void show(Stage stage) {
            post(owner -> {
                this.stage = stage;
                owner.render();
            });
        }

        void received(long count) {
            post(owner -> {
                received = count;
                owner.renderProgress(this);
            });
        }

        void finish(String notice, boolean retry) {
            active = null;
            cancelled = true;
            if (owner != null) {
                owner.notice = notice;
                owner.retry = retry;
                owner.render();
                owner = null;
            }
            worker.execute(() -> {
                if (id != -1) abandon(installer, id);
            });
        }

        void confirm() {
            if (confirmation == null || owner == null || !owner.launcher.canUpdate()) return;
            try {
                owner.launcher.startActivity(confirmation);
                confirmation = null;
                handedOff = true;
                owner.render();
            } catch (RuntimeException unavailable) {
                finish("Cannot open installer", true);
            }
        }

        void run(boolean askPermission) {
            try {
                if (cancelled) return;
                PackageManager manager = app.getPackageManager();
                if (!manager.canRequestPackageInstalls()) {
                    post(owner -> {
                        finish("Allow installs to update", !askPermission);
                        owner.requestPermission(askPermission);
                    });
                    return;
                }
                show(Stage.DOWNLOAD);
                File apk = file(app);
                try {
                    try (FileOutputStream output = new FileOutputStream(apk)) {
                        update.download(output, () -> cancelled, this::received, () -> show(Stage.VERIFY));
                    }
                    if (cancelled) return;
                    PackageInfo current = installed(app, manager);
                    PackageInfo candidate = manager.getPackageArchiveInfo(apk.getPath(),
                            PackageManager.GET_SIGNING_CERTIFICATES);
                    if (candidate == null || candidate.signingInfo == null || current.signingInfo == null
                            || !update.accepts(current.packageName, current.getLongVersionCode(),
                                    current.signingInfo.getApkContentsSigners(), candidate.packageName,
                                    candidate.getLongVersionCode(), candidate.signingInfo.getApkContentsSigners())) {
                        throw new IOException("Unexpected APK identity");
                    }
                    if (!cancelled) {
                        show(Stage.PREPARE);
                        install(manager.getPackageInstaller(), apk);
                    }
                } finally {
                    apk.delete();
                }
            } catch (Exception failure) {
                post(owner -> finish(stage == Stage.VERIFY ? "Update verification failed"
                        : stage == Stage.PREPARE || stage == Stage.CONFIRM ? "Cannot prepare installer"
                        : "Download failed", true));
            }
        }

        private void install(PackageInstaller packages, File apk) throws IOException, NoSuchAlgorithmException {
            installer = packages;
            PackageInstaller.SessionParams params = new PackageInstaller.SessionParams(
                    PackageInstaller.SessionParams.MODE_FULL_INSTALL);
            params.setAppPackageName(app.getPackageName());
            params.setSize(update.size);
            if (Build.VERSION.SDK_INT >= 31) {
                params.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_REQUIRED);
            }
            id = installer.createSession(params);
            try (PackageInstaller.Session session = installer.openSession(id)) {
                try (FileInputStream input = new FileInputStream(apk);
                     OutputStream output = session.openWrite("base.apk", 0, update.size)) {
                    update.copy(input, output, () -> cancelled);
                    session.fsync(output);
                }
                // Android fills in the status and the confirmation intent. Only this receiver can get them.
                int flags = Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0;
                PendingIntent result = PendingIntent.getBroadcast(app, id,
                        new Intent(app, InstallResult.class), flags);
                if (!cancelled) {
                    show(Stage.CONFIRM);
                    session.commit(result.getIntentSender());
                }
            }
        }
    }
}
