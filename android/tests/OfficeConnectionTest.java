package software.froment.superadmin;

import com.sun.net.httpserver.HttpExchange;
import com.sun.net.httpserver.HttpServer;
import org.json.JSONObject;

import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.SequenceInputStream;
import java.net.HttpURLConnection;
import java.net.InetSocketAddress;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Set;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.CopyOnWriteArrayList;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.function.Predicate;

public final class OfficeConnectionTest {
    private static final String SESSION = "ses_test";
    private static final String SECRET = "fake-password";
    private static final String AUTH = "Basic b3BlbmNvZGU6ZmFrZS1wYXNzd29yZA==";
    private static final String EMPTY = "{\"data\":[]}";
    private static final String PERSON = "{\"id\":\"ses_test\",\"location\":{\"directory\":\"/sample dir\"}}";
    private static final String ARCHIVED = "{\"id\":\"ses_archived\",\"location\":{\"directory\":\"/archive\"},"
            + "\"time\":{\"archived\":42}}";

    public static void main(String[] args) throws Exception {
        // A worker can fail even after the last mailbox assertion.
        Thread.setDefaultUncaughtExceptionHandler((thread, failure) -> {
            System.err.println("Uncaught exception in " + thread.getName());
            failure.printStackTrace();
            System.exit(1);
        });
        origins();
        eventFraming();
        commands();
        closeDuringInventory();
        exchange();
        loadedLocations();
        for (int status : new int[]{401, 403}) {
            rejection(status, false, false);
            rejection(status, false, true);
            rejection(status, true, false);
            rejection(status, true, true);
        }
        System.out.println("OfficeConnection checks passed");
    }

    private static void origins() {
        check(OfficeConnection.origin("HTTPS://EXAMPLE.COM:443/").equals("https://example.com"), "HTTPS origin");
        check(OfficeConnection.origin("https://example.com:8443").equals("https://example.com:8443"), "custom port");
        check(OfficeConnection.origin("http://[::1]:4096/").equals("http://[::1]:4096"), "IPv6 loopback");
        check(OfficeConnection.origin("http://localhost:80").equals("http://localhost"), "default HTTP port");
        check(OfficeConnection.origin("http://workhorse:4096").equals("http://workhorse:4096"), "Tailscale name");
        check(OfficeConnection.origin("HTTP://WORKHORSE:4096/").equals("http://workhorse:4096"), "normalized HTTP");
        check(OfficeConnection.origin("http://100.90.80.70:4096").equals("http://100.90.80.70:4096"), "Tailscale IP");
        for (String invalid : List.of("file://example.com", "http://localhost@evil.example",
                "https://user:secret@example.com", "https://example.com?",
                "https://example.com#", "https://example.com/path", "https://example.com:",
                "https://example.com:0", "https://example.com:65536", "https://[::1%25lo]",
                "https://example.com\\@other.net", "https://example.com/%2f", " https://example.com")) {
            check(OfficeConnection.origin(invalid).isEmpty(), "invalid origin: " + invalid);
        }
    }

    private static void eventFraming() throws IOException {
        OfficeConnection.EventReader reader = reader("\ufeff: heartbeat\r\n\r\n"
                + "id: x\rdata: {\"type\":\r\ndata:  \"server.connected\"}\n\r"
                + ": keepalive\n\n"
                + "data: partial without delimiter\n");
        check(string(reader.next()).equals("{\"type\":\n \"server.connected\"}"), "multiline event");
        check(reader.next() == null, "incomplete event");
        try {
            reader("data:" + "x".repeat(1024 * 1024) + "\n\n").next();
            throw new AssertionError("oversized SSE line");
        } catch (IOException expected) {
            // Expected.
        }
        try {
            String line = "data:" + "x".repeat(550_000) + "\n";
            reader(line + line + "\n").next();
            throw new AssertionError("oversized multiline event");
        } catch (IOException expected) {
            // Expected.
        }
    }

    private static void commands() throws Exception {
        OfficeConnection.Request rename = OfficeConnection.action(command(1, 1, "rename", SESSION, "  title "));
        check(rename.method.equals("PATCH") && rename.path.equals("/api/session/" + SESSION), "rename request");
        check(new JSONObject(string(rename.body)).getString("title").equals("  title "), "preserve title");
        OfficeConnection.Request interrupt = OfficeConnection.action(command(1, 1, "interrupt", SESSION, ""));
        check(interrupt.path.endsWith("/interrupt?resume=false") && interrupt.body.length == 0, "interrupt");
        OfficeConnection.Request cancel = OfficeConnection.action(command(1, 1, "cancel", SESSION, "", "msg_pending"));
        check(cancel.method.equals("DELETE") && cancel.path.endsWith("/inbox/msg_pending"), "cancel");
        check(OfficeConnection.action(command(1, 1, "permission", SESSION, "always", "per_request")) == null,
                "no persistent permission grant");
        for (String decision : List.of("once", "reject")) {
            OfficeConnection.Request permission =
                    OfficeConnection.action(command(1, 1, "permission", SESSION, decision, "per_request"));
            check(permission.path.equals("/api/session/" + SESSION + "/permission/per_request/reply")
                    && new JSONObject(string(permission.body)).getString("decision").equals(decision),
                    "permission reply is bound to the session, request and decision");
        }
        check(OfficeConnection.action(command(1, 1, "answer", SESSION, "{\"value\":null}", "frm_request")) == null,
                "reject null answer");
        check(OfficeConnection.action(command(1, 1, "answer", SESSION, "{\"value\":[3]}", "frm_request")) == null,
                "reject non-string answer lists");
        OfficeConnection.Request answer = OfficeConnection.action(
                command(1, 1, "answer", SESSION, "{\"value\":[\"yes\"]}", "frm_request"));
        check(new JSONObject(string(answer.body)).has("answer"), "wrap a valid answer");
        check(OfficeConnection.localAssetPath("/work", "/workspace/a.png").isEmpty(), "asset outside project");
        check(OfficeConnection.localAssetPath("/work", "/work/images/../a.png").isEmpty(), "asset dot segment");
        check(OfficeConnection.localAssetPath("C:\\Work", "C:\\Work\\a b.png")
                .equals("/api/fs/read/a%20b.png?location%5Bdirectory%5D=C%3A%5CWork"), "asset URL");
        check(OfficeConnection.imageSignature(new byte[] {(byte) 0xff, (byte) 0xd8, (byte) 0xff},
                "image/jpeg"), "JPEG magic");
        check(!OfficeConnection.imageSignature(bytes("error page"), "image/png"), "invalid image");
    }

    private static void closeDuringInventory() throws Exception {
        BlockedCall stream = new BlockedCall("/api/event");
        BlockedCall project = new BlockedCall("/api/project");
        OfficeConnection client = new OfficeConnection("http://127.0.0.1", "", new Mailbox(), url -> {
            if (url.getPath().equals("/api/event")) return stream;
            check(url.getPath().equals("/api/project"), "unexpected inventory request");
            return project;
        });
        try {
            client.start();
            check(stream.reading.await(3, TimeUnit.SECONDS), "stream read started");
            check(project.reading.await(3, TimeUnit.SECONDS), "inventory read started");
        } finally {
            client.close();
        }
        client.close();
        stream.checkStopped();
        project.checkStopped();
    }

    private static final class BlockedCall extends HttpURLConnection {
        final CountDownLatch reading = new CountDownLatch(1);
        final CompletableFuture<Void> cancelled = new CompletableFuture<>();
        final AtomicInteger disconnects = new AtomicInteger();
        Thread reader;

        BlockedCall(String path) throws IOException {
            super(new URL("http://127.0.0.1" + path));
        }

        @Override public void connect() {}
        @Override public boolean usingProxy() { return false; }
        @Override public int getResponseCode() { return 200; }
        @Override public String getContentType() { return "text/event-stream"; }

        @Override public InputStream getInputStream() {
            String hello = url.getPath().equals("/api/event")
                    ? "data: {\"type\":\"server.connected\",\"id\":\"start\",\"data\":{}}\n\n" : "";
            return new SequenceInputStream(new ByteArrayInputStream(bytes(hello)), new InputStream() {
                @Override public int read() throws IOException {
                    reader = Thread.currentThread();
                    reading.countDown();
                    // Like a socket read, wait for disconnect even if the worker is interrupted.
                    cancelled.orTimeout(5, TimeUnit.SECONDS).join();
                    throw new IOException("cancelled");
                }
            });
        }

        @Override public void disconnect() {
            disconnects.incrementAndGet();
            cancelled.complete(null);
        }

        void checkStopped() throws InterruptedException {
            reader.join(3000);
            check(!reader.isAlive(), url.getPath() + " reader did not stop");
            check(disconnects.get() == 1, url.getPath() + " must disconnect exactly once");
        }
    }

    private static void exchange() throws Exception {
        Mailbox mailbox = new Mailbox();
        try (Fixture fixture = new Fixture(mailbox.firstEvent)) {
            OfficeConnection client = new OfficeConnection(fixture.origin(), SECRET, mailbox);
            try {
                client.start();
                Packet first = mailbox.await(packet -> packet.type().equals("ready"));
                long epoch = first.numbers[0];
                check(epoch > 0, "live epoch");
                check(mailbox.received.stream().filter(packet -> packet.type().equals("sessions")).count() == 2,
                        "both pages published");
                check(mailbox.received.stream().filter(packet -> packet.type().equals("event")).count() == 2,
                        "duplicate event suppressed");
                check(mailbox.received.stream().filter(packet -> packet.type().equals("event"))
                        .allMatch(packet -> packet.data().contains("\"sessionID\":\"ses_test\"")),
                        "raw V2 events retain their session ID");
                check(mailbox.received.stream().anyMatch(packet -> packet.type().equals("permissions")),
                        "open requests published");
                check(mailbox.received.stream().anyMatch(packet -> packet.type().equals("person")
                        && string(packet.fields[1]).equals("ses_request")), "missing permission owner fetched before ready");
                check(mailbox.received.stream().anyMatch(packet -> packet.type().equals("person")
                        && string(packet.fields[1]).equals("ses_active")), "missing active session fetched before ready");
                check(fixture.requestQueries.contains("permissions:?location%5Bdirectory%5D=%2Farchive")
                        && fixture.requestQueries.contains("forms:?location%5Bdirectory%5D=%2Farchive"),
                        "archived session location queried");
                check(fixture.errors.isEmpty(), "valid authentication and pagination");

                mailbox.send(epoch, 1, "queue", SESSION, "  exact text \n");
                Packet queuedResult = mailbox.result(1, epoch);
                check(queuedResult.numbers[2] == 202, "queue succeeded");
                check(queuedResult.arg().equals("queue") && string(queuedResult.fields[1]).equals(SESSION),
                        "result retains command and session identity");
                mailbox.send(epoch, 1, "queue", SESSION, "duplicate command");
                check(mailbox.result(1, epoch).numbers[2] == 409, "duplicate serial refused");
                mailbox.send(epoch, 2, "steer", SESSION, "next");
                check(mailbox.result(2, epoch).numbers[2] == 202, "steer succeeded");
                JSONObject queued = new JSONObject(fixture.prompts.get(0));
                JSONObject steered = new JSONObject(fixture.prompts.get(1));
                check(queued.getString("text").equals("  exact text \n"), "prompt was unchanged");
                check(queued.getString("delivery").equals("queue") && steered.getString("delivery").equals("steer"),
                        "delivery modes");
                check(queued.getString("id").startsWith("msg_") && !queued.getString("id").equals(steered.getString("id")),
                        "distinct message IDs");

                mailbox.send(epoch, 3, "queue", SESSION, "redirect");
                Packet redirect = mailbox.result(3, epoch);
                check(redirect.numbers[2] == 307, "write redirect refused: HTTP " + redirect.numbers[2]
                        + ", prompts received: " + fixture.prompts.size());
                check(fixture.followed.get() == 0 && !redirect.data().contains(SECRET), "no redirect and no error body");
                mailbox.send(epoch, 4, "queue", SESSION, "drop");
                check(mailbox.result(4, epoch).numbers[2] == 0, "lost write has unknown result");
                check(fixture.prompts.size() == 4, "lost write was not replayed");

                mailbox.send(epoch, 5, "usage", SESSION, "");
                check(mailbox.result(5, epoch).numbers[2] == 204, "usage succeeded");
                check(mailbox.received.stream().anyMatch(packet -> packet.type().equals("usage")
                        && string(packet.fields[1]).equals(SESSION)), "usage is bound to the session");

                mailbox.send(epoch, 6, "interrupt", SESSION, "");
                check(mailbox.result(6, epoch).numbers[2] == 0, "lost interrupt has unknown result");
                mailbox.send(epoch, 7, "cancel", SESSION, "", "msg_pending");
                check(mailbox.result(7, epoch).numbers[2] == 0, "lost cancellation has unknown result");
                check(fixture.bodylessWrites.equals(List.of("POST /api/session/ses_test/interrupt?resume=false",
                        "DELETE /api/session/ses_test/inbox/msg_pending")), "bodyless mutations were not replayed");

                fixture.releaseStream.countDown();
                mailbox.await(packet -> packet.type().equals("offline") && packet.numbers[0] == epoch);
                Packet second = mailbox.await(packet -> packet.type().equals("ready") && packet.numbers[0] > epoch);
                check(mailbox.received.stream().anyMatch(packet -> packet.numbers[0] == second.numbers[0]
                        && packet.type().equals("permissions")), "default permissions fetched with an empty inventory");
                check(mailbox.received.stream().anyMatch(packet -> packet.numbers[0] == second.numbers[0]
                        && packet.type().equals("forms")), "default forms fetched with an empty inventory");
                mailbox.send(epoch, 8, "queue", SESSION, "stale");
                check(mailbox.result(8, epoch).numbers[2] == 409, "old epoch refused");
                mailbox.send(second.numbers[0], 1, "catalog", "", "/sample dir");
                check(mailbox.result(1, second.numbers[0]).numbers[2] == 204, "catalog in new epoch");
                check(mailbox.received.stream().anyMatch(packet -> packet.type().equals("agents")
                        && packet.arg().equals("/sample dir")), "catalog echoes directory");
                check(fixture.prompts.size() == 4 && fixture.errors.isEmpty(), "no stale write or bad request");
            } finally {
                client.close();
            }
        }
    }

    private static void loadedLocations() throws Exception {
        Mailbox mailbox = new Mailbox();
        try (Fixture fixture = new Fixture(mailbox.firstEvent)) {
            fixture.large = true;
            OfficeConnection client = new OfficeConnection(fixture.origin(), SECRET, mailbox);
            try {
                client.start();
                Packet ready = mailbox.await(packet -> packet.type().equals("ready") || packet.type().equals("offline"));
                check(ready.type().equals("ready"), "large office completed");
                check(fixture.requestQueries.size() == 66 * 2, "only the default and 65 loaded locations");
                check(fixture.requestQueries.stream().noneMatch(s -> s.contains("closed")), "no old folders reactivated");
                check(fixture.requestQueries.contains("forms:?location%5Bdirectory%5D=%2Fextra"),
                        "a loaded location can be absent from the session pages");
                check(fixture.peak.get() > 1 && fixture.peak.get() <= 6, "bounded simultaneous reads");
                check(mailbox.received.stream().anyMatch(p -> p.type().equals("progress")
                        && p.data().endsWith("66 of 66")), "read progress reported");
                check(mailbox.received.stream().filter(p -> p.type().equals("sessions")).count() == 15,
                        "all 3646 sessions were paged");
                check(mailbox.authenticated.get() == 1 && mailbox.refused.get() == 0, "remember an accepted sign-in once");
                check(fixture.errors.isEmpty(), "large inventory requests");
            } finally {
                client.close();
            }
        }
    }

    private static void rejection(int status, boolean reconnect, boolean project) throws Exception {
        Mailbox mailbox = new Mailbox();
        try (Fixture fixture = new Fixture(mailbox.firstEvent)) {
            OfficeConnection client = new OfficeConnection(fixture.origin(), SECRET, mailbox);
            try {
                if (reconnect) {
                    client.start();
                    mailbox.await(packet -> packet.type().equals("ready"));
                    check(mailbox.authenticated.get() == 1, "save the first successful inventory");
                }
                if (project) fixture.projectRejection = status;
                else fixture.rejection = status;
                if (reconnect) fixture.releaseStream.countDown();
                else client.start();
                Packet offline = mailbox.await(packet -> packet.type().equals("offline") && packet.numbers[2] == status);
                check(!offline.data().contains(SECRET), "safe sign-in failure");
                fixture.releaseStream.countDown();
                fixture.stopStream.countDown();
                mailbox.awaitWorkers();
                check(mailbox.refused.get() == 1, "reject exactly once");
                check(mailbox.authenticated.get() == (reconnect ? 1 : 0), "never save a rejected sign-in");
                check(fixture.streams.get() == (reconnect ? 2 : 1), "no retry after rejection");
                if (!reconnect) check(fixture.requestQueries.isEmpty(), "no location reads after rejection");
                check(fixture.errors.isEmpty(), "rejection fixture requests");
            } finally {
                client.close();
            }
        }
    }

    private static final class Fixture implements AutoCloseable {
        final HttpServer server = HttpServer.create(new InetSocketAddress("127.0.0.1", 0), 0);
        final ExecutorService executor = Executors.newCachedThreadPool();
        final CountDownLatch releaseStream = new CountDownLatch(1);
        final CountDownLatch stopStream = new CountDownLatch(1);
        final AtomicInteger streams = new AtomicInteger();
        final AtomicInteger followed = new AtomicInteger();
        final List<String> prompts = new CopyOnWriteArrayList<>();
        final List<String> bodylessWrites = new CopyOnWriteArrayList<>();
        final List<String> requestQueries = new CopyOnWriteArrayList<>();
        final List<String> errors = new CopyOnWriteArrayList<>();
        final CountDownLatch firstEvent;
        final AtomicInteger inflight = new AtomicInteger(), peak = new AtomicInteger();
        final CountDownLatch parallel = new CountDownLatch(3);
        volatile boolean large;
        volatile int rejection;
        volatile int projectRejection;

        Fixture(CountDownLatch firstEvent) throws IOException {
            this.firstEvent = firstEvent;
            server.setExecutor(executor);
            server.createContext("/api", this::handle);
            server.start();
        }

        String origin() {
            return "http://127.0.0.1:" + server.getAddress().getPort();
        }

        private void handle(HttpExchange exchange) throws IOException {
            String path = exchange.getRequestURI().getPath();
            String query = exchange.getRequestURI().getRawQuery();
            if (!AUTH.equals(exchange.getRequestHeaders().getFirst("Authorization"))) errors.add("authorization");
            try {
                switch (path) {
                    case "/api/event":
                        int stream = streams.incrementAndGet();
                        if (rejection != 0) {
                            reply(exchange, rejection, SECRET);
                            return;
                        }
                        if (query == null || !query.contains("types=session.execution.started")
                                || !query.contains("types=permission.asked") || !query.contains("types=form.created")) {
                            errors.add("V2 event query");
                        }
                        exchange.getResponseHeaders().set("Content-Type", "text/event-stream; charset=utf-8");
                        exchange.sendResponseHeaders(200, 0);
                        String started = "data: {\"type\":\"session.execution.started\",\"id\":\"evt_1\","
                                + "\"data\":{\"sessionID\":\"ses_test\"}}\n\n";
                        String stopped = "data: {\"type\":\"session.execution.interrupted\",\"id\":\"evt_2\","
                                + "\"data\":{\"sessionID\":\"ses_test\"}}\n\n";
                        exchange.getResponseBody().write(bytes("data: {\"type\":\"server.connected\",\"id\":\"evt_0\","
                                + "\"data\":{\"stream\":\"fixture\"}}\n\n" + started + started + stopped));
                        exchange.getResponseBody().flush();
                        if (!(stream == 1 ? releaseStream : stopStream).await(10, TimeUnit.SECONDS)) {
                            errors.add("stream deadline");
                        }
                        return;
                    case "/api/project":
                        if (!firstEvent.await(2, TimeUnit.SECONDS)) errors.add("event before inventory");
                        if (projectRejection != 0) reply(exchange, projectRejection, SECRET);
                        else reply(exchange, 200, "[]");
                        return;
                    case "/api/debug/location":
                        if (!large) {
                            reply(exchange, 403, "");
                            return;
                        }
                        StringBuilder list = new StringBuilder("[{\"directory\":\"/extra\"},{\"directory\":\"/extra\"}");
                        for (int i = 0; i < 64; ++i) list.append(",{\"directory\":\"/office").append(i).append("\"}");
                        reply(exchange, 200, list.append("]").toString());
                        return;
                    case "/api/session":
                        if (large) {
                            int first = query.contains("cursor=") ? Integer.parseInt(query.substring(query.indexOf("cursor=") + 7)) : 0;
                            int end = Math.min(first + 256, 3646);
                            StringBuilder page = new StringBuilder("{\"data\":[");
                            for (int i = first; i < end; i++) {
                                if (i > first) page.append(',');
                                String folder = i % 184 < 64 ? "/office" + i % 184 : "/closed" + i % 184;
                                page.append("{\"id\":\"ses_").append(i)
                                        .append("\",\"location\":{\"directory\":\"").append(folder).append("\"}}");
                            }
                            page.append("],\"cursor\":{\"next\":").append(end == 3646 ? "null" : "\"" + end + "\"").append("}}");
                            reply(exchange, 200, page.toString());
                            return;
                        }
                        if (streams.get() > 1) {
                            if (!"limit=256&order=asc".equals(query)) errors.add("second inventory");
                            reply(exchange, 200, "{\"data\":[],\"cursor\":{\"next\":null}}");
                        } else if ("limit=256&order=asc".equals(query)) {
                            reply(exchange, 200, "{\"data\":[" + PERSON + "],\"cursor\":{\"next\":\"x +/\"}}");
                        } else {
                            if (!"limit=256&cursor=x%20%2B%2F".equals(query)) errors.add("cursor");
                            reply(exchange, 200, "{\"data\":[" + ARCHIVED + "],\"cursor\":{\"next\":null}}");
                        }
                        return;
                    case "/api/session/active":
                        reply(exchange, 200, "{\"data\":{\"ses_active\":{}}}");
                        return;
                    case "/api/rpc/superadmin/rooms":
                        if (!exchange.getRequestMethod().equals("POST")
                                || !string(exchange.getRequestBody().readAllBytes()).equals("{\"input\":{}}")) {
                            errors.add("rooms body");
                        }
                        reply(exchange, 404, "{\"message\":\"" + SECRET + "\"}");
                        return;
                    case "/api/permission/request":
                        if (large) {
                            peak.accumulateAndGet(inflight.incrementAndGet(), Math::max);
                            parallel.countDown();
                            if (!parallel.await(3, TimeUnit.SECONDS)) errors.add("reads ran serially");
                            inflight.decrementAndGet();
                        }
                        requestQueries.add("permissions:" + (query == null ? "" : "?" + query));
                        reply(exchange, 200, query == null
                                ? "{\"data\":[{\"id\":\"per_1\",\"sessionID\":\"ses_request\"}]}" : EMPTY);
                        return;
                    case "/api/form":
                        requestQueries.add("forms:" + (query == null ? "" : "?" + query));
                        reply(exchange, 200, query == null
                                ? "{\"data\":[{\"id\":\"frm_1\",\"sessionID\":\"ses_deleted\"}]}" : EMPTY);
                        return;
                    case "/api/session/ses_request": case "/api/session/ses_active":
                        reply(exchange, 200, "{\"data\":{\"id\":\"" + path.substring("/api/session/".length()) + "\"}}");
                        return;
                    case "/api/session/ses_deleted":
                        reply(exchange, 404, "");
                        return;
                    case "/api/model": case "/api/agent":
                        reply(exchange, 200, EMPTY);
                        return;
                    case "/api/experimental/session/ses_test/context/usage":
                        if (!"topItems=1&includeText=false".equals(query)) errors.add("usage query");
                        reply(exchange, 200, "{\"data\":{\"sessionID\":\"ses_test\",\"window\":{\"measured\":4,\"limit\":16}}}");
                        return;
                    case "/api/session/ses_test/prompt":
                        String body = string(exchange.getRequestBody().readAllBytes());
                        prompts.add(body);
                        try {
                            String text = new JSONObject(body).getString("text");
                            if (text.equals("drop")) return;
                            if (text.equals("redirect")) {
                                exchange.getResponseHeaders().set("Location", origin() + "/api/followed");
                                reply(exchange, 307, "{\"message\":\"" + SECRET + "\"}");
                                return;
                            }
                        } catch (Exception invalid) {
                            errors.add("prompt body");
                        }
                        reply(exchange, 202, "{\"data\":{}}");
                        return;
                    case "/api/session/ses_test/interrupt": case "/api/session/ses_test/inbox/msg_pending":
                        if (exchange.getRequestBody().readAllBytes().length != 0) errors.add("unexpected write body");
                        bodylessWrites.add(exchange.getRequestMethod() + " " + exchange.getRequestURI());
                        return;
                    case "/api/followed":
                        followed.incrementAndGet();
                        reply(exchange, 204, "");
                        return;
                    default:
                        errors.add("unexpected path " + path);
                        reply(exchange, 404, "");
                }
            } catch (InterruptedException stopped) {
                Thread.currentThread().interrupt();
            } finally {
                exchange.close();
            }
        }

        @Override public void close() {
            stopStream.countDown();
            releaseStream.countDown();
            server.stop(0);
            executor.shutdownNow();
        }
    }

    private static final class Packet {
        final byte[][] fields;
        final long[] numbers;

        Packet(byte[][] fields, long[] numbers) {
            this.fields = fields;
            this.numbers = numbers;
        }

        String type() { return string(fields[0]); }
        String data() { return string(fields[2]); }
        String arg() { return string(fields[3]); }
    }

    private static final class Mailbox implements OfficeConnection.Mailbox {
        private final BlockingQueue<Packet> outgoing = new LinkedBlockingQueue<>();
        private final BlockingQueue<Packet> incoming = new LinkedBlockingQueue<>();
        final CountDownLatch firstEvent = new CountDownLatch(2);
        final List<Packet> received = new ArrayList<>();
        final AtomicInteger authenticated = new AtomicInteger(), refused = new AtomicInteger();
        final Set<Thread> workers = ConcurrentHashMap.newKeySet();

        void awaitWorkers() throws InterruptedException {
            for (Thread worker : workers) {
                worker.join(3000);
                check(!worker.isAlive(), worker.getName() + " did not stop after rejection");
            }
        }

        @Override public void authenticated() { authenticated.incrementAndGet(); }
        @Override public void refused() { refused.incrementAndGet(); }

        @Override public boolean take(byte[][] fields, long[] numbers, int timeoutMs) {
            workers.add(Thread.currentThread());
            try {
                Packet packet = outgoing.poll(timeoutMs, TimeUnit.MILLISECONDS);
                if (packet == null) return false;
                System.arraycopy(packet.fields, 0, fields, 0, 6);
                System.arraycopy(packet.numbers, 0, numbers, 0, 3);
                return true;
            } catch (InterruptedException stopped) {
                Thread.currentThread().interrupt();
                return false;
            }
        }

        @Override public void post(byte[][] fields, long[] numbers) {
            Packet packet = new Packet(fields, numbers);
            workers.add(Thread.currentThread());
            incoming.add(packet);
            if (packet.type().equals("event")) firstEvent.countDown();
        }

        void send(long epoch, long serial, String... values) {
            outgoing.add(new Packet(fields(values), new long[] {epoch, serial, 0}));
        }

        Packet result(long serial, long epoch) throws InterruptedException {
            return await(packet -> packet.type().equals("result") && packet.numbers[0] == epoch
                    && packet.numbers[1] == serial);
        }

        Packet await(Predicate<Packet> match) throws InterruptedException {
            long deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(8);
            for (long remaining; (remaining = deadline - System.nanoTime()) > 0;) {
                Packet packet = incoming.poll(remaining, TimeUnit.NANOSECONDS);
                if (packet == null) break;
                received.add(packet);
                if (match.test(packet)) return packet;
            }
            throw new AssertionError("packet deadline: " + received.stream().map(Packet::type).collect(java.util.stream.Collectors.toList()));
        }
    }

    private static OfficeConnection.Command command(long epoch, long serial, String... values) {
        return new OfficeConnection.Command(fields(values), new long[] {epoch, serial, 0});
    }

    private static byte[][] fields(String... values) {
        return Arrays.stream(Arrays.copyOf(values, 6)).map(value -> bytes(value == null ? "" : value))
                .toArray(byte[][]::new);
    }

    private static OfficeConnection.EventReader reader(String data) {
        return new OfficeConnection.EventReader(new ByteArrayInputStream(bytes(data)));
    }

    private static void reply(HttpExchange exchange, int code, String body) throws IOException {
        byte[] content = bytes(body);
        exchange.getResponseHeaders().set("Content-Type", "application/json");
        exchange.sendResponseHeaders(code, content.length == 0 ? -1 : content.length);
        if (content.length > 0) exchange.getResponseBody().write(content);
    }

    private static byte[] bytes(String value) {
        return value.getBytes(StandardCharsets.UTF_8);
    }

    private static String string(byte[] value) {
        return new String(value, StandardCharsets.UTF_8);
    }

    private static void check(boolean condition, String reason) {
        if (!condition) throw new AssertionError(reason);
    }
}
