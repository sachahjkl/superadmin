#include "menu.hpp"
#include "menus/drafts.hpp"
#include "menus/comparison.hpp"
#include "menus/ui.hpp"

#include <cassert>
#include <chrono>

namespace {

using namespace office;
using namespace office::menus;
using namespace std::chrono_literals;

void menuNotices() {
    std::deque<Toast> notices;
    assert(!menuNotice(notices, 0));
    notices.push_back({"Action failed", 5, true});
    notices.push_back({"Action outcome unknown", 6, true});
    notices.push_back({"Office ready", 4, false});
    assert(menuNotice(notices, 3) == &notices[1]);
    assert(menuNotice(notices, 5) == &notices[1]);
    assert(!menuNotice(notices, 7));
    notices.push_back({"New request", 10, false});
    notices.push_back({"Note ready", 11, false});
    assert(menuNotice(notices, 8) == &notices.back());
}

void pixelBounds() {
    for (float scale : {.375f, .5f, .875f, 1.f, 1.5f, 2.f, 3.f}) {
        const float x = 20.25f, y = 18.75f;
        const Rect header = pixels({x, y, 746 * scale, 27 * scale});
        const Rect list = pixels({x, y + 27 * scale, 746 * scale, 336 * scale});
        assert(header.y + header.height == list.y);
        assert(header.x == list.x && header.width == list.width);
        assert(list.x + list.width == std::round(x + 746 * scale));
        const Rect face = inset(list, 1);
        assert(face.x == list.x + 1 && face.y == list.y + 1);
        assert(face.width == list.width - 2 && face.height == list.height - 2);
    }
}

void audioMixer() {
    constexpr Settings defaults;
    static_assert(defaults.effectsVolume == 1 && defaults.ambienceVolume == 1 &&
                  defaults.radioVolume == 1 && defaults.alertVolume == 1);
    Settings settings;
    settings.volume = 0;
    settings.effectsVolume = .2f;
    settings.ambienceVolume = .4f;
    settings.radioVolume = .6f;
    settings.alertVolume = .8f;
    settings.resetMix();
    assert(settings.volume == 0);
    assert(settings.effectsVolume == 1 && settings.ambienceVolume == 1);
    assert(settings.radioVolume == 1 && settings.alertVolume == 1);

    Menu menu;
    menu.open(Page::Settings, {}, {});
    for (auto layout : {Settings::Layout::Touch, Settings::Layout::Desktop}) {
        menu.showAudioSettings(layout);
        assert(menu.page() == Page::Settings);
    }
}

void layoutSwitch() {
    using Layout = Settings::Layout;
    constexpr Settings defaults;
    static_assert(defaults.layout == Layout::Auto);
#if defined(__ANDROID__)
    static_assert(defaults.touchLayout());
#else
    static_assert(!defaults.touchLayout());
#endif

    Settings settings;
    settings.layout = Layout::Desktop;
    assert(!settings.touchLayout());
    PressGate presses;
    Touch touch;
    touch.update(0, -1, 0, 0);
    touch.update(1, 4, 25, 30);
    assert(touch.started && presses.accept(true));

    settings.layout = Layout::Touch;
    presses.cancel();
    touch.cancel();
    assert(settings.touchLayout());
    assert(!presses.accept(true));
    touch.update(1, 4, 30, 55);
    assert(!touch.started && !touch.dragged);
    touch.update(0, -1, 0, 0);
    assert(!touch.tapped && presses.accept(false));
    touch.update(1, 5, 25, 30);
    touch.update(0, -1, 0, 0);
    assert(touch.tapped && presses.accept(true));
}

void editUtf8() {
    Edit edit;
    edit.set("Aé中🙂Z");
    edit.move(previousCodepoint(edit.text, edit.cursor), false);
    edit.erase(true);
    assert(edit.text == "Aé中Z");
    edit.move(previousCodepoint(edit.text, edit.cursor), true);
    edit.insert("🧰", true);
    assert(edit.text == "Aé🧰Z");
    edit.erase(false);
    assert(edit.text == "Aé🧰");

    edit.set({});
    edit.insert("é中🙂", true, 5);
    assert(edit.text == "é中");
    edit.insert("\r\nβ\tγ", true);
    assert(edit.text == "é中\nβ\tγ");
    edit.set({});
    edit.insert("A\r\nB\tC\nD", false);
    assert(edit.text == "A B C D");
    edit.set({});
    edit.insert("\xf0\x80\x80\x80" "safe\xed\xa0\x80", true);
    assert(edit.text == "safe");
}

void wrapDocuments() {
    const string text = "éééééé\nαβ γδ\n";
    const auto rows = lines(text, 4);
    assert(rows.size() == 5);
    assert(text.substr(rows.front().begin, rows.front().end) == "éééé");
    assert(text.substr(rows[2].begin, rows[2].end - rows[2].begin) == "αβ ");
    assert(rows.back().begin == text.size());
    assert(rowAt(rows, 8) == 1);
    assert(visibleText("a\tb\r\x1b") == "a    b\\x0D\\x1B");
    assert(visibleText("\xe2\x80\xae" "test") == "[bidi control]test");
}

void touchLifts() {
    Touch touch;
    touch.update(1, 4, 25, 30);
    touch.update(0, -1, 0, 0);
    assert(!touch.tapped);

    touch.update(1, 5, 25, 30);
    assert(touch.started);
    touch.update(1, 5, 27, 33);
    touch.update(0, -1, 0, 0);
    assert(touch.tapped && touch.x == 27 && touch.y == 33);
    touch.update(0, -1, 0, 0);
    assert(!touch.tapped);

    touch.update(1, 6, 25, 120);
    touch.update(1, 6, 25, 60);
    assert(touch.dragged && touch.steps(42) == 1);
    touch.update(1, 6, 25, 35);
    assert(touch.steps(42) == 1);
    touch.update(0, -1, 0, 0);
    assert(!touch.tapped);

    touch.update(1, 7, 25, 30);
    touch.update(2, -1, 0, 0);
    touch.update(1, 7, 25, 30);
    touch.update(0, -1, 0, 0);
    assert(!touch.tapped);

    touch.update(1, 9, 25, 30);
    touch.cancel();
    touch.update(0, -1, 0, 0);
    assert(!touch.tapped);

    touch.update(1, 10, 25, 30);
    touch.update(1, 11, 25, 30);
    touch.update(0, -1, 0, 0);
    assert(!touch.tapped);
}

void equipmentSelection() {
    EquipmentGrid grid;
    Focus focus;
    const int tools = int(Tool::Count);
    // The touch preview has room for three lines at the minimum font size.
    for (string_view text : EquipmentGrid::descriptions) {
        assert(!text.empty());
        assert(lines(text, 19).size() <= 3);
    }
    for (int i = 0; i < tools; ++i) focus.current.push_back(EquipmentGrid{i}.id(false));
    focus.end();
    focus.start(true, false);
    assert(focus.id == "tool.0");
    focus.start(true, true);
    assert(focus.id == "tool.12");
    grid.move(-1, tools);
    assert(grid.selected == 0);
    static_assert(EquipmentGrid::toolColumns * 2 == int(Tool::Count) + 1);
    static_assert(EquipmentGrid::touchColumns * 3 == int(Tool::Count) + 2);
    grid.move(EquipmentGrid::toolColumns, tools);
    assert(grid.selected == int(Tool::Shotgun));
    grid.move(EquipmentGrid::toolColumns, tools);
    assert(grid.selected == int(Tool::Extinguisher));
    assert(focus.activate(grid.id(false), false, true));

    // A mouse click selects the card. Only the matching control can accept Enter.
    assert(focus.activate("prop.1", true, false));
    assert(!focus.activate("apply.prop.1", false, true));
    assert(!focus.activate("prop.0", false, true));
    assert(focus.activate("prop.1", false, true));
    assert(!focus.activate("", false, true));

    constexpr int count = 23;
    grid = {};
    grid.page(1, count);
    assert(grid.first() == 8 && grid.id(true) == "prop.8");
    Touch touch;
    touch.update(0, -1, 0, 0);
    touch.update(1, 1, 100, 370);
    assert(!touch.target(grid.id(true)));
    touch.update(1, 1, 100, 175);
    grid.page(touch.steps(180), count);
    assert(grid.first() == 16 && grid.selected == 16);
    touch.update(0, -1, 0, 0);
    assert(!touch.target(grid.id(true)));
    grid.move(7, count);
    grid.page(1, count);
    assert(grid.id(true) == "prop.22");

    // A page change during a tap invalidates the original Place button.
    touch.update(1, 2, 900, 535);
    assert(!touch.target("apply." + grid.id(true)));
    grid.page(-1, count);
    touch.update(0, -1, 0, 0);
    assert(!touch.target("apply." + grid.id(true)));
    touch.update(1, 3, 900, 535);
    assert(!touch.target("apply." + grid.id(true)));
    touch.update(0, -1, 0, 0);
    assert(touch.target("apply.prop.8"));
}

void conversationRows() {
    Projection projection;
    conversation(projection, "Earlier text\n\nYou: Change this\n\nKeep this line\n\nAssistant: Done.", 80);
    assert((projection.roles == vector<Role>{Role::Body, Role::Gap, Role::You, Role::Body, Role::Body, Role::Body,
                                            Role::Gap, Role::Employee, Role::Body}));
    assert((projection.document == vector<string>{"Earlier text", "", "", "Change this", "", "Keep this line",
                                                  "", "", "Done."}));
    Projection wrapped;
    conversation(wrapped, "Tool: Inspect\n\nNote: aé中β🙂γ", 4);
    assert((wrapped.roles == vector<Role>{Role::Tool, Role::Body, Role::Body, Role::Gap, Role::Note, Role::Body, Role::Body}));
    assert(wrapped.document[5] == "aé中β" && wrapped.document[6] == "🙂γ");
    Projection report;
    conversation(report, "Subagent: Exit signs passed.\n\nNote: Send the plan.", 80);
    assert((report.roles == vector<Role>{Role::Subagent, Role::Body, Role::Gap, Role::Note, Role::Body}));
    assert(report.document[1] == "Exit signs passed." && report.document[4] == "Send the plan.");
}

void values() {
    Field field;
    field.type = "integer";
    field.minimum = 19;
    field.maximum = 21;
    assert(forms::validateValue(field, 19).empty());
    assert(!forms::validateValue(field, 18).empty());
    assert(!forms::validateValue(field, 19.5).empty());
    assert(!forms::validateValue(field, 22).empty());
    field.type = "number";
    assert(forms::validateValue(field, 19.5).empty());
    assert(!forms::validateValue(field, "NaN").empty());
    field.type = "boolean";
    assert(forms::validateValue(field, false).empty());
    assert(!forms::validateValue(field, "false").empty());
    field.type = "string";
    field.hasChoices = true;
    field.choices = {{"35", "Quiet shift", {}}, {"50", "Stock check", {}}};
    assert(!forms::validateValue(field, "70").empty());
    assert(forms::validateValue(field, "50").empty());
    field.custom = true;
    assert(forms::validateValue(field, "70").empty());
    field.minLength = field.maxLength = 2;
    assert(forms::validateValue(field, "🙂").empty());
    assert(forms::validateValue(field, "é").empty());
    assert(!forms::validateValue(field, "é").empty());
    assert(!forms::validateValue(field, "🙂a").empty());
    assert(!forms::concealed(field));
    field.key = "api_key";
    assert(forms::concealed(field));
    assert(absoluteDirectory("/new department"));
    assert(!absoluteDirectory("relative/path"));
    assert(!absoluteDirectory("/with\nnewline"));
}

void numericDrafts() {
    Request request;
    Field field;
    field.key = "count";
    field.type = "number";
    request.fields.push_back(field);
    FormDraft draft;
    draft.start(request);
    auto check = [&](const char *text) {
        draft.fields.front().edit.set(text);
        draft.fields.front().supplied = true;
        draft.validate(request);
        return draft.check.problem.empty();
    };
    assert(check("+.75") && draft.check.answer.at("count") == .75);
    assert(check("-1.25e+2") && draft.check.answer.at("count") == -125);
    assert(check("0") && check("-0.00e3"));
    for (const char *text : {"", " ", " 3", "7 ", "3.5x", "1,5", "1e", "0x12", "+-3", "inf", "NaN", "1e999", "1e-999"}) {
        assert(!check(text));
        assert(draft.check.answer.empty());
    }
}

void visibleAnswers() {
    Field gate, hidden, following, selected, matches;
    gate.key = "gate";
    gate.type = "boolean";
    gate.required = true;
    hidden.key = "hidden-when-off";
    hidden.type = "integer";
    hidden.conditions = {{"gate", "eq", true}};
    following.key = "later";
    following.type = "string";
    following.required = true;
    following.conditions = {{"hidden-when-off", "neq", FormNumber{1}}};
    selected.key = "selected";
    selected.type = "multiselect";
    selected.custom = true;
    selected.minItems = 1;
    selected.maxItems = 2;
    assert(forms::constraints(selected) == "Minimum selections: 1\nMaximum selections: 2");
    matches.key = "matches";
    matches.type = "boolean";
    matches.conditions = {{"selected", "eq", string("a")}, {"selected", "neq", string("b")}};
    const vector<Field> schema{gate, hidden, following, selected, matches};
    assert(forms::schemaProblem(schema).empty());
    const Json input{{"gate", false}, {"hidden-when-off", 2}, {"later", "concealed"},
                     {"selected", Json::array({"a"})}, {"matches", false}};
    const auto normal = forms::evaluate(schema, input);
    assert((normal.visible == vector<bool>{true, false, false, true, true}));
    assert(normal.problem.empty() && normal.answer.size() == 3 && !normal.answer.contains("later"));
    assert(!forms::evaluate(schema, input, true).problem.empty());
    assert(!forms::matches({"value", "eq", true}, Json{{"value", "true"}}));
    assert(!forms::matches({"value", "eq", FormNumber{2}}, Json{{"value", "2"}}));
    assert(!forms::matches({"value", "neq", false}, Json::object()));
    assert(!forms::validateValue(selected, Json::array()).empty());
    assert(!forms::validateValue(selected, Json::array({"a", "b", "c"})).empty());
    assert(!forms::schemaProblem({following, gate, hidden}).empty());
}

void formatsAndURLs() {
    assert(forms::email("person@example.org") && !forms::email("person@example"));
    assert(forms::date("2028-02-29") && !forms::date("2026-02-29"));
    assert(forms::dateTime("2026-12-28T15:07:45.123Z"));
    assert(forms::dateTime("2026-12-28T15:07+05:30") && !forms::dateTime("2026-12-28T25:13Z"));
    assert(forms::uri("urn:example:test") && !forms::uri("relative"));
    assert(forms::httpURL("HTTPS://example.org:443/path/%E2%9C%93?view=full#details"));
    assert(forms::httpURL("http://[2001:db8::1]:8080/") && !forms::httpURL("https://[:::1]/"));
    assert(!forms::httpURL("javascript:alert(1)") && !forms::httpURL("https://example.org:65536"));
    assert(!forms::httpURL("https://name:secret@example.org") && !forms::httpURL("https://example.org/a b"));
    assert(!forms::httpURL("https://example.org/%zz") && !forms::httpURL("https://example.org/?access%5ftoken=secret"));
    assert(forms::visibleURL("https://example.org/a b") == "https://example.org/a\\x20b");
    Field field;
    field.type = "external";
    field.url = "https://example.org/review";
    assert(forms::validateValue(field, true).empty());
    assert(!forms::validateValue(field, false).empty());
    assert(!forms::validateValue(field, nullptr).empty());
}

std::shared_ptr<Snapshot> fixture() {
    auto state = std::make_shared<Snapshot>();
    state->serverKey = "fixture";
    state->epoch = 5;
    state->online = true;

    Person north;
    north.id = "north";
    north.root = north.id;
    north.slot = 3;
    north.title = "Elevator survey";
    north.projectID = "facilities";
    north.project = "Facilities";
    north.address = "Floor 1 / Suite 4";
    north.directory = "/sites/facilities";
    north.run = 7;
    north.duty = Duty::Permission;
    north.requests = {{"permission-1", "Run tool", "Read fixture record\nReview its complete command.", true, {}}};
    Field external;
    external.key = "review";
    external.type = "external";
    external.url = "https://example.org/check/a-long-path-without-spaces?scope=review#details";
    north.requests.push_back({"frm_external", "Review", "", false, {external}, 7});

    Person old;
    old.id = "child";
    old.root = old.parent = north.id;
    old.slot = north.slot;
    old.projectID = north.projectID;
    old.project = north.project;
    old.title = "Lift humidity";
    old.duty = Duty::Failed;

    Person south;
    south.id = "south";
    south.root = south.id;
    south.slot = 6;
    south.title = "Lighting repair";
    south.project = "Leasing";
    south.projectID = "leasing";
    south.directory = "/sites/leasing";

    state->people = {north, old, south};
    state->byId = {{"north", 0}, {"child", 1}, {"south", 2}};
    state->order = {"north", "south"};
    state->attention = {"north"};
    state->standby = {"south"};
    state->history = {"child"};
    state->projects = {{"/sites/empty", "New department"}};
    state->models = {{"provider/model", "Fixture model"}};
    state->modelsDirectory = "/sites/facilities";
    return state;
}

void inspectorTitles() {
    auto state = fixture();
    auto &person = state->people.front();
    InspectorDrafts drafts;
    drafts.bind(*state, person);
    const auto rename = [&](string value) {
        person.title = std::move(value);
        ++state->revision;
        drafts.reconcile(*state);
    };

    rename("Replace a desk lamp");
    assert(drafts.title.text == person.title);
    drafts.title.set("Check the orange lamp");
    rename("Check the orange lamp");
    assert(drafts.title.text == person.title);
    rename("Refit the north wall lights");
    assert(drafts.title.text == person.title);

    drafts.title.set("Local work in progress");
    rename("Another client renamed this session");
    drafts.bind(*state, person);
    assert(drafts.title.text == "Local work in progress");
    drafts.title.set(person.title);
    rename("Follow the server again");
    assert(drafts.title.text == person.title);

    drafts.editorTitle = drafts.title.text;
    rename("First external edit");
    rename("Second external edit");
    drafts.title.set(*drafts.editorTitle);
    drafts.finishTitleEdit();
    assert(drafts.title.text == person.title && !drafts.editorTitle);

    drafts.editorTitle = drafts.title.text;
    rename("Third external edit");
    drafts.title.set("Edited on the phone");
    drafts.finishTitleEdit();
    assert(drafts.title.text == "Edited on the phone");
    drafts.title.set("A newer local edit");
    rename("Edited on the phone");
    assert(drafts.title.text == "A newer local edit");
}

void inspectorDrafts() {
    auto state = fixture();
    auto &person = state->people.front();
    Field input;
    input.type = "string";
    input.key = "note";
    person.requests.push_back({"frm_note", "Note", "", false, {input}, 8});
    auto &note = person.requests.back();
    InspectorDrafts drafts;
    drafts.bind(*state, person);
    drafts.prompt.set("Keep this prompt");
    drafts.title.set("New title");
    drafts.select(note);
    drafts.form.fields.front().edit.set("Unsaved answer");
    drafts.form.fields.front().supplied = true;
    const auto editor = fieldPrefix(note, 0) + "value";
    assert(editor != fieldPrefix(note, 1) + "value");
    assert(editor != fieldPrefix(person.requests[1], 0) + "value");

    drafts.select(person.requests[1]);
    drafts.form.fields.front().acknowledged = true;
    drafts.select(person.requests.front());
    assert(drafts.form.fields.empty());
    drafts.select(note);
    assert(drafts.form.fields.front().edit.text == "Unsaved answer");
    drafts.form.validate(note);
    assert(drafts.form.check.answer.at("note") == "Unsaved answer");

    // A child operation has its own title and task. Back binds the same inspector again.
    drafts.bind(*state, person);
    assert(drafts.prompt.text == "Keep this prompt" && drafts.title.text == "New title");
    assert(drafts.requestID == note.id && drafts.form.fields.front().supplied);
    ++person.run;
    drafts.bind(*state, person);
    assert(!drafts.owner.validate(*state));
    assert(drafts.prompt.text == "Keep this prompt");

    ++state->revision;
    ++note.formVersion;
    assert(drafts.reconcile(*state));
    assert(drafts.form.fields.empty() && editor != fieldPrefix(note, 0) + "value");
    drafts.select(note);
    assert(drafts.form.fields.front().edit.text.empty());
    drafts.select(person.requests[1]);
    assert(drafts.form.fields.front().acknowledged);
    person.requests.pop_back();
    ++state->revision;
    drafts.reconcile(*state);
    assert(drafts.saved.empty());
    person.requests.pop_back();
    ++state->revision;
    assert(drafts.reconcile(*state) && drafts.form.fields.empty());

    for (size_t i = 0; i < InspectorDrafts::limit + 3; ++i) {
        person.requests.push_back({"frm_" + std::to_string(i), "Task", "", false, {input}, 20 + i});
        drafts.select(person.requests.back());
        assert(drafts.saved.size() < InspectorDrafts::limit);
    }
    ++state->epoch;
    assert(drafts.reconcile(*state));
    assert(drafts.saved.empty() && drafts.form.fields.empty() && drafts.prompt.text.empty() && drafts.title.text.empty());
    drafts.bind(*state, person);
    drafts.prompt.set("Only north");
    drafts.bind(*state, state->people.back());
    assert(drafts.prompt.text.empty());
    drafts.prompt.set("Only south");
    state->online = false;
    assert(drafts.reconcile(*state) && drafts.prompt.text.empty());
}

void noteConnection() {
    auto state = fixture();
    const auto binding = Binding::capture(*state, state->people.front());
    Edit note;
    note.set("First note");
    state->online = false;
    assert(!binding.takeNote(*state, note) && note.text.empty());
    state->online = true;
    note.set("Second note");
    ++state->epoch;
    assert(!binding.takeNote(*state, note) && note.text.empty());
    const auto current = Binding::capture(*state, state->people.front());
    note.set("New note");
    assert(current.takeNote(*state, note) == "New note");
    assert(!current.takeNote(*state, note));
}

void boundTarget() {
    auto state = fixture();
    const auto captured = Binding::capture(*state, state->people.front());
    assert(captured.validate(*state) == &state->people.front());
    auto action = Command::forPerson("permission", *state, *captured.validate(*state), "once", "permission-1");
    assert(action.id == "north" && action.epoch == 5 && action.run == 7 && action.arg == "permission-1");
    state->people.front().run++;
    assert(!captured.validate(*state));
    state->people.front().run--;
    state->online = false;
    assert(!captured.validate(*state));
    state->online = true;
    ++state->epoch;
    assert(!captured.connection(*state));
    --state->epoch;
    state->serverKey = "another";
    assert(!captured.validate(*state));
}

std::shared_ptr<const Projection> run(Worker &worker, const Query &query) {
    worker.submit(query);
    const auto deadline = std::chrono::steady_clock::now() + 2s;
    while (std::chrono::steady_clock::now() < deadline) {
        const auto result = worker.result();
        if (result && result->query == query) return result;
        std::this_thread::yield();
    }
    assert(false && "Menu worker did not publish the requested view.");
    return {};
}

void compareForks() {
    auto state=fixture();
    auto &s=*state;
    for (const string id:{"a","b","c","d"}) {
        s.byId[id]=s.people.size();
        auto &p=s.people.emplace_back();
        p.id=id;
        p.title="Survey (fork #1)";
        p.directory="/sites/facilities";
        p.fork.source="north";
        p.fork.position=s.forks["north"].size();
        p.answer=std::make_shared<Answer>("Task "+id,"Reply "+id);
        s.forks["north"].push_back(id);
    }
    Comparison panel;
    panel.choose(s,"north","c");
    assert(panel.view.ids[0]=="c" && panel.view.ids[1]=="a");
    assert(panel.alternatives(s));
    auto example=*panel.view.member(s,0);
    example.inbox.push_back({"fork_notice","Fork notice"});
    assert(string_view(replyState(example))=="Answered");
    example.queuedInstruction=true;
    assert(string_view(replyState(example))=="Queued");
    panel.picking=0;
    assert(!panel.pick(s,"a") && !panel.pick(s,"north"));
    Touch tap;
    tap.update(0,-1,0,0);
    tap.update(1,2,200,300);
    assert(!tap.target("fork.pick.A.b"));
    std::ranges::reverse(s.forks["north"]);
    for (size_t i=0;i<4;++i) s.people[s.byId.at(s.forks.at("north")[i])].fork.position=i;
    tap.update(0,-1,0,0);
    assert(!tap.target("fork.pick.A.d"));
    auto archived=s;
    archived.people[archived.byId.at("b")].archived=true;
    assert(!panel.pick(archived,"b") && panel.view.ids[0]=="c");
    assert(panel.pick(s,"d") && panel.view.ids[0]=="d" && panel.idle());
    panel.picking=0;
    assert(panel.pick(s,"c") && panel.view.ids[0]=="c");
    assert(panel.read(s,0)->id=="c" && !panel.read(s,0));
    assert(panel.read(s,1)->id=="a" && !panel.read(s,1));
    panel.reload(s);
    auto readA=panel.read(s,0),readB=panel.read(s,1);
    assert(readA && readB && readA->type=="messages" && readB->type=="messages");
    assert(readA->arg=="compare" && readA->option=="A" && readB->arg=="compare" && readB->option=="B");
    assert(!panel.create(s));
    assert(panel.ask(s,1) && !panel.write(s,0));
    auto command=panel.create(s);
    assert(command && command->type=="fork" && command->arg=="compare");
    assert(command->id=="north" && command->run==7 && !command->option.empty());
    assert(command->extra==s.find("north")->directory);
    assert(!panel.ask(s,0) && !panel.create(s));
    Notice done{"Session ready",{},false,{},"b","north",s.epoch,"wrong"};
    assert(!panel.confirm(s,done) && panel.creating==1);
    done.forkTag=command->option;
    done.epoch++;
    assert(!panel.confirm(s,done) && panel.creating==1);
    done.epoch--;
    assert(panel.confirm(s,done) && panel.idle());
    assert(panel.view.ids[0]=="c" && panel.view.ids[1]=="b");
    assert(!panel.confirm(s,done));
    assert(panel.ask(s,0));
    command=panel.create(s);
    assert(!panel.confirm(s,done));
    done.forkTag=command->option;
    done.error=true;
    assert(!panel.confirm(s,done) && panel.idle() && panel.view.ids[0]=="c");

    assert(panel.write(s,0) && !panel.write(s,1) && !panel.ask(s,1));
    assert(!panel.submit(s));
    panel.details=true;
    panel.columns[0].draft.set("First approach");
    auto moved=s;
    moved.people[moved.byId.at("c")].directory="/other/worktree";
    assert(!panel.editable(moved) && !panel.submit(moved));
    assert(!Dictation::valid(panel.columns[0].binding,true,moved));
    auto &copy=s.people[s.byId.at("c")];
    copy.run++;
    assert(!panel.editable(s) && !panel.submit(s));
    panel.closeEditor();
    assert(!panel.details && panel.columns[0].draft.text.empty());
    for (int side:{0,1}) {
        assert(panel.write(s,side));
        panel.columns[side].draft.set(side ? "Other task" : "First approach");
        command=panel.submit(s);
        assert(command && command->type=="queue" && command->id==(side ? "b" : "c"));
        assert(command->data==(side ? "Other task" : "First approach") && command->epoch==s.epoch);
        assert(command->extra=="/sites/facilities");
        assert(!panel.submit(s) && panel.idle());
    }
    assert(panel.write(s,0));
    panel.columns[0].draft.set("Never send");
    auto stale=s;
    ++stale.epoch;
    assert(!panel.submit(stale) && !panel.connected(stale));
    stale=s;
    stale.serverKey="other";
    assert(!panel.submit(stale));
    stale=s;
    stale.people[stale.byId.at("c")].archived=true;
    assert(!panel.submit(stale));
    stale=s;
    stale.people[stale.byId.at("c")].fork.source="south";
    assert(!panel.submit(stale) && !panel.view.member(stale,0));

    Query query;
    query.state=state;
    query.id=panel.view.source;
    query.compared=panel.view.ids;
    query.columns=72;
    Worker worker;
    auto reply=run(worker,query);
    for (int i=0;i<2;++i) {
        const auto &rows=reply->replies[i].rows;
        assert(rows.size()==4 && rows[0].role==Role::You && rows[2].role==Role::Employee);
        assert(rows[1].role==Role::Body && rows[1].value==(i ? "Task b" : "Task c"));
        assert(rows[3].role==Role::Body && rows[3].value==(i ? "Reply b" : "Reply c"));
    }
    auto wrapped=std::make_shared<Snapshot>(*state);
    wrapped->people[wrapped->byId.at("c")].answer=std::make_shared<Answer>("Cart\nDistance","Stopping");
    query.state=wrapped;
    auto aligned=run(worker,query);
    assert(aligned->replies[0].rows[3].role==Role::Employee && aligned->replies[1].rows[2].role==Role::Gap &&
           aligned->replies[1].rows[3].role==Role::Employee);
    auto longText=std::make_shared<Snapshot>(*state);
    longText->people[longText->byId.at("c")].answer=std::make_shared<Answer>(string(2000,'x'),"Long task");
    query.state=longText;
    auto independent=run(worker,query);
    assert(independent->replies[0].rows.size()>20 && independent->replies[1].rows[2].role==Role::Employee);
    query.state=std::make_shared<Snapshot>(stale);
    assert(run(worker,query)->replies[0].rows.empty());

    auto destination=std::make_shared<Snapshot>(*state);
    auto &target=destination->people[destination->byId.at("c")];
    target.title="Frein du chariot de Grumbo";
    target.directory="/équipe " + string(500,'x') + "/département/mécanique/essais";
    Query details;
    details.state=destination;
    details.id=target.id;
    details.columns=13;
    details.document=Document::Destination;
    const auto review=run(worker,details);
    assert(review->documentFound && review->document.size()==review->roles.size());
    string title,path;
    int sections=0;
    for (size_t i=0;i<review->document.size();++i) {
        if (review->roles[i]==Role::Heading) { ++sections; continue; }
        assert(review->roles[i]==Role::Body);
        (sections==1 ? title : path)+=review->document[i];
    }
    assert(sections==2 && title==target.title && path==target.directory);
    assert(review->document[1]=="Frein du ");
    panel.clear();
    assert(!panel.connected(s) && !panel.submit(s));
    panel.choose(s,"north");
    assert(panel.ask(s,0));
    ++s.people[s.byId.at("north")].run;
    assert(!panel.create(s));
    panel.closeEditor();
    panel.reload(s);
    assert(panel.ask(s,0) && panel.create(s));
    panel.clear();
    assert(!panel.confirm(s,done));
}

void workerProjection() {
    Worker worker;
    auto state = fixture();
    Query query;
    query.state = state;
    query.board = true;
    query.search = "FACILITIES lift";
    query.list = List::Folders;
    query.listSearch = "empty";
    auto reply = run(worker, query);
    assert(reply->filters[size_t(Filter::All)].ids == vector<string>{"child"});
    assert(reply->filters[size_t(Filter::Attention)].ids.empty());
    assert(reply->filters[size_t(Filter::History)].positions.at("child") == 0);
    const auto floor = reply->index->floors.at({"facilities", 0});
    assert(floor[3] == "north" && floor[2].empty());
    assert(reply->items.size() == 1 && reply->items.front().id == "/sites/empty");

    query.search = {};
    reply = run(worker, query);
    assert((reply->filters[size_t(Filter::All)].ids == vector<string>{"north", "south", "child"}));
    assert(reply->filters[size_t(Filter::Attention)].ids == vector<string>{"north"});
    auto changed = std::make_shared<Snapshot>(*state);
    changed->order = {"south", "north"};
    changed->attention.clear();
    changed->working = {"north"};
    query.state = changed;
    reply = run(worker, query);
    const auto &active = reply->filters[size_t(Filter::All)];
    assert(active.ids[active.positions.at("north")] == "north");
    assert(reply->filters[size_t(Filter::Running)].ids == vector<string>{"north"});

    query.board = false;
    query.list = List::Models;
    query.listSearch = "model";
    query.catalogDirectory = "/sites/leasing";
    reply = run(worker, query);
    assert(!reply->catalogReady && reply->items.empty());
    query.catalogDirectory = "/sites/facilities";
    reply = run(worker, query);
    assert(reply->catalogReady && reply->items.size() == 1);

    query.list = List::None;
    query.document = Document::Request;
    query.columns = 19;
    query.request = "permission-1";
    query.id = "north";
    reply = run(worker, query);
    assert(reply->documentFound);
    assert(reply->document.size() > 2);
    assert(reply->document.front().starts_with("Request:"));
    const uint64_t serial = reply->documentSerial;
    auto updated = std::make_shared<Snapshot>(*changed);
    updated->people.front().requests.front().detail = "Use the updated fixture instead.";
    query.state = updated;
    reply = run(worker, query);
    assert(reply->documentSerial > serial);
    auto revised = std::make_shared<Snapshot>(*updated);
    revised->people.front().requests.front().formVersion = 9;
    query.state = revised;
    assert(!run(worker, query)->documentFound);
    query.formVersion = 9;
    assert(run(worker, query)->documentSerial > reply->documentSerial);
    query.id = "south";
    reply = run(worker, query);
    assert(!reply->documentFound && reply->document.empty());

    query.id = "north";
    query.document = Document::FormField;
    query.request = "frm_external";
    query.formVersion = 7;
    reply = run(worker, query);
    string url;
    for (const auto &line : reply->document) url += line;
    assert(reply->copyableURL && url == updated->people.front().requests.back().fields.front().url);
    query.formVersion = 8;
    assert(!run(worker, query)->documentFound);
}

} // namespace

int main() {
    menuNotices();
    pixelBounds();
    layoutSwitch();
    audioMixer();
    editUtf8();
    wrapDocuments();
    touchLifts();
    equipmentSelection();
    conversationRows();
    values();
    numericDrafts();
    visibleAnswers();
    formatsAndURLs();
    boundTarget();
    noteConnection();
    inspectorTitles();
    inspectorDrafts();
    workerProjection();
    compareForks();
}
