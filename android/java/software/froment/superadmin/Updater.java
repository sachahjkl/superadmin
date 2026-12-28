package software.froment.superadmin;

import android.app.PendingIntent;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.Settings;
import android.view.View;
import android.widget.Button;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.security.NoSuchAlgorithmException;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

final class Updater {
    static final int SETTINGS = 51;
    private static final String PERMISSION_BUILD = "updatePermissionBuild";
    // Serialize access to the private cache file across launcher recreations.
    private static final ExecutorService worker = Executors.newSingleThreadExecutor();
    private static boolean firstCheck = true;
    private static Attempt active;
    private final Launcher launcher;
    private final Button button;
    private Update update;
    private int permissionBuild;
    private boolean returned;
    private boolean confirming;

    Updater(Launcher launcher, Button button, Bundle state) {
        this.launcher = launcher;
        this.button = button;
        if (state != null) permissionBuild = state.getInt(PERMISSION_BUILD);
        button.setVisibility(View.GONE);
        button.setOnClickListener(v -> {
            if (active == null) start(true);
            else cancel();
        });
        worker.execute(() -> {
            try {
                file().delete();
                PackageManager manager = launcher.getPackageManager();
                if (firstCheck) {
                    firstCheck = false;
                    // A killed process cannot continue a previous confirmation.
                    PackageInstaller installer = manager.getPackageInstaller();
                    for (PackageInstaller.SessionInfo info : installer.getMySessions()) {
                        abandon(installer, info.getSessionId());
                    }
                }
                Update found = Update.check(installed(manager).getLongVersionCode());
                if (found != null) launcher.runOnUiThread(() -> {
                    if (launcher.isDestroyed() || launcher.isFinishing()) return;
                    update = found;
                    button.setVisibility(View.VISIBLE);
                    if (returned) permissionReturned();
                });
            } catch (Exception unavailable) {
                // The channel is private and often unreachable away from the office.
            }
        });
    }

    private File file() {
        return new File(launcher.getCacheDir(), "Superadmin.apk");
    }

    private PackageInfo installed(PackageManager manager) throws PackageManager.NameNotFoundException {
        return manager.getPackageInfo(launcher.getPackageName(), PackageManager.GET_SIGNING_CERTIFICATES);
    }

    private static void abandon(PackageInstaller installer, int id) {
        try {
            installer.abandonSession(id);
        } catch (RuntimeException finished) {
            // Android can already have removed the session.
        }
    }

    private void start(boolean askPermission) {
        Attempt attempt = new Attempt();
        active = attempt;
        button.setText("Cancel update");
        worker.execute(() -> attempt.run(askPermission));
    }

    void save(Bundle state) {
        state.putInt(PERMISSION_BUILD, permissionBuild);
    }

    void permissionReturned() {
        if (permissionBuild == 0) return;
        // Android can recreate the launcher while Settings is open. Wait for the new channel check.
        returned = update == null;
        if (returned) return;
        if (permissionBuild == update.build && active == null) start(false);
        permissionBuild = 0;
    }

    void cancel() {
        permissionBuild = 0;
        if (active != null && active.owner() == this) finish("Update");
    }

    private void finish(String label) {
        Attempt attempt = active;
        active = null;
        confirming = false;
        button.setText(label);
        button.setEnabled(true);
        if (attempt != null) {
            attempt.cancelled = true;
            worker.execute(() -> {
                if (attempt.id != -1) abandon(attempt.installer, attempt.id);
            });
        }
    }

    static void result(Intent intent) {
        Attempt attempt = active;
        int id = intent.getIntExtra(PackageInstaller.EXTRA_SESSION_ID, -1);
        if (attempt == null || id < 0 || id != attempt.id) return;
        attempt.owner().receive(intent);
    }

    private void receive(Intent intent) {
        int status = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
        if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
            if (confirming) return;
            Intent confirmation = intent.getParcelableExtra(Intent.EXTRA_INTENT);
            if (confirmation != null && launcher.canUpdate()) {
                try {
                    confirming = true;
                    button.setEnabled(false);
                    button.setText("Installing…");
                    launcher.startActivity(confirmation);
                    return;
                } catch (RuntimeException unavailable) {
                    // The system can restrict the installer on managed devices.
                }
            }
        } else if (status == PackageInstaller.STATUS_SUCCESS) {
            active = null;
            button.setVisibility(View.GONE);
            return;
        }
        finish(status == PackageInstaller.STATUS_FAILURE_ABORTED ? "Update" : "Retry update");
    }

    private final class Attempt {
        volatile boolean cancelled;
        volatile int id = -1;
        PackageInstaller installer;

        Updater owner() {
            return Updater.this;
        }

        void run(boolean askPermission) {
            try {
                if (cancelled) return;
                PackageManager manager = launcher.getPackageManager();
                if (!manager.canRequestPackageInstalls()) {
                    launcher.runOnUiThread(() -> {
                        if (active != this) return;
                        finish("Update");
                        if (!askPermission || !launcher.canUpdate()) return;
                        try {
                            permissionBuild = update.build;
                            launcher.startActivityForResult(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                                    Uri.parse("package:" + launcher.getPackageName())), SETTINGS);
                        } catch (RuntimeException unavailable) {
                            permissionBuild = 0;
                            button.setText("Retry update");
                        }
                    });
                    return;
                }
                File apk = file();
                try {
                    try (FileOutputStream output = new FileOutputStream(apk)) {
                        update.download(output, () -> cancelled);
                    }
                    if (cancelled) return;
                    PackageInfo current = installed(manager);
                    PackageInfo candidate = manager.getPackageArchiveInfo(apk.getPath(),
                            PackageManager.GET_SIGNING_CERTIFICATES);
                    if (candidate == null || candidate.signingInfo == null || current.signingInfo == null
                            || !update.accepts(current.packageName, current.getLongVersionCode(),
                                    current.signingInfo.getApkContentsSigners(), candidate.packageName,
                                    candidate.getLongVersionCode(), candidate.signingInfo.getApkContentsSigners())) {
                        throw new IOException("Unexpected APK identity");
                    }
                    if (!cancelled) install(manager.getPackageInstaller(), apk);
                } finally {
                    apk.delete();
                }
            } catch (Exception failure) {
                launcher.runOnUiThread(() -> {
                    if (active == this) finish("Retry update");
                });
            }
        }

        private void install(PackageInstaller packages, File apk) throws IOException, NoSuchAlgorithmException {
            installer = packages;
            PackageInstaller.SessionParams params = new PackageInstaller.SessionParams(
                    PackageInstaller.SessionParams.MODE_FULL_INSTALL);
            params.setAppPackageName(launcher.getPackageName());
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
                PendingIntent result = PendingIntent.getBroadcast(launcher, id,
                        new Intent(launcher, InstallResult.class), flags);
                if (!cancelled) session.commit(result.getIntentSender());
            }
        }
    }
}
