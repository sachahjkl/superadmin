package software.froment.superadmin;

import org.json.JSONException;
import org.json.JSONObject;
import org.json.JSONTokener;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InterruptedIOException;
import java.io.OutputStream;
import java.net.URL;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Arrays;
import java.util.HashSet;
import java.util.function.BooleanSupplier;
import java.util.function.LongConsumer;
import java.util.function.LongSupplier;
import javax.net.ssl.HttpsURLConnection;

final class Update {
    static final String BASE = "https://workhorse.panthera-python.ts.net/superadmin-updates/";
    final int build;
    final long size;
    private final String digest;

    private Update(int build, long size, String digest) {
        this.build = build;
        this.size = size;
        this.digest = digest;
    }

    private static long integer(Object value) throws IOException {
        if (!(value instanceof Integer || value instanceof Long)) throw new IOException("Expected integer");
        return ((Number)value).longValue();
    }

    static Update parse(String text, long installed) throws JSONException, IOException {
        JSONTokener tokens = new JSONTokener(text);
        Object root = tokens.nextValue();
        if (!(root instanceof JSONObject) || tokens.nextClean() != 0) throw new IOException("Invalid channel");
        JSONObject channel = (JSONObject)root;
        long build = integer(channel.get("build"));
        if (build <= installed || build > Integer.MAX_VALUE) return null;
        JSONObject apk = channel.getJSONObject("android");
        long size = integer(apk.get("size"));
        Object digest = apk.get("sha256");
        if (size <= 0 || size > Integer.MAX_VALUE || !(digest instanceof String)
                || !((String)digest).matches("[0-9a-f]{64}")) throw new IOException("Invalid APK metadata");
        return new Update((int)build, size, (String)digest);
    }

    String url() {
        return BASE + build + "/Superadmin.apk";
    }

    private static HttpsURLConnection open(String url) throws IOException {
        HttpsURLConnection connection = (HttpsURLConnection)new URL(url).openConnection();
        connection.setInstanceFollowRedirects(false);
        connection.setUseCaches(false);
        connection.setRequestProperty("Accept-Encoding", "identity");
        connection.setConnectTimeout(6000);
        connection.setReadTimeout(15000);
        return connection;
    }

    private static InputStream response(HttpsURLConnection connection) throws IOException {
        if (connection.getResponseCode() != 200) throw new IOException("Update request failed");
        return connection.getInputStream();
    }

    static Update check(long installed) throws IOException, JSONException {
        HttpsURLConnection connection = open(BASE + "latest.json");
        long start = System.nanoTime();
        try (InputStream input = response(connection)) {
            ByteArrayOutputStream body = new ByteArrayOutputStream();
            byte[] buffer = new byte[4096];
            for (int n; (n = input.read(buffer)) != -1;) {
                if (System.nanoTime() - start > 20_000_000_000L) throw new IOException("Channel timeout");
                if (body.size() + n > 65536) throw new IOException("Channel too large");
                body.write(buffer, 0, n);
            }
            return parse(body.toString("UTF-8"), installed);
        } finally {
            connection.disconnect();
        }
    }

    void download(OutputStream output, BooleanSupplier cancelled, LongConsumer received, Runnable verifying)
            throws IOException, NoSuchAlgorithmException {
        HttpsURLConnection connection = open(url());
        long start = System.nanoTime();
        try (InputStream input = response(connection)) {
            long length = connection.getContentLengthLong();
            if (length != -1 && length != size) throw new IOException("Wrong APK length");
            copy(input, output, () -> cancelled.getAsBoolean() || System.nanoTime() - start > 900_000_000_000L,
                    new Progress(received, System::nanoTime), verifying);
        } finally {
            connection.disconnect();
        }
    }

    void copy(InputStream input, OutputStream output, BooleanSupplier cancelled)
            throws IOException, NoSuchAlgorithmException {
        copy(input, output, cancelled, null, null);
    }

    static int percent(long received, long total) {
        return (int)(received * 100 / total);
    }

    static final class Progress {
        private final LongConsumer received;
        private final LongSupplier clock;
        private long last;

        Progress(LongConsumer received, LongSupplier clock) {
            this.received = received;
            this.clock = clock;
            last = clock.getAsLong();
        }

        void report(long count, long total) {
            long now = clock.getAsLong();
            if (count < total && now - last < 250_000_000L) return;
            last = now;
            received.accept(count);
        }
    }

    void copy(InputStream input, OutputStream output, BooleanSupplier cancelled, Progress progress, Runnable verifying)
            throws IOException, NoSuchAlgorithmException {
        MessageDigest sha = MessageDigest.getInstance("SHA-256");
        byte[] buffer = new byte[65536];
        long count = 0;
        while (true) {
            if (cancelled.getAsBoolean()) throw new InterruptedIOException();
            int n = input.read(buffer);
            if (cancelled.getAsBoolean()) throw new InterruptedIOException();
            if (n == -1) break;
            if (n == 0) continue;
            count += n;
            if (count > size) throw new IOException("Oversized APK");
            sha.update(buffer, 0, n);
            output.write(buffer, 0, n);
            if (cancelled.getAsBoolean()) throw new InterruptedIOException();
            if (progress != null) progress.report(count, size);
        }
        if (count != size) throw new IOException("Incomplete APK");
        if (verifying != null) verifying.run();
        StringBuilder hex = new StringBuilder();
        for (byte b : sha.digest()) hex.append(Integer.toHexString(256 + (b & 255)), 1, 3);
        if (!digest.contentEquals(hex)) throw new IOException("Wrong APK digest");
    }

    // Only the current signers count. A past certificate in the rotation history is insufficient.
    boolean accepts(String installed, long version, Object[] signers,
                    String candidate, long candidateVersion, Object[] candidateSigners) {
        return installed.equals(candidate) && build > version && build == candidateVersion
                && signers != null && signers.length > 0 && candidateSigners != null
                && signers.length == candidateSigners.length
                && new HashSet<>(Arrays.asList(signers)).equals(new HashSet<>(Arrays.asList(candidateSigners)));
    }
}
