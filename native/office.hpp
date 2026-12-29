#pragma once

#include "bridge.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

namespace office {

using std::string;
using std::string_view;
using std::vector;

struct Options {
    bool training = false;
    bool windowed = true;
    bool audio = true;
    int width = 1440, height = 900;
    string session, server, capture, scenario;
    int frameLimit = 0;
    int seed = 0;
    bool panorama = false;
};

enum class Duty { Standby, Working, Testing, Permission, Question, Retrying, Failed, Interrupted };
inline const char *status(Duty d) {
    switch (d) {
        case Duty::Standby: return "Standby";
        case Duty::Working: return "Working";
        case Duty::Testing: return "Running tests";
        case Duty::Permission: return "Permission";
        case Duty::Question: return "Question";
        case Duty::Retrying: return "Retrying";
        case Duty::Failed: return "Failed";
        case Duty::Interrupted: return "Interrupted";
    }
    return "";
}

inline uint32_t stableHash(string_view value) {
    uint32_t h = 2166136261u;
    for (unsigned char c : value) h = (h ^ c) * 16777619u;
    return h;
}

struct FormNumber {
    double value = 0;
    bool operator==(const FormNumber &other) const {
        return value == other.value || (std::isnan(value) && std::isnan(other.value));
    }
};
using FormValue = std::variant<std::monostate, string, FormNumber, bool, vector<string>>;
struct Choice {
    string value, label, description;
    bool operator==(const Choice &) const = default;
};
struct Condition {
    string key, op;
    FormValue value;
    bool operator==(const Condition &) const = default;
};
struct Field {
    string key, title, description, type, placeholder, format, url;
    FormValue initial;
    std::optional<string> pattern;
    std::optional<double> minimum, maximum;
    std::optional<uint64_t> minLength, maxLength, minItems, maxItems;
    vector<Choice> choices;
    vector<Condition> conditions;
    bool required = false, custom = false, hidden = false, hasChoices = false;
    bool operator==(const Field &) const = default;
};
enum class FormReply { Ready, Pending, Rejected, Unknown };
struct Request {
    string id, title, detail;
    bool permission = false;
    vector<Field> fields;
    uint64_t formVersion = 0;
    string formUnavailable, formError;
    FormReply formReply = FormReply::Ready;
    bool canReply() const { return formReply == FormReply::Ready || formReply == FormReply::Rejected; }
};
struct Item { string id, label; };

inline constexpr int suitesPerFloor = 6;
inline string suiteAddress(int slot) {
    if (slot < 0) return "No suite";
    const int number = 1 + slot / suitesPerFloor;
    return (number < 10 ? "0" : "") + std::to_string(number) + "-" + char('A' + slot % suitesPerFloor);
}

struct Image {
    int width = 0, height = 0;
    vector<unsigned char> rgba;
};

struct ContextWindow {
    int64_t measured = 0, limit = 0;
};

struct Fork {
    string source, boundary;
    bool before = false;
    size_t position = 0;
};

struct Answer {
    string prompt, text;
    bool operator==(const Answer &) const = default;
};

struct Person {
    string id, parent, root, projectID, project, directory;
    string title, name, agent, model, address, activity, last;
    string transcript, diff;
    std::shared_ptr<const Image> image;
    vector<Request> requests;
    vector<Item> inbox;
    Duty duty = Duty::Standby;
    bool running = false, archived = false, pinned = false;
    int slot = -1, desk = -1;
    int64_t created = 0, updated = 0, run = 0, tokens = 0;
    double cost = 0;
    std::optional<ContextWindow> context;
    Fork fork;
    std::shared_ptr<const Answer> answer;
    bool queuedInstruction = false;
    bool needsYou() const { return !requests.empty() || duty == Duty::Failed; }
    string_view department() const {
        if (!projectID.empty()) return projectID;
        return directory.empty() ? "/" : string_view(directory);
    }
    int floorIndex() const { return slot < 0 ? -1 : slot / suitesPerFloor; }
};

struct LiftStop {
    string project;
    int number = 0;
    auto operator<=>(const LiftStop &) const = default;
};
struct Landing {
    LiftStop stop;
    string session, department;
};

struct Snapshot {
    int64_t epoch = 0;
    uint64_t revision = 0;
    bool online = false, training = false;
    string server, serverKey, connection, preferred;
    vector<Person> people;
    std::unordered_map<string, size_t> byId;
    vector<string> order, attention, working, standby, history;
    std::unordered_map<string, vector<string>> forks;
    vector<string> forkSources;
    vector<Landing> landings;
    vector<Item> agents, models, projects;
    string agentsDirectory, modelsDirectory;
    std::array<string,9> pins{};
    const Person *find(const string &id) const {
        auto it = byId.find(id);
        return it == byId.end() ? nullptr : &people[it->second];
    }
};

inline bool checksDirectory(string_view type) { return type == "fork" || type == "queue" || type == "steer"; }

struct Command {
    string type, id, data, arg, extra, option;
    int64_t epoch = 0, run = 0;
    static Command forPerson(string verb, const Snapshot &state, const Person &p, string value = {}, string parameter = {}) {
        Command command{std::move(verb),p.id,std::move(value),std::move(parameter),{},{},state.epoch,p.run};
        if (checksDirectory(command.type)) command.extra = p.directory;
        if (command.type == "permission" || command.type == "answer") {
            const auto request = std::ranges::find(p.requests, command.arg, &Request::id);
            if (request != p.requests.end()) command.extra = std::to_string(request->formVersion);
        }
        return command;
    }
};

struct Notice {
    string text, visit;
    bool error = false;
    string passage{};
    string fork{}, source{};
    int64_t epoch = 0;
    string forkTag{};
};

struct Packet {
    string type, id, data, arg, extra, option;
    int64_t epoch = 0, serial = 0, code = 0;
};

class Runtime {
public:
    explicit Runtime(const Options &options);
    ~Runtime();
    Runtime(const Runtime &) = delete;
    Runtime &operator=(const Runtime &) = delete;
    std::shared_ptr<const Snapshot> view() const;
    void submit(Command command);
    void advanceWorkday(double seconds);
    bool notice(Notice &notice);
    void post(Packet packet);
    int take(Packet &packet, int timeoutMs);
    void stop();
    bool closing() const;
    bool stopped() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

int play(Runtime &runtime, const Options &options);

} // namespace office
