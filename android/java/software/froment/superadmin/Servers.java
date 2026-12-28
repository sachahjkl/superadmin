package software.froment.superadmin;

import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.NoSuchFileException;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.security.GeneralSecurityException;
import java.security.KeyStore;
import java.util.ArrayList;
import java.util.Base64;
import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.function.Consumer;
import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;

import static java.nio.charset.StandardCharsets.UTF_8;

final class Servers {
    private static final ExecutorService worker = Executors.newSingleThreadExecutor();
    private static final String ALIAS = "superadmin.servers";

    static final class Entry {
        final String origin;
        final boolean saved;

        Entry(String origin, boolean saved) {
            this.origin = origin;
            this.saved = saved;
        }
    }

    static void list(Context context, Consumer<List<Entry>> done) {
        submit(context, Store::list, Collections.emptyList(), done);
    }

    static void open(Context context, String origin, Consumer<String> done) {
        submit(context, store -> store.open(origin), null, done);
    }

    static void save(Context context, String origin, String password, boolean remember, Consumer<Boolean> done) {
        submit(context, store -> store.save(origin, password, remember), false, done);
    }

    static void forget(Context context, String origin, Consumer<Boolean> done) {
        submit(context, store -> store.forget(origin), false, done);
    }

    private interface Operation<T> {
        T run(Store store) throws IOException, JSONException;
    }

    private static <T> void submit(Context context, Operation<T> operation, T failure, Consumer<T> done) {
        worker.execute(() -> {
            T result;
            try {
                Path directory = context.getNoBackupFilesDir().toPath();
                result = operation.run(new Store(directory, Servers::key));
            } catch (IOException | JSONException | RuntimeException ignored) {
                result = failure;
            }
            T value = result;
            new Handler(Looper.getMainLooper()).post(() -> done.accept(value));
        });
    }

    interface Keys {
        SecretKey get(boolean create) throws GeneralSecurityException, IOException;
    }

    private static SecretKey key(boolean create) throws GeneralSecurityException, IOException {
        KeyStore keys = KeyStore.getInstance("AndroidKeyStore");
        keys.load(null);
        SecretKey key = (SecretKey) keys.getKey(ALIAS, null);
        if (key != null || !create) return key;
        KeyGenerator generator = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore");
        generator.init(new KeyGenParameterSpec.Builder(ALIAS,
                KeyProperties.PURPOSE_ENCRYPT | KeyProperties.PURPOSE_DECRYPT)
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                .setKeySize(256)
                .build());
        return generator.generateKey();
    }

    static final class Store {
        private final Path file;
        private final Keys keys;

        Store(Path directory, Keys keys) {
            file = directory.resolve("servers.json");
            this.keys = keys;
        }

        List<Entry> list() throws IOException, JSONException {
            Map<String, JSONObject> records = read();
            List<Entry> entries = new ArrayList<>();
            SecretKey key = null;
            try {
                if (!records.isEmpty()) key = keys.get(false);
            } catch (GeneralSecurityException | IOException | RuntimeException ignored) {
                // A locked Keystore must leave the addresses available.
            }
            for (Map.Entry<String, JSONObject> record : records.entrySet()) {
                String origin = record.getKey();
                entries.add(new Entry(origin, decrypt(key, origin, record.getValue()) != null));
            }
            Collections.reverse(entries);
            return entries;
        }

        String open(String input) throws IOException, JSONException {
            String origin = OfficeConnection.origin(input);
            JSONObject record = read().get(origin);
            if (record == null) return null;
            try {
                byte[] password = decrypt(keys.get(false), origin, record);
                return password == null ? null : new String(password, UTF_8);
            } catch (GeneralSecurityException | IOException | RuntimeException ignored) {
                return null;
            }
        }

        boolean save(String input, String password, boolean remember) throws IOException, JSONException {
            String origin = OfficeConnection.origin(input);
            if (origin.isEmpty()) return false;
            Map<String, JSONObject> records = read();
            JSONObject previous = records.remove(origin);
            JSONObject record = new JSONObject().put("origin", origin);
            boolean saved = false;
            if (remember) {
                try {
                    Cipher cipher = Cipher.getInstance("AES/GCM/NoPadding");
                    cipher.init(Cipher.ENCRYPT_MODE, keys.get(true));
                    cipher.updateAAD(origin.getBytes(UTF_8));
                    byte[] sealed = cipher.doFinal(password.getBytes(UTF_8));
                    record.put("iv", Base64.getEncoder().encodeToString(cipher.getIV()));
                    record.put("sealed", Base64.getEncoder().encodeToString(sealed));
                    saved = true;
                } catch (GeneralSecurityException | IOException | RuntimeException ignored) {
                    // A locked Keystore must not erase a working shortcut.
                    if (previous != null) record = previous;
                }
            }
            records.put(origin, record);
            write(records);
            return !remember || saved;
        }

        boolean forget(String input) throws IOException, JSONException {
            String origin = OfficeConnection.origin(input);
            if (origin.isEmpty()) return false;
            Map<String, JSONObject> records = read();
            if (records.remove(origin) != null) write(records);
            return true;
        }

        private static byte[] decrypt(SecretKey key, String origin, JSONObject record) {
            if (key == null || !record.has("sealed")) return null;
            try {
                byte[] iv = Base64.getDecoder().decode(record.getString("iv"));
                Cipher cipher = Cipher.getInstance("AES/GCM/NoPadding");
                cipher.init(Cipher.DECRYPT_MODE, key, new GCMParameterSpec(128, iv));
                cipher.updateAAD(origin.getBytes(UTF_8));
                return cipher.doFinal(Base64.getDecoder().decode(record.getString("sealed")));
            } catch (GeneralSecurityException | JSONException | RuntimeException ignored) {
                return null;
            }
        }

        private Map<String, JSONObject> read() throws IOException, JSONException {
            Map<String, JSONObject> records = new LinkedHashMap<>();
            byte[] data;
            try {
                data = Files.readAllBytes(file);
            } catch (NoSuchFileException missing) {
                return records;
            }
            JSONArray array = new JSONArray(new String(data, UTF_8));
            for (int i = 0; i < array.length(); i++) {
                JSONObject record = array.optJSONObject(i);
                if (record == null) continue;
                String origin = record.optString("origin");
                if (!origin.isEmpty() && origin.equals(OfficeConnection.origin(origin))) {
                    records.put(origin, record);
                }
            }
            return records;
        }

        private void write(Map<String, JSONObject> records) throws IOException {
            byte[] data = new JSONArray(records.values()).toString().getBytes(UTF_8);
            Path temp = Files.createTempFile(file.getParent(), "servers", ".tmp");
            try {
                try (FileOutputStream stream = new FileOutputStream(temp.toFile())) {
                    stream.write(data);
                    stream.getFD().sync();
                }
                Files.move(temp, file, StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING);
            } finally {
                Files.deleteIfExists(temp);
            }
        }
    }
}
