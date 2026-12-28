#include "directory.hpp"
#include "scene.hpp"

#include <nlohmann/json.hpp>
#include <webp/encode.h>
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <source_location>
#include <thread>

namespace {

using namespace office;
using namespace std::chrono_literals;
static_assert(!std::is_same_v<RoomAddress,Suite>);
using Json = nlohmann::json;

struct TestState {
    std::filesystem::path path;
    TestState() {
        std::filesystem::path temporary = "/tmp/opencode";
        if (!std::filesystem::is_directory(temporary)) temporary = std::filesystem::temp_directory_path();
        string pattern = (temporary / "office-runtime-XXXXXX").string();
        const char *created = mkdtemp(pattern.data());
        assert(created);
        path = created;
        const int result = setenv("XDG_STATE_HOME", path.c_str(), 1);
        assert(result == 0);
    }
    ~TestState() { std::filesystem::remove_all(path); }
};

struct Fixture {
    explicit Fixture(const Options &options = {}) : runtime(options) {}
    Runtime runtime;
    int64_t epoch = 1;
    int64_t eventID = 0;

    void post(string type, Json data = nullptr, string id = {}, string arg = {}) {
        runtime.post({std::move(type), std::move(id), data.is_null() ? string{} : data.dump(),
                      std::move(arg), {}, {}, epoch, 0, 200});
    }

    void begin(string server = "fixture") { runtime.post({"begin", std::move(server), "Fixture Office", {}, {}, {}, epoch}); }
    void offline() { runtime.post({"offline", {}, "Fixture disconnected", {}, {}, {}, epoch}); }

    Json event(string type, string id, Json fields = Json::object()) {
        fields["sessionID"] = id;
        return {{"id", "evt_" + std::to_string(++eventID)}, {"type", type}, {"data", fields}};
    }

    void emit(string type, string id, Json fields = Json::object()) {
        post("event", event(std::move(type), std::move(id), std::move(fields)));
    }

    void result(const Packet &command, Json data = Json::object(), int64_t code = 200) {
        runtime.post({"result", command.id, data.dump(), command.type, {}, {}, command.epoch, command.serial, code});
    }

    template <class Check>
    std::shared_ptr<const Snapshot> wait(Check check, std::source_location where = std::source_location::current()) {
        const auto until = std::chrono::steady_clock::now() + 5s;
        do {
            auto state = runtime.view();
            if (check(*state)) return state;
            std::this_thread::yield();
        } while (std::chrono::steady_clock::now() < until);
        std::cerr << "Timed out waiting for projection at " << where.file_name() << ":" << where.line() << "\n";
        std::abort();
    }

    Notice notice() {
        Notice notice;
        const auto until = std::chrono::steady_clock::now() + 5s;
        do {
            if (runtime.notice(notice)) return notice;
            std::this_thread::yield();
        } while (std::chrono::steady_clock::now() < until);
        std::cerr << "Timed out waiting for an office notice\n";
        std::abort();
    }

    void clearNotices() {
        Notice notice;
        while (runtime.notice(notice)) {}
    }

    void command(const Snapshot &snapshot, string type, string id, string value = {}, string parameter = {}) {
        const auto *person = snapshot.find(id);
        assert(person);
        auto action = Command::forPerson(std::move(type), snapshot, *person, std::move(value), std::move(parameter));
        runtime.submit(std::move(action));
    }

    Packet take() {
        Packet packet;
        assert(runtime.take(packet, 5000) == 1);
        assert(packet.epoch == epoch && packet.serial > 0);
        return packet;
    }

    void empty() {
        Packet packet;
        assert(runtime.take(packet, 0) == 0);
    }
};

void workdayClock() {
    Options options;
    options.training = true;
    options.scenario = "workday";
    Fixture fixture(options);
    const string id = "ses_training01";
    const auto start = fixture.wait([&](const Snapshot &s) { return s.online && s.find(id); });
    const auto run = start->find(id)->run;
    assert(start->find(id)->running);

    const string note = "Check the east wing as well.";
    fixture.command(*start, "steer", id, note);
    fixture.runtime.advanceWorkday(1);
    const auto delivered = fixture.wait([&](const Snapshot &s) {
        return s.find(id)->transcript.find(note) != string::npos;
    });
    assert(delivered->find(id)->inbox.empty() && delivered->find(id)->run == run);

    // The run spends five seconds working and four testing. Interrupt just before completion.
    fixture.runtime.advanceWorkday(5);
    const auto testing = fixture.wait([&](const Snapshot &s) { return s.find(id)->duty == Duty::Testing; });
    assert(testing->find(id)->running && testing->find(id)->run == run);
    fixture.runtime.advanceWorkday(3.999);
    fixture.command(*delivered, "interrupt", id);
    fixture.runtime.advanceWorkday(1);
    const auto stopped = fixture.wait([&](const Snapshot &s) { return !s.find(id)->running; });
    assert(stopped->find(id)->duty == Duty::Interrupted);
}

Json session(string id, int created, string project = "prj_alpha", string parent = {}, bool archived = false) {
    Json time = {{"created", created}, {"updated", created}};
    if (archived) time["archived"] = created + 1;
    Json value = {{"id", id}, {"title", id}, {"projectID", project}, {"time", time},
                  {"location", {{"directory", project == "prj_alpha" ? "/fixture/alpha" : "/fixture/beta"}}}};
    if (!parent.empty()) value["parentID"] = parent;
    return value;
}

bool has(const vector<string> &ids, string_view id) { return std::ranges::find(ids, id) != ids.end(); }

Json envelope(Json rows) { return {{"data", rows}}; }

void inventory() {
    Fixture fixture;
    fixture.begin();
    fixture.wait([](const Snapshot &s) { return s.epoch == 1 && !s.online; });
    fixture.runtime.post({"progress", {}, "Checking requests   3 / 10", {}, {}, {}, fixture.epoch});
    auto progress = fixture.wait([](const Snapshot &s) { return s.connection == "Checking requests   3 / 10"; });
    assert(!progress->online && progress->people.empty());
    fixture.post("projects", Json::array({
        {{"id", "prj_alpha"}, {"canonical", "/fixture/alpha"}, {"name", "Alpha"},
         {"sandboxes", Json::array({"/fixture/alpha-worktree"})}},
        {{"id", "prj_beta"}, {"canonical", "/fixture/beta"}, {"name", "Beta"}}
    }));
    fixture.post("active", envelope({{"ses_active", {{"type", "running"}}}, {"ses_late", {{"type", "running"}}}}));
    const Json permission = {{"id", "per_fixture"}, {"sessionID", "ses_active"}, {"action", "Read"},
                             {"resources", Json::array({"/fixture/alpha/item", "/fixture/alpha/second"})},
                             {"save", Json::array({"/fixture/alpha/*"})}, {"message", "Inspect the fixture"},
                             {"source", {{"type", "tool"}, {"messageID", "msg_fixture"}, {"id", "tool_fixture"}}},
                             {"metadata", {{"command", "curl -H 'Authorization: Bearer fixture-header-secret' https://example.invalid"},
                                           {"cwd", "/fixture/alpha"}, {"password", "fixture-metadata-secret"}}}};
    const Json form = {{"id", "frm_fixture"}, {"sessionID", "ses_form"}, {"title", "Fixture form"},
                       {"fields", Json::array({
                           {{"key", "mode"}, {"type", "string"}, {"required", true}, {"default", "fast"},
                            {"options", Json::array({{{"value", "fast"}, {"label", "Fast"}}})}},
                           {{"key", "checked"}, {"type", "boolean"}, {"default", false}},
                           {{"key", "note"}, {"type", "string"}, {"custom", true}, {"format", "uri"},
                            {"minLength", 5}, {"maxLength", 50}, {"pattern", "^urn:"},
                            {"when", Json::array({{{"key", "mode"}, {"op", "eq"}, {"value", "fast"}},
                                                  {{"key", "checked"}, {"op", "neq"}, {"value", true}}})}},
                           {{"key", "count"}, {"type", "integer"}, {"default", 4}, {"minimum", 0}, {"maximum", 10}},
                           {{"key", "ratio"}, {"type", "number"}, {"default", 0.5}, {"minimum", 0.25}},
                           {{"key", "features"}, {"type", "multiselect"}, {"default", Json::array({"a"})},
                            {"minItems", 1}, {"maxItems", 2},
                            {"options", Json::array({{{"value", "a"}, {"label", "Option A"}}})}},
                           {{"key", "external"}, {"type", "external"}, {"url", "https://example.invalid"}}
                       })}};
    std::jthread requests([&] {
        fixture.post("permissions", envelope(Json::array({permission})));
        fixture.post("forms", envelope(Json::array({form})));
        fixture.post("agents", envelope(Json::array({
            {{"id", "builder"}, {"name", "Builder"}}, {{"id", "hidden"}, {"hidden", true}}
        })));
        fixture.post("models", envelope(Json::array({
            {{"providerID", "fixture"}, {"id", "fixture/model"}, {"modelID", "model"}, {"name", "Fixture Model"}}
        })));
    });
    const auto renamed = fixture.event("session.renamed", "ses_alpha", {{"title", "Renamed suite"}});
    auto active = session("ses_active", 5, "prj_alpha", "ses_alpha");
    auto failed = session("ses_failed", 8, "prj_alpha", "ses_alpha");
    failed["outcome"] = "failed";
    fixture.post("event", renamed);
    fixture.post("sessions", envelope(Json::array({
        session("ses_alpha", 2), session("ses_archived", 1, "prj_alpha", {}, true),
        session("ses_beta", 3, "prj_beta"), active, session("ses_form", 6, "prj_alpha", "ses_alpha"), failed,
        session("ses_secondary", 7, "prj_beta", "ses_beta")
    })));
    constexpr int pages = 24;
    constexpr int pageSize = 100;
    for (int page = 0; page < pages; ++page) {
        Json rows = Json::array();
        for (int i = 0; i < pageSize; ++i) {
            const auto num = page * pageSize + i;
            rows.push_back(session("ses_bulk_" + std::to_string(num), 10 + num, "prj_alpha", "ses_alpha"));
        }
        fixture.post("sessions", {{"data", std::move(rows)}, {"cursor", {{"next", std::to_string(page + 1)}}}});
    }
    const auto start = fixture.event("session.execution.started", "ses_secondary");
    fixture.post("event", start);
    fixture.post("event", start);
    fixture.post("event", renamed);
    fixture.emit("session.created", "ses_late",
                 {{"title", "Late child"}, {"projectID", "prj_alpha"}, {"parentID", "ses_alpha"},
                  {"location", {{"directory", "/fixture/alpha"}}}});
    requests.join();
    fixture.post("ready");
    auto initial = fixture.wait([](const Snapshot &s) { return s.online; });
    assert(initial->people.size() == pages * pageSize + 8);
    assert(initial->byId.size() == initial->people.size());
    assert(initial->history.size() == pages * pageSize + 2);
    assert(initial->attention.size() == 2);
    assert((initial->working == vector<string>{"ses_late", "ses_secondary"}));
    assert(initial->standby.size() == 2);
    assert(initial->order.size() == 6 && initial->order[0] == "ses_active");
    assert(initial->projects.size() == 3 && initial->projects[0].id == "/fixture/alpha");
    assert(initial->agents.size() == 1 && initial->agents[0].label == "Builder");
    assert(initial->models.size() == 1 && initial->models[0].id == "fixture/model");
    assert(initial->agentsDirectory.empty() && initial->modelsDirectory.empty());
    assert(initial->find("ses_alpha")->title == "Renamed suite");
    assert(initial->find("ses_alpha")->slot == 1 && initial->find("ses_archived")->slot == 0);
    assert(initial->find("ses_alpha")->address == "01-B");
    assert(suiteAddress(5) == "01-F" && suiteAddress(6) == "02-A" && suiteAddress(54) == "10-A");
    assert(initial->find("ses_beta")->slot == 0 && initial->find("ses_beta")->desk == 0);
    assert(initial->find("ses_secondary")->root == "ses_beta" && initial->find("ses_secondary")->desk == 1);
    assert(initial->find("ses_secondary")->run == 1);
    const auto &review = initial->find("ses_active")->requests[0];
    assert(review.title == "Read");
    for (const string_view line : {"Inspect the fixture", "/fixture/alpha/item", "/fixture/alpha/second",
                                  "Command: curl", "[redacted]", "https://example.invalid",
                                  "Directory: /fixture/alpha", "tool_fixture", "msg_fixture", "/fixture/alpha/*"})
        assert(review.detail.find(line) != string::npos);
    assert(review.detail.find("fixture-header-secret") == string::npos);
    assert(review.detail.find("fixture-metadata-secret") == string::npos);
    const auto &fields = initial->find("ses_form")->requests[0].fields;
    assert(fields[0].type == "string" && std::get<string>(fields[0].initial) == "fast" && fields[0].choices[0].label == "Fast");
    assert(fields[1].type == "boolean" && !std::get<bool>(fields[1].initial));
    assert(fields[2].conditions[0].key == "mode" && fields[2].conditions[0].op == "eq");
    assert(fields[2].conditions[1].op == "neq" && std::get<bool>(fields[2].conditions[1].value));
    assert(fields[2].minLength == 5 && fields[2].maxLength == 50 && fields[2].format == "uri" && fields[2].pattern == "^urn:");
    assert(fields[3].type == "integer" && std::get<FormNumber>(fields[3].initial).value == 4 &&
           fields[3].minimum == 0 && fields[3].maximum == 10);
    assert(fields[4].type == "number" && std::get<FormNumber>(fields[4].initial).value == 0.5 && fields[4].minimum == 0.25);
    assert(fields[5].type == "multiselect" && std::get<vector<string>>(fields[5].initial) == vector<string>{"a"} &&
           fields[5].minItems == 1 && fields[5].maxItems == 2);
    assert(fields[6].type == "external" && fields[6].url == "https://example.invalid");
    assert(initial->find("ses_failed")->desk == -1 && has(initial->history, "ses_failed"));
    assert(!has(initial->attention, "ses_failed"));

    fixture.post("agents", envelope(Json::array({{{"id", "reviewer"}, {"name", "Reviewer"}}})), {}, "/fixture/alpha");
    fixture.post("models", envelope(Json::array({{{"providerID", "fixture"}, {"id", "fixture/local"},
                                                  {"modelID", "local"}, {"name", "Local Model"}}})), {}, "/fixture/beta");
    const auto locationCatalog = fixture.wait([](const Snapshot &s) {
        return s.agentsDirectory == "/fixture/alpha" && s.modelsDirectory == "/fixture/beta";
    });
    assert(locationCatalog->agents[0].id == "reviewer" && locationCatalog->models[0].id == "fixture/local");
    fixture.post("agents", envelope(Json::array()));
    const auto defaultCatalog = fixture.wait([](const Snapshot &s) {
        return s.agentsDirectory.empty() && s.modelsDirectory == "/fixture/beta";
    });
    assert(defaultCatalog->agents.empty() && defaultCatalog->models[0].id == "fixture/local");

    const auto activeDesk = initial->find("ses_active")->desk;
    fixture.command(*initial, "pin", "ses_bulk_0", "1");
    auto pinned = fixture.wait([](const Snapshot &s) { return s.pins[0] == "ses_bulk_0"; });
    assert(has(pinned->order, "ses_bulk_0") && !has(pinned->history, "ses_bulk_0"));
    assert(pinned->find("ses_bulk_0")->pinned && pinned->find("ses_bulk_0")->desk > 0);
    assert(pinned->find("ses_active")->desk == activeDesk);
    fixture.command(*pinned, "pin", "ses_bulk_0", "1");
    fixture.wait([](const Snapshot &s) { return s.pins[0].empty(); });
    fixture.command(*initial, "visit", "ses_failed");
    const auto visit = fixture.notice();
    assert(!visit.error && visit.visit == "ses_failed");
    auto visited = fixture.wait([](const Snapshot &s) { return s.preferred == "ses_failed"; });
    assert(visited->find("ses_failed")->desk > 0 && !has(visited->attention, "ses_failed"));
    assert(initial->find("ses_failed")->desk == -1);
    fixture.empty();

    fixture.emit("session.archived", "ses_alpha");
    auto archived = fixture.wait([](const Snapshot &s) { return s.find("ses_alpha")->archived; });
    assert(has(archived->history, "ses_alpha") && !has(archived->order, "ses_alpha"));
    fixture.command(*archived, "steer", "ses_alpha", "This prompt must never leave the worker.");
    assert(fixture.notice().error);
    fixture.empty();
    fixture.command(*archived, "restore", "ses_alpha");
    auto restored = fixture.take();
    assert(restored.type == "restore");
    fixture.result(restored);
    fixture.emit("session.unarchived", "ses_alpha");
    const auto restoredState = fixture.wait([](const Snapshot &s) { return !s.find("ses_alpha")->archived; });
    assert(restoredState->find("ses_alpha")->slot == initial->find("ses_alpha")->slot);
}

void actions() {
    Fixture fixture;
    fixture.begin("actions");
    fixture.post("sessions", envelope(Json::array({session("ses_action", 1)})));
    fixture.post("active", envelope({{"ses_action", {{"type", "running"}}}}));
    fixture.post("ready");
    const auto first = fixture.wait([](const Snapshot &s) { return s.online; });
    fixture.command(*first, "inspect", "ses_action");
    const auto inspect = fixture.take();
    assert(inspect.type == "inspect");
    fixture.post("messages", envelope(Json::array({
        {{"id", "msg_asst"}, {"type", "assistant"}, {"time", {{"created", 3}}},
         {"content", Json::array({{{"type", "text"}, {"text", "Generated response"}}})}},
        {{"id", "msg_user"}, {"type", "user"}, {"time", {{"created", 2}}}, {"text", "Generated input"}}
    })), "ses_action");
    fixture.post("diff", envelope(Json::array({{{"file", "fixture.txt"}, {"patch", "+fixture"}}})), "ses_action");
    fixture.result(inspect);
    fixture.command(*first, "usage", "ses_action");
    const auto context = fixture.take();
    assert(context.type == "usage");
    auto window = [](string id, Json measured, int64_t limit) {
        return envelope({{"sessionID", id}, {"window", {{"measured", measured}, {"limit", limit}}}});
    };
    fixture.post("usage", window("ses_action", 64002, 128000), "ses_action");
    fixture.post("usage", window("ses_other", 127000, 128000), "ses_action");
    fixture.post("usage", window("ses_action", 35, 0), "ses_action");
    fixture.post("usage", window("ses_action", nullptr, 128000), "ses_action");
    fixture.result(context);
    fixture.emit("session.tool.input.started", "ses_action", {{"id", "tool_fixture"}, {"name", "bash"}});
    fixture.emit("session.tool.called", "ses_action",
                 {{"id", "tool_fixture"}, {"input", {{"command", "go test ./..."}}}});
    const auto testing = fixture.wait([](const Snapshot &s) { return s.find("ses_action")->duty == Duty::Testing; });
    const auto *person = testing->find("ses_action");
    assert(person->context && person->context->measured == 64002 && person->context->limit == 128000);
    assert(person->tokens == 0);
    assert(person->transcript == "You: Generated input\n\nAssistant: Generated response");
    assert(person->activity == "bash: go test ./..." && person->diff.find("+fixture") != string::npos);
    constexpr unsigned char image[] = {
        0x89,0x50,0x4e,0x47,0x0d,0x0a,0x1a,0x0a,0,0,0,0x0d,0x49,0x48,0x44,0x52,0,0,0,1,0,0,0,1,
        8,6,0,0,0,0x1f,0x15,0xc4,0x89,0,0,0,0x0d,0x49,0x44,0x41,0x54,8,0xd7,0x63,0xf8,0xcf,
        0xc0,0xf0,0x1f,0,5,0,1,0xff,0x89,0x99,0x3d,0x1d,0,0,0,0,0x49,0x45,0x4e,0x44,0xae,0x42,
        0x60,0x82
    };
    fixture.runtime.post({"asset", "ses_action", {reinterpret_cast<const char *>(image), sizeof image},
                          "image/png", {}, {}, fixture.epoch, 0, 200});
    const auto withImage = fixture.wait([](const Snapshot &s) { return bool(s.find("ses_action")->image); });
    assert(withImage->find("ses_action")->image->rgba.size() == 4);
    constexpr unsigned char pixels[] = {7, 42, 63, 255};
    unsigned char *webp = nullptr;
    const auto webpSize = WebPEncodeLosslessRGBA(pixels, 1, 1, 4, &webp);
    assert(webpSize && webp);
    fixture.runtime.post({"asset", "ses_action", {reinterpret_cast<const char *>(webp), webpSize},
                          "image/webp", {}, {}, fixture.epoch, 0, 200});
    WebPFree(webp);
    const auto withWebP = fixture.wait([&](const Snapshot &s) { return s.revision > withImage->revision; });
    assert(withWebP->find("ses_action")->image->rgba[0] == 7);
    string oversized{reinterpret_cast<const char *>(image), sizeof image};
    oversized[16] = 1;
    fixture.runtime.post({"asset", "ses_action", std::move(oversized),
                          "image/png", {}, {}, fixture.epoch, 0, 200});

    fixture.emit("permission.asked", "ses_action",
                 {{"id", "per_action"}, {"action", "Inspect"}, {"resources", Json::array({"fixture"})}});
    const auto waiting = fixture.wait([](const Snapshot &s) { return s.attention.size() == 1; });
    assert(waiting->find("ses_action")->image == withWebP->find("ses_action")->image);
    fixture.command(*waiting, "permission", "ses_action", "always", "per_action");
    assert(fixture.notice().error);
    fixture.command(*waiting, "permission", "ses_action", "once", "per_wrong");
    assert(fixture.notice().error);
    fixture.command(*waiting, "permission", "ses_action", "once", "per_action");
    const auto permission = fixture.take();
    assert(permission.serial > inspect.serial);
    fixture.command(*waiting, "permission", "ses_action", "reject", "per_action");
    assert(fixture.notice().error);
    fixture.empty();
    auto wrong = permission;
    wrong.type = "answer";
    fixture.result(wrong);
    wrong = permission;
    wrong.id = "ses_other";
    fixture.result(wrong);
    fixture.result(permission);
    const auto granted = fixture.wait([](const Snapshot &s) { return s.attention.empty(); });
    assert(granted->find("ses_action")->requests.empty());
    assert(!fixture.notice().error);
    fixture.result(permission);
    fixture.emit("form.created", "ses_action", {{"form", {{"id", "frm_action"}, {"sessionID", "ses_action"},
                 {"title", "Next step"}, {"fields", Json::array({{{"key", "choice"}, {"type", "string"}, {"required", true}}})}}}});
    const auto form = fixture.wait([](const Snapshot &s) { return s.find("ses_action")->duty == Duty::Question; });
    fixture.command(*form, "answer", "ses_action", "[]", "frm_action");
    assert(fixture.notice().error);
    fixture.command(*form, "answer", "ses_action", R"({"choice":"fixture"})", "frm_action");
    const auto answer = fixture.take();
    assert(answer.type == "answer" && answer.arg == "frm_action");
    assert(Json::parse(answer.data).at("choice") == "fixture");
    fixture.emit("form.replied", "ses_action", {{"id", answer.arg}, {"answer", Json::parse(answer.data)}});
    fixture.result(answer);
    assert(fixture.notice().text == "Form answered.");
    fixture.emit("session.inbox.enqueued", "ses_action", {{"inboxID", "msg_queued"},
                 {"item", {{"type", "user"}, {"payload", {{"text", "Fixture inbox"}}}}}});
    const auto inbox = fixture.wait([](const Snapshot &s) { return s.find("ses_action")->inbox.size() == 1; });
    fixture.command(*inbox, "cancel", "ses_action", {}, "msg_queued");
    const auto cancel = fixture.take();
    assert(cancel.type == "cancel" && cancel.arg == "msg_queued");
    fixture.result(cancel);
    assert(!fixture.notice().error);
    fixture.post("requests", envelope(Json::array({{{"id", "per_action"}, {"action", "Stale request"}}})), "ses_action");
    fixture.emit("session.execution.interrupted", "ses_action");
    fixture.emit("session.execution.started", "ses_action");
    const auto rerun = fixture.wait([&](const Snapshot &s) {
        return s.find("ses_action")->running && s.find("ses_action")->run != person->run;
    });
    assert(rerun->find("ses_action")->requests.empty());
    fixture.command(*testing, "interrupt", "ses_action");
    assert(fixture.notice().error);
    fixture.empty();
    fixture.command(*rerun, "interrupt", "ses_action");
    fixture.result(fixture.take(), {{"interrupted", false}});
    const auto missed = fixture.notice();
    assert(missed.error && missed.text == "No execution was interrupted.");
    fixture.command(*rerun, "interrupt", "ses_action");
    fixture.result(fixture.take(), envelope({{"interrupted", true}}));
    const auto stopped = fixture.notice();
    assert(!stopped.error && stopped.text == "Execution interrupted.");
    fixture.command(*rerun, "queue", "ses_action", "Queued once");
    const auto queued = fixture.take();
    assert(queued.type == "queue");
    fixture.result(queued, {}, -1);
    const auto unknown = fixture.notice();
    assert(unknown.error && unknown.text.find("unknown") != string::npos);
    fixture.command(*rerun, "child", "ses_action");
    const auto child = fixture.take();
    fixture.result(child, envelope(session("ses_new_child", 7, "prj_alpha", "ses_action")));
    const auto created = fixture.notice();
    assert(!created.error && created.visit == "ses_new_child");
    const auto afterCreation = fixture.wait([](const Snapshot &s) { return s.preferred == "ses_new_child"; });
    assert(afterCreation->find("ses_new_child")->desk == 1);
    fixture.empty();

    fixture.command(*afterCreation, "rename", "ses_new_child", "Never replay");
    fixture.offline();
    assert(!fixture.runtime.view()->online);
    const auto offline = fixture.wait([](const Snapshot &s) { return s.connection == "Fixture disconnected"; });
    assert(offline->find("ses_new_child"));
    fixture.empty();
    fixture.clearNotices();
    fixture.epoch = 2;
    fixture.begin("actions");
    fixture.post("sessions", envelope(Json::array({
        session("ses_action", 1), session("ses_earlier_child", 6, "prj_alpha", "ses_action"),
        session("ses_new_child", 7, "prj_alpha", "ses_action")
    })));
    fixture.post("active", envelope({{"ses_earlier_child", {{"type", "running"}}}}));
    fixture.runtime.post({"event", {}, fixture.event("session.deleted", "ses_action").dump(), {}, {}, {}, 1, 0, 200});
    fixture.post("ready");
    const auto reconnected = fixture.wait([](const Snapshot &s) { return s.online && s.epoch == 2; });
    assert(reconnected->find("ses_action"));
    assert(reconnected->find("ses_new_child")->desk == 1 && reconnected->find("ses_earlier_child")->desk == 2);
    fixture.command(*afterCreation, "rename", "ses_new_child", "Old epoch");
    assert(fixture.notice().error);
    fixture.empty();
    fixture.runtime.stop();
    Packet afterStop;
    assert(fixture.runtime.take(afterStop, 0) == -1);
}

void permissionDecisions() {
    Fixture fixture;
    fixture.begin("permission-decisions");
    const string id = "ses_decision";
    Json request = {{"id", "per_review"}, {"sessionID", id}, {"action", "Read"}, {"message", "First file"}};
    fixture.post("sessions", envelope(Json::array({session(id, 1)})));
    fixture.post("permissions", envelope(Json::array({request})));
    fixture.post("ready");
    const auto first = fixture.wait([](const Snapshot &s) { return s.online; });
    const auto current = [&](const Snapshot &s) -> const Request & { return s.find(id)->requests.at(0); };
    const auto refresh = [&] { fixture.post("requests", envelope(Json::array({request})), id); };
    const auto decide = [&](const Snapshot &s) { fixture.command(s, "permission", id, "once", "per_review"); };
    decide(*first);
    fixture.wait([&](const Snapshot &s) { return current(s).formReply == FormReply::Pending; });
    request["message"] = "Second file";
    refresh();
    const auto changed = fixture.wait([&](const Snapshot &s) { return current(s).detail == "Second file"; });
    assert(current(*changed).formVersion != current(*first).formVersion);
    assert(fixture.notice().error);
    fixture.empty();
    decide(*first);
    assert(fixture.notice().error);
    fixture.empty();

    decide(*changed);
    const auto pending = fixture.take();
    assert(pending.extra.empty() && pending.arg == "per_review" && pending.data == "once");
    refresh();
    decide(*changed);
    assert(fixture.notice().error);
    fixture.empty();
    fixture.result(pending, {}, 422);
    const auto refused = fixture.wait([&](const Snapshot &s) { return current(s).formReply == FormReply::Rejected; });
    assert(current(*refused).canReply() && fixture.notice().error);
    fixture.empty();
    decide(*refused);
    const auto retry = fixture.take();
    request["message"] = "Third file";
    fixture.emit("permission.asked", id, request);
    fixture.result(retry);
    assert(fixture.notice().error);
    const auto revised = fixture.wait([&](const Snapshot &s) { return current(s).detail == "Third file"; });
    assert(current(*revised).canReply());
    decide(*revised);
    fixture.result(fixture.take(), {}, 0);
    assert(fixture.notice().error);
    refresh();
    decide(*revised);
    assert(fixture.notice().error);
    const auto unknown = fixture.wait([&](const Snapshot &s) { return current(s).formReply == FormReply::Unknown; });
    assert(!current(*unknown).canReply());
    fixture.empty();
}

void replyHistory() {
    Fixture fixture;
    const string id = "ses_history";
    fixture.begin("reply-history");
    fixture.post("sessions", envelope(Json::array({session(id, 1)})));
    fixture.post("ready");
    fixture.wait([](const Snapshot &s) { return s.online; });
    const auto history = [&](string value) {
        Json rows = Json::array({{{"id", "msg_user"}, {"type", "user"}, {"text", "Question"}}});
        if (!value.empty()) rows.push_back({{"id", "msg_first"}, {"type", "assistant"},
            {"content", Json::array({{{"type", "text"}, {"text", value}}})}});
        fixture.post("messages", envelope(rows), id);
    };
    int sequence = 0;
    const auto transcript = [&] {
        const string title = "Read " + std::to_string(++sequence);
        fixture.emit("session.renamed", id, {{"title", title}});
        return fixture.wait([&](const Snapshot &s) { return s.find(id)->title == title; })->find(id)->transcript;
    };
    history("First");
    fixture.emit("session.text.delta", id, {{"assistantMessageID", "msg_first"}, {"delta", "Fir"}});
    assert(transcript() == "You: Question\n\nAssistant: First");
    fixture.emit("session.text.ended", id, {{"assistantMessageID", "msg_first"}, {"text", "First reply"}});
    history("First");
    const string first = "You: Question\n\nAssistant: First reply";
    assert(transcript() == first);
    history("");
    assert(transcript() == first);
    history("First reply");
    fixture.emit("session.text.ended", id, {{"assistantMessageID", "msg_first"}, {"text", "First reply"}});
    assert(transcript() == first);
    fixture.emit("session.text.delta", id, {{"assistantMessageID", "msg_second"}, {"delta", "First reply"}});
    history("First reply");
    const string both = first + "\n\nAssistant: First reply";
    assert(transcript() == both);
    fixture.emit("session.text.ended", id, {{"assistantMessageID", "msg_second"}});
    history("First reply");
    assert(transcript() == both);
    fixture.emit("session.text.ended", id, {{"assistantMessageID", string(257, 'x')}, {"text", "Invalid"}});
    assert(transcript() == both);
    for (int i = 0; i < 140; ++i)
        fixture.emit("session.text.ended", id, {{"assistantMessageID", "msg_" + std::to_string(i)},
                                               {"text", string(512, 'x') + std::to_string(i)}});
    const auto recent = transcript();
    assert(recent.size() <= 32 * 1024 && recent.ends_with("139") && recent.find("Question") == string::npos);
    fixture.offline();
    ++fixture.epoch;
    fixture.begin("reply-history");
    fixture.post("sessions", envelope(Json::array({session(id, 1)})));
    fixture.post("ready");
    fixture.wait([](const Snapshot &s) { return s.online && s.epoch == 2; });
    assert(transcript().empty());
    fixture.post("messages", envelope(Json::array({{{"id", "msg_parts"}, {"type", "assistant"},
        {"content", Json::array({{{"type", "text"}, {"text", "Before"}},
                                 {{"type", "tool"}, {"name", "Check"}},
                                 {{"type", "text"}, {"text", "After"}}})}}})), id);
    fixture.emit("session.text.ended", id, {{"assistantMessageID", "msg_parts"}, {"text", "After"}});
    assert(transcript() == "Assistant: Before\n\nTool: Check\n\nAssistant: After");
}

void snapshotUpdates() {
    Fixture fixture;
    const string a = "ses_a", b = "ses_b";
    fixture.begin("snapshot-updates");
    fixture.post("sessions", envelope(Json::array({session(a, 1), session(b, 2)})));
    fixture.emit("session.text.delta", a, {{"assistantMessageID", "msg_a"}, {"delta", "A"}});
    fixture.post("ready");
    const auto initial = fixture.wait([](const Snapshot &s) { return s.online; });
    assert(initial->find(a)->transcript == "Assistant: A");
    assert(initial->order == vector<string>({a, b}));

    const auto append = [&](const string &id, string suffix, string expected) {
        const auto event = fixture.event("session.text.delta", id,
                                         {{"assistantMessageID", id == a ? "msg_a" : "msg_b"}, {"delta", suffix}});
        fixture.post("event", event);
        fixture.post("event", event);
        return fixture.wait([&](const Snapshot &s) {
            return s.find(id)->transcript == "Assistant: " + expected;
        });
    };
    std::weak_ptr<const Snapshot> old = append(b, "B", "B");
    append(a, "1", "A1");
    const auto held = append(b, "2", "B2");
    assert(old.expired());
    assert(held->find(a)->transcript == "Assistant: A1");
    append(a, "3", "A13");
    append(b, "4", "B24");
    append(a, "5", "A135");
    assert(held->find(b)->transcript == "Assistant: B2");
    assert(initial->find(b)->transcript.empty());

    fixture.emit("session.tool.input.started", b, {{"id", "tool"}, {"name", "bash"}});
    fixture.wait([&](const Snapshot &s) { return s.working == vector<string>{b}; });
    fixture.emit("session.tool.called", b, {{"id", "tool"}, {"input", {{"command", "go test ./..."}}}});
    fixture.wait([&](const Snapshot &s) { return s.find(b)->duty == Duty::Testing; });
    const auto latest = append(a, "6", "A1356");
    assert(latest->order == vector<string>({b, a}));
    assert(latest->find(b)->duty == Duty::Testing);
    assert(latest->find(b)->transcript == "Assistant: B24");
    fixture.offline();
    const auto offline = fixture.runtime.view();
    assert(!offline->online && offline->order == latest->order);
    assert(offline->find(a)->transcript == latest->find(a)->transcript);
    assert(latest->online);
}

void liveUpdates() {
    Fixture fixture;
    fixture.begin("live-updates");
    fixture.post("sessions", envelope(Json::array({session("ses_parent", 1)})));
    fixture.post("ready");
    const auto initial = fixture.wait([](const Snapshot &s) { return s.online; });

    fixture.command(*initial, "inspect", "ses_parent");
    const auto inspect = fixture.take();
    fixture.command(*initial, "inspect", "ses_parent");
    fixture.command(*initial, "messages", "ses_parent");
    fixture.command(*initial, "refresh", "ses_parent");
    const auto refresh = fixture.take();
    assert(refresh.type == "refresh");
    Notice notice;
    assert(!fixture.runtime.notice(notice));
    fixture.result(inspect);
    fixture.result(refresh);

    fixture.emit("session.created", "ses_child",
                 {{"title", "New child"}, {"projectID", "prj_alpha"}, {"parentID", "ses_parent"},
                  {"location", {{"directory", "/fixture/alpha"}}}});
    fixture.emit("session.execution.started", "ses_child");
    fixture.emit("session.tool.input.started", "ses_child", {{"id", "tool_fixture"}, {"name", "bash"}});
    fixture.emit("session.tool.called", "ses_child", {{"id", "tool_fixture"}, {"input", {{"command", "go test ./..."}}}});
    const auto child = fixture.wait([](const Snapshot &s) {
        const auto *person = s.find("ses_child");
        return person && person->duty == Duty::Testing;
    });
    assert(child->find("ses_child")->desk == 1 && child->find("ses_child")->root == "ses_parent");

    fixture.post("usage", envelope({{"sessionID", "ses_child"}, {"window", {{"measured", 16}, {"limit", 128}}}}),
                 "ses_child");
    fixture.wait([](const Snapshot &s) { return s.find("ses_child")->context.has_value(); });
    fixture.emit("session.step.started", "ses_child", {{"model", {{"providerID", "fixture"}, {"id", "replacement"}}}});
    const auto changedModel = fixture.wait([](const Snapshot &s) {
        return s.find("ses_child")->model == "fixture/replacement";
    });
    assert(!changedModel->find("ses_child")->context);

    fixture.command(*changedModel, "interrupt", "ses_child");
    fixture.emit("session.execution.started", "ses_child");
    const auto restarted = fixture.wait([&](const Snapshot &s) {
        return s.find("ses_child")->run != child->find("ses_child")->run;
    });
    assert(restarted->find("ses_child")->duty == Duty::Working && restarted->find("ses_child")->activity.empty());
    assert(fixture.notice().text.find("before the action was sent") != string::npos);
    fixture.empty();

    fixture.emit("session.execution.failed", "ses_child", {{"error", {{"message", "Fixture failure"}}}});
    auto old = session("ses_child", 3, "prj_alpha", "ses_parent");
    old["outcome"] = "succeeded";
    fixture.post("person", envelope(old), "ses_child");
    const auto failed = fixture.wait([](const Snapshot &s) { return s.find("ses_child")->created == 3; });
    assert(!failed->find("ses_child")->running && failed->find("ses_child")->duty == Duty::Failed);
    assert(failed->find("ses_child")->last == "Fixture failure" && has(failed->attention, "ses_child"));

    const Json item{{"id", "msg_removed"}, {"type", "user"}, {"payload", {{"text", "Fixture input"}}}};
    fixture.emit("session.inbox.enqueued", "ses_child", {{"inboxID", "msg_removed"}, {"item", item}});
    fixture.emit("session.inbox.delivered", "ses_child", {{"inboxID", "msg_removed"}});
    fixture.post("inbox", envelope(Json::array({item})), "ses_child");
    fixture.emit("session.renamed", "ses_child", {{"title", "Inbox checked"}});
    const auto delivered = fixture.wait([](const Snapshot &s) { return s.find("ses_child")->title == "Inbox checked"; });
    assert(delivered->find("ses_child")->inbox.empty());
    fixture.command(*delivered, "cancel", "ses_child", {}, "msg_removed");
    assert(fixture.notice().error);
    fixture.empty();

    fixture.emit("session.execution.started", "ses_child");
    fixture.emit("session.execution.succeeded", "ses_child");
    fixture.wait([](const Snapshot &s) { return has(s.history, "ses_child") && s.find("ses_child")->duty == Duty::Standby; });
}

void archivedRequests() {
    Fixture fixture;
    fixture.begin("archived-requests");
    fixture.post("sessions", envelope(Json::array()));
    fixture.post("person", envelope(session("ses_archived_request", 1, "prj_alpha", {}, true)), "ses_archived_request");
    fixture.post("permissions", envelope(Json::array({
        {{"id", "per_pending"}, {"sessionID", "ses_archived_request"}, {"action", "Read"},
         {"resources", Json::array({"first/file", "second/file"})}}
    })));
    fixture.post("forms", envelope(Json::array({
        {{"id", "frm_pending"}, {"sessionID", "ses_archived_request"}, {"title", "Review the fixture"},
         {"fields", Json::array({{{"key", "count"}, {"type", "integer"}, {"maximum", 10}}})}}
    })));
    fixture.post("ready");
    const auto ready = fixture.wait([](const Snapshot &s) { return s.online; });
    const auto *person = ready->find("ses_archived_request");
    assert(person && person->archived && person->requests.size() == 2);
    assert(has(ready->history, person->id) && has(ready->attention, person->id));
    assert(!has(ready->order, person->id));
    assert(person->requests[0].detail.find("second/file") != string::npos);
    assert(person->requests[1].fields.at(0).maximum == 10);
    fixture.emit("permission.replied", person->id, {{"requestID", "per_pending"}});
    fixture.emit("form.cancelled", person->id, {{"id", "frm_pending"}});
    fixture.wait([](const Snapshot &s) { return s.attention.empty(); });
}

void durableRooms() {
    string stableName;
    {
        Fixture fixture;
        fixture.begin("durable");
        fixture.post("sessions", envelope(Json::array({session("ses_saved", 2), session("ses_local", 3)})));
        fixture.post("rooms", {{"output", {{"rooms", Json::array({
            {{"projectID", "prj_alpha"}, {"sessionID", "ses_saved"}, {"slot", 8}},
            {{"projectID", "prj_alpha"}, {"sessionID", "ses_deleted_remote"}, {"slot", 9}}
        })}}}});
        fixture.post("ready");
        const auto rooms = fixture.wait([](const Snapshot &s) { return s.online; });
        assert(rooms->find("ses_saved")->slot == 8);
        assert(rooms->find("ses_local")->slot == 10);
        stableName = rooms->find("ses_saved")->name;
        fixture.command(*rooms, "pin", "ses_saved", "2");
        fixture.wait([](const Snapshot &s) { return s.pins[1] == "ses_saved"; });
    }
    {
        Fixture fixture;
        fixture.begin("durable");
        fixture.post("sessions", envelope(Json::array({session("ses_saved", 2), session("ses_new", 1)})));
        fixture.post("ready");
        const auto rooms = fixture.wait([](const Snapshot &s) { return s.online; });
        assert(rooms->find("ses_saved")->slot == 8 && rooms->find("ses_saved")->pinned);
        assert(rooms->find("ses_saved")->name == stableName && rooms->pins[1] == "ses_saved");
        assert(rooms->find("ses_new")->slot == 11);
        fixture.post("rooms", {{"output", {{"rooms", Json::array({
            {{"projectID", "prj_alpha"}, {"sessionID", "ses_new"}, {"slot", 8}},
            {{"projectID", "prj_alpha"}, {"sessionID", "ses_saved"}, {"slot", 11}}
        })}}}});
        const auto shared = fixture.wait([](const Snapshot &s) { return s.find("ses_new")->slot == 8; });
        assert(shared->find("ses_saved")->slot == 11);
    }
    {
        Fixture fixture;
        fixture.begin("different-server");
        fixture.post("sessions", envelope(Json::array({session("ses_saved", 2)})));
        fixture.post("ready");
        const auto rooms = fixture.wait([](const Snapshot &s) { return s.online; });
        assert(rooms->find("ses_saved")->slot == 0 && rooms->pins[1].empty());
    }
}

void formActions() {
    Fixture fixture;
    constexpr const char *id = "frm_review";
    Json form = {{"id", id}, {"sessionID", "ses_review"}, {"title", "Review an external work order"},
                 {"fields", Json::array({
                     {{"key", "allowNote"}, {"type", "boolean"}, {"required", true}},
                     {{"key", "note"}, {"type", "string"}, {"maxLength", 2}, {"pattern", "^(a+)+$"},
                      {"when", Json::array({{{"key", "allowNote"}, {"op", "eq"}, {"value", true}}})}},
                     {{"key", "next"}, {"type", "string"}, {"required", true},
                      {"when", Json::array({{{"key", "note"}, {"op", "neq"}, {"value", "skip"}}})}},
                     {{"key", "external"}, {"type", "external"}, {"url", "https://example.invalid/review?a=1#inspection"}}
                 })}};
    const Json privateForm = {{"id", "frm_private"}, {"sessionID", "ses_review"}, {"title", "Sensitive fixture title"},
                              {"metadata", {{"description", "Sensitive fixture description"}}},
                              {"fields", Json::array({{{"key", "password"}, {"type", "string"},
                                                       {"hidden", true}, {"default", "do-not-project"}}})}};
    fixture.begin();
    fixture.post("sessions", envelope(Json::array({session("ses_review", 1)})));
    fixture.post("forms", envelope(Json::array({form, privateForm})));
    fixture.post("ready");
    const auto request = [](const Snapshot &state, string_view key) -> const Request * {
        const auto *person = state.find("ses_review");
        if (!person) return nullptr;
        const auto found = std::ranges::find(person->requests, key, &Request::id);
        return found == person->requests.end() ? nullptr : &*found;
    };
    const auto start = fixture.wait([](const Snapshot &state) { return state.online; });
    const auto *secret = request(*start, "frm_private");
    assert(secret && secret->fields.empty() && secret->detail.empty() && secret->title == "Private form");
    fixture.command(*start, "answer", "ses_review", R"({"password":"synthetic"})", "frm_private");
    assert(fixture.notice().error);
    fixture.empty();

    fixture.command(*start, "answer", "ses_review", R"({"allowNote":false,"note":"a","next":"concealed","external":true})", id);
    assert(fixture.notice().text.find("concealed") != string::npos);
    fixture.command(*start, "answer", "ses_review", R"({"allowNote":true,"note":"🙂x","next":"review","external":true})", id);
    assert(fixture.notice().text.find("UTF-16") != string::npos);
    fixture.command(*start, "answer", "ses_review", R"({"allowNote":false})", id);
    assert(fixture.notice().error);
    fixture.empty();

    const string answer = R"({"allowNote":true,"note":"🙂","next":"review","external":true})";
    fixture.command(*start, "answer", "ses_review", answer, id);
    const auto first = fixture.take();
    assert(first.extra.empty() && Json::parse(first.data).at("external") == true);
    fixture.result(first, {{"message", "The form rejected this value"}}, 422);
    assert(fixture.notice().text.find("patterns") != string::npos);
    const auto rejected = fixture.wait([&](const Snapshot &state) {
        const auto *current = request(state, id);
        return current && current->formReply == FormReply::Rejected;
    });
    assert(request(*rejected, id)->formVersion == request(*start, id)->formVersion);

    fixture.post("questions", envelope(Json::array({form, privateForm})), "ses_review");
    fixture.command(*rejected, "answer", "ses_review", answer, id);
    const auto second = fixture.take();
    fixture.result(second, Json::object(), 0);
    assert(fixture.notice().text.find("not confirmed") != string::npos);
    fixture.command(*rejected, "answer", "ses_review", answer, id);
    assert(fixture.notice().error);
    fixture.empty();

    form["fields"][3]["url"] = "https://example.invalid/new-destination";
    fixture.post("questions", envelope(Json::array({form, privateForm})), "ses_review");
    const auto changed = fixture.wait([&](const Snapshot &state) {
        const auto *current = request(state, id);
        return current && current->formVersion != request(*start, id)->formVersion;
    });
    fixture.command(*start, "answer", "ses_review", answer, id);
    assert(fixture.notice().text.find("changed") != string::npos);
    fixture.empty();
    fixture.emit("form.cancelled", "ses_review", {{"id", id}});
    fixture.wait([&](const Snapshot &state) { return !request(state, id); });
    fixture.post("questions", envelope(Json::array({form, privateForm})), "ses_review");
    fixture.command(*changed, "answer", "ses_review", answer, id);
    assert(fixture.notice().error);
    assert(!request(*fixture.runtime.view(), id));
    fixture.empty();
}

void concurrentRooms() {
    Fixture one, two;
    std::jthread first([&] {
        one.begin("concurrent");
        one.post("sessions", envelope(Json::array({session("ses_same", 1), session("ses_one", 2)})));
        one.post("ready");
    });
    std::jthread second([&] {
        two.begin("concurrent");
        two.post("sessions", envelope(Json::array({session("ses_same", 1), session("ses_two", 3)})));
        two.post("ready");
    });
    first.join();
    second.join();
    const auto a = one.wait([](const Snapshot &s) { return s.online; });
    const auto b = two.wait([](const Snapshot &s) { return s.online; });
    assert(a->find("ses_same")->slot == 0 && b->find("ses_same")->slot == 0);
    assert(a->find("ses_one")->slot > 0 && b->find("ses_two")->slot > 0);
    assert(a->find("ses_one")->slot != b->find("ses_two")->slot);
}

} // namespace

int main() {
    TestState state;
    workdayClock();
    inventory();
    actions();
    permissionDecisions();
    replyHistory();
    snapshotUpdates();
    liveUpdates();
    archivedRequests();
    formActions();
    durableRooms();
    concurrentRooms();
    assert(std::filesystem::exists(state.path / "superadmin/office.sqlite"));
    std::cout << "Runtime tests passed\n";
}
