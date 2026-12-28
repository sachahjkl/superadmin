package software.froment.superadmin;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;
import org.json.JSONTokener;

import java.io.BufferedInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.Proxy;
import java.net.URI;
import java.net.URISyntaxException;
import java.net.URL;
import java.net.UnknownHostException;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.Base64;
import java.util.Collections;
import java.util.HashSet;
import java.util.Iterator;
import java.util.LinkedHashSet;
import java.util.Locale;
import java.util.Set;
import java.util.UUID;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.ExecutorCompletionService;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicLong;

public final class OfficeConnection {
    public interface Mailbox {
        boolean take(byte[][] fields, long[] numbers, int timeoutMs);
        void post(byte[][] fields, long[] numbers);
        default void authenticated() {}
        default void refused() {}
    }

    private static final int MIB = 1024 * 1024;
    private static final int IMAGE_LIMIT = 4 * MIB;
    private static final int RECENT_EVENTS = 4096;
    private static final String CHANGED = "The connection changed. Select the session again.";
    private static final String NO_USAGE = "This server does not expose context usage.";
    private static final String UNKNOWN =
            "Connection lost during the command. Its outcome is unknown. Check the session before trying again.";
    private static final String[] EVENTS = {
        "project.updated", "session.created", "session.forked", "session.deleted",
        "session.renamed", "session.archived", "session.unarchived", "session.moved",
        "session.metadata.updated", "session.agent.selected", "session.model.selected",
        "session.usage.updated", "session.permissions", "session.viewed",
        "session.execution.started", "session.execution.succeeded", "session.execution.failed",
        "session.execution.interrupted", "session.retry.scheduled", "session.idle", "session.status",
        "session.step.started", "session.step.ended", "session.tool.input.started", "session.tool.called",
        "session.tool.success", "session.text.started", "session.text.ended", "session.tool.failed",
        "session.shell.started", "session.shell.ended", "session.inbox.delivered", "session.inbox.enqueued",
        "session.inbox.cancelled", "session.inbox.delivery.changed", "session.asset.added",
        "session.asset.updated", "session.asset.removed", "permission.asked", "permission.replied",
        "form.created", "form.replied", "form.cancelled"
    };
    private static final Set<String> EVENT_TYPES = new HashSet<>(Arrays.asList(EVENTS));
    private static final String EVENT_PATH = "/api/event?types=" + String.join("&types=", EVENTS);
    private static final AtomicLong EPOCHS = new AtomicLong();

    private final String origin;
    private final String authorization;
    private final Mailbox mailbox;
    private final ConnectionFactory factory;
    private final Object state = new Object();
    private final AtomicBoolean closed = new AtomicBoolean();
    private final Thread streamWorker = new Thread(this::streamLoop, "office-stream");
    private final Thread requestWorker = new Thread(this::requestLoop, "office-requests");

    // Serialize packet publication with epoch changes. Neither worker holds this lock during HTTP I/O.
    private long epoch = EPOCHS.get();
    private boolean started;
    private boolean connected;
    private boolean ready;
    private final Set<HttpURLConnection> calls = new LinkedHashSet<>();
    private boolean accepted;

    /** Returns the normalized URL origin, or an empty string if the address is invalid. */
    public static String origin(String input) {
        if (input == null || input.isEmpty() || input.length() > 2048) return "";
        try {
            URI uri = new URI(input);
            String scheme = uri.getScheme();
            String host = uri.getHost();
            if (scheme == null || host == null || uri.getRawUserInfo() != null
                    || uri.getRawQuery() != null || uri.getRawFragment() != null
                    || !(uri.getRawPath().isEmpty() || uri.getRawPath().equals("/"))
                    || uri.getRawAuthority().endsWith(":") || host.indexOf('%') >= 0) return "";
            scheme = scheme.toLowerCase(Locale.ROOT);
            host = host.toLowerCase(Locale.ROOT);
            boolean secure = scheme.equals("https");
            if (!secure && !scheme.equals("http")) return "";
            int port = uri.getPort();
            if (port == 0 || port > 65535) return "";
            return scheme + "://" + host + (port == -1 || port == (secure ? 443 : 80) ? "" : ":" + port);
        } catch (URISyntaxException ignored) {
            return "";
        }
    }

    interface ConnectionFactory {
        HttpURLConnection open(URL url) throws IOException;
    }

    public OfficeConnection(String origin, String password, Mailbox mailbox) {
        this(origin, password, mailbox, url -> (HttpURLConnection) url.openConnection(Proxy.NO_PROXY));
    }

    OfficeConnection(String origin, String password, Mailbox mailbox, ConnectionFactory factory) {
        this.origin = origin(origin);
        this.mailbox = mailbox;
        this.factory = factory;
        authorization = password == null || password.isEmpty() ? ""
                : "Basic " + Base64.getEncoder().encodeToString(utf8("opencode:" + password));
    }

    public void start() {
        synchronized (state) {
            if (closed.get() || started) return;
            started = true;
            streamWorker.start();
            if (!origin.isEmpty()) requestWorker.start();
        }
    }

    // The caller holds state. Removal grants exclusive ownership of disconnect().
    private HttpURLConnection[] takeCalls() {
        HttpURLConnection[] pending = calls.toArray(new HttpURLConnection[0]);
        calls.clear();
        return pending;
    }

    private static void disconnect(HttpURLConnection[] pending) {
        // Cancel requests before the stream, whose read can block for longer.
        for (int i = pending.length - 1; i >= 0; --i) pending[i].disconnect();
    }

    public void close() {
        if (!closed.compareAndSet(false, true)) return;
        streamWorker.interrupt();
        requestWorker.interrupt();
        // Socket cancellation can wait on the network implementation. Leave it off the UI thread.
        new Thread(() -> {
            HttpURLConnection[] pending;
            synchronized (state) {
                pending = takeCalls();
            }
            disconnect(pending);
        }, "office-cancel").start();
    }

    private void post(String type, String id, byte[] data, String arg, long epoch, long serial, int code) {
        if (closed.get()) return;
        mailbox.post(new byte[][] {utf8(type), utf8(id), data, utf8(arg), new byte[0], new byte[0]},
                new long[] {epoch, serial, code});
    }

    private boolean current(long expected) {
        return !closed.get() && connected && epoch == expected;
    }

    private boolean emit(long expected, String type, String id, String arg, Response response) {
        synchronized (state) {
            if (!current(expected)) return false;
            post(type, id, response.body, arg, expected, 0, response.code);
            return true;
        }
    }

    private void offline(String message, int code) {
        connected = ready = false;
        post("offline", "", utf8(message), "", epoch, 0, code);
    }

    // Both callers hold state. Closing invalidates the epoch and cancels outstanding reads.
    private void refuse(int code) {
        if (closed.get()) return;
        mailbox.refused();
        offline("The service refused the credentials.", code);
        close();
    }

    private void stopInventory(long expected, String reason) {
        HttpURLConnection[] pending;
        synchronized (state) {
            if (!current(expected)) return;
            offline(reason, 502);
            pending = takeCalls();
        }
        disconnect(pending);
    }

    private void streamLoop() {
        if (origin.isEmpty()) {
            synchronized (state) {
                offline("Enter an HTTP or HTTPS server address.", 0);
            }
            return;
        }
        while (!closed.get()) {
            streamOnce();
            if (closed.get()) return;
            try {
                Thread.sleep(1000);
            } catch (InterruptedException stopped) {
                return;
            }
        }
    }

    private void streamOnce() {
        InputStream input = null;
        long observed = 0;
        int code = 0;
        String problem = null;
        try {
            HttpURLConnection connection = open("GET", EVENT_PATH, "text/event-stream", 35_000);
            synchronized (state) {
                if (closed.get()) return;
                calls.add(connection);
            }
            code = connection.getResponseCode();
            if (code == 401 || code == 403) {
                synchronized (state) {
                    refuse(code);
                }
                return;
            }
            String mime = connection.getContentType();
            if (!success(code) || mime == null
                    || !mime.split(";", 2)[0].trim().equalsIgnoreCase("text/event-stream")) return;
            Set<String> seen = new LinkedHashSet<>();
            input = new BufferedInputStream(connection.getInputStream());
            EventReader events = new EventReader(input);
            for (byte[] event; !closed.get() && (event = events.next()) != null;) {
                JSONObject object = object(event);
                String type = text(object, "type");
                if (!type.equals("server.connected") && !EVENT_TYPES.contains(type)) continue;
                String id = text(object, "id");
                if (id.isEmpty() || utf8(id).length > 1024 || object.optJSONObject("data") == null) return;
                if (type.equals("server.connected")) {
                    synchronized (state) {
                        if (closed.get() || observed != 0) return;
                        epoch = observed = EPOCHS.incrementAndGet();
                        connected = true;
                        ready = false;
                        post("begin", origin, utf8(origin), "", observed, 0, 200);
                    }
                } else if (observed != 0) {
                    if (!seen.add(id)) continue;
                    if (seen.size() > RECENT_EVENTS) {
                        Iterator<String> oldest = seen.iterator();
                        oldest.next();
                        oldest.remove();
                    }
                    if (!emit(observed, "event", id, "", new Response(200, event))) return;
                }
            }
        } catch (java.net.SocketTimeoutException ignored) {
            problem = "OpenCode did not respond in time. Reconnecting…";
        } catch (UnknownHostException ignored) {
            problem = "Cannot resolve the server name. Check DNS or your VPN.";
        } catch (javax.net.ssl.SSLHandshakeException ignored) {
            problem = "Cannot verify the server’s TLS certificate.";
        } catch (java.net.ConnectException ignored) {
            problem = "Cannot connect to the server. Check the address and port.";
        } catch (IOException | JSONException ignored) {
            // HTTP and JSON errors can contain credentials or server data.
        } finally {
            HttpURLConnection[] pending;
            synchronized (state) {
                if (!closed.get() && (observed == 0 || current(observed)))
                    offline(problem == null ? streamFailure(code, observed) : problem, code);
                pending = takeCalls();
            }
            disconnect(pending);
            if (input != null) {
                try {
                    input.close();
                } catch (IOException ignored) {
                    // The epoch is already offline.
                }
            }
        }
    }

    private static String streamFailure(int code, long observed) {
        if (code == 0 && observed == 0) return "Could not reach the OpenCode service.";
        if (!success(code)) return "The server refused the V2 event stream.";
        return "The event stream ended. Reconnecting.";
    }

    static final class EventReader {
        private final InputStream input;
        private boolean skipLf;
        private boolean first = true;

        EventReader(InputStream input) {
            this.input = input;
        }

        private byte[] line() throws IOException {
            ByteArrayOutputStream bytes = new ByteArrayOutputStream(128);
            for (int ch; (ch = input.read()) != -1;) {
                if (skipLf) {
                    skipLf = false;
                    if (ch == '\n') continue;
                }
                if (ch == '\n' || ch == '\r') {
                    skipLf = ch == '\r';
                    return bytes.toByteArray();
                }
                if (bytes.size() == MIB) throw new IOException();
                bytes.write(ch);
            }
            return null;
        }

        byte[] next() throws IOException {
            ByteArrayOutputStream data = new ByteArrayOutputStream(256);
            boolean hasData = false;
            int size = 0;
            for (byte[] line; (line = line()) != null;) {
                int start = 0;
                if (first && line.length >= 3 && (line[0] & 255) == 0xef
                        && (line[1] & 255) == 0xbb && (line[2] & 255) == 0xbf) start = 3;
                first = false;
                if (line.length == start) {
                    if (hasData) return data.toByteArray();
                    size = 0;
                    continue;
                }
                if (line[start] == ':') continue;
                size += line.length + 1;
                if (size > MIB) throw new IOException();
                if (line.length - start < 4 || line[start] != 'd' || line[start + 1] != 'a'
                        || line[start + 2] != 't' || line[start + 3] != 'a') continue;
                int value = start + 4;
                if (value < line.length && line[value++] != ':') continue;
                if (value < line.length && line[value] == ' ') value++;
                if (hasData) data.write('\n');
                data.write(line, value, line.length - value);
                hasData = true;
            }
            return null;
        }
    }

    private HttpURLConnection open(String method, String path, String accept, int readTimeout)
            throws IOException {
        // Paths are local API paths built from constants and encoded parameters.
        HttpURLConnection connection = factory.open(new URL(origin + path));
        connection.setRequestMethod(method);
        connection.setConnectTimeout(8_000);
        connection.setReadTimeout(readTimeout);
        connection.setInstanceFollowRedirects(false);
        connection.setUseCaches(false);
        connection.setRequestProperty("Accept", accept);
        connection.setRequestProperty("Content-Type", "application/json");
        if (!method.equals("GET")) connection.setRequestProperty("Connection", "close");
        if (!authorization.isEmpty()) connection.setRequestProperty("Authorization", authorization);
        return connection;
    }

    private static final class Stale extends IOException {
        private static final long serialVersionUID = 1L;
    }

    private static final class Rejected extends IOException {
        private static final long serialVersionUID = 1L;
        final int code;

        Rejected(int code) { this.code = code; }
    }

    private static void requireSuccess(Response response) throws IOException {
        if (response.code == 401 || response.code == 403) throw new Rejected(response.code);
        if (!success(response.code)) throw new IOException();
    }

    private Response exchange(long expected, String method, String path, byte[] body,
                              String accept, int limit, boolean write, boolean readMissing)
            throws IOException {
        HttpURLConnection connection = open(method, path, accept, 15_000);
        boolean reusable = false;
        try {
            if (body != null) {
                connection.setDoOutput(true);
                // Android's HTTP implementation cannot replay a fixed-length streamed body.
                connection.setFixedLengthStreamingMode(body.length);
            }
            synchronized (state) {
                if (!current(expected) || (write && !ready)) throw new Stale();
                calls.add(connection);
            }
            if (body != null) {
                try (OutputStream output = connection.getOutputStream()) {
                    synchronized (state) {
                        if (!current(expected)) throw new IOException();
                    }
                    output.write(body);
                }
            }
            int code = connection.getResponseCode();
            if (code < 100) throw new IOException();
            if (code == 204 || (!success(code) && !(readMissing && code == 404))) {
                return new Response(code, new byte[0]);
            }
            try (InputStream input = success(code) ? connection.getInputStream() : connection.getErrorStream()) {
                Response response = new Response(code, collect(input, limit));
                reusable = method.equals("GET");
                return response;
            }
        } finally {
            boolean owned;
            synchronized (state) {
                owned = calls.remove(connection);
            }
            if (owned && !reusable) connection.disconnect();
        }
    }

    private static byte[] collect(InputStream input, int limit) throws IOException {
        if (input == null) return new byte[0];
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        byte[] buffer = new byte[8192];
        long deadline = System.nanoTime() + 30_000_000_000L;
        for (int size; (size = input.read(buffer)) != -1;) {
            if (size > limit - bytes.size() || System.nanoTime() - deadline >= 0) throw new IOException();
            bytes.write(buffer, 0, size);
        }
        return bytes.toByteArray();
    }

    private Response get(long expected, String path) throws IOException {
        return exchange(expected, "GET", path, null, "application/json", 8 * MIB, false, false);
    }

    private void requestLoop() {
        long observed = 0;
        long lastSerial = 0;
        while (!closed.get()) {
            long available;
            synchronized (state) {
                available = connected ? epoch : 0;
            }
            if (available != 0 && available != observed) {
                observed = available;
                lastSerial = 0;
                try {
                    inventory(observed);
                } catch (Rejected denied) {
                    synchronized (state) {
                        if (current(observed)) refuse(denied.code);
                    }
                } catch (java.net.SocketTimeoutException timeout) {
                    stopInventory(observed, "The server timed out during inventory. Reconnecting…");
                } catch (JSONException invalid) {
                    stopInventory(observed, "Invalid OpenCode inventory. Check the server version.");
                } catch (IOException ignored) {
                    stopInventory(observed, "Cannot finish the OpenCode inventory. Reconnecting…");
                }
            }
            if (closed.get()) return;
            byte[][] fields = new byte[6][];
            long[] numbers = new long[3];
            if (!mailbox.take(fields, numbers, 80) || closed.get()) continue;
            Command command = new Command(fields, numbers);
            if (!allowed(command.epoch) || command.epoch != observed) {
                fail(command, 409, CHANGED);
            } else if (command.serial <= lastSerial) {
                fail(command, 409, "This command was already handled.");
            } else {
                lastSerial = command.serial;
                serve(command);
            }
        }
    }

    private boolean allowed(long expected) {
        synchronized (state) {
            return current(expected) && ready;
        }
    }

    private void inventory(long expected) throws IOException, JSONException {
        snapshot(expected, "projects", "/api/project", "", false, true);
        Set<String> locations = new LinkedHashSet<>();
        locations.add("");
        Set<String> sessionsSeen = new HashSet<>();
        Set<String> owners = Collections.synchronizedSet(new LinkedHashSet<>());
        Set<String> cursors = new HashSet<>();
        String path = "/api/session?limit=256&order=asc";
        while (true) {
            Response response = get(expected, path);
            requireSuccess(response);
            JSONObject page = object(response.body);
            JSONArray sessions = page.getJSONArray("data");
            Object cursor = page.getJSONObject("cursor").get("next");
            for (int i = 0; i < sessions.length(); i++) {
                JSONObject session = sessions.optJSONObject(i);
                String id = text(session, "id");
                if (validId(id, "ses")) sessionsSeen.add(id);
                String location = text(session == null ? null : session.optJSONObject("location"), "directory");
                if (absoluteDirectory(location)) locations.add(location);
            }
            if (!emit(expected, "sessions", "", "", response)) throw new Stale();
            progress(expected, "Reading sessions   " + sessionsSeen.size());
            if (cursor == JSONObject.NULL) break;
            if (!(cursor instanceof String) || ((String) cursor).isEmpty()
                    || utf8((String) cursor).length > 8192 || sessions.length() == 0
                    || !cursors.add((String) cursor)) throw new IOException();
            path = "/api/session?limit=256&cursor=" + escape((String) cursor);
        }
        JSONObject active = (JSONObject) snapshot(expected, "active", "/api/session/active", "", true, false);
        for (Iterator<String> keys = active.keys(); keys.hasNext();) {
            String id = keys.next();
            if (validId(id, "ses")) owners.add(id);
        }
        rooms(expected);
        checkLocations(expected, loadedLocations(expected, locations), owners);
        for (String owner : owners) {
            if (sessionsSeen.contains(owner)) continue;
            Response response = get(expected, sessionPath(owner));
            if (response.code == 404) continue;
            requireSuccess(response);
            if (!owner.equals(text(object(response.body).getJSONObject("data"), "id"))) {
                throw new IOException();
            }
            if (!emit(expected, "person", owner, "", response)) throw new Stale();
        }
        catalog(expected, "");
        synchronized (state) {
            if (!current(expected)) throw new Stale();
            // A server can open the stream but reject a required inventory read.
            if (!accepted) {
                accepted = true;
                mailbox.authenticated();
            }
            ready = true;
            post("ready", "", new byte[0], "", expected, 0, 200);
        }
    }

    private Object snapshot(long expected, String type, String path, String directory, boolean object,
                            boolean bare) throws IOException, JSONException {
        Response response = get(expected, path);
        requireSuccess(response);
        Object data = bare ? json(response.body) : object(response.body).get("data");
        if (object ? !(data instanceof JSONObject) : !(data instanceof JSONArray)) throw new IOException();
        if (!emit(expected, type, "", directory, response)) throw new Stale();
        return data;
    }

    private void progress(long expected, String message) throws Stale {
        synchronized (state) {
            if (!current(expected)) throw new Stale();
            post("progress", "", utf8(message), "", expected, 0, 200);
        }
    }

    private Set<String> loadedLocations(long expected, Set<String> historical) throws IOException, JSONException {
        Response response = get(expected, "/api/debug/location");
        // Some reverse proxies block the debug subtree. Never omit pending requests in that case.
        if (response.code == 403 || response.code == 404 || response.code == 405) return historical;
        requireSuccess(response);
        Object body = json(response.body);
        if (!(body instanceof JSONArray)) throw new JSONException("Expected a list of locations");
        JSONArray array = (JSONArray) body;
        Set<String> loaded = new LinkedHashSet<>();
        loaded.add("");
        for (int i = 0; i < array.length(); ++i) {
            String folder = text(array.getJSONObject(i), "directory");
            if (!absoluteDirectory(folder)) throw new JSONException("Invalid location");
            loaded.add(folder);
        }
        return loaded;
    }

    private void checkLocations(long expected, Set<String> locations, Set<String> owners)
            throws IOException, JSONException {
        // Commands stay on the serial request worker. Only the initial reads can overlap.
        final int count = locations.size();
        final int workers = Math.min(count, 6);
        ExecutorService pool = Executors.newFixedThreadPool(workers, job -> new Thread(job, "office-location"));
        ExecutorCompletionService<Void> reads = new ExecutorCompletionService<>(pool);
        Iterator<String> folders = locations.iterator();
        progress(expected, "Checking requests   0 / " + count);
        try {
            int submitted = 0;
            for (int completed = 0; completed < count; ++completed) {
                while (submitted < completed + workers && folders.hasNext()) {
                    String query = locationQuery(folders.next());
                    reads.submit(() -> {
                        snapshotRequests(expected, "permissions", "/api/permission/request" + query, owners);
                        snapshotRequests(expected, "forms", "/api/form" + query, owners);
                        return null;
                    });
                    ++submitted;
                }
                reads.take().get();
                int done = completed + 1;
                if (done == count || done % ((count + 9) / 10) == 0)
                    progress(expected, "Checking requests   " + done + " / " + count);
            }
        } catch (InterruptedException stopped) {
            Thread.currentThread().interrupt();
            throw new Stale();
        } catch (ExecutionException failed) {
            Throwable cause = failed.getCause();
            if (cause instanceof JSONException) throw (JSONException) cause;
            if (cause instanceof IOException) throw (IOException) cause;
            throw new IOException("Location check failed");
        } finally {
            pool.shutdownNow();
        }
    }

    private void snapshotRequests(long expected, String type, String path, Set<String> owners)
            throws IOException, JSONException {
        Response response = get(expected, path);
        if (response.code == 404) return;
        requireSuccess(response);
        JSONArray requests = object(response.body).getJSONArray("data");
        if (requests.length() == 0) return;
        for (int i = 0; i < requests.length(); i++) {
            String owner = text(requests.optJSONObject(i), "sessionID");
            if (validId(owner, "ses")) owners.add(owner);
        }
        if (!emit(expected, type, "", "", response)) throw new Stale();
    }

    private Response rooms(long expected) {
        try {
            Response response = exchange(expected, "POST", "/api/rpc/superadmin/rooms", utf8("{\"input\":{}}"),
                    "application/json", 8 * MIB, false, false);
            if (!success(response.code)) return response;
            if (!object(response.body).getJSONObject("output").has("rooms")) throw new JSONException("rooms");
            return emit(expected, "rooms", "", "", response) ? response : new Response(409, new byte[0]);
        } catch (Stale ignored) {
            return new Response(409, new byte[0]);
        } catch (IOException | JSONException ignored) {
            return new Response(502, new byte[0]);
        }
    }

    private void catalog(long expected, String directory) throws IOException, JSONException {
        String query = locationQuery(directory);
        snapshot(expected, "agents", "/api/agent" + query, directory, false, false);
        snapshot(expected, "models", "/api/model" + query, directory, false, false);
    }

    private void serve(Command command) {
        try {
            switch (command.type) {
                case "rooms": {
                    Response response = rooms(command.epoch);
                    if (success(response.code)) result(command, response);
                    else fail(command, response.code, refusal(command.type, response.code, false));
                    return;
                }
                case "catalog":
                    if (!command.data.isEmpty() && !absoluteDirectory(command.data)) {
                        fail(command, 400, "The directory must be absolute.");
                        return;
                    }
                    catalog(command.epoch, command.data);
                    complete(command);
                    return;
                case "inspect": case "refresh": case "messages": case "usage": case "tower":
                    if (!validId(command.id, "ses")) {
                        fail(command, 400, "The session ID is invalid.");
                        return;
                    }
                    readCommand(command);
                    return;
                default:
                    Request request = action(command);
                    if (request == null) fail(command, 400, "The command or its input is invalid.");
                    else mutate(command, request);
            }
        } catch (Stale ignored) {
            fail(command, 409, CHANGED);
        } catch (IOException | JSONException ignored) {
            String message = command.type.equals("catalog") ? "Could not read the agent and model catalog."
                    : command.type.equals("usage") ? "Could not read context usage from OpenCode."
                    : "Could not read all session details.";
            fail(command, 502, message);
        }
    }

    private void readCommand(Command command) throws IOException, JSONException {
        long expected = command.epoch;
        String id = command.id;
        boolean read;
        switch (command.type) {
            case "tower":
                fail(command, 400, "Tower is not available on Android.");
                return;
            case "usage":
                usage(command);
                return;
            case "refresh":
                read = sessionRead(expected, "person", id, "");
                break;
            case "messages":
                read = sessionRead(expected, "messages", id, "/message?limit=32&order=desc");
                break;
            default:
                read = sessionRead(expected, "messages", id, "/message?limit=32&order=desc");
                read = sessionRead(expected, "requests", id, "/permission") && read;
                read = sessionRead(expected, "questions", id, "/form") && read;
                read = sessionRead(expected, "inbox", id, "/inbox") && read;
                read = sessionRead(expected, "diff", id, "/diff") && read;
                inspectAsset(expected, id);
        }
        if (read) complete(command);
        else if (!allowed(expected)) fail(command, 409, CHANGED);
        else fail(command, 502, "Could not read all session details.");
    }

    private boolean sessionRead(long expected, String type, String id, String suffix) {
        try {
            Response response = get(expected, sessionPath(id) + suffix);
            if (!success(response.code)) return false;
            Object data = object(response.body).get("data");
            if (type.equals("person")) {
                if (!(data instanceof JSONObject) || !id.equals(text((JSONObject) data, "id"))) return false;
            } else if (!(data instanceof JSONArray)) return false;
            return emit(expected, type, id, "", response);
        } catch (IOException | JSONException ignored) {
            return false;
        }
    }

    private void usage(Command command) throws IOException, JSONException {
        String path = experimentalSession(command.id) + "/context/usage?topItems=1&includeText=false";
        Response response = exchange(command.epoch, "GET", path, null, "application/json", MIB, false, true);
        if (!success(response.code)) {
            String reason = refusal("usage", response.code, false);
            if (response.code == 404) {
                String tag = "";
                try {
                    tag = text(object(response.body), "_tag");
                } catch (JSONException ignored) {
                    // Older services can return plain text for an unknown route.
                }
                reason = tag.equals("SessionNotFoundError")
                        ? "OpenCode could not find this session. Refresh the session list." : NO_USAGE;
            } else if (response.code == 405 || response.code == 501) {
                reason = NO_USAGE;
            } else if (response.code == 400) {
                reason = "OpenCode rejected the context usage request. Check that the selected server supports it.";
            }
            fail(command, response.code, reason);
            return;
        }
        boolean valid;
        try {
            JSONObject data = object(response.body).getJSONObject("data");
            JSONObject window = data.getJSONObject("window");
            valid = command.id.equals(text(data, "sessionID")) && nonnegativeInteger(window.opt("measured"))
                    && nonnegativeInteger(window.opt("limit"));
        } catch (JSONException ignored) {
            valid = false;
        }
        if (!valid) fail(command, 502, "OpenCode returned invalid context usage for this session.");
        else if (!emit(command.epoch, "usage", command.id, "", response)) fail(command, 409, CHANGED);
        else complete(command);
    }

    private void inspectAsset(long expected, String id) {
        try {
            Response list = get(expected, experimentalSession(id) + "/asset?type=image&order=desc&limit=6");
            if (!success(list.code)) return;
            JSONArray assets = object(list.body).getJSONArray("data");
            for (int i = 0; i < Math.min(assets.length(), 6); i++) {
                JSONObject asset = assets.optJSONObject(i);
                if (asset == null || !id.equals(text(asset, "sessionID")) || asset.optLong("bytes") > IMAGE_LIMIT) continue;
                String mime = text(asset, "mime");
                if (!mime.equals("image/png") && !mime.equals("image/jpeg") && !mime.equals("image/webp")) continue;
                try {
                    String path = assetPath(expected, id, asset);
                    if (path.isEmpty()) continue;
                    Response image = exchange(expected, "GET", path, null, mime, IMAGE_LIMIT, false, false);
                    if (success(image.code) && imageSignature(image.body, mime)) {
                        emit(expected, "asset", id, mime, image);
                        return;
                    }
                } catch (Stale stale) {
                    return;
                } catch (IOException | JSONException ignored) {
                    // Another listed image can still be available.
                }
            }
        } catch (IOException | JSONException ignored) {
            // Assets are optional.
        }
    }

    private String assetPath(long expected, String id, JSONObject asset) throws IOException, JSONException {
        String blob = text(asset, "blobID");
        if (validId(blob, "blob_")) return "/api/experimental/blob/" + escape(blob) + "/content";
        String path = text(asset, "path");
        if (!text(asset, "environmentID").equals("local") || !absoluteDirectory(path)) return "";
        Response response = get(expected, sessionPath(id));
        if (!success(response.code)) return "";
        JSONObject person = object(response.body).getJSONObject("data");
        if (!id.equals(text(person, "id"))) return "";
        String directory = text(person.optJSONObject("location"), "directory");
        if (!absoluteDirectory(directory)) return "";
        return localAssetPath(directory, path);
    }

    static String localAssetPath(String directory, String file) {
        String root = directory;
        if (!directory.startsWith("/")) {
            root = directory.replace('\\', '/');
            file = file.replace('\\', '/');
        }
        int end = root.length();
        while (end > 0 && root.charAt(end - 1) == '/') end--;
        String prefix = root.substring(0, end) + "/";
        if (!file.startsWith(prefix)) return "";
        StringBuilder path = new StringBuilder("/api/fs/read");
        for (String part : file.substring(prefix.length()).split("/", -1)) {
            // Keep path segments unambiguous in URL and file server decoders.
            if (part.isEmpty() || part.equals(".") || part.equals("..") || part.indexOf('\\') >= 0) return "";
            path.append('/').append(escape(part));
        }
        return path.append(locationQuery(directory)).toString();
    }

    static boolean imageSignature(byte[] bytes, String mime) {
        switch (mime) {
            case "image/png":
                return prefix(bytes, 0, 0x89, 'P', 'N', 'G', 13, 10, 26, 10);
            case "image/jpeg":
                return prefix(bytes, 0, 0xff, 0xd8, 0xff);
            case "image/webp":
                return prefix(bytes, 0, 'R', 'I', 'F', 'F') && prefix(bytes, 8, 'W', 'E', 'B', 'P');
            default:
                return false;
        }
    }

    private static boolean prefix(byte[] bytes, int offset, int... signature) {
        if (bytes.length < offset + signature.length) return false;
        for (int i = 0; i < signature.length; i++) {
            if ((bytes[offset + i] & 255) != signature[i]) return false;
        }
        return true;
    }

    private void mutate(Command command, Request request) {
        Response response;
        try {
            response = write(command.epoch, request);
        } catch (Stale ignored) {
            fail(command, 409, "The connection changed before the command was sent.");
            return;
        } catch (IOException ignored) {
            fail(command, 0, UNKNOWN);
            return;
        }
        if (!success(response.code)) {
            boolean empty = command.type.equals("fork") && response.code == 400 && emptyHistory(command);
            fail(command, response.code, refusal(command.type, response.code, empty));
            return;
        }
        boolean newborn = command.type.equals("create") || command.type.equals("child") || command.type.equals("fork");
        if (!newborn) {
            result(command, response);
            return;
        }
        String id = createdId(response);
        if (!validId(id, "ses") || id.equals(command.id)) {
            fail(command, 502, "The service did not return a new session. Check the session list before trying again.");
            return;
        }
        if (!command.type.equals("fork") && !command.extra.isEmpty()) {
            try {
                Response task = write(command.epoch, prompt(id, command.extra, "queue"));
                if (!success(task.code)) {
                    emit(command.epoch, "person", id, "", response);
                    fail(command, task.code, "The session was created. Open it to review the first task. "
                            + refusal("queue", task.code, false));
                    return;
                }
            } catch (IOException | JSONException ignored) {
                emit(command.epoch, "person", id, "", response);
                fail(command, 502, "The session was created. The first task was not confirmed. Check its inbox before trying again.");
                return;
            }
        }
        result(command, response);
    }

    private Response write(long expected, Request request) throws IOException {
        return exchange(expected, request.method, request.path, request.body, "application/json", 2 * MIB, true, false);
    }

    private boolean emptyHistory(Command command) {
        try {
            Response response = exchange(command.epoch, "GET", sessionPath(command.id) + "/message?limit=1",
                    null, "application/json", 16 * 1024, false, false);
            return success(response.code) && object(response.body).getJSONArray("data").length() == 0;
        } catch (IOException | JSONException ignored) {
            return false;
        }
    }

    private static String createdId(Response response) {
        try {
            return text(object(response.body).getJSONObject("data"), "id");
        } catch (JSONException ignored) {
            return "";
        }
    }

    static Request action(Command command) {
        if (command.oversize) return null;
        try {
            if (command.type.equals("create") || command.type.equals("child")) {
                JSONObject body = new JSONObject();
                if (command.type.equals("child")) {
                    if (!validId(command.id, "ses")) return null;
                    body.put("parentID", command.id);
                } else {
                    if (!command.id.isEmpty() || !absoluteDirectory(command.data)) return null;
                    body.put("location", new JSONObject().put("directory", command.data));
                }
                if (!command.arg.isEmpty()) body.put("title", command.arg);
                if (!command.option.isEmpty()) body.put("agent", command.option);
                return new Request("POST", "/api/session", body);
            }
            if (!validId(command.id, "ses")) return null;
            String path = sessionPath(command.id);
            switch (command.type) {
                case "steer": case "queue":
                    return command.data.isEmpty() ? null : prompt(command.id, command.data, command.type);
                case "interrupt":
                    return new Request("POST", path + "/interrupt?resume=false", null);
                case "fork":
                    return new Request("POST", path + "/fork", new JSONObject());
                case "rename":
                    return command.data.codePoints().allMatch(ch -> Character.isWhitespace(ch) || Character.isSpaceChar(ch)) ? null
                            : new Request("PATCH", path, new JSONObject().put("title", command.data));
                case "archive": case "restore":
                    return new Request("PATCH", path, new JSONObject().put("archived", command.type.equals("archive")));
                case "agent":
                    return command.data.isEmpty() ? null
                            : new Request("POST", path + "/agent", new JSONObject().put("agent", command.data));
                case "model": {
                    int split = command.data.indexOf('/');
                    if (split <= 0 || split == command.data.length() - 1) return null;
                    JSONObject model = new JSONObject().put("providerID", command.data.substring(0, split))
                            .put("id", command.data.substring(split + 1));
                    return new Request("POST", path + "/model", new JSONObject().put("model", model));
                }
                case "cancel":
                    return !validId(command.arg, "msg_") ? null
                            : new Request("DELETE", path + "/inbox/" + escape(command.arg), null);
                case "permission":
                    if (!validId(command.arg, "per") || !(command.data.equals("once") || command.data.equals("reject"))) return null;
                    return new Request("POST", path + "/permission/" + escape(command.arg) + "/reply",
                            new JSONObject().put("decision", command.data));
                case "answer":
                    if (!validId(command.arg, "frm_")) return null;
                    JSONObject answer = object(utf8(command.data));
                    if (!validAnswer(answer)) return null;
                    return new Request("POST", path + "/form/" + escape(command.arg) + "/reply",
                            new JSONObject().put("answer", answer));
                default:
                    return null;
            }
        } catch (JSONException ignored) {
            return null;
        }
    }

    private static Request prompt(String id, String text, String delivery) throws JSONException {
        return new Request("POST", sessionPath(id) + "/prompt",
                new JSONObject().put("id", "msg_" + UUID.randomUUID().toString().replace("-", ""))
                        .put("text", text).put("delivery", delivery));
    }

    private static boolean validAnswer(JSONObject answer) {
        for (Iterator<String> keys = answer.keys(); keys.hasNext();) {
            Object value = answer.opt(keys.next());
            if (value instanceof JSONArray) {
                JSONArray list = (JSONArray) value;
                for (int i = 0; i < list.length(); i++) {
                    if (!(list.opt(i) instanceof String)) return false;
                }
            } else if (!(value instanceof String || value instanceof Number || value instanceof Boolean)) {
                return false;
            }
        }
        return true;
    }

    private void complete(Command command) {
        result(command, new Response(204, new byte[0]));
    }

    private void fail(Command command, int code, String message) {
        result(command, new Response(code, utf8("{\"message\":" + JSONObject.quote(message) + "}")));
    }

    private void result(Command command, Response response) {
        synchronized (state) {
            post("result", command.id, response.body, command.type, command.epoch, command.serial, response.code);
        }
    }

    private static String refusal(String verb, int code, boolean emptyHistory) {
        switch (code) {
            case 400: case 422:
                switch (verb) {
                    case "fork":
                        return emptyHistory ? "This session has no messages to fork. Choose a session with conversation history."
                                : "OpenCode refused the fork. If the session has no conversation history, choose another session.";
                    case "answer": return "OpenCode rejected the answer. Review the form fields and submit again.";
                    case "permission": return "OpenCode rejected the permission reply. Refresh the session and review the request.";
                    case "create": return "OpenCode rejected the new session. Check the project directory and selected agent.";
                    case "child": return "OpenCode rejected the child session. Check the parent session and selected agent.";
                    case "agent": return "OpenCode rejected the agent. Refresh the catalog and select an available agent.";
                    case "model": return "OpenCode rejected the model. Refresh the catalog and select an available model.";
                    default: return "OpenCode rejected the command input. Review the values you entered.";
                }
            case 401: return "OpenCode did not accept the credentials. Check the password for the selected server.";
            case 403: return "This command is not allowed. Check your access on the selected server.";
            case 404:
                switch (verb) {
                    case "create": return "OpenCode could not find the project location. Choose an existing project directory.";
                    case "child": return "OpenCode could not find the parent session. Refresh the session list and select a parent.";
                    case "permission": return "The session, location or permission request is no longer available. Refresh the session before replying.";
                    case "answer": return "The session, location or form is no longer available. Refresh the session before answering.";
                    case "cancel": return "The session or inbox item is no longer available. Refresh the inbox before cancelling.";
                    case "rooms": return "Shared addresses are unavailable. Check that the Superadmin plugin is enabled on this server.";
                    default: return "OpenCode could not find the target. Refresh the session list and select the target again.";
                }
            case 409: return verb.equals("answer")
                    ? "Refresh the session to check whether the form still needs an answer."
                    : "The command conflicts with the current server state. Refresh the session before deciding what to do next.";
            case 429: return "The server is limiting requests. Wait before sending another command.";
            case 503: return "The service is temporarily unavailable. Check that OpenCode is running before sending another command.";
            default:
                if (code >= 300 && code < 400) return "The server redirected the command. Check the selected server address.";
                if (code >= 500) return verb.equals("rooms")
                        ? "Could not read shared addresses. Check the connection and the Superadmin plugin."
                        : "The server could not complete the command. Check the session and the service.";
                return "OpenCode refused the command (HTTP " + code + "). Refresh the office and review the target.";
        }
    }

    static final class Command {
        final String type, id, data, arg, extra, option;
        final long epoch, serial;
        final boolean oversize;

        Command(byte[][] fields, long[] numbers) {
            type = string(fields[0]);
            id = string(fields[1]);
            data = string(fields[2]);
            arg = string(fields[3]);
            extra = string(fields[4]);
            option = string(fields[5]);
            epoch = numbers[0];
            serial = numbers[1];
            boolean large = false;
            for (int i = 2; i < fields.length; i++) large |= fields[i] != null && fields[i].length > MIB;
            oversize = large;
        }
    }

    static final class Request {
        final String method, path;
        final byte[] body;

        Request(String method, String path, JSONObject body) {
            this.method = method;
            this.path = path;
            this.body = body == null ? new byte[0] : utf8(body.toString());
        }
    }

    private static final class Response {
        final int code;
        final byte[] body;

        Response(int code, byte[] body) {
            this.code = code;
            this.body = body;
        }
    }

    private static Object json(byte[] bytes) throws JSONException {
        String input = string(bytes);
        // Android's JSON parser recurses through containers.
        int depth = 0;
        char quote = 0;
        for (int i = 0; i < input.length(); i++) {
            char ch = input.charAt(i);
            if (quote != 0) {
                if (ch == '\\') i++;
                else if (ch == quote) quote = 0;
            } else if (ch == '"' || ch == '\'') {
                quote = ch;
            } else if (ch == '{' || ch == '[') {
                if (++depth > 64) throw new JSONException("JSON nesting limit");
            } else if (ch == '}' || ch == ']') {
                if (--depth < 0) throw new JSONException("JSON nesting");
            } else if (ch == '/' || ch == '#' || ch == '\0') {
                // Reject comments so they cannot make the parser see a different nesting depth.
                throw new JSONException("Unexpected JSON character");
            }
        }
        JSONTokener parser = new JSONTokener(input);
        Object result = parser.nextValue();
        if (parser.nextClean() != 0) throw new JSONException("Trailing JSON");
        return result;
    }

    private static JSONObject object(byte[] bytes) throws JSONException {
        Object value = json(bytes);
        if (value instanceof JSONObject) return (JSONObject) value;
        throw new JSONException("Expected a JSON object");
    }

    private static String text(JSONObject object, String key) {
        Object value = object == null ? null : object.opt(key);
        return value instanceof String ? (String) value : "";
    }

    private static boolean nonnegativeInteger(Object number) {
        return (number instanceof Integer || number instanceof Long) && ((Number) number).longValue() >= 0;
    }

    private static boolean success(int code) {
        return code >= 200 && code < 300;
    }

    private static boolean validId(String id, String prefix) {
        if (id.length() <= prefix.length() || id.length() > 256 || !id.startsWith(prefix)) return false;
        for (int i = 0; i < id.length(); i++) {
            char ch = id.charAt(i);
            if (!letter(ch) && !(ch >= '0' && ch <= '9') && ch != '-' && ch != '_') return false;
        }
        return true;
    }

    private static boolean absoluteDirectory(String path) {
        if (path.indexOf('\0') >= 0) return false;
        return path.startsWith("/") || path.startsWith("\\\\") || (path.length() >= 3 && letter(path.charAt(0))
                && path.charAt(1) == ':' && (path.charAt(2) == '/' || path.charAt(2) == '\\'));
    }

    private static boolean letter(int ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
    }

    private static String experimentalSession(String id) {
        return "/api/experimental/session/" + escape(id);
    }

    private static String sessionPath(String id) {
        return "/api/session/" + escape(id);
    }

    private static String locationQuery(String directory) {
        return directory.isEmpty() ? "" : "?location%5Bdirectory%5D=" + escape(directory);
    }

    private static String escape(String text) {
        StringBuilder escaped = new StringBuilder(text.length());
        String hex = "0123456789ABCDEF";
        for (byte value : utf8(text)) {
            int ch = value & 255;
            if (letter(ch) || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.' || ch == '~') {
                escaped.append((char) ch);
            } else {
                escaped.append('%').append(hex.charAt(ch >> 4)).append(hex.charAt(ch & 15));
            }
        }
        return escaped.toString();
    }

    private static byte[] utf8(String value) {
        return value.getBytes(StandardCharsets.UTF_8);
    }

    private static String string(byte[] value) {
        return value == null ? "" : new String(value, StandardCharsets.UTF_8);
    }
}
