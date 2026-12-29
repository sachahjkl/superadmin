package software.froment.superadmin;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.FilterInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InterruptedIOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.GeneralSecurityException;
import java.util.ArrayList;
import java.util.Base64;
import java.util.List;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicLong;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;

public final class ServersTest {
    private static final String OFFICE = "https://office";
    private static final String OTHER = "http://office:4096";
    private static final String PASSWORD = "synthetic password é";

    public static void main(String[] args) throws Exception {
        updates();
        Path directory = Files.createTempDirectory("servers-test");
        Path file = directory.resolve("servers.json");
        try {
            SecretKey key = KeyGenerator.getInstance("AES").generateKey();
            Servers.Store store = new Servers.Store(directory, create -> key);
            check(store.list().isEmpty(), "first launch");
            check(store.save(OFFICE, "old", true), "first sign-in");
            check(store.save(OTHER, "", true), "passwordless sign-in");
            check(store.list().get(0).origin.equals(OTHER), "recent first");
            check(store.save("HTTPS://OFFICE:443/", PASSWORD, true), "replace");
            check(!store.save("https://user@office", PASSWORD, true), "invalid address");
            check(!Files.readString(file).contains(PASSWORD), "plaintext on disk");

            store = new Servers.Store(directory, create -> key);
            List<Servers.Entry> entries = store.list();
            check(entries.size() == 2 && entries.get(0).origin.equals(OFFICE), "restart order");
            check(entries.get(0).saved && entries.get(1).saved, "one-tap open");
            check(PASSWORD.equals(store.open("https://office/")), "replacement after restart");
            check("".equals(store.open(OTHER)), "empty password");
            check(store.open("http://office") == null && store.open("https://office:4096") == null
                    && store.open("https://another") == null, "origin isolation");
            check(store.save(OFFICE, PASSWORD, false), "opt out");
            check(!store.list().get(0).saved && store.open(OFFICE) == null, "remove old password");

            Servers.Store locked = new Servers.Store(directory, create -> {
                throw new GeneralSecurityException();
            });
            check(locked.list().size() == 2 && !locked.list().get(1).saved, "locked addresses");
            check(locked.open(OTHER) == null && "".equals(store.open(OTHER)), "temporary key failure");
            check(!locked.save(OTHER, PASSWORD, true), "report encryption failure");
            check(store.list().get(0).origin.equals(OTHER) && "".equals(store.open(OTHER)),
                    "retain the encrypted password while the key is locked");
            check(!locked.save(OFFICE, PASSWORD, true) && store.open(OFFICE) == null, "keep an address without a key");
            check(store.save(OTHER, PASSWORD, true), "recover after key failure");
            check(store.save(OFFICE, PASSWORD, true), "restore shortcut");
            tamper(store, file);
            check(store.forget("HTTPS://OFFICE/"), "forget normalized origin");
            store = new Servers.Store(directory, create -> key);
            check(store.open(OFFICE) == null && store.list().size() == 1, "persistent deletion");
            check(PASSWORD.equals(store.open(OTHER)), "preserve other record");

            for (int i = 0; i < 40; i++) {
                check(store.save("https://office" + i, "", false), "add address");
            }
            entries = store.list();
            check(entries.size() == 41 && entries.get(40).origin.equals(OTHER), "complete history");
            System.out.println("Servers checks passed");
        } finally {
            Files.deleteIfExists(file);
            Files.delete(directory);
        }
    }

    private static void tamper(Servers.Store store, Path file) throws Exception {
        JSONArray records = new JSONArray(Files.readString(file));
        JSONObject other = records.getJSONObject(0);
        JSONObject office = records.getJSONObject(1);
        check(!office.getString("iv").equals(other.getString("iv")), "fresh nonce");
        String sealed = office.getString("sealed");
        byte[] bytes = Base64.getDecoder().decode(sealed);
        bytes[bytes.length - 1] ^= 1;
        office.put("sealed", Base64.getEncoder().encodeToString(bytes));
        Files.writeString(file, records.toString());
        check(store.open(OFFICE) == null && !store.list().get(0).saved, "reject changed tag");
        office.put("sealed", sealed);
        office.put("origin", "https://another");
        Files.writeString(file, records.toString());
        check(store.open("https://another") == null, "reject moved record");
        office.put("origin", OFFICE);
        Files.writeString(file, records.toString());
        check(PASSWORD.equals(store.open(OFFICE)), "restore original record");
    }

    private static void updates() throws Exception {
        String digest = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
        String channel = "{\"build\":5,\"android\":{\"size\":3,\"sha256\":\"" + digest
                + "\",\"url\":\"https://invalid.example/other\"}}";
        Update update = Update.parse(channel, 4);
        check(update.url().equals("https://workhorse.panthera-python.ts.net/superadmin-updates/5/Superadmin.apk"),
                "fixed update address");
        check(Update.parse(channel, 5) == null && Update.parse(channel, 6) == null, "strict upgrade");
        check(Update.parse(channel.replace(":5,", ":2147483648,"), 4) == null, "build overflow");
        for (String invalid : List.of(channel.replace(":5,", ":\"5\","),
                channel.replace(":5,", ":5.5,"), channel.replace(":3,", ":0,"),
                channel.replace(digest, digest.toUpperCase(java.util.Locale.ROOT)), channel + "{}")) {
            try {
                Update.parse(invalid, 4);
                throw new AssertionError("invalid channel accepted");
            } catch (java.io.IOException | org.json.JSONException expected) {}
        }
        String[] current = {"A", "B"};
        check(update.accepts("app", 4, current, "app", 5, new String[]{"B", "A"}), "current signers");
        check(!update.accepts("app", 4, current, "other", 5, current), "wrong package");
        check(!update.accepts("app", 4, current, "app", 6, current), "wrong build");
        check(!update.accepts("app", 5, current, "app", 5, current), "installed during download");
        check(!update.accepts("app", 4, current, "app", 5, new String[]{"A", "C"}), "wrong signer");
        check(!update.accepts("app", 4, current, "app", 5, new String[]{"A"}), "missing signer");
        check(!update.accepts("app", 4, current, "app", 5, null), "unsigned APK");

        ByteArrayOutputStream output = new ByteArrayOutputStream();
        update.copy(new ByteArrayInputStream(new byte[]{97, 98, 99}), output, () -> false);
        check(output.toString("UTF-8").equals("abc"), "valid APK bytes");
        for (String input : List.of("ab", "abcd", "abd", "abc")) {
            output.reset();
            boolean cancel = input.equals("abc");
            try {
                update.copy(new ByteArrayInputStream(input.getBytes(java.nio.charset.StandardCharsets.UTF_8)),
                        output, () -> cancel);
                throw new AssertionError("invalid or cancelled download accepted");
            } catch (java.io.IOException expected) {
                check(output.size() <= 3 && (!cancel || output.size() == 0), "bounded download");
            }
        }
        updateProgress(update);
    }

    private static InputStream chunks(String bytes, AtomicLong clock) {
        return new FilterInputStream(new ByteArrayInputStream(bytes.getBytes(StandardCharsets.UTF_8))) {
            @Override public int read(byte[] buffer, int offset, int length) throws IOException {
                clock.addAndGet(150_000_000L);
                return super.read(buffer, offset, Math.min(1, length));
            }
        };
    }

    private static void updateProgress(Update update) throws Exception {
        List<String> events = new ArrayList<>();
        ByteArrayOutputStream output = new ByteArrayOutputStream();
        AtomicLong clock = new AtomicLong();
        Update.Progress progress = new Update.Progress(count -> {
            check(count == output.size(), "report only written bytes");
            events.add(count + "/" + update.size + " " + Update.percent(count, update.size) + "%");
        }, clock::get);
        update.copy(chunks("abc", clock), output, () -> false, progress, () -> events.add("verify"));
        check(events.equals(List.of("2/3 66%", "3/3 100%", "verify")),
                "throttle intermediate events and report the full signed size before verification");

        for (String input : List.of("ab", "abd")) {
            events.clear();
            output.reset();
            progress = new Update.Progress(count -> events.add(Long.toString(count)), clock::get);
            try {
                update.copy(chunks(input, clock), output, () -> false, progress, () -> events.add("verify"));
                throw new AssertionError("invalid APK copied");
            } catch (IOException expected) {
                boolean complete = input.length() == update.size;
                check(expected.getMessage().equals(complete ? "Wrong APK digest" : "Incomplete APK"),
                        "preserve exact length and digest checks");
                check(events.equals(complete ? List.of("2", "3", "verify") : List.of("2")),
                        "verify only after all signed bytes arrive");
            }
        }

        events.clear();
        output.reset();
        AtomicBoolean cancelled = new AtomicBoolean();
        progress = new Update.Progress(count -> {
            events.add(Long.toString(count));
            cancelled.set(true);
        }, clock::get);
        try {
            update.copy(chunks("abc", clock), output, cancelled::get, progress, () -> events.add("verify"));
            throw new AssertionError("cancelled APK copied");
        } catch (InterruptedIOException expected) {
            check(output.size() == 2 && events.equals(List.of("2")), "cancel before reporting more bytes");
        }

        output.reset();
        cancelled.set(false);
        InputStream blocked = new ByteArrayInputStream(new byte[]{97, 98, 99}) {
            @Override public int read(byte[] buffer, int offset, int length) {
                cancelled.set(true);
                return super.read(buffer, offset, length);
            }
        };
        try {
            update.copy(blocked, output, cancelled::get, progress, () -> events.add("verify"));
            throw new AssertionError("cancelled read accepted");
        } catch (InterruptedIOException expected) {
            check(output.size() == 0 && events.equals(List.of("2")), "ignore bytes returned after cancellation");
        }
    }

    private static void check(boolean ok, String message) {
        if (!ok) throw new AssertionError(message);
    }
}
