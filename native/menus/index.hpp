#pragma once

#include "core.hpp"
#include <condition_variable>
#include <map>
#include <mutex>
#include <set>
#include <thread>

namespace office::menus {

struct Index {
    std::unordered_map<string, string> entries;
    vector<Item> folders;
    std::map<std::pair<string, int>, std::array<string, suitesPerFloor>> floors;

    explicit Index(const Snapshot &snapshot) {
        std::set<string> directories;
        entries.reserve(snapshot.people.size());
        for (size_t i = 0; i < snapshot.people.size(); ++i) {
            const auto &person = snapshot.people[i];
            const string search = person.title + '\n' + person.name + '\n' + person.project + '\n' +
                person.directory + '\n' + person.address + '\n' + person.agent + '\n' + person.model + '\n' + person.id;
            entries.emplace(person.id, asciiFold(search));
            if (absoluteDirectory(person.directory) && directories.insert(person.directory).second)
                folders.push_back({person.directory, person.project.empty() ? person.directory : person.project});
            if (person.slot >= 0 && person.parent.empty() && (person.root.empty() || person.root == person.id))
                floors[{string(person.department()), person.floorIndex()}][person.slot % suitesPerFloor] = person.id;
        }
        for (const auto &project : snapshot.projects) {
            if (absoluteDirectory(project.id) && directories.insert(project.id).second) folders.push_back(project);
        }
        std::ranges::sort(folders, {}, &Item::id);
    }
};

enum class List { None, Folders, Agents, Models };
enum class Document { None, History, Diff, Request, FormField, FormIntro, FieldDetails, Choice, Destination };
enum class Role { Body, Gap, You, Employee, Tool, Note, Subagent, Heading };

struct Query {
    std::shared_ptr<const Snapshot> state;
    string search, id, request, listSearch, catalogDirectory;
    List list = List::None;
    Document document = Document::None;
    int columns = 0;
    uint64_t formVersion = 0;
    size_t field = 0, choice = 0;
    bool board = false;
    std::array<string,2> compared{};

    bool operator==(const Query &) const = default;
};

struct Projection {
    struct Rows {
        vector<string> ids;
        std::unordered_map<string, size_t> positions;
    };
    Query query;
    std::array<Rows, size_t(Filter::Count)> filters;
    vector<Item> items;
    std::shared_ptr<const Index> index;
    vector<string> document;
    vector<Role> roles;
    struct Reply {
        struct Row { Role role; string value; };
        vector<Row> rows;
        std::shared_ptr<const Answer> answer;
    };
    std::array<Reply,2> replies;
    string requestTitle, requestDetail;
    uint64_t documentSerial = 0;
    bool documentFound = false, catalogReady = false, copyableURL = false;
};

inline bool catalogMatches(const Snapshot &snapshot, List list, const string &directory) {
    if (list == List::Agents) return snapshot.agentsDirectory == directory;
    if (list == List::Models) return snapshot.modelsDirectory == directory;
    return true;
}

inline void addRows(Projection::Rows &rows, const vector<string> &ids, const Index &index, const vector<string> &words) {
    for (const auto &id : ids) {
        const auto entry = index.entries.find(id);
        if (entry == index.entries.end() || !matches(entry->second, words)) continue;
        if (rows.positions.emplace(id, rows.ids.size()).second) rows.ids.push_back(id);
    }
}

inline string visibleText(string_view text) {
    string result;
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned char ch = text[i];
        const string_view tail = text.substr(i);
        if (tail.size() >= 3 && static_cast<unsigned char>(tail[0]) == 0xe2 &&
            ((static_cast<unsigned char>(tail[1]) == 0x80 &&
              static_cast<unsigned char>(tail[2]) >= 0xaa && static_cast<unsigned char>(tail[2]) <= 0xae) ||
             (static_cast<unsigned char>(tail[1]) == 0x81 &&
              static_cast<unsigned char>(tail[2]) >= 0xa6 && static_cast<unsigned char>(tail[2]) <= 0xa9))) {
            result += "[bidi control]";
            i += 2;
            continue;
        }
        if (ch == '\t') result += "    ";
        else if (ch < 32 || ch == 127) {
            const char hex[] = "0123456789ABCDEF";
            result += "\\x";
            result += hex[ch >> 4];
            result += hex[ch & 15];
        } else result += char(ch);
    }
    return result;
}

inline string safeDocument(string_view source) {
    string safe;
    for (size_t at = 0; at < source.size();) {
        const size_t after = source.find('\n', at);
        safe += visibleText(source.substr(at, after == string::npos ? after : after - at));
        if (after == string::npos) break;
        safe += '\n';
        at = after + 1;
    }
    return safe;
}

inline void conversation(Projection &reply, string_view source, int columns) {
    constexpr std::array prefixes{
        std::pair{string_view("You: "), Role::You},
        std::pair{string_view("Assistant: "), Role::Employee},
        std::pair{string_view("Tool: "), Role::Tool},
        std::pair{string_view("Note: "), Role::Note},
        std::pair{string_view("Subagent: "), Role::Subagent},
    };
    const auto roleAt = [&](size_t at) {
        const auto text = source.substr(at);
        return std::ranges::find_if(prefixes, [text](const auto &entry) { return text.starts_with(entry.first); });
    };
    for (size_t at = 0; at < source.size();) {
        const auto role = roleAt(at);
        const size_t start = role == prefixes.end() ? at : at + role->first.size();
        size_t end = source.find("\n\n", start);
        while (end != string_view::npos && roleAt(end + 2) == prefixes.end()) end = source.find("\n\n", end + 2);
        if (role != prefixes.end()) {
            if (!reply.document.empty()) {
                reply.document.emplace_back();
                reply.roles.push_back(Role::Gap);
            }
            reply.document.emplace_back();
            reply.roles.push_back(role->second);
        }
        const string text = safeDocument(source.substr(start, end == string_view::npos ? end : end - start));
        for (const auto &line : lines(text, columns)) {
            reply.document.push_back(text.substr(line.begin, line.end - line.begin));
            reply.roles.push_back(Role::Body);
        }
        if (end == string_view::npos) break;
        at = end + 2;
    }
}

class Worker {
    mutable std::mutex mutex;
    std::condition_variable signal;
    std::optional<Query> pending;
    vector<std::shared_ptr<const Projection>> retired;
    std::shared_ptr<const Projection> current;
    bool stopping = false;
    std::thread thread;

    void run() {
        std::shared_ptr<const Snapshot> indexed;
        std::shared_ptr<const Index> index;
        string previousRequest, previousTitle, previousDetail, previousServer;
        int64_t previousEpoch = 0;
        uint64_t requestSerial = 0, previousVersion = 0;
        for (;;) {
            Query job;
            vector<std::shared_ptr<const Projection>> release;
            {
                std::unique_lock lock(mutex);
                signal.wait(lock, [this] { return stopping || pending.has_value() || !retired.empty(); });
                if (stopping) return;
                release.swap(retired);
                if (pending) {
                    job = std::move(*pending);
                    pending.reset();
                }
            }
            release.clear();
            if (!job.state) continue;
            const auto &snapshot = *job.state;
            if ((job.board || job.list == List::Folders) && indexed != job.state) {
                index = std::make_shared<Index>(snapshot);
                indexed = job.state;
            }
            auto reply = std::make_shared<Projection>();
            reply->query = job;
            if (job.board) {
                reply->index = index;
                const auto words = terms(job.search);
                auto &filters = reply->filters;
                addRows(filters[size_t(Filter::All)], snapshot.order, *index, words);
                addRows(filters[size_t(Filter::All)], snapshot.history, *index, words);
                addRows(filters[size_t(Filter::Attention)], snapshot.attention, *index, words);
                addRows(filters[size_t(Filter::Running)], snapshot.working, *index, words);
                addRows(filters[size_t(Filter::Standby)], snapshot.standby, *index, words);
                addRows(filters[size_t(Filter::History)], snapshot.history, *index, words);
            }
            reply->catalogReady = catalogMatches(snapshot, job.list, job.catalogDirectory);
            if (job.list != List::None && reply->catalogReady) {
                const auto &items = job.list == List::Folders ? index->folders :
                    job.list == List::Agents ? snapshot.agents : snapshot.models;
                const auto words = terms(job.listSearch);
                for (const auto &item : items) {
                    if (matches(asciiFold(item.label + '\n' + item.id), words)) reply->items.push_back(item);
                }
            }
            std::array<size_t,2> instructions{};
            for (size_t side=0;side<job.compared.size();++side) {
                if (job.compared[side].empty()) continue;
                const auto *person=snapshot.find(job.compared[side]);
                if (!person || !person->answer || person->fork.source!=job.id || person->archived) continue;
                auto &column=reply->replies[side];
                column.answer=person->answer;
                const auto append=[&](Role role,const string &source) {
                    if (source.empty()) return;
                    column.rows.push_back({role,{}});
                    const string text=safeDocument(source);
                    for (auto line:lines(text,std::max(4,job.columns)))
                        column.rows.push_back({Role::Body,text.substr(line.begin,line.end-line.begin)});
                };
                append(Role::You,person->answer->prompt);
                instructions[side]=column.rows.size();
                append(Role::Employee,person->answer->text);
            }
            // Align two short instructions without hiding the other reply behind a long prompt.
            const size_t shorter=instructions[1]<instructions[0] ? 1 : 0;
            const size_t a=instructions[shorter], b=instructions[1-shorter];
            auto &rows=reply->replies[shorter].rows;
            if (a && a<b && b<=4 && a<rows.size())
                rows.insert(rows.begin()+a,b-a,{Role::Gap,{}});
            if (const auto *person = snapshot.find(job.id); person && job.document != Document::None) {
                const string *source = nullptr;
                string fieldReview;
                if (job.document == Document::History) {
                    reply->documentFound = true;
                    conversation(*reply, person->transcript, job.columns);
                }
                if (job.document == Document::Destination) {
                    const auto section = [&](const char *label, const string &value) {
                        reply->document.emplace_back(label);
                        reply->roles.push_back(Role::Heading);
                        const string shown = visibleText(value);
                        for (const auto line : lines(shown, job.columns)) {
                            reply->document.push_back(shown.substr(line.begin, line.end - line.begin));
                            reply->roles.push_back(Role::Body);
                        }
                    };
                    reply->documentFound = true;
                    section("Session", person->title.empty() ? person->name : person->title);
                    section("Working folder", person->directory.empty() ? "Unavailable" : person->directory);
                }
                if (job.document == Document::Diff) source = &person->diff;
                if (job.document == Document::Request) {
                    const auto found = std::ranges::find(person->requests, job.request, &Request::id);
                    if (found != person->requests.end() && found->formVersion == job.formVersion) {
                        reply->requestTitle = found->title;
                        reply->requestDetail = found->detail;
                        source = &found->detail;
                        if (previousRequest != job.request || previousTitle != found->title ||
                            previousDetail != found->detail || previousEpoch != snapshot.epoch ||
                            previousServer != snapshot.serverKey || previousVersion != found->formVersion) {
                            previousVersion = found->formVersion;
                            previousEpoch = snapshot.epoch;
                            previousRequest = job.request;
                            previousTitle = found->title;
                            previousDetail = found->detail;
                            previousServer = snapshot.serverKey;
                            ++requestSerial;
                        }
                        reply->documentSerial = requestSerial;
                    }
                }
                if (job.document == Document::FormField || job.document == Document::FormIntro ||
                    job.document == Document::FieldDetails ||
                    job.document == Document::Choice) {
                    const auto found = std::ranges::find(person->requests, job.request, &Request::id);
                    if (found != person->requests.end() && !found->permission && found->formUnavailable.empty() &&
                        found->formVersion == job.formVersion && job.document == Document::FormIntro) {
                        fieldReview = found->title;
                        if (!found->detail.empty()) {
                            if (!fieldReview.empty()) fieldReview += "\n\n";
                            fieldReview += found->detail;
                        }
                        source = &fieldReview;
                    } else if (found != person->requests.end() && !found->permission && found->formUnavailable.empty() &&
                               found->formVersion == job.formVersion && job.field < found->fields.size()) {
                        const auto &field = found->fields[job.field];
                        if (job.document == Document::Choice && job.choice < field.choices.size()) {
                            const auto &choice = field.choices[job.choice];
                            fieldReview = choice.label.empty() ? choice.value : choice.label;
                            if (!choice.description.empty()) fieldReview += "\n\n" + choice.description;
                            source = &fieldReview;
                        } else if (job.document == Document::FormField && forms::external(field)) {
                            reply->copyableURL = forms::httpURL(field.url);
                            fieldReview = forms::visibleURL(field.url);
                            source = &fieldReview;
                        } else if (job.document == Document::FormField || job.document == Document::FieldDetails) {
                            fieldReview = forms::label(field);
                            if (!field.description.empty()) fieldReview += "\n\n" + field.description;
                            const auto notes = forms::constraints(field);
                            if (!notes.empty()) fieldReview += "\n" + notes;
                            if (field.pattern) fieldReview += "\n\nPattern checked by OpenCode (JSON string):\n" +
                                Json(*field.pattern).dump(-1, ' ', true);
                            source = &fieldReview;
                        }
                    }
                }
                if (source) {
                    reply->documentFound = true;
                    string safe;
                    if (job.document == Document::Request && !reply->requestTitle.empty()) {
                        safe = "Request: " + visibleText(reply->requestTitle) + "\n\n";
                    }
                    safe += safeDocument(*source);
                    if (!safe.empty()) {
                        for (const Line &line : lines(safe, job.columns,
                            job.document != Document::Diff && job.document != Document::FormField))
                            reply->document.emplace_back(safe.substr(line.begin, line.end - line.begin));
                    }
                }
            }
            // Drop the previous directory on the worker, after releasing the mailbox.
            std::shared_ptr<const Projection> published = std::move(reply);
            {
                std::lock_guard lock(mutex);
                current.swap(published);
            }
        }
    }

public:
    Worker() : thread([this] { run(); }) {}
    ~Worker() {
        {
            std::lock_guard lock(mutex);
            stopping = true;
        }
        signal.notify_one();
        thread.join();
    }
    void submit(Query query) {
        {
            std::lock_guard lock(mutex);
            pending = std::move(query);
        }
        signal.notify_one();
    }
    std::shared_ptr<const Projection> result() const {
        std::lock_guard lock(mutex);
        return current;
    }
    void retire(std::shared_ptr<const Projection> previous) {
        if (!previous) return;
        {
            std::lock_guard lock(mutex);
            retired.push_back(std::move(previous));
        }
        signal.notify_one();
    }
};

} // namespace office::menus
