#include "training.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <limits>
#include <utility>

namespace office {
namespace {

using Json = nlohmann::json;
constexpr int64_t epoch = 1;
constexpr int64_t shiftStart = 1798437600000;
constexpr double noDeadline = std::numeric_limits<double>::infinity();

// The orange line marks the corridor. The green ends mark the independent exit signs.
constexpr unsigned char corridorPlan[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
    0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x18,
    0x02, 0x03, 0x00, 0x00, 0x00, 0xf5, 0xea, 0x57, 0x53, 0x00, 0x00, 0x00,
    0x0c, 0x50, 0x4c, 0x54, 0x45, 0x14, 0x1f, 0x2a, 0x80, 0xa8, 0xad, 0xeb,
    0xa4, 0x40, 0x69, 0xd6, 0xb1, 0x28, 0x35, 0x97, 0xdf, 0x00, 0x00, 0x01,
    0x13, 0x49, 0x44, 0x41, 0x54, 0x78, 0x01, 0x01, 0x08, 0x01, 0xf7, 0xfe,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x55,
    0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x40, 0x00, 0x01, 0x00, 0x00,
    0x04, 0x00, 0x00, 0x10, 0x00, 0x00, 0x40, 0x00, 0x01, 0x00, 0x00, 0x04,
    0x00, 0x00, 0x10, 0x00, 0x00, 0x40, 0x00, 0x01, 0x00, 0x00, 0x04, 0x00,
    0x00, 0x10, 0x00, 0x00, 0x40, 0x00, 0x01, 0x00, 0x00, 0x04, 0x00, 0x00,
    0x10, 0x00, 0x00, 0x40, 0x00, 0x01, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55,
    0x55, 0x55, 0x40, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x40, 0x00, 0x03, 0xf0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0f,
    0xc0, 0x00, 0x03, 0xfa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaf, 0xc0,
    0x00, 0x03, 0xfa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaf, 0xc0, 0x00,
    0x03, 0xf0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0f, 0xc0, 0x00, 0x03,
    0xf0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0f, 0xc0, 0x00, 0x01, 0x55,
    0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x40, 0x00, 0x01, 0x00, 0x00,
    0x04, 0x00, 0x00, 0x10, 0x00, 0x00, 0x40, 0x00, 0x01, 0x00, 0x00, 0x04,
    0x00, 0x00, 0x10, 0x00, 0x00, 0x40, 0x00, 0x01, 0x00, 0x00, 0x04, 0x00,
    0x00, 0x10, 0x00, 0x00, 0x40, 0x00, 0x01, 0x00, 0x00, 0x04, 0x00, 0x00,
    0x10, 0x00, 0x00, 0x40, 0x00, 0x01, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55,
    0x55, 0x55, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x98, 0x5e, 0x20, 0xa4, 0x3e, 0xce, 0xc1, 0x46, 0x00, 0x00, 0x00, 0x00,
    0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

struct Department {
    string id, name, directory;
};

struct StaffRole {
    const char *id;
    const char *name;
    const char *description;
    const char *mode;
    size_t model;
};

constexpr StaffRole roles[] = {
    {"build", "Build", "Implements the work order.", "primary", 0},
    {"plan", "Plan", "Reviews scope before the first change.", "primary", 1},
    {"explore", "Survey", "Traces the source of the fault.", "all", 2},
    {"review", "Inspection", "Checks the patch against the work order.", "all", 1},
    {"test", "Test bench", "Runs regression checks.", "all", 3}
};

struct Model {
    const char *provider;
    const char *id;
    const char *name;
};
constexpr Model models[] = {
    {"forge", "anvil-3", "Anvil 3"},
    {"inkwell", "ledger-2", "Ledger 2"},
    {"forge", "spark-mini", "Spark Mini"},
    {"gauge", "caliper-4", "Caliper 4"}
};

Json modelRef(const Model &model) {
    return {{"providerID", model.provider}, {"id", model.id}};
}

const StaffRole *findRole(string_view id) {
    for (const auto &role : roles) {
        if (role.id == id) return &role;
    }
    return nullptr;
}

const Model *findModel(string_view key) {
    const size_t separator = key.find('/');
    if (separator == string_view::npos) return nullptr;
    for (const auto &model : models) {
        if (key.substr(0, separator) == model.provider && key.substr(separator + 1) == model.id) return &model;
    }
    return nullptr;
}

Json location(string_view directory) {
    return {{"directory", directory}};
}

Json envelope(const Json &data) {
    return {{"data", data}};
}

Json page(const Json &rows) {
    return {{"data", rows}, {"cursor", {{"next", nullptr}, {"previous", nullptr}}}};
}

Json atLocation(string_view directory, const Json &rows) {
    return {{"location", location(directory)}, {"data", rows}};
}

Json usage(int input, int output) {
    return {{"input", input}, {"output", output}, {"reasoning", 0}, {"cache", {{"read", 0}, {"write", 0}}}};
}

Packet packet(string type, Json data = nullptr, string id = {}) {
    return {std::move(type), std::move(id), data.is_null() ? string{} : data.dump(), {}, {}, {}, epoch, 0, 200};
}

enum class Phase { Idle, Working, Testing, Waiting };

struct Session {
    Json info;
    Json messages = Json::array();
    Json diffs = Json::array();
    Json inbox = Json::array();
    Json permissions = Json::array();
    Json forms = Json::array();
    Phase phase = Phase::Idle;
    double deadline = noDeadline;
    double steerAt = noDeadline;
    string completion;
    uint64_t eventSequence = 0;

    const string &id() const { return info.at("id").get_ref<const string &>(); }
    const string &directory() const { return info.at("location").at("directory").get_ref<const string &>(); }
    bool running() const { return phase != Phase::Idle; }
    bool archived() const { return info.at("time").contains("archived"); }
};

string forkReport(const string &prompt) {
    string words = prompt;
    for (char &c : words) {
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    }
    if (words.find("cart") != string::npos) {
        if (words.find("stopping distance") != string::npos)
            return "Allow 1.5 m from the moment Grumbo sees the obstacle.\n\n"
                   "At 1.5 m/s, a half-second reaction takes 0.75 m. With a steady deceleration of "
                   "1.5 m/s², braking takes another 0.75 m: speed squared divided by twice the deceleration.\n\n"
                   "That estimate assumes a dry, level floor. Measure the longest stop with a full load "
                   "before marking a safe clearance.";
        if (words.find("brake") != string::npos)
            return "Fit a spring-applied brake to each rear wheel. Grumbo squeezes a bar on the handle "
                   "to release both brakes. If he lets go, the springs stop the cart.\n\n"
                   "Use a cable equalizer so the cart tracks straight. Shield the cables from loose boxes.\n\n"
                   "Test empty and loaded stops on a closed lane. Check for wheel lock, then verify "
                   "that the parked cart holds on the steepest ramp.";
    }
    return "I reviewed this work order in the training office: " + prompt +
           "\n\nThe simulated checks passed. I left the shared files unchanged.";
}

struct WorkOrder {
    const char *id;
    size_t department;
    const char *title;
    size_t role;
    const char *instruction;
    const char *report;
};

constexpr WorkOrder roots[] = {
    {"01", 0, "Night shift lighting", 0, "Dim the west corridor after the last badge scan. Keep the exit signs bright.",
     "The west timers now use the night profile. The exit signs remain on a separate circuit, for once on purpose."},
    {"02", 0, "Freight lift calibration", 4, "Find why the empty cage stops 8 mm above the mezzanine.",
     "The empty cage now stops at floor level. Its previous elevation is still on the procurement invoice."},
    {"03", 0, "Spare parts ledger", 1, "Group the stock cards by bin and leave the disputed washers in quarantine.",
     "The stock cards reconcile. The disputed washers will retain their own drawer and legal counsel."},
    {"04", 0, "Boiler room labels", 3, "Compare the valve tags with the map. Stop if the serial numbers disagree.",
     "I found a duplicate serial on the return line and stopped the print run. The duplicate declined to comment."},
    {"05", 0, "Pneumatic dispatch", 0, "Audit the capsule routers before we put the revised floor plan in the tubes.",
     "The north branch has a stale route to Accounts. A pay slip should not arrive with a pressure warning."},
    {"06", 0, "Concrete humidity survey", 2, "Log the humidity scan at all twelve columns before repainting.",
     "Recorded all twelve columns. Column nine is dry enough for paint, but not for a second opinion."},
    {"07", 0, "Clock drift on level two", 4, "Compare the canteen clock with the dispatch time stamp.",
     "The clock gained 43 seconds per shift. The canteen has asked to keep those seconds."},
    {"08", 0, "Loading bay platemarks", 3, "Close the old stencil job when the new bay numbers have cured.",
     "The old stencils are filed under superseded. The tape will retain its position until retirement."},
    {"30", 1, "Seal register migration", 0, "Import the red ledger into the stamp register. Keep disputed entries separate.",
     "All 128 seals imported. The rejected seal is a thumbprint with unusually good margins."},
    {"31", 1, "Retention calendar", 1, "Mark records that expire on a leap day.",
     "The expiry report lists two crates and a notice about the expiry report."},
    {"32", 1, "Cabinet index audit", 2, "Check the cabinet map against the revised index.",
     "Drawers D through H have new index cards. Drawer F has asked to remain anonymous."},
    {"40", 2, "Rain gauge replay", 4, "Replay the quarter-hour samples and account for the zero-length storm.",
     "The storm was in the CSV header. We have issued a corrected forecast for the spreadsheet."},
    {"41", 2, "Antenna icing alarm", 0, "Separate sensor dropout from ice on the north antenna.",
     "The dropout gets its own alarm. The antenna still gets a scarf."},
    {"42", 2, "Wind tunnel sign-off", 3, "Check the tunnel report against the anemometer readings.",
     "The readings agree. The paper copy has left the wind tunnel without notice."}
};

constexpr WorkOrder nightCrew[] = {
    {"11", 0, "Choose the corridor dim level", 1, "Resolve the dim level before I send the schedule to Facilities.",
     "The accessibility notes give two safe settings. I need a selection before I can write the schedule."},
    {"12", 0, "Read the sealed fixture log", 3, "Look up the emergency fixture output in the sealed inspection log.",
     "The archive copy of the inspection log has the original figures. I need permission to read that file."},
    {"13", 0, "Test night shift boundaries", 4, "Run the lighting tests across midnight and with a badge held at the door.",
     "The midnight boundary checks are running. The badge reader has not filed a time sheet."},
    {"14", 0, "Trace the exit sign circuit", 2, "Identify any circuit the night profile must leave alone.",
     "I traced the exit signs to permanent power. I am checking the stairwell next."}
};

struct CapsuleCheck {
    const char *name;
    const char *report;
};

constexpr CapsuleCheck capsuleChecks[] = {
    {"Accounts branch", "The old router sends unclaimed mail to Accounts. I marked the route for removal."},
    {"Canteen return", "I measured a 19-second return from Canteen. That does not include lunch."},
    {"East turntable", "The turntable pauses at the east detent. I am checking the spring."},
    {"South riser", "I found the revised floor stop two inches above the previous one."},
    {"Capsule liners", "Three felt liners match the stock card. The fourth is a sock."},
    {"Expedite lane", "The expedite lane now has a distinct routing code."},
    {"Pressure recorder", "I replayed the pressure trace with the corrected scale."},
    {"Intake shutter", "The shutter closes against the gasket. I am testing it with short capsules."},
    {"Dispatch bell", "The bell rings once per delivery again. The old code rang once per floor."},
    {"Lost capsule index", "All missing capsules have labels. This makes them easier to discuss."},
    {"Diverter seals", "I am comparing the new seals with the overnight leak log."},
    {"West line check", "The return line held pressure for six minutes."}
};

} // namespace

struct Training::Impl {
    vector<Department> departments{
        {"foundry", "Foundry", "/training/foundry"},
        {"records", "Records Office", "/training/records"},
        {"weather", "Weather Bureau", "/training/weather"}
    };
    vector<Session> sessions;
    double now = 0;
    int64_t earliest = shiftStart;
    uint64_t nextEvent = 0, nextMessage = 0, nextSession = 100;
    unsigned pacing;
    bool started = false;

    explicit Impl(int seed);
    int64_t time() const { return std::max(earliest, shiftStart + static_cast<int64_t>(now * 1000)); }
    string messageId() { return "msg_training" + std::to_string(++nextMessage); }
    Session *find(const string &id);
    Session &add(string id, const Department &department, const string &title, const StaffRole &role,
                 int64_t created, const string &parent = {});
    Session &seed(const WorkOrder &order, const string &parent = {});
    Json userMessage(const string &text, int64_t created, const string &id);
    Json assistantMessage(const Session &session, const string &text, int64_t created, bool completed);
    Json projects() const;
    Json rooms() const;
    void catalog(vector<Packet> &out, const string &directory) const;
    void inspect(vector<Packet> &out, const Session &session) const;
    void detail(vector<Packet> &out, const Session &session, const char *type, const Json &rows) const;
    void event(vector<Packet> &out, Session &session, string type, Json data = Json::object(), int version = 0);
    void statusEvent(vector<Packet> &out, Session &session, const char *status);
    void refresh(vector<Packet> &out, const Session &session) const;
    void beginWork(vector<Packet> &out, Session &session);
    Json submit(vector<Packet> &out, Session &session, const string &text, const string &delivery,
                const char *type = "user");
    void deliver(vector<Packet> &out, Session &session, Json::iterator item);
    void finish(vector<Packet> &out, Session &session, bool interrupted);
    void clearRequests(vector<Packet> &out, Session &session);
    void replyToRequest(vector<Packet> &out, Session &session, const string &text);
    void startTest(Session &session, const string &command, int64_t created);
    void endTest(vector<Packet> &out, Session &session, bool interrupted);
    void advance(vector<Packet> &out, Session &session);
    void create(vector<Packet> &out, const Packet &command, Session *source);
};

Session &Training::Impl::add(string id, const Department &department, const string &title, const StaffRole &role,
                              int64_t created, const string &parent) {
    Session &session = sessions.emplace_back();
    session.info = {
        {"id", std::move(id)}, {"projectID", department.id}, {"location", location(department.directory)},
        {"title", title}, {"agent", role.id}, {"model", modelRef(models[role.model])}, {"cost", 0},
        {"tokens", usage(0, 0)}, {"time", {{"created", created}, {"updated", created}}}
    };
    if (!parent.empty()) session.info["parentID"] = parent;
    return session;
}

Session &Training::Impl::seed(const WorkOrder &order, const string &parent) {
    const int64_t created = shiftStart - 1800000 + static_cast<int64_t>(sessions.size()) * 13000;
    Session &session = add(string("ses_training") + order.id, departments[order.department],
                           order.title, roles[order.role], created, parent);
    session.messages.push_back(userMessage(order.instruction, created + 100, messageId()));
    session.messages.push_back(assistantMessage(session, order.report, created + 1600, true));
    session.info["time"]["updated"] = created + 2500;
    session.info["time"]["idle"] = created + 2500;
    session.info["outcome"] = "succeeded";
    session.info["tokens"] = usage(320 + 79 * static_cast<int>(sessions.size()), 125);
    session.info["cost"] = 0.001 * static_cast<double>(sessions.size());
    session.completion = order.report;
    return session;
}

Json Training::Impl::userMessage(const string &text, int64_t created, const string &id) {
    return {{"id", id}, {"type", "user"}, {"text", text}, {"time", {{"created", created}}}};
}

Json Training::Impl::assistantMessage(const Session &session, const string &text, int64_t created, bool completed) {
    Json entry = {{"id", messageId()}, {"type", "assistant"},
                  {"agent", session.info.at("agent")}, {"model", session.info.at("model")},
                  {"time", {{"created", created}}},
                  {"content", Json::array({{{"type", "text"}, {"text", text}}})}};
    if (completed) {
        entry["time"]["completed"] = created;
        entry["finish"] = "stop";
    }
    return entry;
}

Training::Impl::Impl(int seedValue) : pacing(static_cast<unsigned>(seedValue) % 4) {
    const auto working = [](Session &session, Phase phase, double deadline) {
        session.phase = phase;
        session.deadline = deadline;
        session.info.erase("outcome");
        session.info["time"].erase("idle");
        session.info["time"]["busy"] = session.info["time"]["updated"];
    };

    for (const auto &order : roots) seed(order);

    auto &lighting = *find("ses_training01");
    working(lighting, Phase::Working, 55 + pacing);
    lighting.completion = "The west profile passes the badge and midnight checks. The exit circuit never dimmed.";
    lighting.diffs = Json::array({
        {{"file", "config/corridor.toml"}, {"status", "modified"}, {"additions", 2}, {"deletions", 1},
         {"patch", "diff --git a/config/corridor.toml b/config/corridor.toml\n"
                   "--- a/config/corridor.toml\n+++ b/config/corridor.toml\n"
                   "@@ -8,3 +8,4 @@ [west_corridor]\n-exit_signs_follow_schedule = true\n"
                   "+exit_signs_follow_schedule = false\n+badge_grace_seconds = 90\n night_start = \"22:00\"\n "
                   "night_end = \"06:00\"\n"}},
        {{"file", "tests/test_corridor.py"}, {"status", "modified"}, {"additions", 3}, {"deletions", 0},
         {"patch", "diff --git a/tests/test_corridor.py b/tests/test_corridor.py\n"
                   "--- a/tests/test_corridor.py\n+++ b/tests/test_corridor.py\n"
                   "@@ -18,2 +18,5 @@ def test_night_profile():\n     assert profile.at(\"23:00\").dim\n \n"
                   "+def test_exit_signs_ignore_schedule():\n+    assert profile.at(\"23:00\").exit_signs == 100\n+\n"}}
    });

    auto &lift = *find("ses_training02");
    working(lift, Phase::Testing, 39 + pacing);
    startTest(lift, "pytest -q tests/test_lift.py", time() - 1500);
    find("ses_training04")->info["outcome"] = "interrupted";
    working(*find("ses_training05"), Phase::Working, 76 + pacing);
    find("ses_training08")->info["time"]["archived"] = shiftStart - 10000;
    working(*find("ses_training30"), Phase::Working, 27 + pacing);
    working(*find("ses_training40"), Phase::Testing, 49 + pacing);
    startTest(*find("ses_training40"), "pytest -q tests/test_gauge_replay.py", time() - 900);
    find("ses_training42")->info["time"]["archived"] = shiftStart - 20000;

    for (const auto &order : nightCrew) seed(order, "ses_training01");

    auto &planner = *find("ses_training11");
    working(planner, Phase::Waiting, noDeadline);
    planner.forms.push_back({
        {"id", "frm_training_dim"}, {"sessionID", planner.id()},
        {"title", "West corridor night profile"},
        {"fields", Json::array({
            {{"key", "level"}, {"type", "string"}, {"title", "Dim level"}, {"required", true},
             {"default", "35"}, {"description", "The exit signs stay at full power in both profiles."},
             {"options", Json::array({
                 {{"value", "35"}, {"label", "35% — Quiet shift"}, {"description", "Keep the west stairs easy to read."}},
                 {{"value", "50"}, {"label", "50% — Stock check"}, {"description", "Keep shelf numbers legible from the corridor."}}
             })}},
            {{"key", "note"}, {"type", "string"}, {"title", "Stock check note"},
             {"placeholder", "Leave blank if all aisles are open."},
             {"when", Json::array({{{"key", "level"}, {"op", "eq"}, {"value", "50"}}})}}
        })}
    });

    auto &inspector = *find("ses_training12");
    working(inspector, Phase::Waiting, noDeadline);
    inspector.permissions.push_back({
        {"id", "per_training_fixture_log"}, {"sessionID", inspector.id()}, {"action", "read"},
        {"resources", Json::array({"/training/archive/fixture-calibration.csv"})},
        {"message", "Read the dry-run copy of last winter's fixture calibration log."}
    });
    auto &tester = *find("ses_training13");
    working(tester, Phase::Testing, 41 + pacing);
    tester.completion = "All eight checks passed, including a badge scan at midnight.";
    startTest(tester, "pytest -q tests/test_corridor.py tests/test_badge_timer.py", time() - 1200);
    working(*find("ses_training14"), Phase::Working, 46 + pacing);

    size_t index = 0;
    for (const auto &check : capsuleChecks) {
        const string id = "capsule" + std::to_string(index + 1);
        WorkOrder order{id.c_str(), 0, check.name, 1 + index % 4,
                        "Check this stop on the pneumatic dispatch route. File your result under PM-12.", check.report};
        auto &session = seed(order, "ses_training05");
        if (index < 10) working(session, Phase::Working, 61 + static_cast<double>(index) + pacing);
        ++index;
    }
}

Session *Training::Impl::find(const string &id) {
    for (auto &session : sessions) {
        if (session.id() == id) return &session;
    }
    return nullptr;
}

Json Training::Impl::projects() const {
    Json rows = Json::array();
    for (const auto &department : departments) {
        rows.push_back({
            {"id", department.id}, {"canonical", department.directory}, {"name", department.name},
            {"sandboxes", Json::array()},
            {"time", {{"created", shiftStart - 86400000}, {"updated", time()}, {"active", time()}}}
        });
    }
    return rows;
}

Json Training::Impl::rooms() const {
    Json rows = Json::array();
    std::unordered_map<string, int> slots;
    for (const auto &session : sessions) {
        if (session.info.contains("parentID")) continue;
        const string projectID = session.info.at("projectID");
        rows.push_back({{"sessionID", session.id()}, {"projectID", projectID}, {"slot", slots[projectID]++}});
    }
    return {{"output", {{"rooms", rows}}}};
}

void Training::Impl::catalog(vector<Packet> &out, const string &directory) const {
    Json agents = Json::array(), inventory = Json::array();
    for (const auto &role : roles) {
        agents.push_back({
            {"id", role.id}, {"name", role.name}, {"description", role.description}, {"mode", role.mode}, {"hidden", false},
            {"model", modelRef(models[role.model])}, {"permissions", Json::array()},
            {"request", {{"settings", Json::object()}, {"headers", Json::object()}, {"body", Json::object()}}}
        });
    }
    for (const auto &model : models) {
        inventory.push_back({
            {"id", model.id}, {"providerID", model.provider},
            {"modelID", model.id}, {"name", model.name},
            {"capabilities", {{"tools", true}, {"input", Json::array({"text"})}, {"output", Json::array({"text"})}}},
            {"limit", {{"context", 128000}, {"output", 8192}}}, {"variants", Json::array()},
            {"cost", Json::array()}, {"time", {{"released", shiftStart - 86400000}}}, {"status", "active"}, {"enabled", true}
        });
    }
    out.push_back(packet("agents", atLocation(directory, agents)));
    out.push_back(packet("models", atLocation(directory, inventory)));
}

void Training::Impl::detail(vector<Packet> &out, const Session &session, const char *type, const Json &rows) const {
    out.push_back(packet(type, envelope(rows), session.id()));
}

void Training::Impl::inspect(vector<Packet> &out, const Session &session) const {
    out.push_back(packet("messages", page(session.messages), session.id()));
    detail(out, session, "requests", session.permissions);
    detail(out, session, "questions", session.forms);
    detail(out, session, "inbox", session.inbox);
    detail(out, session, "diff", session.diffs);
    if (session.id() == "ses_training01") {
        out.push_back({"asset", session.id(), string(reinterpret_cast<const char *>(corridorPlan), sizeof(corridorPlan)),
                       "image/png", {}, {}, epoch, 0, 200});
    }
}

void Training::Impl::refresh(vector<Packet> &out, const Session &session) const {
    detail(out, session, "person", session.info);
}

void Training::Impl::event(vector<Packet> &out, Session &session, string type, Json data, int version) {
    if (!data.contains("form")) data["sessionID"] = session.id();
    Json entry = {
        {"id", "evt_training" + std::to_string(++nextEvent)}, {"type", std::move(type)}, {"created", time()},
        {"location", session.info.at("location")}, {"data", std::move(data)}
    };
    if (version) {
        entry["durable"] = {{"aggregateID", session.id()}, {"seq", ++session.eventSequence}, {"version", version}};
    }
    out.push_back(packet("event", std::move(entry), session.id()));
}

void Training::Impl::statusEvent(vector<Packet> &out, Session &session, const char *status) {
    event(out, session, "session.status", {{"status", {{"type", status}}}});
}

void Training::Impl::beginWork(vector<Packet> &out, Session &session) {
    session.phase = Phase::Working;
    session.deadline = now + 5.0 + pacing * 0.25;
    session.info.erase("outcome");
    auto &times = session.info["time"];
    times["busy"] = time();
    times["updated"] = time();
    times.erase("idle");
    event(out, session, "session.execution.started", Json::object(), 1);
    statusEvent(out, session, "busy");
    refresh(out, session);
}

Json Training::Impl::submit(vector<Packet> &out, Session &session, const string &text, const string &delivery,
                            const char *type) {
    Json item = {{"type", type}, {"delivery", delivery}, {"payload", {{"text", text}}}};
    const string id = messageId();
    event(out, session, "session.inbox.enqueued", {{"inboxID", id}, {"item", item}}, 1);
    item["id"] = id;
    item["sessionID"] = session.id();
    item["time"] = {{"created", time()}};
    session.inbox.push_back(item);
    if (!session.running()) {
        beginWork(out, session);
        deliver(out, session, delivery == "steer" ? std::prev(session.inbox.end()) : session.inbox.begin());
    } else {
        if (delivery == "steer") session.steerAt = std::min(session.steerAt, now + 1.0);
        detail(out, session, "inbox", session.inbox);
    }
    return item;
}

void Training::Impl::deliver(vector<Packet> &out, Session &session, Json::iterator item) {
    const string id = item->at("id");
    const string type = item->at("type");
    if (session.info.contains("fork") && type == "user") {
        session.completion = forkReport(item->at("payload").at("text").get_ref<const string &>());
    } else {
        session.completion = "The dry-run checks passed for " + session.info.at("title").get<string>() +
                             ". I filed the result with this work order.";
    }
    Json entry = {{"id", id}, {"type", type}, {"time", {{"created", time()}}},
                  {"text", item->at("payload").at("text")}};
    session.messages.push_back(entry);
    session.inbox.erase(item);
    event(out, session, "session.inbox.delivered", {{"inboxID", id}}, 1);
    if (type == "synthetic") event(out, session, "session.synthetic", {{"text", entry.at("text")}}, 1);
    if (std::any_of(session.inbox.begin(), session.inbox.end(),
                    [](const Json &other) { return other.at("delivery") == "steer"; })) {
        session.steerAt = now + 1.0;
    }
    detail(out, session, "inbox", session.inbox);
    out.push_back(packet("messages", page(session.messages), session.id()));
}

void Training::Impl::startTest(Session &session, const string &command, int64_t created) {
    Json step = assistantMessage(session, "Running the regression checks.", created, false);
    step["content"].push_back({
        {"type", "tool"}, {"id", "call_" + step.at("id").get<string>()}, {"name", "bash"},
        {"time", {{"created", created}, {"ran", created}}},
        {"state", {{"status", "running"}, {"input", {{"command", command}, {"description", "Run regression tests"}}},
                   {"metadata", {{"title", "Running tests"}}}}}
    });
    session.messages.push_back(std::move(step));
}

void Training::Impl::endTest(vector<Packet> &out, Session &session, bool interrupted) {
    if (session.phase != Phase::Testing) return;
    auto &step = session.messages.back();
    auto &tool = step["content"].back();
    auto &state = tool["state"];
    tool["time"]["completed"] = time();
    step["time"]["completed"] = time();
    Json data = {{"assistantMessageID", step.at("id")}, {"id", tool.at("id")}, {"executed", true}};
    if (interrupted) {
        state["status"] = "error";
        state["error"] = {{"type", "interrupted"}, {"message", "The user stopped this run."}};
        step["finish"] = "error";
        data["error"] = state.at("error");
        event(out, session, "session.tool.failed", data, 2);
    } else {
        state["status"] = "completed";
        state["content"] = Json::array({{{"type", "text"}, {"text", "........ [100%]\n8 passed"}}});
        step["finish"] = "tool-calls";
        data["content"] = state.at("content");
        event(out, session, "session.tool.success", data, 2);
    }
}

void Training::Impl::clearRequests(vector<Packet> &out, Session &session) {
    if (!session.permissions.empty()) {
        for (const auto &permission : session.permissions) {
            event(out, session, "permission.replied", {{"requestID", permission.at("id")}, {"reply", "reject"}});
        }
        session.permissions.clear();
        detail(out, session, "requests", session.permissions);
    }
    if (!session.forms.empty()) {
        for (const auto &form : session.forms) event(out, session, "form.cancelled", {{"id", form.at("id")}});
        session.forms.clear();
        detail(out, session, "questions", session.forms);
    }
}

void Training::Impl::finish(vector<Packet> &out, Session &session, bool interrupted) {
    endTest(out, session, interrupted);
    session.phase = Phase::Idle;
    session.deadline = noDeadline;
    session.steerAt = noDeadline;
    session.info["outcome"] = interrupted ? "interrupted" : "succeeded";
    session.info["time"]["idle"] = time();
    session.info["time"]["updated"] = time();
    if (interrupted) {
        clearRequests(out, session);
        event(out, session, "session.execution.interrupted", {{"reason", "user"}}, 1);
    } else {
        session.messages.push_back(assistantMessage(session, session.completion, time(), true));
        auto &tokens = session.info["tokens"];
        tokens["input"] = tokens["input"].get<int>() + 310;
        tokens["output"] = tokens["output"].get<int>() + 124;
        session.info["cost"] = session.info["cost"].get<double>() + 0.002;
        event(out, session, "session.usage.updated", {{"cost", session.info["cost"]}, {"tokens", tokens}});
        event(out, session, "session.execution.succeeded", Json::object(), 1);
    }
    statusEvent(out, session, "idle");
    event(out, session, "session.idle");
    out.push_back(packet("messages", page(session.messages), session.id()));
    refresh(out, session);

    if (interrupted) return;
    auto *parent = find(session.info.value("parentID", string{}));
    if (parent && !parent->archived()) {
        const string text = "<background-result kind=\"subagent\">\n" + session.info.at("title").get<string>() +
                            ": " + session.completion + "\n</background-result>";
        submit(out, *parent, text, "steer", "synthetic");
    }
    if (!session.inbox.empty()) {
        beginWork(out, session);
        const auto steer = std::find_if(session.inbox.begin(), session.inbox.end(), [](const Json &item) {
            return item.at("delivery") == "steer";
        });
        deliver(out, session, steer == session.inbox.end() ? session.inbox.begin() : steer);
    }
}

void Training::Impl::replyToRequest(vector<Packet> &out, Session &session, const string &text) {
    session.messages.push_back(assistantMessage(session, text, time(), true));
    session.completion = "I finished the follow-up and filed the inspection notes.";
    session.phase = Phase::Working;
    session.deadline = now + 6.0;
    statusEvent(out, session, "busy");
    out.push_back(packet("messages", page(session.messages), session.id()));
    refresh(out, session);
}

void Training::Impl::advance(vector<Packet> &out, Session &session) {
    if (session.steerAt <= now) {
        session.steerAt = noDeadline;
        auto steer = std::find_if(session.inbox.begin(), session.inbox.end(), [](const Json &item) {
            return item.at("delivery") == "steer";
        });
        if (steer != session.inbox.end()) {
            endTest(out, session, false);
            deliver(out, session, steer);
            session.phase = Phase::Working;
            session.deadline = now + 5.0;
        }
        return;
    }
    // The fork room compares two proposals. Neither proposal needs a simulated build log.
    if (session.phase == Phase::Working && !session.info.contains("fork")) {
        session.phase = Phase::Testing;
        session.deadline = now + 4.0;
        startTest(session, "make test", time());
        const auto &step = session.messages.back();
        const auto &tool = step.at("content").back();
        event(out, session, "session.step.started",
              {{"assistantMessageID", step.at("id")}, {"agent", step.at("agent")},
               {"model", step.at("model")}, {"started", time()}}, 1);
        event(out, session, "session.tool.input.started",
              {{"assistantMessageID", step.at("id")}, {"id", tool.at("id")}, {"name", tool.at("name")}}, 1);
        event(out, session, "session.tool.called",
              {{"assistantMessageID", step.at("id")}, {"id", tool.at("id")}, {"executed", true},
               {"input", tool.at("state").at("input")}}, 1);
        out.push_back(packet("messages", page(session.messages), session.id()));
    } else {
        finish(out, session, false);
    }
}

namespace {

Packet result(const Packet &command, Json body = nullptr, int64_t code = 200) {
    Packet reply = packet("result", std::move(body), command.id);
    reply.arg = command.type;
    reply.serial = command.serial;
    reply.code = code;
    return reply;
}

Packet failure(const Packet &command, int64_t code, const string &message) {
    return result(command, {{"message", message}}, code);
}

bool absolute(const string &directory) {
    return directory.starts_with('/') && directory.find('\0') == string::npos;
}

} // namespace

void Training::Impl::create(vector<Packet> &out, const Packet &command, Session *source) {
    const bool fork = command.type == "fork";
    if (fork && source->messages.empty()) {
        out.push_back(failure(command, 400, "This session has no messages to fork. Choose a session with conversation history."));
        return;
    }
    const StaffRole *role = fork || command.option.empty() ? &roles[0] : findRole(command.option);
    if (!role) {
        out.push_back(failure(command, 400, "Unknown training agent."));
        return;
    }

    string directory = source ? source->directory() : command.data;
    if (!absolute(directory)) {
        out.push_back(failure(command, 400, "A training location must be an absolute directory."));
        return;
    }
    while (directory.size() > 1 && directory.ends_with('/')) directory.pop_back();
    auto department = std::find_if(departments.begin(), departments.end(), [&](const Department &candidate) {
        return candidate.directory == directory;
    });
    const bool newDepartment = department == departments.end();
    if (newDepartment) {
        const string name = directory == "/" ? "Training annex" : directory.substr(directory.find_last_of('/') + 1);
        departments.push_back({"annex-" + std::to_string(departments.size()), name, directory});
        department = std::prev(departments.end());
    }

    const string sourceId = source ? source->id() : string{};
    string title = command.arg;
    Json history, diffs, sourceInfo;
    if (fork) {
        history = source->messages;
        // A workday can stay on the same tick between a reply and a fork.
        earliest = std::max(earliest, history.back().at("time").at("created").get<int64_t>() + 1);
        diffs = source->diffs;
        sourceInfo = source->info;
        title = sourceInfo.value("title", string("Training session")) + " (fork)";
    }
    if (title.empty()) title = source ? "New desk" : "New training office";

    auto &session = add("ses_training" + std::to_string(nextSession++), *department, title, *role, time(),
                        command.type == "child" ? sourceId : string{});
    Json boundary;
    if (fork) {
        session.messages = std::move(history);
        session.diffs = std::move(diffs);
        session.info["agent"] = sourceInfo.at("agent");
        session.info["model"] = sourceInfo.at("model");
        boundary = {{"type", "through"}, {"messageID", session.messages.back().at("id")}};
        for (auto &message : session.messages) message["id"] = messageId();
        session.info["fork"] = {{"sessionID", sourceId}, {"boundary", boundary}};
    }

    if (newDepartment) out.push_back(packet("projects", projects()));
    Json creation = {{"projectID", session.info.at("projectID")}, {"location", session.info.at("location")},
                     {"title", title}, {"agent", session.info.at("agent")}, {"model", session.info.at("model")},
                     {"slug", session.id()}, {"version", "2.0.0"}};
    if (session.info.contains("parentID")) creation["parentID"] = sourceId;
    event(out, session, "session.created", creation, 1);
    if (fork) event(out, session, "session.forked", {{"parentID", sourceId}, {"boundary", boundary}}, 2);
    if (!command.extra.empty() && !fork) submit(out, session, command.extra, "steer");
    out.insert(out.begin(), result(command, envelope(session.info)));
    refresh(out, session);
    if (!session.info.contains("parentID")) out.push_back(packet("rooms", rooms()));
    inspect(out, session);
}

Training::Training(int seed) : impl(std::make_unique<Impl>(seed)) {}
Training::~Training() = default;

vector<Packet> Training::start() {
    auto &state = *impl;
    state.started = true;
    vector<Packet> out{{"begin", "training", "Training office", {}, {}, {}, epoch, 0, 200}};
    out.push_back(packet("projects", state.projects()));
    Json people = Json::array(), active = Json::object();
    for (const auto &session : state.sessions) {
        people.push_back(session.info);
        if (session.running()) active[session.id()] = {{"type", "running"}};
    }
    out.push_back(packet("sessions", page(people)));
    out.push_back(packet("active", envelope(active)));
    out.push_back(packet("rooms", state.rooms()));
    state.catalog(out, state.departments.front().directory);
    for (const auto &department : state.departments) {
        Json requests = Json::array(), forms = Json::array();
        for (const auto &session : state.sessions) {
            if (session.directory() != department.directory) continue;
            for (const auto &request : session.permissions) requests.push_back(request);
            for (const auto &form : session.forms) forms.push_back(form);
        }
        out.push_back(packet("permissions", atLocation(department.directory, requests)));
        out.push_back(packet("forms", atLocation(department.directory, forms)));
    }
    out.push_back(packet("ready"));
    for (const auto &session : state.sessions) {
        out.push_back(packet("messages", page(session.messages), session.id()));
        if (!session.diffs.empty()) state.detail(out, session, "diff", session.diffs);
    }
    return out;
}

vector<Packet> Training::tick(double seconds) {
    auto &state = *impl;
    vector<Packet> out;
    if (!state.started || !std::isfinite(seconds) || seconds <= 0) return out;
    const double limit = state.now + std::min(seconds, 86400.0);
    for (;;) {
        Session *next = nullptr;
        double due = noDeadline;
        for (auto &session : state.sessions) {
            const double deadline = session.phase == Phase::Waiting
                ? session.deadline : std::min(session.deadline, session.steerAt);
            if (deadline < due) {
                due = deadline;
                next = &session;
            }
        }
        if (!next || due > limit) break;
        state.now = std::max(state.now, due);
        state.advance(out, *next);
    }
    state.now = limit;
    return out;
}

vector<Packet> Training::handle(const Packet &command) {
    auto &state = *impl;
    const string &verb = command.type;
    if (!state.started || command.epoch != epoch) return {failure(command, 409, "The training observation is stale.")};
    vector<Packet> out;
    if (verb == "rooms") {
        return {packet("rooms", state.rooms()), result(command, state.rooms())};
    }
    if (verb == "catalog") {
        const auto &directory = command.data.empty() ? state.departments.front().directory : command.data;
        if (!absolute(directory)) return {failure(command, 400, "A training location must be an absolute directory.")};
        state.catalog(out, directory);
        out.push_back(result(command));
        return out;
    }
    if (verb == "create") {
        state.create(out, command, nullptr);
        return out;
    }
    Session *target = state.find(command.id);
    if (!target) return {failure(command, 404, "Training session not found.")};
    Session &session = *target;
    if (verb == "child" || verb == "fork") {
        state.create(out, command, target);
        return out;
    }
    if (verb == "tower") return {failure(command, 409, "Tower is unavailable in the offline training office.")};
    if (verb == "inspect") {
        state.inspect(out, session);
    } else if (verb == "usage") {
        const auto tokens = session.info.at("tokens").at("input").get<int64_t>();
        state.detail(out, session, "usage", {{"sessionID", session.id()},
                     {"window", {{"measured", tokens + 12640}, {"limit", 128000}}}});
    } else if (verb == "refresh") {
        state.refresh(out, session);
    } else if (verb == "messages") {
        out.push_back(packet("messages", page(session.messages), session.id()));
    } else if (verb == "steer" || verb == "queue") {
        if (session.archived()) return {failure(command, 409, "Restore this training session before assigning work.")};
        if (command.data.empty()) return {failure(command, 400, "Enter a work order.")};
        const auto item = state.submit(out, session, command.data, verb);
        out.insert(out.begin(), result(command, envelope(item)));
        return out;
    } else if (verb == "interrupt") {
        const bool running = session.running();
        if (running) state.finish(out, session, true);
        out.insert(out.begin(), result(command, {{"interrupted", running}}));
        return out;
    } else if (verb == "coffee") {
        if (session.running() && session.phase != Phase::Waiting) {
            session.deadline = std::min(session.deadline, state.now + 1.0);
        }
    } else if (verb == "cancel") {
        const auto item = std::find_if(session.inbox.begin(), session.inbox.end(), [&](const Json &row) {
            return row.at("id") == command.arg;
        });
        if (item == session.inbox.end()) return {failure(command, 404, "This work order is no longer in the inbox.")};
        session.inbox.erase(item);
        state.event(out, session, "session.inbox.cancelled", {{"inboxID", command.arg}}, 1);
        state.detail(out, session, "inbox", session.inbox);
    } else if (verb == "rename") {
        if (command.data.empty()) return {failure(command, 400, "Enter a title for the session.")};
        session.info["title"] = command.data;
        session.info["time"]["updated"] = state.time();
        state.event(out, session, "session.renamed", {{"title", command.data}}, 1);
        state.refresh(out, session);
    } else if (verb == "archive" || verb == "restore") {
        const bool archive = verb == "archive";
        if (session.archived() != archive) {
            if (archive && session.running()) state.finish(out, session, true);
            auto &times = session.info["time"];
            if (archive) times["archived"] = state.time();
            else times.erase("archived");
            times["updated"] = state.time();
            state.event(out, session, archive ? "session.archived" : "session.unarchived", Json::object(), 1);
            state.refresh(out, session);
        }
    } else if (verb == "agent") {
        if (!findRole(command.data)) return {failure(command, 404, "Unknown training agent.")};
        const Json previous = session.info.at("agent");
        session.info["agent"] = command.data;
        session.info["time"]["updated"] = state.time();
        state.event(out, session, "session.agent.selected", {{"agent", command.data}, {"previous", previous}}, 1);
        state.refresh(out, session);
    } else if (verb == "model") {
        const Model *model = findModel(command.data);
        if (!model) return {failure(command, 404, "Unknown training model.")};
        const Json previous = session.info.at("model"), selected = modelRef(*model);
        session.info["model"] = selected;
        session.info["time"]["updated"] = state.time();
        state.event(out, session, "session.model.selected", {{"model", selected}, {"previous", previous}}, 1);
        state.refresh(out, session);
    } else if (verb == "permission") {
        if (command.data != "once" && command.data != "reject") {
            return {failure(command, 400, "Select allow once or reject.")};
        }
        const auto request = std::find_if(session.permissions.begin(), session.permissions.end(), [&](const Json &row) {
            return row.at("id") == command.arg;
        });
        if (request == session.permissions.end()) return {failure(command, 404, "Permission request is no longer open.")};
        session.permissions.erase(request);
        state.event(out, session, "permission.replied", {{"requestID", command.arg}, {"reply", command.data}});
        state.detail(out, session, "requests", session.permissions);
        state.replyToRequest(out, session, command.data == "once"
            ? "I checked the fixture log in the training archive. The emergency fittings draw 4 watts each."
            : "I left the fixture log sealed. I will mark the output figures as unverified.");
    } else if (verb == "answer") {
        const auto form = std::find_if(session.forms.begin(), session.forms.end(), [&](const Json &row) {
            return row.at("id") == command.arg;
        });
        if (form == session.forms.end()) return {failure(command, 404, "This training form is no longer open.")};
        const Json answer = Json::parse(command.data, nullptr, false);
        if (!answer.is_object() || !answer.contains("level") || !answer.at("level").is_string() ||
            (answer["level"] != "35" && answer["level"] != "50") ||
            answer.size() > 1 + static_cast<size_t>(answer.contains("note")) ||
            (answer.contains("note") && !answer.at("note").is_string())) {
            return {failure(command, 400, "Select a valid corridor dim level.")};
        }
        session.forms.erase(form);
        state.event(out, session, "form.replied", {{"id", command.arg}, {"answer", answer}});
        state.detail(out, session, "questions", session.forms);
        state.replyToRequest(out, session, "I marked the night profile at " + answer.at("level").get<string>() +
                             "%. The exit signs keep their full supply.");
    } else {
        return {failure(command, 400, "Unknown training command.")};
    }
    out.push_back(result(command));
    return out;
}

} // namespace office
