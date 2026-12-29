#include "office.hpp"
#include "directory.hpp"
#include "training.hpp"
#include "forms.hpp"

#include <raylib.h>
#include <nlohmann/json.hpp>
#include <webp/decode.h>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <limits>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <tuple>
#include <unordered_set>
#include <variant>

namespace office {
namespace {

using Json = nlohmann::json;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr size_t MaxPacket = 16 * 1024 * 1024;
constexpr size_t MaxBytes = 64 * 1024 * 1024;
constexpr size_t MaxPackets = 1024;
constexpr size_t MaxCommands = 64;
constexpr size_t MaxPending = 256;
constexpr size_t MaxNotices = 64;
constexpr size_t MaxTranscript = 32 * 1024;
constexpr size_t MaxImage = 4 * 1024 * 1024;

const Json &get(const Json &value, string_view key) {
    static const Json empty;
    if (!value.is_object()) return empty;
    const auto it = value.find(key);
    return it == value.end() ? empty : *it;
}

const Json &payload(const Json &value) {
    const auto &data = get(value, "data");
    return data.is_null() ? value : data;
}

string text(const Json &value) {
    return value.is_string() ? value.get<string>() : string{};
}

string text(const Json &value, string_view key) { return text(get(value, key)); }

int64_t integer(const Json &value) {
    if (!value.is_number()) return 0;
    const double n = value.get<double>();
    if (!std::isfinite(n) || n <= -0x1p63 || n >= 0x1p63) return 0;
    return static_cast<int64_t>(n);
}

int64_t integer(const Json &value, string_view key) { return integer(get(value, key)); }

bool flag(const Json &value, string_view key) {
    const auto &field = get(value, key);
    return field.is_boolean() && field.get<bool>();
}

string fallback(string value, string other) { return value.empty() ? std::move(other) : std::move(value); }

string permissionText(string_view input) {
    const auto space = [](char ch) { return ch == ' ' || ch == '\t'; };
    const auto quote = [](char ch) { return ch == '\'' || ch == '"'; };
    string lower(input);
    for (char &ch : lower) {
        if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
    }
    constexpr string_view headers[] = {"authorization:", "proxy-authorization:", "cookie:", "x-api-key:"};
    constexpr string_view arguments[] = {"--password ", "--token ", "--api-key ", "--secret ", "bearer ",
                                         "password=", "token=", "api_key=", "api-key=", "secret="};
    vector<std::pair<size_t, size_t>> spans;
    const auto collect = [&](string_view key, bool header) {
        size_t index = 0;
        while ((index = lower.find(key, index)) != string::npos) {
            size_t start = index + key.size();
            while (start < input.size() && space(input[start])) ++start;
            char closing = header && index && quote(input[index - 1]) ? input[index - 1] : '\0';
            if (start < input.size() && quote(input[start])) closing = input[start++];
            size_t end = start;
            while (end < input.size() && input[end] != '\n' && input[end] != '\r') {
                if (closing && input[end] == closing) break;
                if (!closing && !header && (space(input[end]) ||
                    string_view(";&|<>)'\"").find(input[end]) != string_view::npos))
                    break;
                if (closing && closing == '"' && input[end] == '\\' && end + 1 < input.size()) ++end;
                ++end;
            }
            if (end > start) spans.emplace_back(start, end);
            index = std::max(end, index + key.size());
        }
    };
    for (const auto key : headers) collect(key, true);
    for (const auto key : arguments) collect(key, false);
    for (size_t index = 0; (index = input.find("://", index)) != string_view::npos;) {
        index += 3;
        const auto end = input.find_first_of("@/?# \t\r\n'\"", index);
        if (end != string_view::npos && input[end] == '@' && end > index) spans.emplace_back(index, end);
    }
    std::ranges::sort(spans);
    string output;
    size_t cursor = 0;
    for (const auto &[start, end] : spans) {
        if (end <= cursor) continue;
        if (start >= cursor) {
            output += input.substr(cursor, start - cursor);
            output += "[redacted]";
        }
        cursor = end;
    }
    output += input.substr(cursor);
    return output;
}

string leaf(string_view path) {
    while (path.size() > 1 && path.back() == '/') path.remove_suffix(1);
    if (path == "/") return "Global";
    return string(path.substr(path.find_last_of('/') + 1));
}

bool absolute(string_view path) {
    return path.starts_with('/') && path.find('\0') == string_view::npos;
}

string modelID(const Json &value, bool catalog = false) {
    const auto provider = text(value, "providerID");
    if (provider.empty()) return {};
    const auto prefix = provider + "/";
    const auto id = text(value, "id");
    if (!catalog) return id.empty() ? string{} : prefix + id;
    const auto model = text(value, "modelID");
    if (!model.empty()) return prefix + model;
    if (id.empty() || id.starts_with(prefix)) return id;
    return prefix + id;
}

string employeeName(string_view id) {
    constexpr string_view given[] = {"Ada", "Basil", "Cleo", "Dara", "Ellis", "Fern", "Gale", "Ira",
                                     "Jules", "Kit", "Lane", "Mina", "Noor", "Remy", "Sage", "Tess"};
    constexpr string_view family[] = {"Ames", "Brook", "Chen", "Dale", "Eames", "Frost", "Grey", "Hale",
                                      "Ives", "Jain", "Kerr", "Lin", "Moss", "Nash", "Ortiz", "Park"};
    const auto hash = stableHash(id);
    return string(given[hash % std::size(given)]) + " " + string(family[(hash >> 12) % std::size(family)]);
}

bool ok(int64_t code) { return code >= 200 && code < 300; }

size_t size(const Packet &p) {
    return p.type.size() + p.id.size() + p.data.size() + p.arg.size() + p.extra.size() + p.option.size();
}

bool readOnly(string_view type) {
    return type == "inspect" || type == "refresh" || type == "messages" || type == "usage" || type == "catalog" ||
           type == "rooms" || type == "tower";
}

template<class Action>
bool comparisonRead(const Action &action) {
    return action.type == "messages" && action.arg == "compare" &&
           (action.option == "A" || action.option == "B");
}

bool serverCommand(string_view type) { return type == "create" || type == "catalog" || type == "rooms"; }

bool serviceVerb(string_view type) {
    constexpr string_view verbs[] = {"inspect", "refresh", "messages", "usage", "catalog", "rooms", "steer", "queue",
                                     "interrupt", "create", "child", "fork", "rename", "agent", "model",
                                     "archive", "restore", "cancel", "permission", "answer", "tower"};
    return std::ranges::find(verbs, type) != std::end(verbs);
}

bool testTool(string_view name, const Json &input) {
    if (name == "test" || name == "tests" || name == "run_tests") return true;
    if (name != "bash" && name != "shell") return false;
    const string command = text(input, "command");
    return command.starts_with("pytest") || command.starts_with("ctest") ||
           command.starts_with("go test") || command.find(" test") != string::npos;
}

Duty outcome(string_view value) {
    if (value == "failed") return Duty::Failed;
    if (value == "interrupted") return Duty::Interrupted;
    return Duty::Standby;
}

void appendLimited(string &target, string_view chunk, size_t limit) {
    if (target.size() >= limit) return;
    auto count = std::min(limit - target.size(), chunk.size());
    while (count < chunk.size() && count > 0 && (static_cast<unsigned char>(chunk[count]) & 0xC0) == 0x80)
        --count;
    target.append(chunk.substr(0, count));
}

void keepRecent(string &target, size_t limit) {
    if (target.size() <= limit) return;
    auto cut = target.size() - limit;
    while (cut < target.size() && (static_cast<unsigned char>(target[cut]) & 0xC0) == 0x80) ++cut;
    target.erase(0, cut);
}

string imageType(string_view mime) {
    if (mime == "image/png") return ".png";
    if (mime == "image/jpeg") return ".jpg";
    return {};
}

// Check the compressed image header before the decoder can allocate its output.
std::pair<unsigned, unsigned> imageSize(string_view bytes, string_view type) {
    const auto byte = [&](size_t i) { return static_cast<unsigned>(static_cast<unsigned char>(bytes[i])); };
    const auto be = [&](size_t at, size_t length) {
        unsigned value = 0;
        for (size_t i = 0; i < length; ++i) value = (value << 8) | byte(at + i);
        return value;
    };
    if (type == ".png" && bytes.size() >= 33 && bytes.starts_with("\x89PNG\r\n\x1a\n") &&
        be(8, 4) == 13 && bytes.substr(12, 4) == "IHDR")
        return {be(16, 4), be(20, 4)};
    if (type == ".jpg" && bytes.size() >= 4 && be(0, 2) == 0xffd8) {
        for (size_t i = 2; i + 3 < bytes.size();) {
            if (byte(i++) != 0xff) break;
            while (i < bytes.size() && byte(i) == 0xff) ++i;
            if (i + 2 >= bytes.size()) break;
            const auto marker = byte(i++);
            if (marker == 0xda || marker == 0xd9) break;
            const auto length = be(i, 2);
            if (length < 2 || length > bytes.size() - i) break;
            if (marker >= 0xc0 && marker <= 0xcf && marker != 0xc4 && marker != 0xc8 && marker != 0xcc &&
                length >= 8) return {be(i + 5, 2), be(i + 3, 2)};
            i += length;
        }
    }
    return {};
}

std::shared_ptr<const Image> decodeImage(const Packet &packet) {
    if (packet.data.empty() || packet.data.size() > MaxImage) return {};
    const auto *bytes = reinterpret_cast<const unsigned char *>(packet.data.data());
    if (packet.arg == "image/webp") {
        WebPBitstreamFeatures features{};
        if (WebPGetFeatures(bytes, packet.data.size(), &features) != VP8_STATUS_OK ||
            features.has_animation || features.width < 1 || features.height < 1 ||
            features.width > 2048 || features.height > 2048) return {};
        auto image = std::make_shared<Image>();
        image->width = features.width;
        image->height = features.height;
        image->rgba.resize(static_cast<size_t>(features.width) * features.height * 4);
        if (!WebPDecodeRGBAInto(bytes, packet.data.size(), image->rgba.data(),
                               image->rgba.size(), features.width * 4)) return {};
        return image;
    }
    const auto type = imageType(packet.arg);
    const auto [width, height] = imageSize(packet.data, type);
    if (!width || !height || width > 2048 || height > 2048) return {};
    auto decoded = LoadImageFromMemory(type.c_str(), bytes, static_cast<int>(packet.data.size()));
    const std::unique_ptr<::Image, void (*)(::Image *)> release(
        &decoded, [](::Image *value) { UnloadImage(*value); });
    if (!decoded.data || decoded.width != static_cast<int>(width) || decoded.height != static_cast<int>(height))
        return {};
    ImageFormat(&decoded, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    if (!decoded.data || decoded.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) return {};
    auto image = std::make_shared<Image>();
    image->width = decoded.width;
    image->height = decoded.height;
    const auto *pixels = static_cast<const unsigned char *>(decoded.data);
    image->rgba.assign(pixels, pixels + static_cast<size_t>(width) * height * 4);
    return image;
}

// Only synthetic messages carry a transport envelope. Keep incomplete reports readable as notes.
string_view subagentReport(string_view value) {
    constexpr string_view prefix = "<background-result kind=\"subagent\"";
    constexpr string_view closing = "</background-result>";
    if (!value.starts_with(prefix)) return {};
    value.remove_prefix(prefix.size());
    if (!value.starts_with('>') && !value.starts_with(' ')) return {};
    const auto end = value.find_first_of(">\r\n");
    if (end == string_view::npos || value[end] != '>') return {};
    value.remove_prefix(end + 1);
    while (value.ends_with('\n') || value.ends_with('\r')) value.remove_suffix(1);
    if (!value.ends_with(closing)) return {};
    value.remove_suffix(closing.size());
    if (value.starts_with("\r\n")) value.remove_prefix(2);
    else if (value.starts_with('\n')) value.remove_prefix(1);
    if (value.ends_with("\r\n")) value.remove_suffix(2);
    else if (value.ends_with('\n')) value.remove_suffix(1);
    return value;
}

struct Transcript {
    struct Row {
        string_view role;
        string id, value;
        bool streamed = false;
        int64_t ordinal = -1;
    };
    vector<Row> rows;
    size_t bytes = 0;

    void trim() {
        while (rows.size() > 128 || bytes > MaxTranscript) {
            bytes -= rows.front().value.size();
            rows.erase(rows.begin());
        }
    }

    void add(string_view role, string value, string id = {}, bool streamed = false, int64_t ordinal = -1) {
        if (value.empty()) return;
        if (id.size() > 256) id.clear();
        if (value.size() > MaxTranscript) {
            string clipped;
            appendLimited(clipped, value, MaxTranscript);
            value = std::move(clipped);
        }
        bytes += value.size();
        rows.push_back({role, std::move(id), std::move(value), streamed, ordinal});
        trim();
    }

    // History and the event stream can arrive in either order, including partial text.
    void merge(const string &id, const string &value, bool acceptHistory = false, int64_t ordinal = -1) {
        if (value.empty()) return;
        // One assistant message can contain text on both sides of a tool call.
        auto row = rows.rend();
        for (auto it = rows.rbegin(); it != rows.rend(); ++it) {
            if (it->id != id) continue;
            if (ordinal >= 0) {
                if (it->ordinal != ordinal) continue;
                row = it;
                break;
            }
            if (row == rows.rend()) row = it;
            if (it->value.starts_with(value) || value.starts_with(it->value)) {
                row = it;
                break;
            }
        }
        if (row == rows.rend()) {
            add("Assistant", value, id, true, ordinal);
            return;
        }
        if (row->value.starts_with(value)) {
            row->streamed = !acceptHistory;
            return;
        }
        row->streamed = true;
        bytes -= row->value.size();
        row->value.clear();
        appendLimited(row->value, value, MaxTranscript);
        bytes += row->value.size();
        trim();
    }

    string render() const {
        string result;
        for (const auto &row : rows) {
            if (!result.empty()) result += "\n\n";
            result += row.role;
            result += ": ";
            result += row.value;
        }
        keepRecent(result, MaxTranscript);
        return result;
    }
};

struct Record {
    Person person;
    Duty execution = Duty::Standby;
    bool explicitStart = false, newFailure = false, executionObserved = false;
    int64_t metadataUpdated = 0;
    string toolID;
    Transcript history;
    Transcript reply;
    struct Stream {
        string id, text;
        int64_t ordinal;
    };
    vector<Stream> streams;
    std::unordered_map<string, string> instructions;
    string user, prompt;
    int64_t asked = 0, deliverySequence = 0, latestDelivery = 0;
    vector<string> assistants;
    vector<string> retired;
    bool answerChanged = false, acceptStep = false;

    void retire(const string &id) {
        if (id.empty() || id.size() > 256 || stale(id)) return;
        retired.push_back(id);
        if (retired.size() > 128) retired.erase(retired.begin());
    }

    bool stale(const string &id) const {
        return !id.empty() && std::ranges::find(retired, id) != retired.end();
    }

    bool owns(const string &id) const {
        return std::ranges::find(assistants, id) != assistants.end();
    }

    void disown(const string &id) {
        std::erase(assistants, id);
        retire(id);
    }

    void instruction(const string &id, int64_t time, const string &value, int64_t sequence = 0) {
        if (id != user) {
            if (!user.empty()) {
                retire(user);
                for (const auto &assistant : assistants) retire(assistant);
            }
            assistants.clear();
            reply = {};
            user = id;
            asked = time;
            deliverySequence = 0;
            acceptStep = false;
        }
        if (sequence) {
            deliverySequence = sequence;
            acceptStep = true;
        }
        prompt.clear();
        appendLimited(prompt, value, MaxTranscript);
        answerChanged = true;
    }

    void associate(const string &id) {
        if (id.empty() || id.size() > 256 || stale(id) || owns(id)) return;
        if (assistants.size() == 128) {
            retire(assistants.front());
            assistants.erase(assistants.begin());
        }
        assistants.push_back(id);
        for (const auto &row : history.rows) {
            if (row.id == id) reply.add(row.role, row.value, id, row.streamed, row.ordinal);
        }
        answerChanged = true;
    }

    void publishAnswer() {
        person.queuedInstruction = !instructions.empty();
        if (!answerChanged) return;
        Answer result{prompt, {}};
        for (const auto &id : assistants) {
            vector<const Transcript::Row *> parts;
            for (const auto &row : reply.rows) if (row.id == id) parts.push_back(&row);
            std::stable_sort(parts.begin(), parts.end(), [](const auto *a, const auto *b) {
                return a->ordinal < b->ordinal;
            });
            for (const auto *part : parts) {
                if (!result.text.empty()) appendLimited(result.text, "\n\n", MaxTranscript);
                appendLimited(result.text, part->value, MaxTranscript);
            }
        }
        // A refresh with identical text must keep the visible rows and the scroll position.
        if (!person.answer || *person.answer != result)
            person.answer = std::make_shared<const Answer>(std::move(result));
        answerChanged = false;
    }
};

struct Project {
    string id, name, directory;
    vector<string> sandboxes;
};

struct Pending {
    Packet packet;
    int64_t run;
    uint64_t formVersion = 0;
};

struct Projection {
    explicit Projection(const Options &options)
        : directory(options.training),
          launchSession(options.training ? fallback(options.session, "ses_training01") : options.session) {
        state.training = options.training;
        state.connection = options.training ? "Starting training" : "Connecting";
    }

    Directory directory;
    string launchSession, selected;
    Snapshot state;
    std::unordered_map<string, Record> records;
    std::unordered_map<string, Project> projects;
    std::unordered_set<string> events, deleted;
    std::set<std::pair<string, string>> settled, settledForms, settledInbox;
    std::unordered_map<string, std::pair<string, int>> priorDesks;
    std::deque<string> eventOrder;
    vector<Json> buffered;
    vector<std::pair<bool, Json>> openRequests;
    Json active;
    size_t bufferedBytes = 0;
    vector<RoomAddress> shared;
    std::unordered_map<int64_t, Pending> pending;
    string assetOwner;
    bool staging = false, complete = false, dirty = true, layoutDirty = true, directoryWarned = false;
    std::unordered_set<string> details;
    bool detailsDirty = false;
    int64_t nextSerial = 0;
    uint64_t nextFormVersion = 0;
    vector<Notice> notices;

    Record *find(const string &id) {
        const auto it = records.find(id);
        return it == records.end() ? nullptr : &it->second;
    }

    void notice(string value, bool error = false, string visit = {}) {
        notices.push_back({std::move(value), std::move(visit), error});
    }

    template<class Action>
    static Notice failure(const Action &action,string message) {
        Notice result{std::move(message),{},true};
        if (action.type=="fork" && action.arg=="compare") {
            result.source=action.id;
            result.epoch=action.epoch;
            result.forkTag=action.option;
        }
        return result;
    }

    void resetPending() {
        const bool uncertain = std::ranges::any_of(pending, [](const auto &entry) {
            return !readOnly(entry.second.packet.type);
        });
        if (uncertain) notice("Connection lost. The result of an outstanding action is unknown.", true);
        pending.clear();
    }

    void offline(const Packet &packet) {
        if (packet.epoch < state.epoch) return;
        const auto reason = fallback(packet.data, "Offline");
        if (!state.online && !staging && state.epoch == packet.epoch && state.connection == reason) return;
        resetPending();
        state.epoch = packet.epoch;
        state.online = false;
        state.connection = reason;
        staging = false;
        buffered.clear();
        bufferedBytes = 0;
        openRequests.clear();
        active = {};
        dirty = true;
    }

    void begin(const Packet &packet) {
        if (packet.epoch <= state.epoch || packet.id.empty()) return;
        resetPending();
        state.epoch = packet.epoch;
        state.online = false;
        state.connection = "Reading office directory";
        const bool sameServer = state.serverKey == packet.id;
        state.serverKey = packet.id;
        state.server = fallback(packet.data, packet.id);
        state.pins = directory.pins(packet.id);
        state.projects.clear();
        state.models.clear();
        state.agents.clear();
        state.modelsDirectory.clear();
        state.agentsDirectory.clear();
        if (!sameServer) {
            selected.clear();
            priorDesks.clear();
        } else if (complete) {
            priorDesks.clear();
            for (const auto &[id, record] : records) {
                if (record.person.desk > 0) priorDesks.emplace(id, std::pair(record.person.root, record.person.desk));
            }
        }
        records.clear();
        projects.clear();
        events.clear();
        eventOrder.clear();
        deleted.clear();
        settled.clear();
        settledForms.clear();
        settledInbox.clear();
        buffered.clear();
        bufferedBytes = 0;
        openRequests.clear();
        active = {};
        shared.clear();
        assetOwner.clear();
        complete = false;
        staging = dirty = layoutDirty = true;
    }

    void itemList(const Packet &packet, const Json &data) {
        if (!data.is_array()) return;
        const bool models = packet.type == "models";
        vector<Item> updated;
        for (const auto &entry : data) {
            if (flag(entry, "hidden")) continue;
            auto id = models ? modelID(entry, true) : text(entry, "id");
            if (!id.empty()) updated.push_back({id, fallback(text(entry, "name"), id)});
        }
        std::ranges::sort(updated, {}, &Item::id);
        const auto end = std::ranges::unique(updated, {}, &Item::id).begin();
        updated.erase(end, updated.end());
        std::ranges::sort(updated, [](const Item &a, const Item &b) {
            return std::tie(a.label, a.id) < std::tie(b.label, b.id);
        });
        auto &items = models ? state.models : state.agents;
        auto &directoryName = models ? state.modelsDirectory : state.agentsDirectory;
        items = std::move(updated);
        directoryName = packet.arg;
        dirty = true;
    }

    void project(const Json &entry) {
        auto id = text(entry, "id");
        auto path = text(entry, "canonical");
        if (id.empty() || !absolute(path)) return;
        Project value{id, fallback(text(entry, "name"), leaf(path)), path, {}};
        const auto &sandboxes = get(entry, "sandboxes");
        if (sandboxes.is_array()) {
            for (const auto &sandbox : sandboxes) {
                auto directoryName = text(sandbox);
                if (absolute(directoryName)) value.sandboxes.push_back(std::move(directoryName));
            }
        }
        projects[id] = std::move(value);
        dirty = true;
    }

    void provenance(Record &record, const string &source, const Json &boundary) {
        auto &p = record.person;
        if (source.empty() || source.size() > 256 || source == p.id) return;
        if (!p.fork.source.empty() && (p.fork.source != source || !p.fork.boundary.empty())) return;
        if (p.fork.source.empty() && !record.deliverySequence && record.asked <= p.created &&
            (!record.user.empty() || !record.assistants.empty() || p.answer)) {
            record.instruction({}, 0, {});
            record.assistants.clear();
        }
        p.parent.clear();
        p.fork.source = source;
        layoutDirty = dirty = true;
        const auto type = text(boundary, "type");
        if (type == "before" || type == "through") {
            p.fork.before = type == "before";
            p.fork.boundary = text(boundary, "messageID");
        }
    }

    Record *session(const Json &entry, const Json &location = {}, bool partial = false, int64_t created = 0) {
        const string id = text(entry, partial ? "sessionID" : "id");
        if (id.empty() || id.size() > 256 || deleted.contains(id)) return nullptr;
        auto [it, inserted] = records.try_emplace(id);
        auto &record = it->second;
        auto &p = record.person;
        const auto &time = get(entry, "time");
        const auto updated = integer(time, "updated");
        if (inserted) {
            p.id = id;
            p.name = employeeName(id);
        }
        const auto &fork = get(entry, "fork");
        const bool stale = !inserted && !partial && updated && updated < record.metadataUpdated;
        const auto started = integer(time, "created");
        if (inserted || (started && !stale)) p.created = started ? started : created;
        provenance(record, text(fork, "sessionID"), get(fork, "boundary"));
        if (stale) return &record;
        const string parent = p.fork.source.empty() ? text(entry, "parentID") : string{};
        const string projectID = text(entry, "projectID");
        const auto directoryName = fallback(text(get(entry, "location"), "directory"), text(location, "directory"));
        if ((!partial || inserted) && p.parent != parent) {
            p.parent = parent;
            layoutDirty = true;
        }
        if (!projectID.empty() && p.projectID != projectID) {
            p.slot = -1;
            p.projectID = projectID;
            layoutDirty = true;
        }
        if (absolute(directoryName) && p.directory != directoryName) {
            p.directory = directoryName;
            if (p.projectID.empty()) layoutDirty = true;
        }
        const auto title = text(entry, "title");
        if (!title.empty() || inserted) p.title = fallback(title, p.name);
        const auto agent = text(entry, "agent");
        if (!agent.empty()) p.agent = agent;
        const auto model = fallback(modelID(get(entry, "model")), text(entry, "model"));
        if (!model.empty() && p.model != model) {
            p.model = model;
            p.context.reset();
        }
        p.updated = std::max({p.updated, updated, created});
        record.metadataUpdated = std::max({record.metadataUpdated, updated, created});
        if (!partial) {
            p.archived = flag(entry, "archived") || integer(time, "archived") > 0;
            if (!record.executionObserved) {
                const auto value = text(entry, "outcome");
                if (!value.empty()) record.execution = outcome(value);
            }
            usage(p, entry);
        }
        dirty = true;
        layoutDirty = layoutDirty || inserted;
        return &record;
    }

    static void usage(Person &person, const Json &entry) {
        const auto &tokens = get(entry, "tokens");
        if (tokens.is_object()) {
            const auto &cache = get(tokens, "cache");
            double count = 0;
            for (const auto key : {"input", "output", "reasoning"}) count += integer(tokens, key);
            for (const auto key : {"read", "write"}) count += integer(cache, key);
            person.tokens = count >= 0 && count < 0x1p63 ? static_cast<int64_t>(count) : 0;
        }
        const auto &cost = get(entry, "cost");
        if (cost.is_number() && std::isfinite(cost.get<double>())) person.cost = cost.get<double>();
    }

    void rooms(const Json &response) {
        const auto &output = get(response, "output");
        const auto &list = get(output.is_object() ? output : payload(response), "rooms");
        if (!list.is_array()) return;
        std::set<std::pair<string, int>> slots;
        std::set<std::pair<string, string>> ids;
        vector<RoomAddress> rooms;
        for (const auto &entry : list) {
            auto projectID = text(entry, "projectID");
            auto sessionID = text(entry, "sessionID");
            const auto &value = get(entry, "slot");
            const auto slot = integer(value);
            if (projectID.empty() || sessionID.empty() || !value.is_number_integer() ||
                slot < 0 || slot >= std::numeric_limits<int>::max()) return;
            if (!slots.emplace(projectID, static_cast<int>(slot)).second || !ids.emplace(projectID, sessionID).second)
                return;
            rooms.push_back({std::move(projectID), std::move(sessionID), static_cast<int>(slot)});
        }
        shared = std::move(rooms);
        dirty = layoutDirty = true;
    }

    static Request request(const Json &entry, bool permission) {
        Request result;
        result.id = text(entry, "id");
        result.permission = permission;
        if (permission) {
            result.title = fallback(permissionText(text(entry, "action")), "Permission");
            result.detail = permissionText(text(entry, "message"));
            const auto line = [&](string_view label, string value) {
                if (value.empty()) return;
                if (!result.detail.empty()) result.detail += "\n";
                result.detail += label;
                result.detail += permissionText(value);
            };
            const auto rows = [&](string_view label, const Json &values) {
                if (!values.is_array() || values.empty()) return;
                if (!result.detail.empty()) result.detail += "\n";
                result.detail += label;
                for (const auto &value : values) line("  ", text(value));
            };
            rows("Resources:", get(entry, "resources"));
            const auto &metadata = get(entry, "metadata");
            // Metadata is open-ended and can contain credentials. Copy only fields used to explain the action.
            constexpr std::pair<string_view, string_view> labels[] = {
                {"command", "Command: "}, {"description", "Description: "}, {"cwd", "Directory: "},
                {"workdir", "Working directory: "}, {"directory", "Directory: "},
                {"filePath", "File: "}, {"tool", "Tool: "}, {"shell", "Shell: "}
            };
            for (const auto &[key, label] : labels) line(label, text(metadata, key));
            const auto &source = get(entry, "source");
            if (text(source, "type") == "tool") {
                line("Tool call: ", text(source, "id"));
                line("Message ID: ", text(source, "messageID"));
            }
            rows("Persistent approval patterns:", get(entry, "save"));
            return result;
        }
        const auto &metadata = get(entry, "metadata");
        const auto privateForm = [&] {
            result.title = "Private form";
            result.detail.clear();
            result.formUnavailable = "Review this private form in OpenCode.";
            result.fields.clear();
            return result;
        };
        if (flag(metadata, "private") || flag(metadata, "hidden") || flag(metadata, "password") ||
            flag(metadata, "secret") || forms::credentialName(text(metadata, "type")) ||
            forms::credentialName(text(entry, "title"))) return privateForm();
        const auto &fields = get(entry, "fields");
        if (!fields.is_array() || fields.size() > forms::maxFields) {
            result.title = "Form";
            result.formUnavailable = "This form is outside the inspector size limit.";
            return result;
        }
        for (const auto &data : fields) {
            if (flag(data, "hidden") || forms::credentialName(text(data, "key")) ||
                forms::credentialName(text(data, "title")) || forms::credentialName(text(data, "type")) ||
                forms::credentialURL(text(data, "url"))) return privateForm();
        }
        result.title = fallback(permissionText(text(entry, "title")), "Form");
        result.detail = permissionText(text(metadata, "description"));
        const auto bound = [&](const Json &data, string_view key) -> std::optional<double> {
            const auto &value = get(data, key);
            if (value.is_number()) return value.get<double>();
            if (value == "Infinity") return std::numeric_limits<double>::infinity();
            if (value == "-Infinity") return -std::numeric_limits<double>::infinity();
            if (value == "NaN") return std::numeric_limits<double>::quiet_NaN();
            return {};
        };
        const auto count = [&](const Json &data, string_view key) -> std::optional<uint64_t> {
            const auto &value = get(data, key);
            if (value.is_number_integer() && value >= 0 && value <= 9007199254740991ULL) return value.get<uint64_t>();
            return {};
        };
        for (const auto &data : fields) {
            Field field;
            field.key = text(data, "key");
            field.title = permissionText(text(data, "title"));
            field.description = permissionText(text(data, "description"));
            field.type = text(data, "type");
            field.initial = forms::value(get(data, "default"));
            if (forms::numeric(field)) {
                if (const auto number = bound(data, "default")) field.initial = FormNumber{*number};
            }
            field.placeholder = text(data, "placeholder");
            field.url = text(data, "url");
            field.format = text(data, "format");
            if (get(data, "pattern").is_string()) field.pattern = text(data, "pattern");
            field.minimum = bound(data, "minimum");
            field.maximum = bound(data, "maximum");
            field.minLength = count(data, "minLength");
            field.maxLength = count(data, "maxLength");
            field.minItems = count(data, "minItems");
            field.maxItems = count(data, "maxItems");
            field.required = flag(data, "required");
            field.custom = flag(data, "custom");
            field.hidden = flag(data, "hidden");
            const auto &options = get(data, "options");
            field.hasChoices = options.is_array();
            const auto &conditions = get(data, "when");
            if (options.size() > forms::maxOptions || conditions.size() > forms::maxConditions) {
                result.formUnavailable = "This form is outside the inspector size limit.";
                result.fields.clear();
                return result;
            }
            if (field.hasChoices) {
                for (const auto &option : options) {
                    auto value = text(option, "value");
                    field.choices.push_back({value, fallback(text(option, "label"), value),
                                             text(option, "description")});
                }
            }
            if (conditions.is_array()) {
                for (const auto &condition : conditions) {
                    const auto key = text(condition, "key");
                    auto operand = forms::value(get(condition, "value"));
                    const auto previous = std::ranges::find(result.fields, key, &Field::key);
                    if (previous != result.fields.end() && forms::numeric(*previous)) {
                        if (const auto number = bound(condition, "value")) operand = FormNumber{*number};
                    }
                    field.conditions.push_back({key, text(condition, "op"), std::move(operand)});
                }
            }
            result.fields.push_back(std::move(field));
        }
        result.formUnavailable = forms::schemaProblem(result.fields);
        if (!result.formUnavailable.empty()) result.fields.clear();
        return result;
    }

    void addRequest(Record &record, const Json &entry, bool permission) {
        if (!permission && (text(entry, "sessionID") != record.person.id ||
            (!get(entry, "state").is_null() && text(get(entry, "state"), "status") != "pending"))) return;
        auto value = request(entry, permission);
        if (value.id.empty() || value.id.size() > 256 ||
            (permission ? settled : settledForms).contains({record.person.id, value.id})) return;
        auto &requests = record.person.requests;
        const auto existing = std::ranges::find(requests, value.id, &Request::id);
        if (existing != requests.end() && existing->permission == permission && existing->title == value.title &&
            existing->detail == value.detail && existing->fields == value.fields &&
            existing->formUnavailable == value.formUnavailable) return;
        value.formVersion = ++nextFormVersion;
        if (existing == requests.end()) requests.push_back(std::move(value));
        else *existing = std::move(value);
        dirty = true;
    }

    void removeRequest(Record &record, const string &id, bool form = false) {
        if (id.empty() || id.size() > 256) return;
        if (form) settledForms.emplace(record.person.id, id);
        else settled.emplace(record.person.id, id);
        std::erase_if(record.person.requests, [&](const Request &value) { return value.id == id && value.permission != form; });
        dirty = true;
    }

    void requestList(const Packet &packet, const Json &data, bool permission) {
        if (!data.is_array()) return;
        const auto add = [&](const Json &entry, Record &record) { addRequest(record, entry, permission); };
        if (packet.id.empty()) {
            for (const auto &entry : data) {
                if (auto *record = find(text(entry, "sessionID"))) add(entry, *record);
            }
        } else if (auto *record = find(packet.id)) {
            std::unordered_set<string> present;
            for (const auto &entry : data) {
                const auto owner = text(entry, "sessionID");
                if (!owner.empty() && owner != packet.id) continue;
                add(entry, *record);
                if (permission || get(entry, "state").is_null() || text(get(entry, "state"), "status") == "pending")
                    present.insert(text(entry, "id"));
            }
            std::erase_if(record->person.requests, [&](const Request &value) {
                return value.permission == permission && !present.contains(value.id);
            });
            dirty = true;
        }
    }

    void start(Record &record, bool explicitEvent = false) {
        auto &p = record.person;
        if (!p.running) dirty = true;
        if (!p.running || (record.explicitStart && explicitEvent)) {
            ++p.run;
            p.activity.clear();
            record.toolID.clear();
            record.streams.clear();
            record.execution = Duty::Working;
        }
        p.running = true;
        record.explicitStart = record.explicitStart || explicitEvent;
        record.newFailure = false;
        record.executionObserved = true;
        if (record.execution != Duty::Testing) record.execution = Duty::Working;
    }

    void finish(Record &record, Duty status, string message = {}) {
        auto &p = record.person;
        if (p.running) ++p.run;
        p.running = false;
        p.activity.clear();
        record.explicitStart = false;
        record.toolID.clear();
        record.acceptStep = false;
        record.execution = status;
        record.newFailure = status == Duty::Failed;
        record.executionObserved = true;
        if (!message.empty()) {
            p.last.clear();
            appendLimited(p.last, message, 512);
        }
        dirty = true;
    }

    void tool(Record &record, const string &id, string name, const Json &input) {
        if (id.empty() || name.empty()) return;
        start(record);
        auto &p = record.person;
        record.toolID = id;
        record.execution = testTool(name, input) ? Duty::Testing : Duty::Working;
        p.activity = std::move(name);
        const auto command = text(input, "command");
        if (!command.empty()) {
            p.activity += ": ";
            appendLimited(p.activity, permissionText(command), 512);
        }
    }

    void addInbox(Record &record, const string &id, const Json &entry) {
        if (id.empty() || settledInbox.contains({record.person.id, id})) return;
        auto &items = record.person.inbox;
        if (text(entry, "type") == "user") {
            auto &prompt = record.instructions[id];
            prompt.clear();
            appendLimited(prompt, text(get(entry, "payload"), "text"), MaxTranscript);
        }
        auto label = fallback(text(get(entry, "payload"), "text"), text(entry, "type"));
        if (text(entry, "type") == "synthetic") {
            const auto body = subagentReport(label);
            if (!body.empty()) label = "Subagent: " + string(body.substr(0, 160));
        }
        string clipped;
        appendLimited(clipped, label, 160);
        const auto it = std::ranges::find(items, id, &Item::id);
        Item value{id, fallback(clipped, "Queued input")};
        if (it == items.end()) items.push_back(std::move(value));
        else *it = std::move(value);
        dirty = true;
    }

    void removeInbox(Record &record, const string &id) {
        if (id.empty()) return;
        settledInbox.emplace(record.person.id, id);
        record.instructions.erase(id);
        std::erase_if(record.person.inbox, [&](const Item &item) { return item.id == id; });
        dirty = true;
    }

    void updateMessages(Record &record, const Json &data) {
        if (!data.is_array()) return;
        vector<const Json *> messages;
        for (const auto &entry : data) messages.push_back(&entry);
        // Live history is newest first in server sequence order, even when timestamps match.
        if (!state.training) std::ranges::reverse(messages);
        const auto time = [](const Json *entry) { return integer(get(*entry, "time"), "created"); };
        Transcript history;
        Transcript reply;
        const Json *latest = nullptr;
        bool seenCurrent = false, currentBeforeLatest = false;
        for (const auto *entry : messages) {
            if (text(*entry, "type") != "user") continue;
            const auto id = text(*entry, "id");
            if (id.empty() || id.size() > 256 || record.stale(id)) continue;
            // Copies have new IDs but retain their source timestamps and sequence order.
            if (record.person.fork.source.empty() || time(entry) > record.person.created ||
                (record.deliverySequence && id == record.user)) {
                latest = entry;
                currentBeforeLatest = seenCurrent;
                seenCurrent = seenCurrent || id == record.user;
            }
        }
        if (latest) {
            const auto id = text(*latest, "id");
            if (record.user.empty() || id == record.user || currentBeforeLatest ||
                (!seenCurrent && time(latest) > record.asked))
                record.instruction(id, time(latest), text(*latest, "text"));
        }
        bool afterUser = false, passedUser = false;
        const bool currentInPage = latest && text(*latest, "id") == record.user;
        for (const auto *entry : messages) {
            const auto kind = text(*entry, "type");
            const auto id = text(*entry, "id");
            if (kind == "assistant") {
                if (afterUser || (record.user.empty() && record.person.fork.source.empty()))
                    record.associate(id);
                else if (currentInPage)
                    record.disown(id);
                const auto &content = get(*entry, "content");
                if (!content.is_array()) continue;
                int64_t ordinal = 0;
                for (const auto &part : content) {
                    const auto type = text(part, "type");
                    // The stream counts text parts independently of tool and reasoning parts.
                    if (type == "text") {
                        auto value = text(part, "text");
                        if (record.owns(id)) reply.add("Assistant", value, id, false, ordinal);
                        history.add("Assistant", std::move(value), id, false, ordinal++);
                    }
                    if (type == "tool") {
                        const auto name = text(part, "name");
                        history.add("Tool", name);
                        const auto &state = get(part, "state");
                        const auto status = text(state, "status");
                        if ((record.person.fork.source.empty() || afterUser) && record.person.running &&
                            (status == "running" || status == "streaming"))
                            tool(record, text(part, "id"), name, get(state, "input"));
                    }
                }
            } else if (kind == "user") {
                afterUser = id == record.user && !id.empty();
                passedUser = passedUser || afterUser;
                if (!passedUser && currentInPage) record.retire(id);
                history.add("You", text(*entry, "text"));
            } else if (kind == "synthetic") {
                auto value = text(*entry, "text");
                const auto report = subagentReport(value);
                if (report.empty()) history.add("Note", std::move(value));
                else history.add("Subagent", string(report));
            } else if (kind == "idle") {
                afterUser = false;
            }
        }
        for (const auto &row : record.history.rows) {
            if (row.streamed) history.merge(row.id, row.value, false, row.ordinal);
        }
        record.history = std::move(history);
        for (const auto &row : record.reply.rows) {
            if (record.owns(row.id)) reply.merge(row.id, row.value, !row.streamed, row.ordinal);
        }
        record.reply = std::move(reply);
        record.answerChanged = true;
        if (!record.history.rows.empty()) {
            record.person.last.clear();
            appendLimited(record.person.last, record.history.rows.back().value, 160);
        }
        details.insert(record.person.id);
        detailsDirty = true;
    }

    void updateDiff(Record &record, const Json &data) {
        if (!data.is_array()) return;
        auto &diff = record.person.diff;
        diff.clear();
        for (const auto &entry : data) {
            appendLimited(diff, text(entry, "file"), MaxTranscript);
            appendLimited(diff, "\n", MaxTranscript);
            appendLimited(diff, text(entry, "patch"), MaxTranscript);
            appendLimited(diff, "\n", MaxTranscript);
            if (diff.size() >= MaxTranscript) break;
        }
        dirty = true;
    }

    void streamText(Record &record, string_view type, const Json &data) {
        const auto id = text(data, "assistantMessageID");
        if (id.empty() || id.size() > 256) return;
        const auto &number = get(data, "ordinal");
        const int64_t ordinal = number.is_number_integer() ? integer(number) : -1;
        auto &streams = record.streams;
        auto stream = std::ranges::find_if(streams, [&](const auto &part) {
            return part.id == id && part.ordinal == ordinal;
        });
        if (type == "session.text.started") return;
        if (record.user.empty() && record.person.fork.source.empty()) record.associate(id);
        const auto merge = [&](const string &value) {
            record.history.merge(id, value, false, ordinal);
            if (!record.owns(id)) return;
            record.reply.merge(id, value, false, ordinal);
            record.answerChanged = true;
        };
        if (type == "session.text.delta") {
            if (stream == streams.end()) {
                if (streams.size() == 8) streams.erase(streams.begin());
                streams.push_back({id, {}, ordinal});
                stream = std::prev(streams.end());
            }
            appendLimited(stream->text, text(data, "delta"), MaxTranscript);
            merge(stream->text);
        } else {
            const auto content = fallback(text(data, "text"), stream == streams.end() ? string{} : stream->text);
            merge(content);
            if (stream != streams.end()) streams.erase(stream);
            if (!record.history.rows.empty()) {
                record.person.last.clear();
                appendLimited(record.person.last, record.history.rows.back().value, 160);
            }
        }
    }

    void event(const Json &value) {
        const auto type = text(value, "type");
        const auto &data = get(value, "data");
        const auto &location = get(value, "location");
        const auto time = integer(value, "created");
        const auto sequence = integer(get(value, "durable"), "seq");
        if (!data.is_object()) return;
        if (type == "project.updated") {
            project(data);
            return;
        }
        if (type == "session.created" || type == "session.forked") {
            auto *record = find(text(data, "sessionID"));
            if (!record) record = session(data, location, true, time);
            if (record && type == "session.forked") {
                provenance(*record, text(data, "parentID"), get(data, "boundary"));
            }
            return;
        }
        const auto &form = get(data, "form");
        const auto id = fallback(text(data, "sessionID"), text(form, "sessionID"));
        auto *record = find(id);
        if (type == "session.deleted" && !id.empty()) {
            deleted.insert(id);
            records.erase(id);
            if (selected == id) selected.clear();
            if (assetOwner == id) assetOwner.clear();
            dirty = true;
            return;
        }
        if (!record) return;
        auto &p = record->person;
        if (time > p.updated) {
            p.updated = time;
            details.insert(id);
        }
        if (type == "session.archived" || type == "session.unarchived" || type == "session.renamed" ||
            type == "session.agent.selected" || type == "session.model.selected" || type == "session.moved") {
            if (time && time < record->metadataUpdated) return;
            record->metadataUpdated = std::max(record->metadataUpdated, time);
        }
        if (type == "session.execution.started") {
            start(*record, true);
        } else if (type == "session.execution.failed") {
            finish(*record, Duty::Failed, text(get(data, "error"), "message"));
        } else if (type == "session.execution.interrupted") {
            finish(*record, Duty::Interrupted);
        } else if (type == "session.execution.succeeded") {
            finish(*record, Duty::Standby);
        } else if (type == "session.archived" || type == "session.unarchived") {
            p.archived = type == "session.archived";
        } else if (type == "session.renamed") {
            p.title = fallback(text(data, "title"), p.name);
        } else if (type == "session.agent.selected") {
            p.agent = text(data, "agent");
        } else if (type == "session.model.selected") {
            p.model = modelID(get(data, "model"));
            p.context.reset();
        } else if (type == "session.moved") {
            const auto path = text(get(data, "location"), "directory");
            if (absolute(path)) p.directory = path;
            const auto projectID = text(data, "projectID");
            p.projectID = fallback(projectID, p.projectID);
            layoutDirty = true;
        } else if (type == "permission.asked") {
            addRequest(*record, data, true);
        } else if (type == "permission.replied") {
            removeRequest(*record, text(data, "requestID"));
        } else if (type == "form.created") {
            addRequest(*record, form, false);
        } else if (type == "form.replied" || type == "form.cancelled") {
            removeRequest(*record, text(data, "id"), true);
        } else if (type == "session.inbox.enqueued") {
            addInbox(*record, text(data, "inboxID"), get(data, "item"));
        } else if (type == "session.inbox.delivered" || type == "session.inbox.cancelled") {
            const auto item = text(data, "inboxID");
            if (type == "session.inbox.delivered" && !settledInbox.contains({id, item}) &&
                (!sequence || sequence > record->latestDelivery)) {
                record->latestDelivery = std::max(record->latestDelivery, sequence);
                const auto prompt = record->instructions.find(item);
                const bool newUser = record->user.empty() ||
                    (sequence && record->deliverySequence ? sequence > record->deliverySequence : time > record->asked);
                if (item != record->user && newUser) record->acceptStep = false;
                if (prompt != record->instructions.end() && !record->stale(item) &&
                    (item == record->user || newUser))
                    record->instruction(item, time, prompt->second, sequence);
            }
            removeInbox(*record, item);
        } else {
            activity(*record, type, data, sequence);
            return;
        }
        dirty = true;
    }

    // Starting or finishing work also invalidates the directory order.
    void activity(Record &record, const string &type, const Json &data, int64_t sequence) {
        auto &p = record.person;
        if (type == "session.text.started" || type == "session.text.delta" || type == "session.text.ended") {
            streamText(record, type, data);
        } else if (type == "session.usage.updated") {
            usage(p, data);
        } else if (type == "session.idle" || type == "session.status") {
            const auto &status = get(data, "status");
            const auto stateType = text(status, "type");
            if (stateType == "busy") start(record);
            if (stateType == "retry") {
                start(record);
                record.execution = Duty::Retrying;
                p.last = text(status, "message");
            }
            if ((type == "session.idle" || stateType == "idle") && p.running) finish(record, Duty::Standby);
        } else if (type == "session.retry.scheduled") {
            start(record);
            record.execution = Duty::Retrying;
            p.last = text(get(data, "error"), "message");
        } else if (type == "session.step.started") {
            // Text events name a part, but only the durable step can place it after a delivery.
            if (record.acceptStep && sequence > record.deliverySequence)
                record.associate(text(data, "assistantMessageID"));
            if (p.running) start(record);
            p.agent = fallback(text(data, "agent"), p.agent);
            const auto model = modelID(get(data, "model"));
            if (!model.empty() && p.model != model) {
                p.model = model;
                p.context.reset();
            }
        } else if (type == "session.tool.input.started") {
            tool(record, text(data, "id"), text(data, "name"), {});
        } else if (type == "session.tool.called" && record.toolID == text(data, "id")) {
            const auto name = p.activity.substr(0, p.activity.find(':'));
            tool(record, record.toolID, name, get(data, "input"));
        } else if (type == "session.tool.success" || type == "session.tool.failed") {
            if (record.toolID == text(data, "id")) {
                record.toolID.clear();
                p.activity.clear();
                if (record.execution == Duty::Testing) record.execution = Duty::Working;
            }
        } else {
            return;
        }
        details.insert(p.id);
        detailsDirty = true;
    }

    void observe(const Json &value, size_t bytes) {
        const auto id = text(value, "id");
        if (id.empty() || !events.insert(id).second) return;
        eventOrder.push_back(id);
        if (eventOrder.size() > 65'536) {
            events.erase(eventOrder.front());
            eventOrder.pop_front();
        }
        if (!staging) {
            event(value);
            return;
        }
        if (buffered.size() >= 16'384 || bytes > MaxBytes - bufferedBytes) {
            offline({"offline", {}, "Too many events during inventory. Reconnect to load the office.",
                     {}, {}, {}, state.epoch});
            return;
        }
        buffered.push_back(value);
        bufferedBytes += bytes;
    }

    void result(const Packet &reply, const Json &data) {
        const auto it = pending.find(reply.serial);
        if (it == pending.end()) return;
        const auto &command = it->second.packet;
        if (reply.id != command.id || reply.arg != command.type || reply.epoch != command.epoch) return;
        const auto formVersion = it->second.formVersion;
        auto action = std::move(it->second.packet);
        pending.erase(it);
        if (action.type == "permission") {
            const auto *request = findRequest(action);
            if (!request || request->formVersion != formVersion) {
                if (ok(reply.code) && settled.contains({action.id, action.arg})) notice("Permission decision confirmed.");
                else notice("The permission request changed. Check its current status.", true);
                return;
            }
            if (ok(reply.code) || reply.code == 404 || reply.code == 410) {
                removeRequest(*find(action.id), action.arg);
                if (ok(reply.code)) notice("Permission decision confirmed.");
                else notice("This permission request is no longer open.", true);
                return;
            }
            const bool unknown = reply.code <= 0 || reply.code == 408 || reply.code == 409 || reply.code >= 500;
            const string reason = unknown ? "Decision unconfirmed. Check the request in OpenCode." :
                                            "Decision refused. Review the request and try again.";
            replyStatus(action, formVersion, unknown ? FormReply::Unknown : FormReply::Rejected, reason);
            notice(reason, true);
            return;
        }
        if (action.type == "answer") {
            auto *form = findRequest(action);
            if (!form || form->formVersion != formVersion) {
                if (!form && ok(reply.code) && settledForms.contains({action.id, action.arg})) notice("Form answered.");
                return;
            }
            if (ok(reply.code)) {
                removeRequest(*find(action.id), action.arg, true);
                notice("Form answered.");
            } else if (reply.code == 404 || reply.code == 410) {
                removeRequest(*find(action.id), action.arg, true);
                notice("This form is no longer open. Check the session's current requests.", true);
            } else {
                const bool uncertain = reply.code <= 0 || reply.code >= 500 || reply.code == 408 || reply.code == 409;
                const bool pattern = std::ranges::any_of(form->fields, [](const Field &field) { return field.pattern.has_value(); });
                const string reason = uncertain ? "The answer was not confirmed. Check this form in OpenCode before sending it again." :
                    pattern ? "OpenCode refused the answer. Check the visible values and patterns." :
                    "OpenCode refused the answer. Check the visible values and constraints.";
                replyStatus(action, formVersion, uncertain ? FormReply::Unknown : FormReply::Rejected, reason);
                notice(reason, true);
            }
            return;
        }
        if (!ok(reply.code)) {
            if (reply.code <= 0 && !readOnly(action.type)) {
                notices.push_back(failure(action,"The connection failed. The result of "+action.type+" is unknown."));
                return;
            }
            const string error = fallback(text(data, "message"), text(get(data, "error"), "message"));
            string message = action.type == "usage" ? "Context window unavailable" : "Could not " + action.type;
            if (!error.empty()) {
                message += ": ";
                appendLimited(message, error, 512);
            }
            notices.push_back(failure(action,std::move(message)));
            return;
        }
        if (action.type == "interrupt") {
            const auto &interrupted = get(payload(data), "interrupted");
            if (!interrupted.is_boolean()) notice("OpenCode did not confirm the interrupt.", true);
            else if (!interrupted.get<bool>()) notice("No execution was interrupted.", true);
            else notice("Execution interrupted.");
            return;
        }
        if (action.type == "fork" && action.arg == "compare") {
            const auto &copy = payload(data);
            if (text(get(copy, "fork"), "sessionID") == action.id && text(copy, "id") != action.id) {
                if (auto *record = session(copy); record && record->person.fork.source == action.id) {
                    notices.push_back({"Session ready", {}, false, {}, record->person.id, action.id, state.epoch, action.option});
                    return;
                }
            }
            notices.push_back(failure(action,"OpenCode did not confirm the fork. Check the session list."));
            return;
        }
        if (action.type == "create" || action.type == "child" || action.type == "fork") {
            if (auto *record = session(payload(data))) {
                selected = record->person.id;
                notice("Session ready", false, selected);
                return;
            }
            notice("Session created. Its address is not available yet.");
            return;
        }
        if (auto *record = find(action.id)) {
            if (action.type == "cancel") removeInbox(*record, action.arg);
        }
        if (!readOnly(action.type) || action.type == "tower") {
            const auto sent = action.type == "steer" || action.type == "queue";
            notice(sent ? "Prompt sent" : "Completed: " + action.type);
        }
    }

    void accept(const Packet &packet) {
        if (packet.type == "offline") {
            offline(packet);
            return;
        }
        if (packet.type == "begin") {
            if (packet.code == 0 || ok(packet.code)) begin(packet);
            return;
        }
        if (packet.epoch != state.epoch || (!staging && !state.online)) return;
        if (packet.type == "progress") {
            if (staging && !packet.data.empty() && packet.data.size() <= 160)
                state.connection = packet.data;
            return;
        }
        if (packet.type == "ready") {
            if (!staging || (packet.code != 0 && !ok(packet.code))) return;
            // A session can start after its page of the inventory was read.
            for (const auto &value : buffered) {
                const auto type = text(value, "type");
                if (type == "session.created" || type == "session.forked") event(value);
            }
            if (active.is_object()) {
                for (auto it = active.begin(); it != active.end(); ++it) {
                    if (auto *record = find(it.key()); record && text(it.value(), "type") == "running")
                        start(*record);
                }
            }
            active = {};
            for (const auto &[permission, requests] : openRequests) requestList({}, requests, permission);
            openRequests.clear();
            for (const auto &value : buffered) event(value);
            buffered.clear();
            bufferedBytes = 0;
            complete = dirty = state.online = true;
            staging = false;
            state.connection.clear();
            return;
        }
        if (packet.type != "result" && packet.code != 0 && !ok(packet.code)) return;
        if (packet.type == "asset") {
            if (auto *record = find(packet.id)) {
                if (auto image = decodeImage(packet)) {
                    if (auto *previous = find(assetOwner)) previous->person.image.reset();
                    assetOwner = packet.id;
                    record->person.image = std::move(image);
                    dirty = true;
                }
            }
            return;
        }
        auto response = Json::parse(packet.data, nullptr, false);
        const auto &data = payload(response);
        if (packet.type == "result") {
            result(packet, response);
        } else if (response.is_discarded()) {
            return;
        } else if (packet.type == "event") {
            observe(response, packet.data.size());
        } else if (packet.type == "projects" && data.is_array()) {
            for (const auto &entry : data) project(entry);
        } else if (packet.type == "sessions" && staging && data.is_array()) {
            for (const auto &entry : data) session(entry);
        } else if (packet.type == "active" && staging && data.is_object()) {
            active = data;
        } else if (packet.type == "rooms") {
            rooms(response);
        } else if (packet.type == "agents" || packet.type == "models") {
            itemList(packet, data);
        } else if (packet.type == "permissions" || packet.type == "requests" ||
                   packet.type == "forms" || packet.type == "questions") {
            const bool permission = packet.type == "permissions" || packet.type == "requests";
            if (staging && (packet.type == "permissions" || packet.type == "forms")) {
                if (packet.data.size() <= MaxBytes - bufferedBytes) {
                    openRequests.emplace_back(permission, data);
                    bufferedBytes += packet.data.size();
                } else {
                    offline({"offline", {}, "Too much request data during inventory. Reconnect to load the office.",
                             {}, {}, {}, state.epoch});
                }
            } else {
                requestList(packet, data, permission);
            }
        } else if (packet.type == "person") {
            if (!packet.id.empty() && text(data, "id") == packet.id) session(data);
        } else if (auto *record = find(packet.id)) {
            if (packet.type == "messages") updateMessages(*record, data);
            if (packet.type == "usage" && text(data, "sessionID") == packet.id) {
                const auto &window = get(data, "window");
                const auto measured = integer(window, "measured"), limit = integer(window, "limit");
                if (get(window, "measured").is_number_integer() && get(window, "limit").is_number_integer() &&
                    measured >= 0 && limit > 0 && measured <= 9007199254740991 && limit <= 9007199254740991) {
                    record->person.context = ContextWindow{measured, limit};
                    dirty = true;
                }
            }
            if (packet.type == "diff") updateDiff(*record, data);
            if (packet.type == "inbox" && data.is_array()) {
                record->person.inbox.clear();
                record->instructions.clear();
                for (const auto &item : data) addInbox(*record, text(item, "id"), item);
                dirty = true;
            }
        }
    }

    Request *findRequest(const Packet &command) {
        auto *record = find(command.id);
        if (!record) return nullptr;
        auto &requests = record->person.requests;
        const auto found = std::ranges::find(requests, command.arg, &Request::id);
        return found != requests.end() && found->permission == (command.type == "permission") ? &*found : nullptr;
    }

    void replyStatus(const Packet &command, uint64_t version, FormReply status, const string &message = {}) {
        if (!version) return;
        if (auto *form = findRequest(command); form && form->formVersion == version) {
            form->formReply = status;
            form->formError = message;
            dirty = true;
        }
    }

    bool target(const Packet &command, int64_t run, uint64_t version = 0) {
        if (command.id.empty()) return serverCommand(command.type) && run == 0;
        const auto *record = find(command.id);
        if (!record || record->person.run != run) return false;
        const auto &p = record->person;
        if (checksDirectory(command.type) && p.directory != command.extra) return false;
        if (command.type == "restore") return p.archived;
        if (p.archived && (comparisonRead(command) || !readOnly(command.type))) return false;
        if (command.type == "interrupt") return p.running;
        if (command.type == "cancel") return std::ranges::find(p.inbox, command.arg, &Item::id) != p.inbox.end();
        if (command.type == "answer" || command.type == "permission") {
            const auto *request = findRequest(command);
            return request && (!version || request->formVersion == version);
        }
        return command.type != "create";
    }

    bool duplicate(const Packet &packet, int64_t run) const {
        return std::ranges::any_of(pending, [&](const auto &entry) {
            const auto &other = entry.second.packet;
            if (other.id != packet.id) return false;
            if (readOnly(packet.type) && entry.second.run != run) return false;
            if (packet.type == "messages" && other.type == "inspect") return true;
            if (other.type != packet.type) return false;
            // A comparison tag routes the reply. It does not change the fork request.
            if (packet.type == "fork") return true;
            if (packet.type == "permission" || packet.type == "answer" || packet.type == "cancel")
                return other.arg == packet.arg;
            return other.data == packet.data && other.arg == packet.arg &&
                   other.extra == packet.extra && other.option == packet.option;
        });
    }

    Packet command(Command command) {
        auto type = std::move(command.type);
        Packet packet{type, std::move(command.id), std::move(command.data), std::move(command.arg),
                      std::move(command.extra), std::move(command.option), command.epoch};
        const auto invalid = [&](string message) {
            notices.push_back(failure(packet,std::move(message)));
            return Packet{};
        };
        if (!complete || packet.epoch != state.epoch) return invalid("This office observation is no longer current.");
        if (type == "visit" || type == "pin") {
            const auto *record = find(packet.id);
            if (!record) return invalid("This session is no longer in the office.");
            if (type == "visit") {
                selected = packet.id;
                notices.push_back({record->person.title,selected,false,std::move(packet.data)});
            } else {
                if (packet.data.size() != 1 || packet.data[0] < '1' || packet.data[0] > '9')
                    return invalid("Choose a pin number from 1 to 9.");
                state.pins = directory.togglePin(state.serverKey, packet.data[0] - '1', packet.id);
            }
            dirty = true;
            return {};
        }
        if (!state.online) return invalid("The office is offline.");
        if (!serviceVerb(type)) return invalid("Unknown office action.");
        if (!target(packet, command.run)) return invalid("The session, execution or request has changed.");
        if ((type == "create" || (type == "catalog" && !packet.data.empty())) && !absolute(packet.data))
            return invalid("Choose an absolute project directory.");
        if (type == "permission" && packet.data != "once" && packet.data != "reject")
            return invalid("Choose Allow once or Reject.");
        uint64_t formVersion = 0;
        if (type == "answer" || type == "permission") {
            const auto *request = findRequest(packet);
            if (!request || packet.extra != std::to_string(request->formVersion))
                return invalid("This request changed. Review it again before replying.");
            if (!request->canReply()) return invalid("Check the previous reply in OpenCode.");
            if (request->permission) {
                if (packet.data == "once" && request->detail.empty()) return invalid("Full permission details required.");
            } else {
                if (!request->formUnavailable.empty()) return invalid(request->formUnavailable);
                const auto answer = Json::parse(packet.data, nullptr, false);
                const auto checked = forms::evaluate(request->fields, answer, true);
                if (!checked.problem.empty()) return invalid(checked.problem);
                packet.data = checked.answer.dump();
            }
            formVersion = request->formVersion;
            packet.extra.clear();
        }
        if ((type == "steer" || type == "queue" || type == "rename" || type == "model" || type == "agent") &&
            packet.data.empty()) return invalid("Enter a value for " + type + ".");
        if (duplicate(packet, command.run)) {
            if (type == "inspect" || type == "messages") return {};
            return invalid("This action is already pending.");
        }
        if (pending.size() >= MaxPending) return invalid("Too many actions are pending.");
        if (type == "usage") {
            find(packet.id)->person.context.reset();
            dirty = true;
        }
        packet.serial = ++nextSerial;
        pending.emplace(packet.serial, Pending{packet, command.run, formVersion});
        replyStatus(packet, formVersion, FormReply::Pending);
        return packet;
    }

    void assignSuites(vector<Record *> &sorted) {
        if (!layoutDirty) return;
        vector<RoomAddress> roots;
        vector<Record *> primary;
        for (auto *record : sorted) {
            if (record->person.parent.empty()) primary.push_back(record);
        }
        std::ranges::sort(primary, [](const Record *a, const Record *b) {
            return std::tie(a->person.created, a->person.id) < std::tie(b->person.created, b->person.id);
        });
        for (const auto *record : primary) {
            const auto &p = record->person;
            roots.push_back({string(p.department()), p.id});
        }
        directory.allocate(state.serverKey, roots, shared);
        for (size_t i = 0; i < roots.size(); ++i) primary[i]->person.slot = roots[i].slot;
        layoutDirty = false;
    }

    static void indexForks(Snapshot &result, const vector<Record *> &sorted) {
        vector<Person *> copies;
        for (auto *record : sorted) {
            auto &p = record->person;
            if (p.fork.source.empty()) continue;
            p.fork.position = 0;
            if (!p.archived) copies.push_back(&p);
        }
        std::ranges::sort(copies, [](const Person *a, const Person *b) {
            return std::tie(a->created, a->id) > std::tie(b->created, b->id);
        });
        for (auto *p : copies) {
            auto &group = result.forks[p->fork.source];
            if (group.empty()) result.forkSources.push_back(p->fork.source);
            p->fork.position = group.size();
            group.push_back(p->id);
        }
    }

    void updateDetails(Snapshot &live, Snapshot *offline) {
        for (const auto &id : details) {
            auto &record = records.at(id);
            record.publishAnswer();
            if (record.person.requests.empty()) record.person.duty = record.execution;
            const auto index = live.byId.at(id);
            auto &person = live.people[index];
            person = record.person;
            person.transcript = record.history.render();
            if (offline) offline->people[index] = person;
        }
        live.revision = ++state.revision;
        if (offline) offline->revision = ++state.revision;
    }

    std::shared_ptr<Snapshot> snapshot(const Snapshot *previous) {
        auto result = std::make_shared<Snapshot>(state);
        result->revision = ++state.revision;
        if (!complete) {
            if (previous && previous->serverKey == state.serverKey) {
                result->people = previous->people;
                result->byId = previous->byId;
                result->order = previous->order;
                result->landings = previous->landings;
                result->history = previous->history;
                result->forks = previous->forks;
                result->forkSources = previous->forkSources;
                result->attention = previous->attention;
                result->working = previous->working;
                result->standby = previous->standby;
                result->projects = previous->projects;
                result->preferred = previous->preferred;
            }
            dirty = false;
            return result;
        }
        if (selected.empty() && find(launchSession)) selected = launchSession;
        if (find(selected)) result->preferred = selected;
        vector<Record *> sorted;
        for (auto &[id, record] : records) {
            record.publishAnswer();
            sorted.push_back(&record);
        }
        std::ranges::sort(sorted, [](const Record *a, const Record *b) { return a->person.id < b->person.id; });
        assignSuites(sorted);
        indexForks(*result, sorted);
        if (directory.unavailable() && !directoryWarned) {
            notice("Office state is unavailable. New addresses and pins can be lost when the office closes.", true);
            directoryWarned = true;
        }
        std::map<string, string> paths;
        for (const auto &[id, project] : projects) {
            paths.try_emplace(project.directory, project.name);
            for (const auto &path : project.sandboxes) paths.try_emplace(path, project.name);
        }
        std::unordered_map<string, string> roots;
        for (auto *record : sorted) {
            auto &p = record->person;
            auto known = projects.find(p.projectID);
            if (known != projects.end()) {
                p.project = known->second.name;
                if (p.directory.empty()) p.directory = known->second.directory;
            } else {
                p.project = fallback(leaf(p.directory), "Global");
            }
            if (absolute(p.directory)) paths.try_emplace(p.directory, p.project);
            if (p.parent.empty()) {
                roots.emplace(p.id, p.id);
                p.address = suiteAddress(p.slot);
            }
            p.pinned = std::ranges::find(state.pins, p.id) != state.pins.end();
            p.duty = record->execution;
            if (!p.requests.empty()) {
                const bool permission = std::ranges::any_of(p.requests, &Request::permission);
                p.duty = permission ? Duty::Permission : Duty::Question;
            }
        }
        for (const auto &[path, name] : paths) result->projects.push_back({path, name});
        std::ranges::sort(result->projects, [](const Item &a, const Item &b) {
            return std::tie(a.label, a.id) < std::tie(b.label, b.id);
        });

        const auto rootFor = [&](Record &record) {
            vector<string> chain;
            std::unordered_set<string> seen;
            string cursor = record.person.id, root;
            while (!cursor.empty() && seen.insert(cursor).second) {
                const auto known = roots.find(cursor);
                if (known != roots.end()) {
                    root = known->second;
                    break;
                }
                const auto *entry = find(cursor);
                if (!entry) break;
                chain.push_back(cursor);
                cursor = entry->person.parent;
            }
            for (const auto &id : chain) roots.emplace(id, root);
            return root;
        };
        const auto attention = [](const Record &record) {
            const auto &p = record.person;
            return !p.requests.empty() || (p.duty == Duty::Failed && (p.parent.empty() || record.newFailure));
        };
        const auto visible = [&](const Record &record) {
            const auto &p = record.person;
            return !p.archived && (p.parent.empty() || p.running || attention(record) || p.pinned || p.id == selected);
        };
        std::unordered_map<string, std::set<int>> occupied;
        for (auto *record : sorted) {
            auto &p = record->person;
            const auto root = rootFor(*record);
            if (root != p.root) p.desk = -1;
            p.root = root;
            const auto prior = priorDesks.find(p.id);
            if (prior != priorDesks.end() && prior->second.first == root) p.desk = prior->second.second;
            if (p.parent.empty()) {
                p.desk = 0;
            } else if (root.empty() || !visible(*record)) {
                p.desk = -1;
            } else if (p.desk > 0) {
                occupied[root].insert(p.desk);
            }
        }
        priorDesks.clear();
        std::unordered_map<string, int> nextDesk;
        for (auto *record : sorted) {
            auto &p = record->person;
            if (p.parent.empty()) continue;
            auto *root = find(p.root);
            p.slot = root ? root->person.slot : -1;
            if (root && visible(*record)) {
                auto &used = occupied[p.root];
                if (p.desk < 0) {
                    auto &candidate = nextDesk.try_emplace(p.root, 1).first->second;
                    while (used.contains(candidate)) ++candidate;
                    p.desk = candidate++;
                    used.insert(p.desk);
                }
                p.address = "Desk " + std::to_string(p.desk) + " in " + root->person.address;
            } else {
                p.address = "Off duty";
            }
        }
        const auto rank = [&](const Record &record) {
            if (attention(record)) return 0;
            return record.person.running ? 1 : 2;
        };
        std::ranges::sort(sorted, [&](const Record *a, const Record *b) {
            const auto &left = a->person;
            const auto &right = b->person;
            const int aRank = rank(*a), bRank = rank(*b);
            if (aRank != bRank) return aRank < bRank;
            return std::tie(left.title, left.id) < std::tie(right.title, right.id);
        });
        result->people.reserve(sorted.size());
        result->byId.reserve(sorted.size());
        std::map<LiftStop,string> floors;
        for (const auto *record : sorted) {
            const auto &p = record->person;
            result->byId.emplace(p.id, result->people.size());
            result->people.push_back(p);
            result->people.back().transcript = record->history.render();
            if (!visible(*record)) {
                result->history.push_back(p.id);
                if (!p.requests.empty()) result->attention.push_back(p.id);
                continue;
            }
            result->order.push_back(p.id);
            if (p.root==p.id && p.slot>=0)
                floors.try_emplace(LiftStop{string(p.department()),p.floorIndex()},p.id);
            if (attention(*record)) result->attention.push_back(p.id);
            else if (p.running) result->working.push_back(p.id);
            else result->standby.push_back(p.id);
        }
        for (const auto &[stop,id]:floors) {
            const auto &p=*result->find(id);
            result->landings.push_back({stop,id,fallback(p.project,"Administration")});
        }
        dirty = false;
        return result;
    }
};

} // namespace

struct Runtime::Impl {
    using Work = std::variant<Packet, Command, std::chrono::duration<double>>;

    struct Views {
        std::shared_ptr<Snapshot> live, offline;
        std::atomic<bool> released = false;
    };

    // Both aliases expire together. An old weak reference cannot acquire the next publication.
    struct Publication {
        std::shared_ptr<Views> views;
        explicit Publication(std::shared_ptr<Views> value) : views(std::move(value)) {}
        ~Publication() { views->released = true; }
    };

    Options options;
    mutable std::mutex lock;
    std::condition_variable changed;
    std::deque<Work> incoming;
    std::deque<Packet> outgoing;
    std::deque<Notice> notices;
    std::deque<Notice> comparisonResults;
    std::shared_ptr<const Snapshot> published, disconnectedView;
    size_t packetCount = 0, packetBytes = 0, commandCount = 0;
    int64_t newestEpoch = 0;
    bool connected = false, processing = false;
    std::atomic<bool> stopping = false, finished = false;
    std::thread worker;

    explicit Impl(const Options &options)
        : options(options), published(std::make_shared<Snapshot>()), worker([this] {
            run();
            finished = true;
        }) {}

    ~Impl() {
        stop();
        worker.join();
    }

    void addNotice(Notice notice) {
        if (!notice.source.empty()) {
            if (options.training || (connected && notice.epoch == newestEpoch))
                comparisonResults.push_back(std::move(notice));
            return;
        }
        if (notices.size() == MaxNotices) notices.pop_front();
        notices.push_back(std::move(notice));
    }

    void stop() {
        {
            std::lock_guard guard(lock);
            stopping = true;
        }
        changed.notify_all();
    }

    void post(Packet packet) {
        if (options.training) return;
        if (size(packet) > MaxPacket) {
            if (packet.type == "asset") return;
            if (packet.type == "result") {
                packet.data.clear();
                packet.code = -1;
            } else {
                packet = {"offline", {}, "An office response exceeded the mailbox limit.",
                          {}, {}, {}, packet.epoch};
            }
        }
        if (packet.type == "begin" && packet.code != 0 && !ok(packet.code)) {
            packet = {"offline", {}, "Could not connect to the office.", {}, {}, {}, packet.epoch};
        }
        const auto bytes = size(packet);
        std::deque<Work> dropped;
        std::unique_lock guard(lock);
        if (stopping) return;
        const auto stale = [&] {
            if (packet.type == "begin") return packet.epoch <= newestEpoch;
            if (packet.type == "offline") return packet.epoch < newestEpoch;
            return packet.epoch != newestEpoch || !connected;
        };
        if (stale()) return;
        if (packet.type == "begin" || packet.type == "offline") {
            newestEpoch = packet.epoch;
            connected = packet.type == "begin";
            comparisonResults.clear();
            if (commandCount) addNotice({"Connection changed before the queued actions were sent.", {}, true});
            dropped.swap(incoming);
            packetCount = packetBytes = commandCount = 0;
        } else {
            changed.wait(guard, [&] {
                return stopping || stale() || (packetCount < MaxPackets && bytes <= MaxBytes - packetBytes);
            });
            if (stopping || stale()) return;
        }
        ++packetCount;
        packetBytes += bytes;
        incoming.emplace_back(std::move(packet));
        guard.unlock();
        changed.notify_all();
    }

    bool workday() const {
        return options.training && (options.scenario == "workday" || !options.capture.empty());
    }

    void enqueue(Work action, size_t bytes) {
        constexpr size_t MaxInput = 1024 * 1024;
        {
            std::lock_guard guard(lock);
            if (stopping) return;
            const auto *command = std::get_if<Command>(&action);
            if (command && comparisonRead(*command) && bytes <= MaxInput) {
                const auto queued = std::ranges::find_if(incoming, [&](const Work &entry) {
                    const auto *read = std::get_if<Command>(&entry);
                    return read && comparisonRead(*read) && read->epoch == command->epoch &&
                           read->option == command->option;
                });
                if (queued != incoming.end()) {
                    incoming.erase(queued);
                    --commandCount;
                }
            }
            if (bytes > MaxInput || commandCount == MaxCommands) {
                const string reason=bytes>MaxInput ? "This office action is too large." : "The office action queue is full.";
                if (command) addNotice(Projection::failure(*command,reason));
                else addNotice({reason,{},true});
                return;
            }
            ++commandCount;
            incoming.emplace_back(std::move(action));
        }
        changed.notify_all();
    }

    int take(Packet &packet, int timeoutMs) {
        // A nonblocking consumer must still see shutdown while the worker holds the mailbox.
        if (stopping) return -1;
        Packet next;
        {
            std::unique_lock guard(lock, std::defer_lock);
            if (timeoutMs > 0) guard.lock();
            else if (!guard.try_lock()) return 0;
            const auto available = [&] {
                return connected && packetCount == 0 && !processing && !outgoing.empty() &&
                       outgoing.front().epoch == newestEpoch &&
                       (!comparisonRead(outgoing.front()) || commandCount == 0);
            };
            if (!stopping && !available()) {
                if (timeoutMs <= 0) return 0;
                if (!changed.wait_for(guard, std::chrono::milliseconds(timeoutMs),
                                      [&] { return stopping || available(); })) return 0;
            }
            if (stopping) return -1;
            next = std::move(outgoing.front());
            outgoing.pop_front();
        }
        if (checksDirectory(next.type)) next.extra.clear();
        packet = std::move(next);
        return 1;
    }

    void run() {
        Projection projection(options);
        std::unique_ptr<Training> training;
        if (options.training) {
            training = std::make_unique<Training>(options.seed);
            for (const auto &packet : training->start()) projection.accept(packet);
        }
        const bool realTime = training && !workday();
        auto lastTick = Clock::now();
        vector<std::shared_ptr<Views>> retired;
        std::shared_ptr<Views> current, spare;
        std::unordered_set<string> previousChanges;
        for (;;) {
            std::deque<Packet> requests;
            vector<Work> work;
            work.reserve(64);
            {
                std::unique_lock guard(lock);
                const auto ready = [&] { return stopping || !incoming.empty(); };
                if (!projection.dirty) {
                    if (realTime) changed.wait_until(guard, lastTick + 40ms, ready);
                    else changed.wait(guard, ready);
                }
                if (stopping) break;
                processing = true;
                requests.swap(outgoing);
                while (!incoming.empty() && work.size() < 64) {
                    auto &entry = incoming.front();
                    if (const auto *packet = std::get_if<Packet>(&entry)) {
                        --packetCount;
                        packetBytes -= size(*packet);
                    } else {
                        --commandCount;
                    }
                    work.push_back(std::move(entry));
                    incoming.pop_front();
                }
            }
            changed.notify_all();
            for (auto &entry : work) {
                if (const auto *packet = std::get_if<Packet>(&entry)) {
                    projection.accept(*packet);
                    continue;
                }
                if (const auto *elapsed = std::get_if<std::chrono::duration<double>>(&entry)) {
                    for (const auto &packet : training->tick(elapsed->count())) projection.accept(packet);
                    continue;
                }
                auto &action = std::get<Command>(entry);
                if (comparisonRead(action) && action.epoch == projection.state.epoch) {
                    std::erase_if(requests, [&](const Packet &queued) {
                        if (!comparisonRead(queued) || queued.epoch != action.epoch ||
                            queued.option != action.option) return false;
                        projection.pending.erase(queued.serial);
                        return true;
                    });
                }
                auto command = projection.command(std::move(action));
                if (command.type.empty()) continue;
                if (training) {
                    for (const auto &reply : training->handle(command)) projection.accept(reply);
                } else if (requests.size() < MaxCommands) {
                    requests.push_back(std::move(command));
                } else {
                    if (const auto pending = projection.pending.find(command.serial); pending != projection.pending.end())
                        projection.replyStatus(command, pending->second.formVersion, FormReply::Rejected, "The service request queue is full. Try again.");
                    projection.pending.erase(command.serial);
                    projection.notices.push_back(Projection::failure(command,"The service request queue is full."));
                }
            }
            if (realTime) {
                const auto now = Clock::now();
                if (now - lastTick >= 40ms) {
                    const double seconds = std::chrono::duration<double>(now - lastTick).count();
                    for (const auto &packet : training->tick(seconds)) projection.accept(packet);
                    lastTick = now;
                }
            }
            std::erase_if(requests, [&](const Packet &packet) {
                const auto pending = projection.pending.find(packet.serial);
                if (pending == projection.pending.end()) return true;
                if (projection.state.online && packet.epoch == projection.state.epoch &&
                    projection.target(packet, pending->second.run, pending->second.formVersion))
                    return false;
                projection.replyStatus(packet, pending->second.formVersion, FormReply::Rejected,
                                       "The session changed before this reply was sent. Review the current request.");
                projection.pending.erase(pending);
                if (packet.type != "inspect" && packet.type != "messages")
                    projection.notices.push_back(Projection::failure(packet,
                        "The session, execution or request changed before the action was sent."));
                return true;
            });
            // Report the first load without publishing partial records or copying the old office on reconnect.
            if (projection.staging && current && current->live->epoch == projection.state.epoch) {
                projection.dirty = current->live->people.empty() &&
                                   current->live->connection != projection.state.connection;
                projection.detailsDirty = false;
            }
            std::shared_ptr<Views> next;
            const bool incremental = !projection.dirty && projection.detailsDirty && current &&
                                     current->live->online && current->live->epoch == projection.state.epoch;
            if (incremental) {
                if (spare && spare->released) {
                    next = std::move(spare);
                    next->released = false;
                    // This buffer is one publication behind the current view.
                    auto changes = projection.details;
                    projection.details.merge(previousChanges);
                    previousChanges = std::move(changes);
                } else {
                    next = std::make_shared<Views>();
                    next->live = std::make_shared<Snapshot>(*current->live);
                    if (current->offline) next->offline = std::make_shared<Snapshot>(*current->offline);
                    previousChanges = projection.details;
                }
                projection.updateDetails(*next->live, next->offline.get());
            } else if (projection.dirty || projection.detailsDirty) {
                next = std::make_shared<Views>();
                next->live = projection.snapshot(current ? current->live.get() : nullptr);
                if (next->live->online && !training) {
                    next->offline = std::make_shared<Snapshot>(*next->live);
                    next->offline->online = false;
                    next->offline->connection = "Reconnecting";
                    next->offline->revision = ++projection.state.revision;
                }
                previousChanges.clear();
            }
            auto publication = next ? std::make_shared<Publication>(next) : nullptr;
            if (next) {
                projection.details.clear();
                projection.detailsDirty = false;
            }
            bool didPublish = false;
            {
                std::lock_guard guard(lock);
                if (!stopping && connected && !requests.empty() && requests.front().epoch == newestEpoch)
                    outgoing.swap(requests);
                if (next && (training || (next->live->epoch == newestEpoch && (!next->live->online || connected)))) {
                    published = {publication, next->live.get()};
                    disconnectedView = {publication, next->offline.get()};
                    didPublish = true;
                }
                for (auto &notice : projection.notices) addNotice(std::move(notice));
                processing = false;
            }
            changed.notify_all();
            projection.notices.clear();
            if (didPublish) {
                if (spare) retired.push_back(std::move(spare));
                if (incremental) spare = std::move(current);
                else if (current) retired.push_back(std::move(current));
                current = std::move(next);
            }
            // A snapshot that was replaced can still be in use by the render thread.
            std::erase_if(retired, [](const auto &views) { return views.use_count() == 1; });
        }
    }
};

Runtime::Runtime(const Options &options) : impl(std::make_unique<Impl>(options)) {}
Runtime::~Runtime() = default;

std::shared_ptr<const Snapshot> Runtime::view() const {
    std::lock_guard guard(impl->lock);
    if (impl->disconnectedView && (!impl->connected || impl->published->epoch != impl->newestEpoch))
        return impl->disconnectedView;
    return impl->published;
}

void Runtime::submit(Command command) {
    const auto bytes = command.data.size() + command.extra.size() + command.arg.size() +
                       command.id.size() + command.type.size() + command.option.size();
    impl->enqueue(std::move(command), bytes);
}
void Runtime::advanceWorkday(double seconds) {
    if (impl->workday()) impl->enqueue(std::chrono::duration<double>(seconds), 0);
}
void Runtime::post(Packet packet) { impl->post(std::move(packet)); }
int Runtime::take(Packet &packet, int timeoutMs) { return impl->take(packet, timeoutMs); }
void Runtime::stop() { impl->stop(); }

bool Runtime::closing() const { return impl->stopping; }

bool Runtime::stopped() const { return impl->finished; }

bool Runtime::notice(Notice &notice) {
    Notice next;
    {
        std::lock_guard guard(impl->lock);
        auto &queue = impl->comparisonResults.empty() ? impl->notices : impl->comparisonResults;
        if (queue.empty()) return false;
        next = std::move(queue.front());
        queue.pop_front();
    }
    notice = std::move(next);
    return true;
}

} // namespace office
