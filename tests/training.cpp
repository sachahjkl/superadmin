#include "training.hpp"

#include <nlohmann/json.hpp>

#include <cassert>
#include <chrono>
#include <cstdlib>
#include <limits>
#include <set>
#include <thread>

namespace {

using namespace office;
using Json = nlohmann::json;

constexpr auto lighting = "ses_training01";
constexpr auto planner = "ses_training11";
constexpr auto inspector = "ses_training12";
constexpr auto tester = "ses_training13";

const Packet &findPacket(const vector<Packet> &packets, string_view type, string_view id = {}) {
    const auto found = std::find_if(packets.begin(), packets.end(), [&](const Packet &packet) {
        return packet.type == type && (id.empty() || packet.id == id);
    });
    assert(found != packets.end());
    return *found;
}

Json body(const vector<Packet> &packets, string_view type, string_view id = {}) {
    return Json::parse(findPacket(packets, type, id).data);
}

bool hasEvent(const vector<Packet> &packets, string_view type, string_view id = {}) {
    return std::any_of(packets.begin(), packets.end(), [&](const Packet &packet) {
        return packet.type == "event" && (id.empty() || packet.id == id) &&
               Json::parse(packet.data).at("type") == type;
    });
}

vector<Packet> send(Training &office, string type, string id = {}, string data = {},
                    string arg = {}, string extra = {}, string option = {}, int code = 200, int epoch = 1) {
    const Packet command{type, id, data, arg, extra, option, epoch, 49, 0};
    auto packets = office.handle(command);
    const auto &reply = findPacket(packets, "result");
    assert(reply.serial == command.serial);
    assert(reply.arg == type && reply.id == id && reply.code == code && reply.epoch == 1);
    assert(std::count_if(packets.begin(), packets.end(), [](const Packet &packet) {
        return packet.type == "result";
    }) == 1);
    return packets;
}

Json details(Training &office, const char *type, const string &id) {
    return body(send(office, "inspect", id), type, id).at("data");
}

Json person(Training &office, const string &id) {
    return body(send(office, "refresh", id), "person", id).at("data");
}

bool hasUserText(const Json &history, const string &text) {
    return std::any_of(history.begin(), history.end(), [&](const Json &entry) {
        return entry.at("type") == "user" && entry.at("text") == text;
    });
}

void inventory() {
    Training office(1);
    assert(office.tick(10).empty());
    send(office, "refresh", lighting, {}, {}, {}, {}, 409);
    const auto packets = office.start();
    assert(packets.front().type == "begin");
    assert(packets.front().id == "training" && packets.front().data == "Training office");
    const auto ready = &findPacket(packets, "ready");
    assert(&findPacket(packets, "sessions") < ready);
    assert(&findPacket(packets, "active") < ready);
    assert(&findPacket(packets, "permissions") < ready);
    assert(&findPacket(packets, "forms") < ready);
    assert(&findPacket(packets, "messages", lighting) > ready);
    for (const auto &packet : packets) assert(packet.epoch == 1 && packet.code == 200);

    assert(body(packets, "projects").size() >= 3);
    const auto sessions = body(packets, "sessions").at("data");
    assert(sessions.front().at("id") == lighting);
    assert(sessions.front().at("title") == "Night shift lighting");
    const auto active = body(packets, "active").at("data");
    assert(active.at(lighting).at("type") == "running");
    assert(active.at(planner).at("type") == "running");
    assert(active.at(inspector).at("type") == "running");
    assert(active.at(tester).at("type") == "running");
    assert(active.at("ses_training14").at("type") == "running");
    assert(!active.contains("ses_training03"));
    assert(person(office, "ses_training04").at("outcome") == "interrupted");
    assert(person(office, "ses_training08").at("time").contains("archived"));
    int roots = 0, children = 0;
    for (const auto &session : sessions) {
        if (session.at("projectID") == "foundry" && !session.contains("parentID")) ++roots;
        if (session.value("parentID", string{}) == "ses_training05") ++children;
    }
    assert(roots >= 7 && children >= 10);
    const auto rooms = body(packets, "rooms").at("output").at("rooms");
    assert(rooms.front().at("sessionID") == lighting && rooms.front().at("slot") == 0);
    assert(std::any_of(rooms.begin(), rooms.end(), [](const Json &room) {
        return room.at("projectID") == "foundry" && room.at("slot") == 6;
    }));
    assert(details(office, "messages", tester).back().at("content").back().at("state").at("status") == "running");
    assert(details(office, "diff", lighting).front().at("patch").get<string>().starts_with("diff --git "));
    const auto peek = send(office, "inspect", lighting);
    const auto context = body(send(office, "usage", lighting), "usage", lighting).at("data");
    assert(context.at("sessionID") == lighting);
    assert(context.at("window").at("measured") > 0 && context.at("window").at("limit") == 128000);
    const auto &art = findPacket(peek, "asset", lighting);
    assert(art.arg == "image/png" && art.data.starts_with("\x89PNG\r\n\x1a\n"));
    assert(office.tick(0.1).empty());
    assert(office.tick(-5).empty());
    assert(office.tick(std::numeric_limits<double>::quiet_NaN()).empty());
}

void inboxAndInterrupt() {
    Training office(0);
    office.start();
    const string queued = "Check the dawn schedule.";
    const auto work = send(office, "queue", lighting, queued);
    const auto item = body(work, "result").at("data");
    assert(item.at("delivery") == "queue" && item.at("payload").at("text") == queued);
    assert(hasEvent(work, "session.inbox.enqueued", lighting));
    assert(!hasEvent(work, "session.inbox.delivered"));
    assert(!hasUserText(details(office, "messages", lighting), queued));
    assert(details(office, "inbox", lighting).front() == item);
    const auto cancel = send(office, "cancel", lighting, {}, item.at("id"));
    assert(hasEvent(cancel, "session.inbox.cancelled", lighting));
    assert(details(office, "inbox", lighting).empty());
    send(office, "cancel", lighting, {}, item.at("id"), {}, {}, 404);

    const string first = "Check the badge delay.\nKeep the exit signs bright — all night.";
    send(office, "queue", lighting, queued);
    const auto steer = send(office, "steer", lighting, first);
    assert(steer.front().type == "result");
    assert(!hasEvent(steer, "session.inbox.delivered"));
    assert(hasEvent(office.tick(1), "session.inbox.delivered", lighting));
    assert(hasUserText(details(office, "messages", lighting), first));
    assert(!hasUserText(details(office, "messages", lighting), queued));

    const auto interrupted = send(office, "interrupt", lighting);
    assert(body(interrupted, "result").at("interrupted") == true);
    assert(hasEvent(interrupted, "session.execution.interrupted", lighting));
    assert(person(office, lighting).at("outcome") == "interrupted");
    assert(details(office, "inbox", lighting).size() == 1);
    assert(!hasEvent(office.tick(20), "session.inbox.delivered", lighting));
    assert(body(send(office, "interrupt", lighting), "result").at("interrupted") == false);

    const auto resume = send(office, "steer", lighting, "Resume the profile review.");
    assert(hasEvent(resume, "session.execution.started", lighting));
    assert(hasEvent(resume, "session.inbox.delivered", lighting));
    send(office, "coffee", lighting);
    assert(hasEvent(office.tick(1), "session.tool.called", lighting));
    assert(details(office, "messages", lighting).back().at("content").back().at("state").at("status") == "running");
    const auto end = office.tick(4);
    assert(hasEvent(end, "session.execution.succeeded", lighting));
    assert(hasEvent(end, "session.inbox.delivered", lighting));
    assert(hasUserText(details(office, "messages", lighting), queued));
    assert(details(office, "inbox", lighting).empty());
    assert(hasEvent(office.tick(10), "session.execution.succeeded", lighting));
    assert(person(office, lighting).at("outcome") == "succeeded");
}

void approvals() {
    Training office(2);
    office.start();
    const Json form = details(office, "questions", planner).front();
    const Json permission = details(office, "requests", inspector).front();
    assert(form.at("fields").at(1).at("when").front().at("value") == "50");

    send(office, "answer", inspector, R"({"level":"50"})", form.at("id"), {}, {}, 404);
    send(office, "answer", planner, "{", form.at("id"), {}, {}, 400);
    send(office, "answer", planner, R"({"level":"95"})", form.at("id"), {}, {}, 400);
    assert(!details(office, "questions", planner).empty());
    const auto answered = send(office, "answer", planner, R"({"level":"50","note":"Use the west aisle."})", form.at("id"));
    assert(hasEvent(answered, "form.replied", planner));
    assert(details(office, "questions", planner).empty());
    send(office, "answer", planner, R"({"level":"35"})", form.at("id"), {}, {}, 404);

    send(office, "permission", inspector, "always", permission.at("id"), {}, {}, 400);
    assert(!details(office, "requests", inspector).empty());
    const auto rejected = send(office, "permission", inspector, "reject", permission.at("id"));
    assert(hasEvent(rejected, "permission.replied", inspector));
    assert(details(office, "requests", inspector).empty());
    const auto history = details(office, "messages", inspector);
    assert(history.back().at("content").front().at("text").get<string>().find("left the fixture log sealed") != string::npos);

    Training anotherShift(2);
    anotherShift.start();
    const auto granted = send(anotherShift, "permission", inspector, "once", permission.at("id"));
    assert(hasEvent(granted, "permission.replied", inspector));
    assert(details(anotherShift, "requests", inspector).empty());
    const auto settled = anotherShift.tick(12);
    assert(hasEvent(settled, "session.execution.succeeded", inspector));
    assert(hasEvent(settled, "session.synthetic", lighting));
    const auto supervisor = details(anotherShift, "messages", lighting);
    assert(std::any_of(supervisor.begin(), supervisor.end(), [](const Json &entry) {
        return entry.at("type") == "synthetic" &&
               entry.at("text").get<string>().find("Read the sealed fixture log") != string::npos;
    }));
}

void hiringAndCatalog() {
    Training office(3);
    office.start();
    const auto catalog = send(office, "catalog", {}, "/training/weather");
    assert(body(catalog, "agents").at("location").at("directory") == "/training/weather");
    assert(body(catalog, "models").at("data").front().at("id") == "anvil-3");
    send(office, "create", {}, "relative", {}, {}, {}, 400);
    send(office, "create", {}, "/training/foundry", {}, {}, "bogus", 400);
    send(office, "rename", lighting, "Stale", {}, {}, {}, 409, 0);
    assert(person(office, lighting).at("title") == "Night shift lighting");
    const auto empty = body(send(office, "create", {}, "/training/weather", "New desk"), "result").at("data");
    const string emptyID = empty.at("id");
    assert(details(office, "messages", emptyID).empty());
    const auto assigned = body(send(office, "rooms"), "rooms");
    for (const string mode : {"", "compare"}) {
        const auto refused = send(office, "fork", emptyID, {}, mode, {}, {}, 400);
        assert(refused.size() == 1 && body(refused, "result").at("message").get<string>().find("no messages") != string::npos);
        assert(body(send(office, "rooms"), "rooms") == assigned);
    }
    const auto rootResult = send(office, "create", {}, "/training/instrument-shop/", "Gauge 7", "Check the zero.", "test");
    const auto root = body(rootResult, "result").at("data");
    const string rootID = root.at("id");
    assert(rootResult.front().type == "result");
    assert(root.at("title") == "Gauge 7" && root.at("agent") == "test");
    assert(root.at("location").at("directory") == "/training/instrument-shop");
    assert(root.at("time").contains("busy"));
    assert(body(rootResult, "projects").size() >= 4);
    assert(hasEvent(rootResult, "session.created", rootID));
    assert(hasEvent(rootResult, "session.execution.started", rootID));
    assert(hasUserText(details(office, "messages", rootID), "Check the zero."));

    const auto childResult = send(office, "child", rootID, {}, "Bench check", "Check the full span.", "review");
    const auto child = body(childResult, "result").at("data");
    const string childID = child.at("id");
    assert(child.at("parentID") == rootID && child.at("projectID") == root.at("projectID"));
    assert(hasUserText(details(office, "messages", childID), "Check the full span."));
    assert(hasEvent(send(office, "agent", childID, "plan"), "session.agent.selected", childID));
    assert(hasEvent(send(office, "model", childID, "gauge/caliper-4"), "session.model.selected", childID));
    assert(person(office, childID).at("agent") == "plan");
    assert(person(office, childID).at("model").at("id") == "caliper-4");
    send(office, "model", childID, "gauge/absent", {}, {}, {}, 404);

    const auto forkResult = send(office, "fork", lighting, {}, "compare",
                                 person(office, lighting).at("location").at("directory"), "42");
    const auto fork = body(forkResult, "result").at("data");
    const string forkID = fork.at("id");
    assert(fork.at("fork").at("sessionID") == lighting);
    assert(!fork.contains("parentID") && !fork.at("time").contains("busy"));
    assert(hasEvent(forkResult, "session.forked", forkID));
    const auto original = details(office, "messages", lighting);
    auto inherited = details(office, "messages", forkID);
    assert(inherited.size() == original.size());
    const auto &boundary = fork.at("fork").at("boundary");
    assert(boundary.at("type") == "through" && boundary.at("messageID") == original.back().at("id"));
    for (size_t i = 0; i < original.size(); ++i) {
        assert(inherited[i].at("id") != original[i].at("id"));
        inherited[i]["id"] = original[i].at("id");
        assert(inherited[i] == original[i]);
    }
    assert(details(office, "diff", forkID) == details(office, "diff", lighting));
    const auto rooms = body(send(office, "rooms"), "rooms");
    assert(hasEvent(send(office, "rename", forkID, "New corridor study"), "session.renamed", forkID));
    assert(person(office, forkID).at("title") == "New corridor study");
    assert(hasEvent(send(office, "archive", forkID), "session.archived", forkID));
    assert(person(office, forkID).at("time").contains("archived"));
    assert(!hasEvent(send(office, "archive", forkID), "session.archived", forkID));
    send(office, "queue", forkID, "Review the old result.", {}, {}, {}, 409);
    assert(hasEvent(send(office, "restore", forkID), "session.unarchived", forkID));
    assert(!person(office, forkID).at("time").contains("archived"));
    assert(body(send(office, "rooms"), "rooms") == rooms);
    assert(body(send(office, "messages", forkID), "messages").at("data").is_array());
    send(office, "tower", forkID, {}, {}, {}, {}, 409);
    send(office, "inspect", "ses_missing", {}, {}, {}, {}, 404);
}

void compareForks() {
    Options options;
    options.training = true;
    options.scenario = "workday";
    Runtime runtime(options);
    const auto wait = [&](auto ready) {
        const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        do {
            auto view = runtime.view();
            if (ready(*view)) return view;
            std::this_thread::yield();
        } while (std::chrono::steady_clock::now() < limit);
        std::abort();
    };
    const auto command = [&](string verb, const string &id, string data = {}, string arg = {}) {
        const auto view = runtime.view();
        const auto &person = *view->find(id);
        auto action = Command::forPerson(verb, *view, person, data, arg);
        if (verb == "fork") action.option = "42";
        runtime.submit(std::move(action));
    };
    const auto copy = [&](const string &source) {
        const auto initial = runtime.view();
        command("fork", source, {}, "compare");
        Notice notice;
        const auto state = wait([&](const Snapshot &s) {
            while (runtime.notice(notice)) {
                assert(!notice.error && notice.visit.empty());
                if (!notice.fork.empty()) break;
            }
            return !notice.fork.empty() && s.find(notice.fork);
        });
        assert(notice.source == source && notice.epoch == state->epoch && notice.forkTag == "42");
        assert(state->preferred == initial->preferred && state->people.size() == initial->people.size() + 1);
        const auto &p = *state->find(notice.fork);
        assert(p.fork.source == source && !p.fork.boundary.empty() && !p.fork.before);
        assert(p.parent.empty() && !p.running && p.duty == Duty::Standby && p.inbox.empty());
        assert(p.answer && p.answer->prompt.empty() && p.answer->text.empty());
        assert(p.transcript == state->find(source)->transcript && !p.transcript.empty());
        return p.id;
    };

    const string source = "ses_training02";
    const auto initial = wait([](const Snapshot &s) { return s.online; });
    assert(initial->forks.empty() && initial->find(source)->duty == Duty::Testing);
    const auto left = copy(source);
    const auto right = copy(source);
    const auto pair = runtime.view();
    assert(pair->forks.at(source).size() == 2 && left != right);
    assert(pair->find(left)->title == pair->find(right)->title);
    assert(pair->find(left)->fork.boundary == pair->find(right)->fork.boundary);
    const string distance = "Estimate the stopping distance of a loaded cart.";
    const string brake = "Design a brake for Grumbo’s cart.";
    command("steer", left, distance);
    command("queue", right, brake);
    wait([&](const Snapshot &s) { return s.find(left)->running && s.find(right)->running; });
    command("inspect", left);
    command("inspect", right);
    command("usage", right);
    const auto working = wait([&](const Snapshot &s) { return s.find(right)->context.has_value(); });
    for (const auto &id : {left, right}) {
        const auto &p = *working->find(id);
        assert(p.answer->prompt == (id == left ? distance : brake) && p.answer->text.empty());
        assert(p.duty == Duty::Working && p.activity.empty());
    }
    runtime.advanceWorkday(9);
    const auto finished = wait([&](const Snapshot &s) { return !s.find(left)->running && !s.find(right)->running; });
    assert(finished->find(left)->answer->text.starts_with("Allow 1.5 m"));
    assert(finished->find(right)->answer->text.starts_with("Fit a spring-applied brake"));
    assert(finished->find(source)->running && finished->find(source)->transcript == initial->find(source)->transcript);
    command("inspect", left);
    command("inspect", right);
    const auto nested = copy(left);
    const auto inspected = runtime.view();
    assert(inspected->find(nested)->fork.boundary != inspected->find(left)->fork.boundary);
    assert(inspected->find(left)->answer->prompt == distance && inspected->find(right)->answer->prompt == brake);
    assert(inspected->find(left)->answer->text == finished->find(left)->answer->text);
    assert(inspected->find(right)->answer->text == finished->find(right)->answer->text);
    const string freeText = "Check the wheels for flat spots.";
    command("steer", nested, freeText);
    runtime.advanceWorkday(9);
    const auto last = wait([&](const Snapshot &s) {
        return !s.find(nested)->running && s.find(nested)->answer->prompt == freeText;
    });
    assert(last->find(nested)->answer->text.find(freeText) != string::npos);
    assert(last->find(left)->answer->prompt == distance && last->find(right)->answer->prompt == brake);
    command("steer", left, brake);
    const auto revised = wait([&](const Snapshot &s) { return s.find(left)->running; });
    assert(revised->find(left)->answer->prompt == brake && revised->find(left)->answer->text.empty());
    runtime.advanceWorkday(9);
    const auto done = wait([&](const Snapshot &s) { return !s.find(left)->running; });
    assert(done->find(left)->answer->text == done->find(right)->answer->text);
}

void clockPartitioning() {
    Training jump(0), steps(0);
    jump.start();
    steps.start();
    const auto oneTick = jump.tick(75);
    vector<Packet> smallTicks;
    for (int i = 0; i < 75; ++i) {
        auto packets = steps.tick(1);
        smallTicks.insert(smallTicks.end(), packets.begin(), packets.end());
    }
    assert(!oneTick.empty() && oneTick.size() == smallTicks.size());
    std::set<string> ids;
    for (size_t i = 0; i < oneTick.size(); ++i) {
        assert(oneTick[i].type == smallTicks[i].type && oneTick[i].id == smallTicks[i].id);
        assert(oneTick[i].data == smallTicks[i].data);
        if (oneTick[i].type == "event") {
            const auto entry = Json::parse(oneTick[i].data);
            assert(ids.insert(entry.at("id")).second);
        }
    }
}

} // namespace

int main() {
    inventory();
    inboxAndInterrupt();
    approvals();
    hiringAndCatalog();
    compareForks();
    clockPartitioning();
}
