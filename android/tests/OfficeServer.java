package software.froment.superadmin;

import com.sun.net.httpserver.HttpExchange;
import com.sun.net.httpserver.HttpServer;

import java.io.IOException;
import java.io.OutputStream;
import java.net.InetSocketAddress;
import java.net.URLDecoder;
import java.nio.charset.StandardCharsets;
import java.util.Base64;
import java.util.HashMap;
import java.util.Map;
import java.util.StringJoiner;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.Executors;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;

// Host only. Run OfficeServer [port] [stall|reject-inventory|reject-reconnect].
public final class OfficeServer {
    private static final String AUTH = "Basic " + Base64.getEncoder().encodeToString(bytes("opencode:DeskTest42"));
    private static final String EMPTY = "{\"data\":[]}";
    private static final String FORM = "{\"data\":[{\"id\":\"frm_route\",\"sessionID\":\"ses_0\","
            + "\"title\":\"Which route should the ferry take?\",\"fields\":[{\"key\":\"route\","
            + "\"type\":\"string\",\"required\":true,\"options\":[{\"value\":\"bay\",\"label\":\"Bay\"},"
            + "{\"value\":\"canal\",\"label\":\"Canal\"}]}]}]}";
    private static final String[] NAMES = {"Harbor Atlas", "Orchard Press", "Lunar Railway", "Cedar Observatory"};
    private static final String[] STAFF = {"Mira", "Jonas", "Lin", "Rosa", "Omar", "Tess"};
    private final Map<String, AtomicInteger> counts = new ConcurrentHashMap<>();
    private final Map<String, String> people = new HashMap<>();
    private final Map<String, String> pages = new HashMap<>();
    private final String projects;
    private final String locations;
    private final String active;
    private final String mode;
    private final CountDownLatch disconnect = new CountDownLatch(1);
    private volatile boolean catalogSent;

    private static String directory(int i) {
        return "/fixture/" + (i < 100 ? "studio-" : "branch-") + i;
    }

    private OfficeServer(String mode) {
        this.mode = mode;
        for (String key : new String[]{"gets", "streamsOpened", "streamsActive", "rejected", "projects",
                "pages", "active", "locations", "permissions", "forms", "missing", "rooms", "people",
                "agents", "models", "inspect", "usage", "writes", "stalled"}) {
            counts.put(key, new AtomicInteger());
        }
        StringJoiner list = new StringJoiner(",", "[", "]");
        for (int i = 0; i < 114; i++) {
            String name = i < NAMES.length ? NAMES[i] : "Regional transport planning and field survey office " + i;
            String branches = i < 84 ? "\"" + directory(100 + i) + "\"" : "";
            list.add("{\"id\":\"prj_" + i + "\",\"canonical\":\"" + directory(i) + "\",\"name\":\""
                    + name + "\",\"sandboxes\":[" + branches + "],\"icon\":{\"color\":\"blue\",\"url\":\""
                    + "data:image/svg+xml;base64," + ICON + "\"}}");
        }
        projects = list.toString();
        list = new StringJoiner(",", "[", "]");
        for (int i = 0; i < 65; i++) list.add("{\"directory\":\"" + directory(i) + "\"}");
        locations = list.toString();

        // Two children started after the last page. The client must fetch them by ID.
        StringJoiner running = new StringJoiner(",", "{\"data\":{", "}}");
        for (int i = 0; i < 3648; i++) {
            boolean busy = i < 6 || (i >= 100 && i < 104) || i >= 3646;
            if (busy) running.add("\"ses_" + i + "\":{\"type\":\"running\"}");
            int folder = i >= 3646 ? i - 3646 : i >= 100 && i < 104 ? i - 100 : i % 184;
            int project = folder % 100;
            long created = 1740000000000L + i * 60000L;
            String title = STAFF[i % STAFF.length] + " " + i + ": "
                    + (i == 0 ? "Choose the ferry route" : "Check the winter timetable");
            if (i % 5 == 4) title = (title + " for the northern harbor and its connecting railway lines".repeat(3))
                    .substring(0, 160);
            people.put("ses_" + i, "{\"id\":\"ses_" + i + "\",\"title\":\"" + title + "\",\"projectID\":\"prj_"
                    + project + "\",\"location\":{\"directory\":\"" + directory(folder) + "\"},"
                    + (i < 100 ? "" : "\"parentID\":\"ses_" + project + "\",")
                    + "\"time\":{\"created\":" + created + ",\"updated\":" + (busy ? 1750000000000L : created)
                    + (i > 103 && !busy && i % 7 == 0 ? ",\"archived\":" + (created + 1) : "") + "}}");
        }
        active = running.toString();
        for (int start = 0; start < 3646; start += 256) {
            int end = Math.min(3646, start + 256);
            String next = end == 3646 ? "null" : "\"" + end + "\"";
            StringJoiner page = new StringJoiner(",", "{\"data\":[", "],\"cursor\":{\"next\":" + next + "}}");
            for (int i = start; i < end; i++) page.add(people.get("ses_" + i));
            pages.put(Integer.toString(start), page.toString());
        }
    }

    // Inline project icons account for most of the 1.25 MB response.
    private static final String ICON = Base64.getEncoder().encodeToString(bytes(
            "<svg xmlns='http://www.w3.org/2000/svg' width='32' height='32'>"
            + "<rect width='32' height='32' fill='blue'/>" + " ".repeat(7960) + "</svg>"));

    private static byte[] bytes(String text) {
        return text.getBytes(StandardCharsets.UTF_8);
    }

    private static String query(HttpExchange exchange, String name, String fallback) {
        String raw = exchange.getRequestURI().getRawQuery();
        if (raw != null) {
            for (String pair : raw.split("&")) {
                int split = pair.indexOf('=');
                if (split > 0 && URLDecoder.decode(pair.substring(0, split), StandardCharsets.UTF_8).equals(name))
                    return URLDecoder.decode(pair.substring(split + 1), StandardCharsets.UTF_8);
            }
        }
        return fallback;
    }

    private static void reply(HttpExchange exchange, int code, String json) throws IOException {
        byte[] body = bytes(json);
        exchange.getResponseHeaders().set("Content-Type", "application/json");
        exchange.sendResponseHeaders(code, body.length);
        exchange.getResponseBody().write(body);
    }

    private void count(String key) {
        counts.get(key).incrementAndGet();
    }

    private void stream(HttpExchange exchange, boolean events) throws IOException {
        exchange.getResponseHeaders().set("Content-Type", events ? "text/event-stream" : "application/json");
        exchange.sendResponseHeaders(200, 0);
        if (events) count("streamsOpened");
        AtomicInteger current = counts.get(events ? "streamsActive" : "stalled");
        current.incrementAndGet();
        // JSON whitespace keeps the read pending and lets the next write detect a disconnect.
        byte[] heartbeat = bytes(events ? ": heartbeat\n\n" : " ");
        try (OutputStream out = exchange.getResponseBody()) {
            if (events) {
                out.write(bytes("data: {\"id\":\"evt_fixture\",\"type\":\"server.connected\",\"data\":{}}\n\n"));
            }
            do {
                out.write(heartbeat);
                out.flush();
            } while (!disconnect.await(1, TimeUnit.SECONDS));
        } catch (InterruptedException stopped) {
            Thread.currentThread().interrupt();
        } finally {
            current.decrementAndGet();
        }
    }

    private String session(String path) {
        String[] parts = path.split("/");
        if (parts.length >= 6 && path.startsWith("/api/experimental/session/") && people.containsKey(parts[4])) {
            if (parts.length == 6 && parts[5].equals("asset")) return EMPTY;
            if (parts.length != 7 || !path.endsWith("/context/usage")) return null;
            count("usage");
            return "{\"data\":{\"sessionID\":\"" + parts[4] + "\",\"window\":{\"measured\":64002,\"limit\":128000}}}";
        }
        if (!path.startsWith("/api/session/") || parts.length < 4 || parts.length > 5
                || !people.containsKey(parts[3])) return null;
        if (parts.length == 4) {
            count("people");
            return "{\"data\":" + people.get(parts[3]) + "}";
        }
        count("inspect");
        switch (parts[4]) {
            case "form": return parts[3].equals("ses_0") ? FORM : EMPTY;
            case "permission": case "inbox": return EMPTY;
            case "message":
                return "{\"data\":[{\"id\":\"msg_" + parts[3] + "\",\"type\":\"assistant\","
                        + "\"time\":{\"created\":1750000000000},\"content\":[{\"type\":\"text\","
                        + "\"text\":\"The winter timetable is ready for review.\"}]}]}";
            case "diff": return "{\"data\":[{\"file\":\"timetable.txt\",\"patch\":\"+08:30 Ferry\"}]}";
            default: return null;
        }
    }

    private String inventory(HttpExchange exchange, String path) {
        switch (path) {
            case "/api/project": count("projects"); return projects;
            case "/api/session": count("pages"); return pages.get(query(exchange, "cursor", "0"));
            case "/api/session/active": count("active"); return active;
            case "/api/debug/location": count("locations"); return locations;
            case "/api/agent":
                count("agents");
                return "{\"data\":[{\"id\":\"builder\",\"name\":\"Builder\"},{\"id\":\"reviewer\",\"name\":\"Reviewer\"}]}";
            case "/api/model":
                count("models");
                return "{\"data\":[{\"providerID\":\"fixture\",\"id\":\"fixture/model\","
                        + "\"modelID\":\"model\",\"name\":\"Fixture Model\"}]}";
            case "/api/permission/request": case "/api/form":
                boolean form = path.equals("/api/form");
                count(form ? "forms" : "permissions");
                String folder = query(exchange, "location[directory]", "");
                if (folder.isEmpty()) return EMPTY;
                if (folder.equals(directory(0)) && form) return FORM;
                for (int i = 0; i < 12; i++) if (folder.equals(directory(i))) return EMPTY;
                return null;
            default: return session(path);
        }
    }

    private void handle(HttpExchange exchange) throws IOException {
        try {
            String origin = exchange.getRequestHeaders().getFirst("Origin");
            if (origin != null && origin.matches("https?://(localhost|127\\.0\\.0\\.1|\\[::1\\])(:[0-9]+)?")) {
                exchange.getResponseHeaders().set("Access-Control-Allow-Origin", origin);
                exchange.getResponseHeaders().set("Access-Control-Allow-Headers", "Authorization, Content-Type, Accept");
                exchange.getResponseHeaders().set("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
                exchange.getResponseHeaders().set("Vary", "Origin");
            }
            String method = exchange.getRequestMethod();
            if (method.equals("OPTIONS")) {
                exchange.sendResponseHeaders(204, -1);
                return;
            }
            if (!AUTH.equals(exchange.getRequestHeaders().getFirst("Authorization"))) {
                count("rejected");
                reply(exchange, 401, "{}");
                return;
            }
            String path = exchange.getRequestURI().getPath();
            exchange.getResponseHeaders().set("Cache-Control", "no-store");
            if (mode.equals("reject-reconnect") && method.equals("POST") && path.equals("/reject-reconnect")) {
                if (!catalogSent || counts.get("streamsActive").get() == 0) {
                    reply(exchange, 409, "{}");
                    return;
                }
                disconnect.countDown();
                exchange.sendResponseHeaders(204, -1);
            } else if (method.equals("POST") && path.equals("/api/rpc/superadmin/rooms")) {
                count("rooms");
                reply(exchange, 400, "{}");
            } else if (!method.equals("GET")) {
                count("writes");
                reply(exchange, 405, "{}");
            } else if (path.equals("/report")) {
                StringJoiner report = new StringJoiner(",", "{", "}");
                counts.forEach((key, value) -> report.add("\"" + key + "\":" + value.get()));
                reply(exchange, 200, report.toString());
            } else {
                count("gets");
                if (path.equals("/api/event") && disconnect.getCount() == 0) {
                    count("rejected");
                    reply(exchange, 401, "{}");
                    return;
                }
                if (path.equals("/api/event")) {
                    stream(exchange, true);
                    return;
                }
                if (mode.equals("reject-inventory") && path.equals("/api/project")) {
                    count("projects");
                    count("rejected");
                    reply(exchange, 401, "{}");
                    return;
                }
                boolean stall = mode.equals("stall");
                if (stall && path.equals("/api/project")) {
                    count("projects");
                    stream(exchange, false);
                    return;
                }
                String body = stall ? null : inventory(exchange, path);
                if (body == null) count("missing");
                reply(exchange, body == null ? 404 : 200, body == null ? "{}" : body);
                // The initial inventory ends with the model catalog.
                if (body != null && path.equals("/api/model")) catalogSent = true;
            }
        } finally {
            exchange.close();
        }
    }

    public static void main(String[] args) throws IOException {
        String mode = args.length == 0 ? "" : args[args.length - 1];
        if (!mode.equals("stall") && !mode.equals("reject-inventory") && !mode.equals("reject-reconnect"))
            mode = "";
        int ports = args.length - (mode.isEmpty() ? 0 : 1);
        if (ports > 1) throw new IllegalArgumentException("OfficeServer [port] [stall|reject-inventory|reject-reconnect]");
        int port = ports == 0 ? 0 : Integer.parseInt(args[0]);
        System.setProperty("sun.net.httpserver.maxReqTime", "10");
        System.setProperty("sun.net.httpserver.maxRspTime", "1800");
        OfficeServer fixture = new OfficeServer(mode);
        HttpServer server = HttpServer.create(new InetSocketAddress("127.0.0.1", port), 0);
        server.createContext("/", fixture::handle);
        server.setExecutor(Executors.newFixedThreadPool(16));
        server.start();
        System.out.println("http://127.0.0.1:" + server.getAddress().getPort());
    }
}
