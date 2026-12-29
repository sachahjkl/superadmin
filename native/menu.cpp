#include "menu.hpp"
#include "menus/drafts.hpp"
#include "menus/comparison.hpp"
#include "menus/ui.hpp"

namespace office {
namespace {

using namespace menus;

constexpr std::array<const char *, 5> filterNames{"All", "Needs you", "Running", "Standby", "History"};
constexpr std::array<const char *, 5> inspectorTabs{"Conversation", "Changes", "Requests", "Inbox", "Session"};

enum class Pane { Replies, Diff, Requests, Inbox, Session };

enum class Confirm { None, Interrupt, Archive };

const char *name(Page page) {
    switch (page) {
        case Page::Dispatch: return "Dispatch";
        case Page::Inspect: return "Session inspector";
        case Page::Spawn: return "Hire and place";
        case Page::Note: return "Prepare a note";
        case Page::Queue: return "Queue a task";
        case Page::Coffee: return "Steer a session";
        case Page::Tools: return "Equipment";
        case Page::ChooseDoor: return "Set door destination";
        case Page::Copy: return "Copy a session";
        case Page::Forks: return "Compare forks";
        case Page::ChooseSource: return "Choose a source session";
        case Page::Help: return "Office controls";
        case Page::Settings: return "Settings";
        case Page::Closed: return "";
    }
    return "";
}

Icon pageIcon(Page page) {
    switch (page) {
        case Page::Dispatch: return Icon::Dispatch;
        case Page::Inspect: return Icon::Chat;
        case Page::Spawn: return Icon::Hire;
        case Page::Note: return Icon::Note;
        case Page::Queue: return Icon::Inbox;
        case Page::Coffee: return Icon::Deliver;
        case Page::Tools: return Icon::Tools;
        case Page::ChooseDoor: return Icon::DoorTarget;
        case Page::Copy: case Page::Forks: case Page::ChooseSource: return Icon::Folder;
        case Page::Help: return Icon::Help;
        case Page::Settings: return Icon::Settings;
        case Page::Closed: return Icon::Count;
    }
    return Icon::Count;
}

string personName(const Person &person) {
    return person.title.empty() ? (person.name.empty() ? person.id : person.name) : person.title;
}

string ticket(size_t number) {
    return number < 10 ? "0" + std::to_string(number) : std::to_string(number);
}

string cost(double value) {
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "$%.4f", value);
    return buffer;
}

bool sameConnection(const Snapshot &left, const Snapshot &right) {
    return left.epoch == right.epoch && left.serverKey == right.serverKey;
}

string padPerson(const Person *person) {
    if (!person) return {};
    return person->id + '\0' + person->directory + '\0' + std::to_string(person->run);
}

string padRequest(const Request &request) {
    return request.id + '\0' + std::to_string(request.formVersion);
}

bool accepted(const Projection &result, const Query &wanted) {
    const auto &actual = result.query;
    if (!wanted.state || !actual.state || !sameConnection(*actual.state, *wanted.state)) return false;
    if (wanted.document == Document::Destination) {
        const auto *shown = actual.state->find(actual.id), *target = wanted.state->find(wanted.id);
        if (!shown || !target || shown->directory != target->directory || shown->title != target->title ||
            shown->name != target->name) return false;
    }
    return wanted.board == actual.board && wanted.search == actual.search && wanted.id == actual.id &&
        wanted.request == actual.request && wanted.document == actual.document && wanted.columns == actual.columns &&
        wanted.list == actual.list && wanted.listSearch == actual.listSearch &&
        wanted.catalogDirectory == actual.catalogDirectory && wanted.compared == actual.compared &&
        wanted.formVersion == actual.formVersion && wanted.field == actual.field && wanted.choice == actual.choice;
}

} // namespace

struct Menu::Impl {
    Page current = Page::Closed, back = Page::Closed;
    string target, selection, selectedServer;
    Binding binding;
    bool captured = false, inspected = false, child = false;
    bool follow = true, landmarks = false, reset = false, spawnProps = false, setPins = false, padHelp = false;
    int settingsTab = 0;
    enum class Panel { Main, Lcd, Audio };
    Panel panel = Panel::Main;
    Filter filter = Filter::All;
    Pane pane = Pane::Replies;
    List picker = List::None;
    Confirm confirm = Confirm::None;
    Focus focus;
    Touch touch;
    PressGate presses;
    MenuPad pad;
    string padContext;
    Settings::Layout appliedLayout = Settings::Layout::Auto;
    Worker worker;
    Query submitted;
    std::shared_ptr<const Projection> projection;
    Edit search, draft, title, folder, pickerSearch;
    string selectedAgent, picked, customError, catalogFolder;
    size_t boardTop = 0, boardPosition = 0, documentTop = 0, pickerTop = 0, inboxTop = 0, reviewNext = 0;
    uint64_t reviewSerial = 0;
    bool reveal = true, reviewed = false;
    InspectorDrafts inspector;
    Comparison comparison;
    Rect inspectArea{};
    vector<string> props;
    EquipmentGrid toolGrid, propGrid;
    Decision decision;

    void clearInput() {
        touch.cancel();
        pad.cancel();
        inspector.editorTitle.reset();
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
        device::cancelEdit();
#else
        focus.dictation.cancel();
#endif
    }

    void applyLayout(Settings::Layout selected) {
        if (selected == appliedLayout) return;
        appliedLayout = selected;
        clearInput();
        presses.cancel();
        focus.reset();
        settingsTab = 0;
        panel = Panel::Main;
        setPins = false;
        reveal = follow = true;
        boardTop = documentTop = pickerTop = inboxTop = reviewNext = 0;
        inspector.form.top = inspector.form.reviewedThrough = 0;
        reviewed = false;
    }

    void open(Page page, const string &id, Page returnPage = Page::Closed, bool preserveBoard = false) {
        clearInput();
        current = page;
        back = returnPage;
        target = id;
        binding = {};
        captured = inspected = false;
        child = !id.empty();
        reset = spawnProps = setPins = false;
        padHelp = false;
        settingsTab = 0;
        panel = Panel::Main;
        follow = true;
        pane = Pane::Replies;
        confirm = Confirm::None;
        picker = List::None;
        focus.reset();
        draft = title = folder = pickerSearch = {};
        pickerTop = documentTop = inboxTop = 0;
        if (page != Page::Inspect && returnPage != Page::Inspect) inspector = {};
        selectedAgent.clear();
        picked.clear();
        customError.clear();
        catalogFolder.clear();
        reviewed = false;
        reviewSerial = reviewNext = 0;
        if ((page == Page::Dispatch || page == Page::ChooseDoor || page == Page::ChooseSource) && !preserveBoard) {
            if (!id.empty()) selection = id;
            else if (page != Page::Dispatch) selection.clear();
            search = {};
            filter = Filter::All;
            landmarks = false;
            boardTop = boardPosition = 0;
            reveal = true;
        }
        if (page == Page::Tools || page == Page::Spawn) {
            if (props.empty()) props = propNames();
            propGrid = {};
        }
    }

    void close() {
        clearInput();
        current = Page::Closed;
        comparison.closeEditor();
        inspector = {};
        draft = title = folder = {};
        back = Page::Closed;
        submitted = {};
        worker.retire(std::move(projection));
        focus.reset();
    }

    void result(Action action, string value = {}, int number = 0) {
        decision = {action, std::move(value), number};
        close();
    }

    void goBack() {
        pad.forget();
        if (current==Page::Forks && comparison.details) {
            comparison.details=false;
            focus.reset();
            return;
        }
        if (current==Page::Forks && (comparison.writing>=0 || comparison.asking>=0 || comparison.picking>=0)) {
            clearInput();
            comparison.closeEditor();
            focus.reset();
            return;
        }
        if (current == Page::Settings && panel != Panel::Main) {
            focus.id = panel == Panel::Audio ? "audio.open" : "lcd.open";
            panel = Panel::Main;
            return;
        }
        if (current == Page::Settings && reset) {
            reset = false;
            return;
        }
        if (current == Page::Inspect && pane == Pane::Requests && inspector.form.review != Document::None) {
            inspector.form.review = Document::None;
            clearInput();
        } else if (picker != List::None) {
            picker = List::None;
            clearInput();
        } else if (confirm != Confirm::None) confirm = Confirm::None;
        else if (back == Page::Dispatch) open(Page::Dispatch, {}, Page::Closed, true);
        else if (back == Page::Inspect)
            open(Page::Inspect, inspector.owner.id.empty() ? target : inspector.owner.id);
        else if (back == Page::Forks) open(Page::Forks, comparison.view.source);
        else if (back == Page::Tools) open(Page::Tools, target);
        else if (back == Page::Settings) open(Page::Settings, {});
        else close();
    }

    const Person *capture(const Snapshot &snapshot, const string &worldFocus) {
        if (inspector.reconcile(snapshot) &&
            (inspector.owner.id.empty() || (current == Page::Inspect && pane == Pane::Requests))) {
            clearInput();
            focus.reset();
            reviewSerial = reviewNext = documentTop = 0;
            reviewed = false;
        }
        const auto *person = snapshot.find(target);
        if (!captured) {
            binding = {{}, snapshot.serverKey, snapshot.epoch, 0};
            const bool targeted = current == Page::Inspect || current == Page::Copy || current == Page::Forks || current == Page::Queue ||
                current == Page::Coffee || (current == Page::Spawn && child);
            if (targeted && target.empty() && current != Page::Spawn) {
                target = worldFocus;
                person = snapshot.find(target);
            }
            if (person) binding = Binding::capture(snapshot, *person);
            captured = true;
            if (person && targeted) {
                if (current == Page::Inspect && snapshot.online) {
                    inspector.bind(snapshot, *person);
                    binding = inspector.owner;
                } else if (back == Page::Inspect && inspector.owner.id == person->id) {
                    binding = inspector.owner;
                }
                folder.set(person->directory);
            } else if (current == Page::Spawn) {
                if (const auto *here = snapshot.find(worldFocus)) folder.set(here->directory);
            }
        }
        if (snapshot.epoch != binding.epoch || snapshot.serverKey != binding.server) return nullptr;
        return person;
    }

    void query(Query wanted) {
        if (wanted != submitted) {
            worker.submit(wanted);
            submitted = wanted;
        }
        auto answer = worker.result();
        if (answer != projection) {
            if (answer && accepted(*answer, wanted)) {
                worker.retire(std::move(projection));
                projection = std::move(answer);
            } else worker.retire(std::move(answer));
        }
        if (projection && !accepted(*projection, wanted)) worker.retire(std::move(projection));
    }

    bool send(Runtime &runtime, string verb, string value = {}, string arg = {},
              string extra = {}, string option = {}, const Request *request = nullptr, const Item *item = nullptr) {
        const auto live = runtime.view();
        const auto *person = live ? binding.validate(*live) : nullptr;
        if (!person) {
            customError = "This target changed. Reopen it before sending an action.";
            return false;
        }
        if (request) {
            const auto found = std::ranges::find(person->requests, request->id, &Request::id);
            if (found == person->requests.end() || found->permission != request->permission ||
                found->title != request->title || found->detail != request->detail ||
                found->formVersion != request->formVersion || !found->canReply()) {
                customError = "This request changed. Review it again.";
                return false;
            }
        }
        if (item && std::ranges::find(person->inbox, item->id, &Item::id) == person->inbox.end()) {
            customError = "This inbox item is no longer queued.";
            return false;
        }
        if (person->archived && (verb == "queue" || verb == "steer" || verb == "child" || verb == "interrupt")) {
            customError = "Restore this session to continue.";
            return false;
        }
        if (verb == "interrupt" && !person->running) {
            customError = "This execution has ended.";
            return false;
        }
        Command command = Command::forPerson(std::move(verb), *live, *person, std::move(value), std::move(arg));
        if (!request && !extra.empty()) command.extra = std::move(extra);
        command.option = std::move(option);
        runtime.submit(std::move(command));
        customError.clear();
        return true;
    }

    bool server(Runtime &runtime, string verb, string directory = {}, string caption = {},
                string text = {}, string agent = {}) {
        const auto live = runtime.view();
        if (!live || !binding.connection(*live)) {
            customError = "The connection changed. Reopen this panel before sending an action.";
            return false;
        }
        runtime.submit({std::move(verb), {}, std::move(directory), std::move(caption), std::move(text),
                        std::move(agent), binding.epoch, 0});
        customError.clear();
        return true;
    }

    void frame(UI &ui, const Snapshot &snapshot) {
        ui.window({0, 0, UI::width, UI::height}, 86, pageIcon(current));
        ui.one(ui.type.bold, name(current), {84, 5, current == Page::Settings ? 195.f : 754.f, 86}, 32);
        const string state = snapshot.training ? "Training office" : snapshot.online ? "Connected" : "Service offline";
        ui.lamp({839, 14, 22, snapshot.training ? 68.f : 32.f}, snapshot.training ? rgb(0xb6d5f1) :
                snapshot.online ? rgb(0x8be4b4) : danger);
        ui.one(ui.type.bold, state, {865, 14, 310, snapshot.training ? 68.f : 32.f}, 17,
               snapshot.online || snapshot.training ? paper : danger);
        if (!snapshot.training)
            ui.one(ui.type.regular, snapshot.online ? snapshot.server : snapshot.connection, {865, 46, 310, 32}, 16, muted);
    }

    void message(UI &ui, Rect area, const Toast *notice) const {
        if (!customError.empty()) ui.block(customError, area, 15, danger, 2);
        else if (notice) ui.block(notice->text, area, 15, notice->error ? danger : paper, 2);
    }

    void footer(UI &ui) {
        if (back != Page::Closed && ui.button({891, 600, 139, 52}, "Back", "back", true, false, false, Icon::Back)) goBack();
        if (ui.button({1042, 600, 134, 52}, "Close", "close")) close();
    }

    void empty(UI &ui, Rect area, const string &heading, const string &text) {
        ui.panel(area);
        ui.one(ui.type.bold, heading, {area.x + 19, area.y + 15, area.width - 38, 27}, 20);
        ui.block(text, {area.x + 19, area.y + 51, area.width - 38, area.height - 51}, 15, muted, 3);
    }

    void setSelection(string id, const Snapshot &snapshot) {
        selection = std::move(id);
        selectedServer = snapshot.serverKey;
        reveal = true;
        customError.clear();
    }

    void activate(Runtime &runtime, const Snapshot &snapshot, bool remote) {
        const auto live = runtime.view();
        if (!live || !sameConnection(*live, snapshot) || !live->find(selection)) {
            customError = "The selected session is no longer available.";
            return;
        }
        if (current==Page::ChooseSource) {
            compare(snapshot,selection,Page::Closed);
        } else if (remote) {
            open(Page::Inspect, selection, Page::Dispatch);
            capture(snapshot, selection);
        } else result(current == Page::ChooseDoor ? Action::DoorTarget : Action::Visit, selection);
    }

    void numberPin(Runtime &runtime, const Snapshot &snapshot, size_t index, bool assign) {
        if (assign) {
            const auto live = runtime.view();
            const auto *person = live && sameConnection(*live, snapshot) ? live->find(selection) : nullptr;
            if (!person) {
                customError = "Select an available session to set a pin.";
                return;
            }
            runtime.submit(Command::forPerson("pin", *live, *person, std::to_string(index + 1)));
            return;
        }
        const auto &id = snapshot.pins[index];
        const auto *person = snapshot.find(id);
        if (!person) {
            customError = id.empty() ? "This pin is empty." : "This pin's session is unavailable.";
            return;
        }
        search.set({});
        filter = person->archived ? Filter::History : Filter::All;
        focus.id.clear();
        setSelection(id, snapshot);
    }

    void dispatch(UI &ui, Runtime &runtime, const std::shared_ptr<const Snapshot> &snapshot, const Level *level);
    void boardSide(UI &ui, Runtime &runtime, const Snapshot &snapshot, const Person *person, const Level *level);
    void inspect(UI &ui, Runtime &runtime, const std::shared_ptr<const Snapshot> &snapshot, const Person *person,
                 const Toast *notice);
    void document(UI &ui, Rect area, const string &emptyMessage, const Person *speaker = nullptr);
    void requests(UI &ui, Runtime &runtime, const Snapshot &snapshot, const Person &person);
    void formView(UI &ui, Runtime &runtime, const Snapshot &snapshot, const Request &request, bool valid, Rect area);
    void formReview(UI &ui, Runtime &runtime, const Snapshot &snapshot, const Request &request, bool valid,
                    bool editable, Rect area);
    void session(UI &ui, Runtime &runtime, const Snapshot &snapshot, const Person &person, bool valid);
    bool pickerView(UI &ui, Rect area, const string &active, bool enabled, const string &commit);
    void spawn(UI &ui, Runtime &runtime, const std::shared_ptr<const Snapshot> &snapshot, const Person *person);
    void tools(UI &ui, const string &worldFocus);
    bool equipment(UI &ui, bool showProps, const string &worldFocus);
    void compose(UI &ui, Runtime &runtime, const Snapshot &snapshot, const Person *person);
    void copy(UI &ui, Runtime &runtime, const Snapshot &snapshot, const Person *person);
    void compare(const Snapshot &snapshot,const string &source,Page exit,string first={});
    void forkPicker(UI &ui,Runtime &runtime,const Snapshot &s);
    void forks(UI &ui,Runtime &runtime,const std::shared_ptr<const Snapshot> &snapshot);
    void forkEditor(UI &ui,Runtime &runtime,const Snapshot &snapshot);
    void help(UI &ui);
    void settings(UI &ui, const Snapshot &snapshot, Settings &settings);
};

Menu::Menu() : impl(std::make_unique<Impl>()) {}
Menu::~Menu() {
#if defined(__ANDROID__)
    // Drop the editor's runtime reference before the training office is destroyed.
    device::cancelEdit();
#endif
}
Page Menu::page() const { return impl->current; }
bool Menu::ready() const {
    const auto &wanted=impl->submitted;
    if (!wanted.state) return true;
    if (!impl->projection) return false;
    for (int side:{0,1}) {
        if (wanted.compared[side].empty()) continue;
        const auto *person=impl->comparison.view.member(*wanted.state,side);
        if (person && impl->projection->replies[side].answer!=person->answer) return false;
    }
    return true;
}
void Menu::open(Page page, const Snapshot &snapshot, const string &id) {
    if (page == Page::Closed) return close();
    if (page==Page::Forks) {
        impl->compare(snapshot,id,Page::Closed);
        return;
    }
    impl->open(page, id);
    // The first draw can follow an execution change or a reconnect.
    impl->capture(snapshot, id);
}
void Menu::close() { impl->close(); }

ForkView Menu::forks(const Snapshot &snapshot) const {
    return impl->comparison.connected(snapshot) ? impl->comparison.view : ForkView{};
}

void Menu::forkResult(const Snapshot &snapshot,const Notice &notice) {
    if (impl->comparison.confirm(snapshot,notice) && impl->current==Page::Forks) {
        impl->clearInput();
        impl->focus.reset();
    }
}

void Menu::clearForks() {
    impl->comparison.clear();
    if (impl->current==Page::Forks || impl->current==Page::ChooseSource) close();
}

void Menu::showLcdSettings(Settings::Layout layout) {
    impl->applyLayout(layout);
    impl->pad.cancel();
    impl->settingsTab = 0;
    impl->panel = Impl::Panel::Lcd;
}

void Menu::showAudioSettings(Settings::Layout layout) {
    impl->applyLayout(layout);
    impl->pad.cancel();
    impl->settingsTab = 1;
    impl->panel = Impl::Panel::Audio;
}

Decision Menu::draw(const Type &type, Runtime &runtime, const std::shared_ptr<const Snapshot> &snapshot,
                     const Level *level, const string &worldFocus, Settings &settings, const Toast *notice, const PadFrame &pad) {
    auto &menu = *impl;
    const auto page = menu.current;
    if (page == Page::Closed || !snapshot) {
        menu.clearInput();
        return {};
    }
    menu.decision = {};
    menu.applyLayout(settings.layout);
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    if (device::cancelled()) menu.pad.cancel();
    if (device::backPressed()) {
        menu.goBack();
        return {};
    }
#endif
    if (IsKeyPressed(KEY_ESCAPE) || (page == Page::Dispatch && IsKeyPressed(KEY_TAB))) {
        if (menu.back == Page::Inspect || menu.panel != Impl::Panel::Main ||
            page==Page::Forks || page==Page::ChooseSource) menu.goBack();
        else menu.close();
        return {};
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_SIDE) || IsMouseButtonPressed(MOUSE_BUTTON_BACK)) {
        menu.goBack();
        return {};
    }
    const auto *person = menu.capture(*snapshot, worldFocus);
    const string context = snapshot->serverKey + '\0' + std::to_string(snapshot->epoch) +
        char(snapshot->online) + padPerson(person);
    if (context != menu.padContext) {
        menu.padContext = context;
        menu.pad.forget();
    }
    switch (menu.pad.begin(pad, GetFrameTime())) {
        case MenuPad::Exit::Close: menu.close(); return {};
        case MenuPad::Exit::Back: menu.goBack(); return {};
        case MenuPad::Exit::None: break;
    }
    UI ui(type, menu.focus, menu.touch, menu.presses, settings.touchLayout(), menu.pad);
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    menu.focus.dictation.visible = false;
#endif
    menu.focus.start(page != Page::Dispatch && IsKeyPressed(KEY_TAB), ui.shift);
    if (!menu.binding.connection(*snapshot)) {
        if (page == Page::Spawn && menu.spawnProps) {
            menu.draft = menu.title = menu.folder = {};
        } else if (page == Page::Note || page == Page::Queue || page == Page::Coffee ||
                   page == Page::Spawn || page == Page::Copy || page==Page::Forks || page==Page::ChooseSource) {
            menu.close();
            return {};
        }
    }
    if (page != Page::Inspect) menu.frame(ui, *snapshot);
    switch (page) {
        case Page::Dispatch: case Page::ChooseDoor: case Page::ChooseSource: menu.dispatch(ui, runtime, snapshot, level); break;
        case Page::Forks: menu.forks(ui,runtime,snapshot); break;
        case Page::Inspect: menu.inspect(ui, runtime, snapshot, person, notice); break;
        case Page::Spawn: menu.spawn(ui, runtime, snapshot, person); break;
        case Page::Note: case Page::Queue: case Page::Coffee: menu.compose(ui, runtime, *snapshot, person); break;
        case Page::Copy: menu.copy(ui, runtime, *snapshot, person); break;
        case Page::Tools: menu.tools(ui, worldFocus); break;
        case Page::Help: menu.help(ui); break;
        case Page::Settings: menu.settings(ui, *snapshot, settings); break;
        case Page::Closed: break;
    }
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    if (!menu.focus.dictation.visible) menu.focus.dictation.cancel();
#endif
    if (menu.current == page) {
        if (page != Page::Inspect) menu.message(ui, {24, 596, 840, 60}, notice);
        menu.focus.end();
        ui.finishPad();
    }
    return menu.decision;
}

void Menu::Impl::dispatch(UI &ui, Runtime &runtime, const std::shared_ptr<const Snapshot> &snapshot, const Level *level) {
    const float rowHeight = ui.touchLayout ? 67 : 42;
    const size_t visible = ui.touchLayout ? 5 : 8;
    const Rect board{24, 246, 746, rowHeight * visible};
    const float controlHeight = ui.touchLayout ? 48 : 40;
    const float filterHeight = ui.touchLayout ? 52 : 35;
    const bool door = current == Page::ChooseDoor || current == Page::ChooseSource;
    if (selectedServer != snapshot->serverKey) {
        if (!selectedServer.empty() && target.empty()) selection.clear();
        selectedServer = snapshot->serverKey;
    }
    const bool typing = !UI::deviceInput && focus.id == "search";
    if (!typing && IsKeyPressed(KEY_SLASH)) {
        focus.id = "search";
        if (UI::deviceInput) ui.enter = true;
        while (GetCharPressed()) {}
    }
    if (ui.input({24, 109, 746, controlHeight}, search, "search", "Search sessions", false, 320)) {
        if (ui.touchLayout) selection.clear();
        boardTop = 0;
        reveal = true;
        customError.clear();
    }
    if (!door) {
        if (ui.button({790, 109, 183, controlHeight}, ui.touchLayout ? "Hire" : "Hire session", "hire", true, true, false, Icon::Hire) ||
            (!typing && !ui.alt && !ui.ctrl && IsKeyPressed(KEY_N))) {
            open(Page::Spawn, {}, Page::Dispatch);
            return;
        }
        if (ui.button({985, 109, 191, controlHeight}, landmarks ? "Floor map" : "Places", "places", level != nullptr) ||
            (!typing && IsKeyPressed(KEY_L) && level)) {
            landmarks = !landmarks;
            customError.clear();
        }
    } else if (current==Page::ChooseSource && snapshot->find(selection)) {
        const auto group=snapshot->forks.find(selection);
        const size_t count=group==snapshot->forks.end() ? 0 : group->second.size();
        ui.one(ui.type.regular, count ? std::to_string(count)+(count==1 ? " available fork" : " available forks") :
               "No forks yet", {805, 109, 362, controlHeight}, 17, muted);
    }

    Query wanted;
    wanted.state = snapshot;
    wanted.search = search.text;
    wanted.board = true;
    query(std::move(wanted));
    const auto *listed = projection ? &projection->filters[size_t(filter)] : nullptr;
    auto changeFilter = [&](Filter next) {
        if (filter != next) {
            filter = next;
            if (ui.touchLayout) selection.clear();
            boardTop = boardPosition = 0;
            reveal = true;
            customError.clear();
            focus.id.clear();
            listed = projection ? &projection->filters[size_t(filter)] : nullptr;
        }
    };
    if (!typing && !ui.ctrl && !ui.alt) {
        if (UI::pressed(KEY_LEFT)) changeFilter(Filter((int(filter) + 4) % 5));
        if (UI::pressed(KEY_RIGHT)) changeFilter(Filter((int(filter) + 1) % 5));
    }
    for (size_t i = 0; i < filterNames.size(); ++i) {
        const auto count = projection && !ui.touchLayout ?
            std::optional<size_t>(projection->filters[i].ids.size()) : std::nullopt;
        if (ui.button({24 + i * 150.f, 163, 146, filterHeight}, filterNames[i], door ? "filter" + std::to_string(i) : "",
                      true, false, i == size_t(filter), Icon::Count, count)) changeFilter(Filter(i));
    }

    ui.bevel({24, 219, 746, 27}, tile);
    ui.one(ui.type.bold, "Session", {44, 219, 310, 27}, 15, muted);
    if (!ui.touchLayout) ui.one(ui.type.bold, "Department", {370, 219, 148, 27}, 15, muted);
    ui.one(ui.type.bold, "Room", {ui.touchLayout ? 458.f : 523.f, 219, 104, 27}, 15, muted);
    ui.one(ui.type.bold, "Duty", {ui.touchLayout ? 585.f : 642.f, 219, 110, 27}, 15, muted);
    ui.panel(board);
    bool selectedShown = false;
    bool navigation = !landmarks && (!typing || focus.id == "search");
    if (door && (focus.id == "places" || focus.id.starts_with("room.") || focus.id.starts_with("filter") ||
                 focus.id.starts_with("pin.") || focus.id == "set-door" || focus.id == "close")) navigation = false;

    if (!listed || listed->ids.empty()) {
        ui.one(ui.type.bold, listed ? "No matching sessions" : "Reading the directory…",
               {43, 268, 706, 32}, 23);
        const string empty = !listed ? "" :
            !blank(search.text) ? "Change the search or duty filter." :
            !snapshot->online ? "The service is offline." :
            filter == Filter::All ? "Use Hire session to create a primary session." : "Select All to return to the directory.";
        ui.one(ui.type.regular, empty, {43, 302, 706, 30}, 17, muted);
    } else {
        auto position = listed->positions.find(selection);
        selectedShown = position != listed->positions.end();
        if (selectedShown) boardPosition = position->second;
        else boardPosition = std::min(boardPosition, listed->ids.size() - 1);
        if (selection.empty()) {
            setSelection(listed->ids.front(), *snapshot);
            boardPosition = 0;
            selectedShown = true;
        }

        ui.scroll(board, boardTop, visible, listed->ids.size(), door ? "directory" : "", false, rowHeight,
                  "dispatch.rows", false);
        if (navigation && (UI::pressed(KEY_DOWN) || UI::pressed(KEY_UP) ||
                           UI::pressed(KEY_PAGE_DOWN) || UI::pressed(KEY_PAGE_UP) ||
                           (!typing && (IsKeyPressed(KEY_HOME) || IsKeyPressed(KEY_END))))) {
            const size_t last = listed->ids.size() - 1;
            if (IsKeyPressed(KEY_HOME) && !typing) boardPosition = 0;
            else if (IsKeyPressed(KEY_END) && !typing) boardPosition = last;
            else if (UI::pressed(KEY_DOWN) && selectedShown) boardPosition = std::min(last, boardPosition + 1);
            else if (UI::pressed(KEY_UP) && selectedShown && boardPosition) --boardPosition;
            else if (UI::pressed(KEY_PAGE_UP)) boardPosition = boardPosition > visible ? boardPosition - visible : 0;
            else if (UI::pressed(KEY_PAGE_DOWN)) boardPosition = std::min(last, boardPosition + visible);
            setSelection(listed->ids[boardPosition], *snapshot);
            selectedShown = true;
        }
        if (selectedShown && reveal) {
            if (boardPosition < boardTop) boardTop = boardPosition;
            if (boardPosition >= boardTop + visible) boardTop = boardPosition - visible + 1;
            reveal = false;
        }
        for (size_t i = boardTop; i < listed->ids.size() && i < boardTop + visible; ++i) {
            const auto *person = snapshot->find(listed->ids[i]);
            if (!person) continue;
            const Rect row{25, board.y + (i - boardTop) * rowHeight, board.width - 2, rowHeight};
            if (ui.target(row, "", true, false, person->id, "session." + person->id, padPerson(person))) {
                setSelection(person->id, *snapshot);
                selectedShown = true;
                boardPosition = i;
                if (door) focus.id = "directory";
            }
            const bool selected = person->id == selection;
            if (selected || ui.over(row)) ui.fill({row.x + 2, row.y + 2, row.width - 14, row.height - 4},
                                                  selected ? highlight : tile);
            if (person->pinned) ui.lamp({30, row.y, 13, row.height}, amber);
            if (ui.touchLayout) {
                ui.one(ui.type.bold, personName(*person), {48, row.y + 3, 393, 30}, 17, selected ? amber : paper);
                ui.one(ui.type.regular, person->project, {48, row.y + 34, 393, 27}, 15, muted);
            } else {
                ui.one(ui.type.bold, personName(*person), {48, row.y, 309, row.height}, 17, selected ? amber : paper);
                ui.one(ui.type.regular, person->project, {370, row.y, 140, row.height}, 16, muted);
            }
            const float roomX = ui.touchLayout ? 458.f : 523.f;
            const auto code = person->slot < 0 ? person->address : suiteAddress(person->slot);
            const bool desk = person->desk > 0;
            ui.one(ui.type.mono, code, {roomX, row.y, 100, desk ? row.height * .5f : row.height}, 16);
            if (desk) ui.one(ui.type.regular, "Desk " + std::to_string(person->desk),
                             {roomX, row.y + row.height * .5f, 104, row.height * .5f}, 15, muted);
            const Color tint = person->archived ? quiet : ink(person->duty);
            const float dutyX = ui.touchLayout ? 585.f : 642.f;
            ui.lamp({dutyX - 20, row.y, 16, row.height}, tint);
            ui.one(ui.type.bold, person->archived ? "Archived" : status(person->duty),
                   {dutyX, row.y, 748 - dutyX, row.height}, 15, tint);
        }
        ui.scrollbar(board, boardTop, visible, listed->ids.size());
    }

    for (size_t i = 0; i < 9; ++i) {
        if ((!typing || ui.alt) && IsKeyPressed(KEY_ONE + int(i))) numberPin(runtime, *snapshot, i, ui.shift);
    }
    const auto *person = snapshot->find(selection);
    if (person && (!selectedShown && listed) && !ui.touchLayout) {
        ui.one(ui.type.mono, "Outside this view: " + personName(*person), {790, 517, 386, 27}, 13, amber);
    }
    const Page before = current;
    boardSide(ui, runtime, *snapshot, person, level);
    if (current != before) return;

    const bool enter = ui.enter && navigation;
    const bool space = !typing && !door && IsKeyPressed(KEY_SPACE);
    if (person && ((enter && (!typing || selectedShown)) || space)) {
        activate(runtime, *snapshot, space);
        return;
    }
    footer(ui);
}

void Menu::Impl::boardSide(UI &ui, Runtime &runtime, const Snapshot &snapshot, const Person *person, const Level *level) {
    const bool door = current == Page::ChooseDoor || current == Page::ChooseSource;
    const bool keys = door;
    ui.panel({790, 170, 386, ui.touchLayout ? 376.f : 348.f});
    const Person *root = person;
    if (person && !person->root.empty() && person->root != person->id) root = snapshot.find(person->root);
    if (!root && person && !person->parent.empty()) root = snapshot.find(person->parent);

    if (landmarks && !door && level) {
        ui.one(ui.type.bold, "Places on this floor", {805, 173, 349, 27}, 16, muted);
        ui.one(ui.type.bold, level->project, {805, 200, 349, 29}, 18);
        constexpr Rect places{803, 234, 358, 151};
        constexpr size_t visible = 4;
        ui.scroll(places, inboxTop, visible, level->landmarks.size(), {}, true, 0, "dispatch.places", false);
        for (size_t i = inboxTop; i < level->landmarks.size() && i < inboxTop + visible; ++i) {
            const auto &place = level->landmarks[i];
            if (ui.button({805, places.y + (i - inboxTop) * 37, 344, 34}, place.title, "place." + place.title)) {
                result(Action::Landmark, place.title, int(i));
                return;
            }
        }
        ui.scrollbar(places, inboxTop, visible, level->landmarks.size());
        size_t place = 0;
        if (!level->landmarks.empty() && focus.id != "search") {
            if (UI::pressed(KEY_UP)) inboxTop = inboxTop > 0 ? inboxTop - 1 : 0;
            if (UI::pressed(KEY_DOWN)) inboxTop = std::min(inboxTop + 1,
                level->landmarks.size() > visible ? level->landmarks.size() - visible : 0);
            for (int i = 0; i < 4; ++i) if (IsKeyPressed(KEY_F5 + i)) place = inboxTop + size_t(i) + 1;
        }
        if (place && place <= level->landmarks.size()) {
            const auto &landmark = level->landmarks[place - 1];
            result(Action::Landmark, landmark.title, int(place - 1));
            return;
        }
    } else {
        ui.one(ui.type.bold, "Floor map", {805, 171, 235, 44}, 16, muted);
        if (ui.button({1059, 174, 100, ui.touchLayout ? 41.f : 25.f}, "Sync", door ? "room.sync" : "", snapshot.online) ||
            (focus.id != "search" && IsKeyPressed(KEY_G) && snapshot.online)) {
            const auto live = runtime.view();
            if (live && live->online && sameConnection(*live, snapshot))
                runtime.submit({"rooms", {}, {}, {}, {}, {}, live->epoch, 0});
        }
        if (root && root->slot >= 0) {
            ui.one(ui.type.bold, root->project, {805, 209, 296, 26}, 18);
            ui.one(ui.type.mono, "F" + ticket(size_t(root->floorIndex() + 1)), {1109, 216, 50, 25}, 14, muted);
            const auto key = std::pair{string(root->department()), root->floorIndex()};
            const std::array<string, suitesPerFloor> *rooms = nullptr;
            if (projection && projection->index) {
                const auto found = projection->index->floors.find(key);
                if (found != projection->index->floors.end()) rooms = &found->second;
            }
            if (!ui.touchLayout) {
                ui.label("COURT", 962, 307, muted, 13);
                ui.label("LIFT", 966, 369, quiet, 13);
            }
            for (size_t i = 0; i < suitesPerFloor; ++i) {
                const auto *occupant = rooms ? snapshot.find((*rooms)[i]) : nullptr;
                // The player enters from the lift at the bottom of the map.
                static constexpr float left[] = {805,805,844,988,1026,1026};
                static constexpr float top[] = {354,298,242,242,298,354};
                const Rect room{left[i],top[i],134,51};
                const bool selected = i == size_t(root->slot % suitesPerFloor);
                const string roomID = "room." + std::to_string(i);
                if (ui.target(room, keys ? roomID : "", occupant != nullptr, true, occupant ? occupant->id : "",
                              roomID, padPerson(occupant)) ||
                    (occupant && focus.id != "search" && IsKeyPressed(KEY_F5 + int(i)))) {
                    search.set({});
                    filter = occupant->archived ? Filter::History : Filter::All;
                    setSelection(occupant->id, snapshot);
                }
                const bool focused = keys && focus.id == roomID;
                ui.bevel(room, focused ? focusFill : selected ? highlight : occupant ? tile : deep, selected || !occupant);
                ui.one(ui.type.mono, suiteAddress(root->floorIndex() * suitesPerFloor + int(i)),
                       {room.x + 8, room.y + 2, 119, 23},
                       14, selected || focused ? amber : occupant ? ink(occupant->duty) : quiet);
                ui.one(ui.type.regular, occupant ? personName(*occupant) : "Vacant", {room.x + 8, room.y + 24, 119, 22},
                       14, occupant ? paper : quiet);
            }
        } else {
            ui.block("Select a session with an assigned room to view its six-door floor.", {805, 231, 350, 50}, 15, muted, 3);
        }
    }
    ui.one(ui.type.bold, "Pins", {805, 411, 140, 39}, 15, muted);
    const bool usePinButton = UI::deviceInput || ui.touchLayout || ui.pad.active() || setPins;
    if (usePinButton && !door && ui.button({976, 410, 183, 41}, setPins ? "Cancel" : "Set a pin", "pins.edit"))
        setPins = !setPins;
    for (size_t i = 0; i < 9; ++i) {
        const auto *pinned = snapshot.find(snapshot.pins[i]);
        const float x = 805 + (ui.touchLayout ? 72.f * (i % 5) : 40.f * i);
        const Rect pin{x, ui.touchLayout ? 456.f + 45.f * (i / 5) : 450.f, ui.touchLayout ? 66.f : 34.f, ui.touchLayout ? 42.f : 30.f};
        const string pinID = "pin." + std::to_string(i);
        const string_view padID = setPins || pinned ? string_view(pinID) : string_view{};
        if (ui.target(pin, keys ? pinID : "", true, true, pinID, padID,
                      setPins ? padPerson(person) : padPerson(pinned))) {
            if (!usePinButton || setPins || pinned || ui.shift) numberPin(runtime, snapshot, i, setPins || ui.shift);
            setPins = false;
        }
        const bool assigned = !snapshot.pins[i].empty();
        const bool selected = pinned && pinned->id == selection;
        const bool focused = keys && focus.id == pinID;
        const bool hovered = ui.over(pin);
        ui.bevel(pin, focused ? focusFill : selected || hovered ? highlight : assigned ? tile : deep, selected);
        const string label = std::to_string(i + 1) + (assigned ? "*" : "");
        ui.center(ui.type.mono, label, {x + 2, pin.y, pin.width - 4, pin.height}, 14,
               selected || focused ? amber : assigned ? paper : muted);
        if (!ui.touchLayout && ui.over(pin)) ui.one(ui.type.regular, pinned ? personName(*pinned) :
                                 snapshot.pins[i].empty() ? "Empty pin" : "Pinned session unavailable",
                                 {805, 482, 347, 24}, 14, muted);
    }
    const string identity = padPerson(person);
    if (door) {
        if (ui.button({790, 548, 386, ui.touchLayout ? 48.f : 34.f},
                      current==Page::ChooseSource ? "Use as source" : "Set destination", "set-door", person != nullptr, true,
                      false, Icon::Count, {}, identity))
            activate(runtime, snapshot, false);
    } else {
        if (ui.button({790, 548, 188, ui.touchLayout ? 48.f : 34.f}, "Visit", "", person != nullptr, true, false,
                      Icon::DoorTarget, {}, identity)) {
            activate(runtime, snapshot, false);
            return;
        }
        if (ui.button({989, 548, 187, ui.touchLayout ? 48.f : 34.f}, "Inspect", "", person != nullptr, false, false,
                      Icon::Inspect, {}, identity)) activate(runtime, snapshot, true);
    }
}

void Menu::Impl::inspect(UI &ui, Runtime &runtime, const std::shared_ptr<const Snapshot> &snapshot, const Person *person,
                         const Toast *notice) {
    auto &draft = inspector.prompt;
    auto &requestID = inspector.requestID;
    auto &form = inspector.form;
    const float lineHeight = ui.legible(17) + 6;
    const float windowWidth = ui.touchLayout ? 1192 : 900;
    constexpr float margin = 16;
    const float titleHeight = ui.touchLayout ? 45 : 40;
    const float tabHeight = ui.touchLayout ? 58 : 36;
    const float buttonHeight = ui.touchLayout ? 54 : 36;
    const float editorHeight = ui.touchLayout ? 76 : 66;
    const float headerHeight = titleHeight + 36 + tabHeight + 7;
    const bool valid = person && binding.validate(*snapshot);
    if (person && !inspected && valid) {
        if (!person->requests.empty()) pane = Pane::Requests;
        inspected = send(runtime, "inspect");
        if (inspected) send(runtime, "usage");
    }

    Query wanted;
    wanted.state = snapshot;
    if (person) {
        wanted.id = person->id;
        if (pane == Pane::Replies) wanted.document = Document::History;
        if (pane == Pane::Diff) wanted.document = Document::Diff;
        if (pane == Pane::Requests && !person->requests.empty()) {
            if (requestID.empty()) requestID = person->requests.front().id;
            const auto request = std::ranges::find(person->requests, requestID, &Request::id);
            if (request != person->requests.end()) wanted.formVersion = request->formVersion;
            wanted.document = form.review == Document::None ? Document::Request : form.review;
            wanted.request = requestID;
            wanted.field = form.field;
            wanted.choice = form.choice;
        }
        wanted.list = pane == Pane::Session ? picker : List::None;
        wanted.listSearch = pickerSearch.text;
        wanted.catalogDirectory = catalogFolder;
    }
    wanted.columns = ui.columns(windowWidth - 2 * margin - 40, 17);
    if (wanted.document != Document::None || wanted.list != List::None) query(std::move(wanted));
    else {
        submitted = {};
        worker.retire(std::move(projection));
    }

    const float composerHeight = editorHeight + buttonHeight + 15;
    const float messageHeight = 24 + lineHeight * (projection ? projection->document.size() : 0);
    const float maxHeight = UI::height - 24;
    const float errors = customError.empty() && !notice ? 0 : (ui.touchLayout ? 62 : 43);
    const bool permission = person && pane == Pane::Requests && person->requests.size() == 1 &&
                            person->requests.front().permission && person->requests.front().id == requestID;
    const float controls = permission ? buttonHeight + 8 : composerHeight;
    const float content = 2 * margin + headerHeight + messageHeight + controls + errors;
    const float windowHeight = !person ? 138 :
        pane == Pane::Replies || permission ? std::clamp(content, ui.touchLayout ? 376.f : 322.f, maxHeight) : maxHeight;
    const Rect window{(UI::width - windowWidth) / 2, (UI::height - windowHeight) / 2, windowWidth, windowHeight};
    const Rect inner = inset(window, margin);
    const float right = inner.x + inner.width;
    ui.window(window, titleHeight + 17, pageIcon(Page::Inspect));
    float titleEnd = right - (back == Page::Closed ? 105 : 210);
    if (person && !valid && binding.connection(*snapshot)) {
        const bool moved = person->directory != binding.directory;
        const string label = moved ? "Reopen session" : "Use current execution";
        const float width = std::ceil(ui.measure(ui.type.bold, label, 17)) + 26;
        titleEnd -= width;
        const string key = moved ? "inspect.reopen" : "update.execution." + std::to_string(person->run);
        if (ui.button({titleEnd, inner.y, width, titleHeight}, label, key)) {
            if (moved) {
                open(Page::Inspect, person->id, back);
                return;
            }
            // Only acknowledge the execution that was on screen when the player chose it.
            clearInput();
            binding = Binding::capture(*snapshot, *person);
            inspector.owner = binding;
            inspected = reviewed = false;
            reviewSerial = reviewNext = 0;
            inspector.form.reviewedThrough = inspector.form.top = 0;
            confirm = Confirm::None;
            picker = List::None;
            customError.clear();
            focus.reset();
            return;
        }
        titleEnd -= 11;
    }
    const float titleX = inner.x + titleHeight + 12;
    ui.one(ui.type.bold, person ? personName(*person) : "Session unavailable",
           {titleX, inner.y, titleEnd - titleX, titleHeight}, ui.touchLayout ? 32 : 27);
    if (back != Page::Closed && ui.button({right - 199, inner.y, 94, titleHeight}, "Back", "inspect.back")) {
        goBack();
        return;
    }
    if (ui.button({right - 94, inner.y, 94, titleHeight}, "Close", "inspect.close")) {
        close();
        return;
    }
    if (!person) {
        message(ui, {inner.x, inner.y + titleHeight + 4, inner.width, 60}, notice);
        return;
    }

    const string state = !snapshot->online ? "Offline" : person->archived ? "Archived" : status(person->duty);
    const float stateWidth = std::ceil(ui.measure(ui.type.bold, state, 15)) + 22;
    const Rect badge{inner.x, inner.y + titleHeight + 2, stateWidth, ui.touchLayout ? 31.f : 24.f};
    ui.badge(badge, state, !snapshot->online || person->archived ? muted : ink(person->duty), 15);
    const auto address = person->slot < 0 ? person->address : suiteAddress(person->slot);
    const float roomWidth = address.empty() ? 0 : std::min(inner.width * .28f, ui.measure(ui.type.bold, address, 16) + 24);
    const float deskWidth = person->desk > 0 ? (ui.touchLayout ? 140.f : 95.f) : 0;
    if (roomWidth) ui.badge({right - roomWidth, badge.y, roomWidth, badge.height}, address);
    if (deskWidth) ui.one(ui.type.regular, "Desk " + std::to_string(person->desk),
                          {right - roomWidth - deskWidth, badge.y, deskWidth - 8, badge.height}, 16, muted);
    if (person->name != personName(*person))
        ui.one(ui.type.regular, person->name, {inner.x + stateWidth + 12, badge.y,
               inner.width - stateWidth - roomWidth - deskWidth - 24, badge.height}, 17, muted);

    const float tabWidth = (inner.width - 4 * 4) / 5;
    const float tabY = inner.y + titleHeight + 36;
    for (size_t i = 0; i < inspectorTabs.size(); ++i) {
        const size_t count = i == size_t(Pane::Requests) ? person->requests.size() :
                             i == size_t(Pane::Inbox) ? person->inbox.size() : 0;
        if (ui.button({inner.x + i * (tabWidth + 4), tabY, tabWidth, tabHeight}, inspectorTabs[i],
                      "pane." + std::to_string(i), true, false, i == size_t(pane), Icon::Count,
                      count ? std::optional<size_t>(count) : std::nullopt) && pane != Pane(i)) {
            clearInput();
            pane = Pane(i);
            documentTop = 0;
            follow = true;
            customError.clear();
            picker = List::None;
            confirm = Confirm::None;
            return;
        }
    }

    const float bodyY = inner.y + headerHeight;
    const float bottom = inner.y + inner.height - errors;
    inspectArea = {inner.x, bodyY, inner.width, bottom - bodyY};
    if (pane == Pane::Replies) {
        const float actionsY = bottom - buttonHeight;
        const float editorY = actionsY - editorHeight - 5;
        document(ui, {inner.x, bodyY, inner.width, editorY - bodyY - 10}, "No messages yet.", person);
        const bool canWrite = valid && !person->archived;
        ui.input({inner.x, editorY, inner.width, editorHeight}, draft, "prompt", person->archived ?
                 "Restore the session to send a message." : "Write a message…", true, 16000, canWrite,
                 UI::DraftTarget{runtime, binding, true});
        const bool hasTask = canWrite && !ui.dictating && !blank(draft.text);
        const bool shortcut = !UI::deviceInput && focus.id == "prompt" && ui.ctrl && ui.enter;
        if (ui.button({right - 204, actionsY, 100, buttonHeight}, "Queue", "queue", hasTask, true) ||
            (hasTask && shortcut && !ui.shift)) {
            if (send(runtime, "queue", draft.text)) draft.set({});
        }
        if (ui.button({right - 96, actionsY, 96, buttonHeight}, "Steer", "steer", hasTask) ||
            (hasTask && shortcut && ui.shift)) {
            if (send(runtime, "steer", draft.text)) draft.set({});
        }
        if (!follow && ui.button({inner.x, actionsY, ui.touchLayout ? 205.f : 146.f, buttonHeight},
                                 "Jump to latest", "end.replies")) follow = true;
        if (!ui.touchLayout && (ui.over({right - 204, actionsY, 100, buttonHeight}) || focus.id == "queue"))
            ui.one(ui.type.regular, "Send after current work.", {inner.x + 154, actionsY, 270, buttonHeight}, 15, muted);
        else if (!ui.touchLayout && (ui.over({right - 96, actionsY, 96, buttonHeight}) || focus.id == "steer"))
            ui.one(ui.type.regular, "Send before the next model call.", {inner.x + 154, actionsY, 270, buttonHeight}, 15, muted);
    } else if (pane == Pane::Diff) {
        document(ui, inspectArea, "No file changes.");
    } else if (pane == Pane::Inbox) {
        ui.panel(inspectArea);
        const Rect inbox = inset(inspectArea, 10);
        const float step = ui.touchLayout ? 62 : 47;
        const size_t visible = size_t(std::max(1.f, std::floor(inbox.height / step)));
        if (person->inbox.empty()) ui.one(ui.type.regular, "No queued messages.", {inbox.x + 6, inbox.y, inbox.width - 16, step}, 17, muted);
        ui.scroll(inbox, inboxTop, visible, person->inbox.size(), "inbox", true, step, {}, false);
        for (size_t i = inboxTop; i < person->inbox.size() && i < inboxTop + visible; ++i) {
            const auto &item = person->inbox[i];
            const float y = inbox.y + (i - inboxTop) * step;
            ui.fill({inbox.x, y, inbox.width - 12, step - 4}, tile);
            ui.one(ui.type.regular, item.label, {inbox.x + 10, y, inbox.width - 191, step - 4}, 17);
            if (ui.button({inbox.x + inbox.width - 175, y, 163, step - 4}, "Cancel item", "cancel." + item.id, valid))
                send(runtime, "cancel", {}, item.id, {}, {}, nullptr, &item);
        }
        ui.scrollbar(inbox, inboxTop, visible, person->inbox.size());
    } else if (pane == Pane::Requests) {
        requests(ui, runtime, *snapshot, *person);
    } else {
        session(ui, runtime, *snapshot, *person, valid);
    }

    if (errors && current == Page::Inspect) message(ui, {inner.x, bottom + 5, inner.width, errors}, notice);
}

void Menu::Impl::document(UI &ui, Rect area, const string &emptyMessage, const Person *speaker) {
    constexpr float size = 17;
    const float lineHeight = ui.legible(size) + 6;
    ui.panel(area);
    const Rect text = inset(area, 10);
    const Rect scrollArea{area.x + 3, text.y, area.width - 6, text.height};
    const size_t visible = size_t(std::max(1.f, std::floor(text.height / lineHeight)));
    const size_t total = projection ? projection->document.size() : 0;
    if (!total) {
        ui.one(ui.type.regular, projection ? emptyMessage : "Reading…", {text.x + 5, text.y, text.width - 5, lineHeight}, size, muted);
        documentTop = 0;
        return;
    }
    const size_t last = total > visible ? total - visible : 0;
    if (speaker && follow) documentTop = last;
    ui.scroll(scrollArea, documentTop, visible, total, "document", true, lineHeight);
    if (speaker) follow = documentTop == last;
    if (pane == Pane::Requests && documentTop <= reviewNext) {
        reviewNext = std::max(reviewNext, documentTop + visible);
        reviewed = reviewNext >= total;
    }
    ui.cut(text);
    for (size_t row = documentTop; row < total && row < documentTop + visible; ++row) {
        const float y = text.y + (row - documentTop) * lineHeight;
        const string &value = projection->document[row];
        if (row < projection->roles.size()) {
            switch (projection->roles[row]) {
                case Role::Heading:
                    ui.one(ui.type.bold, value, {text.x + 6, y, text.width - 22, lineHeight}, size, amber);
                    continue;
                case Role::Gap: continue;
                case Role::You: ui.one(ui.type.bold, "You", {text.x + 6, y, text.width - 22, lineHeight}, size, amber); continue;
                case Role::Employee:
                    ui.one(ui.type.bold, speaker && !speaker->name.empty() ? speaker->name : "Assistant",
                           {text.x + 6, y, text.width - 22, lineHeight}, size, rgb(0xb6d5f1)); continue;
                case Role::Tool: ui.one(ui.type.bold, "Tool", {text.x + 6, y, text.width - 22, lineHeight}, size, muted); continue;
                case Role::Note: ui.one(ui.type.bold, "Note", {text.x + 6, y, text.width - 22, lineHeight}, size, muted); continue;
                case Role::Subagent:
                    ui.one(ui.type.bold, "Subagent", {text.x + 6, y, text.width - 22, lineHeight}, size, rgb(0xb6d5f1));
                    continue;
                case Role::Body: break;
            }
        }
        Color tint = paper;
        if (pane == Pane::Diff) {
            if (value.starts_with("+")) tint = rgb(0x9be2ab);
            if (value.starts_with("-")) tint = danger;
            if (value.starts_with("@@")) tint = amber;
        }
        ui.text(ui.type.mono, value, text.x + 6, y + 3, size, tint);
    }
    ui.uncut();
    ui.scrollbar(scrollArea, documentTop, visible, total);
}

void Menu::Impl::session(UI &ui, Runtime &runtime, const Snapshot &snapshot, const Person &person, bool valid) {
    auto &title = inspector.title;
    const Rect area = inspectArea;
    if (picker != List::None) {
        const bool agents = picker == List::Agents;
        const bool available = valid && person.directory == catalogFolder && catalogMatches(snapshot, picker, catalogFolder);
        if (pickerView(ui, area, agents ? person.agent : person.model, available, agents ? "Set agent" : "Set model")) {
            const auto live = runtime.view();
            const auto *selected = live && binding.connection(*live) && catalogMatches(*live, picker, catalogFolder) ?
                (agents ? &live->agents : &live->models) : nullptr;
            if (!selected || std::ranges::find(*selected, picked, &Item::id) == selected->end()) {
                customError = "This catalog entry is no longer available.";
            } else if (send(runtime, agents ? "agent" : "model", picked)) {
                picker = List::None;
                focus.id = agents ? "agents" : "models";
            }
        }
        return;
    }
    const Rect left{area.x, area.y, area.width * .55f, area.height};
    const Rect right{left.x + left.width + 8, area.y, area.width - left.width - 8, area.height};
    ui.panel(left);
    ui.panel(right);
    const Rect main = inset(left, 12);
    const Rect actions = inset(right, 12);
    const float buttonHeight = ui.touchLayout ? 49 : 34;
    const float step = buttonHeight + 5;
    const float textHeight = ui.touchLayout ? 30 : 23;
    const bool editable = valid && !person.archived;
    const float renameWidth = ui.touchLayout ? 144 : 107;
    ui.one(ui.type.bold, "Title", {main.x, main.y, main.width, textHeight}, 15, muted);
    const bool changed = ui.input({main.x, main.y + textHeight, main.width - renameWidth - 6, buttonHeight},
                                  title, "rename.title", "Display title", false, 320, editable);
    if constexpr (UI::deviceInput) {
        if (changed) inspector.finishTitleEdit();
        if (ui.editorOpened) inspector.editorTitle = title.text;
    }
    if (ui.button({main.x + main.width - renameWidth, main.y + textHeight, renameWidth, buttonHeight},
                  "Rename", "rename.submit", editable && !blank(title.text) && title.text != person.title))
        send(runtime, "rename", title.text);

    float y = main.y + textHeight * 2 + step;
    ui.one(ui.type.bold, "Agent and model", {main.x, y, main.width, textHeight}, 15, muted);
    y += textHeight;
    const auto choose = [&](List list, const string &value) {
        picker = list;
        pickerSearch.set({});
        picked = value;
        pickerTop = 0;
        focus.id = "picker.search";
        catalogFolder = person.directory;
        server(runtime, "catalog", person.directory);
    };
    const float half = (main.width - 6) / 2;
    if (ui.button({main.x, y, half, buttonHeight}, "Choose agent", "agents", editable)) choose(List::Agents, person.agent);
    if (ui.button({main.x + half + 6, y, half, buttonHeight}, "Choose model", "models", editable))
        choose(List::Models, person.model);
    y += step;
    ui.one(ui.type.mono, person.agent.empty() ? "Default" : person.agent, {main.x, y, half, textHeight}, 14, muted);
    ui.one(ui.type.mono, person.model.empty() ? "Unavailable" : person.model,
           {main.x + half + 6, y, half, textHeight}, 14, muted);
    y += textHeight + 12;
    ui.groove(main.x, y - 5, main.width);
    for (int i : {0, 1}) {
        const float left = main.x + i * (half + 6);
        ui.one(ui.type.bold, i ? "Tokens" : "Cost", {left, y, half, textHeight}, 15, muted);
        ui.one(ui.type.mono, i ? std::to_string(person.tokens) : cost(person.cost),
               {left, y + textHeight, half, textHeight}, 18);
    }
    y += textHeight * 2 + 6;
    if (person.context && person.context->limit > 0) {
        const auto [used, limit] = *person.context;
        const double ratio = std::clamp(double(used) / limit, 0., 1.);
        const auto percent = int(std::round(100 * ratio));
        const Color color = percent >= 90 ? amber : rgb(0xb6d5f1);
        const float valueWidth = ui.touchLayout ? 85 : 59;
        ui.one(ui.type.bold, "Context", {main.x, y, 117, textHeight}, 16);
        ui.one(ui.type.regular, std::to_string(used) + " of " + std::to_string(limit),
               {main.x + 121, y, main.width - 125 - valueWidth, textHeight}, 16, muted);
        ui.center(ui.type.bold, std::to_string(percent) + "%",
                  {main.x + main.width - valueWidth, y, valueWidth, textHeight}, 16, color);
        const Rect track{main.x, y + textHeight + 2, main.width, 10};
        ui.bevel(track, deep, true);
        ui.fill({track.x + 2, track.y + 2, float((track.width - 4) * ratio), track.height - 4}, color);
        y += textHeight + 17;
    }
    if (!person.directory.empty() && y + textHeight <= main.y + main.height) {
        ui.type.icons.draw(Icon::Folder, ui.screen({main.x, y, textHeight, textHeight}));
        ui.one(ui.type.mono, person.directory, {main.x + textHeight + 6, y, main.width - textHeight - 6, textHeight}, 15, muted);
    }

    const float x = actions.x, w = actions.width;
    y = actions.y;
    if (ui.button({x, y, w, buttonHeight}, "Refresh session", "refresh", valid) && send(runtime, "refresh"))
        send(runtime, "usage");
    y += step;
    if (ui.button({x, y, w, buttonHeight}, "Reload conversation", "reload.replies", valid) && send(runtime, "messages"))
        send(runtime, "usage");
    y += step;
    if (ui.button({x, y, (w-6)*.5f, buttonHeight}, "Copy", "copy", editable)) {
        open(Page::Copy, person.id, Page::Inspect);
        return;
    }
    if (ui.button({x+(w+6)*.5f,y,(w-6)*.5f,buttonHeight},"Forks","forks",editable || !person.fork.source.empty())) {
        if (person.fork.source.empty()) compare(snapshot,person.id,Page::Inspect);
        else compare(snapshot,person.fork.source,Page::Inspect,person.id);
        return;
    }
    y += step;
    if (ui.button({x, y, w, buttonHeight}, "Hire child", "hire.child", editable)) {
        open(Page::Spawn, person.id, Page::Inspect);
        return;
    }
    y += step;
    if (!UI::deviceInput) {
        if (ui.button({x, y, w, buttonHeight}, "Open Tower", "tower", valid && !snapshot.training)) send(runtime, "tower");
        y += step;
    }
    y += 8;
    if (confirm == Confirm::None) {
        if (ui.button({x, y, w, buttonHeight}, "Interrupt execution", "interrupt", editable && person.running))
            confirm = Confirm::Interrupt;
        if (ui.button({x, y + step, w, buttonHeight}, person.archived ? "Restore session" : "Archive session", "archive", valid)) {
            if (person.archived) send(runtime, "restore");
            else confirm = Confirm::Archive;
        }
    } else {
        const bool interrupt = confirm == Confirm::Interrupt;
        ui.block(interrupt ? "Stop this execution and keep queued input." : "Archive this session and keep its history.",
                 {x, y, w, 2 * textHeight}, 15, muted, 2);
        y += 2 * textHeight;
        if (ui.button({x, y, w * .62f, buttonHeight}, interrupt ? "Confirm stop" : "Confirm archive", "confirm", valid, true)) {
            if (send(runtime, interrupt ? "interrupt" : "archive")) confirm = Confirm::None;
        }
        if (ui.button({x + w * .62f + 6, y, w * .38f - 6, buttonHeight}, "Cancel", "keep")) confirm = Confirm::None;
    }
}

void Menu::Impl::requests(UI &ui, Runtime &runtime, const Snapshot &snapshot, const Person &person) {
    const Rect area = inspectArea;
    if (person.requests.empty()) {
        empty(ui, area, "No open requests", "");
        return;
    }
    const auto found = std::ranges::find(person.requests, inspector.requestID, &Request::id);
    const bool present = found != person.requests.end();
    const size_t index = present ? size_t(found - person.requests.begin()) : 0;
    const float buttonHeight = ui.touchLayout ? 50 : 34;
    const float end = area.x + area.width;
    const float bottom = area.y + area.height;
    const auto select = [&](size_t at) {
        clearInput();
        inspector.select(person.requests[at]);
        documentTop = 0;
        reviewed = false;
        reviewSerial = reviewNext = 0;
        customError.clear();
        worker.retire(std::move(projection));
    };
    float y = area.y;
    if (!present || person.requests.size() > 1) {
        const string position = present ? std::to_string(index + 1) + " of " + std::to_string(person.requests.size()) :
            "Request closed";
        ui.one(ui.type.regular, position, {area.x + 8, y, area.width - 340, buttonHeight}, 15, muted);
        if (present && ui.button({end - 308, y, 147, buttonHeight}, "Previous", "request.prev", index > 0,
                                 false, false, Icon::Count, {}, index > 0 ? padRequest(person.requests[index - 1]) : "")) {
            select(index - 1);
            return;
        }
        const size_t next = present ? index + 1 : 0;
        if (ui.button({end - 153, y, 153, buttonHeight}, present ? "Next" : "Show open", "request.next",
                      next < person.requests.size(), false, false, Icon::Count, {},
                      next < person.requests.size() ? padRequest(person.requests[next]) : "")) {
            select(next);
            return;
        }
        y += buttonHeight + 6;
    }
    if (!present) return;
    const auto &request = *found;
    const bool valid = !person.archived && binding.validate(snapshot);
    if (!request.permission) {
        if (person.archived) {
            ui.one(ui.type.regular, "Restore this session to answer requests.",
                   {area.x + 8, y, area.width - 16, buttonHeight}, 15, muted);
            y += buttonHeight;
        }
        formView(ui, runtime, snapshot, request, valid, {area.x, y, area.width, bottom - y});
        return;
    }
    const bool fresh = projection && projection->documentFound && projection->query.formVersion == request.formVersion;
    const bool decision = valid && request.canReply() && fresh && reviewSerial == projection->documentSerial;
    if (fresh && reviewSerial != projection->documentSerial) {
        reviewSerial = projection->documentSerial;
        documentTop = reviewNext = 0;
        reviewed = false;
    }
    document(ui, {area.x, y, area.width, bottom - y - buttonHeight - 8}, "No permission details.");
    const bool allow = decision && reviewed && !blank(request.detail);
    y = bottom - buttonHeight;
    const string key = "permission." + std::to_string(request.formVersion) + ".";
    const string identity = padRequest(request) + '\0' + std::to_string(reviewSerial);
    if (ui.button({area.x, y, 174, buttonHeight}, "Allow once", key + "once", allow, true, false,
                  Icon::Count, {}, identity)) {
        if (projection->requestTitle != request.title || projection->requestDetail != request.detail)
            customError = "This request changed. Read the updated details before allowing it.";
        else send(runtime, "permission", "once", request.id, {}, {}, &request);
    }
    if (ui.button({area.x + 182, y, 137, buttonHeight}, "Reject", key + "reject", decision, false, false,
                  Icon::Count, {}, identity)) {
        send(runtime, "permission", "reject", request.id, {}, {}, &request);
    }
    const string status = person.archived ? "Restore this session to answer requests." :
        request.formReply == FormReply::Pending ? "Waiting for OpenCode…" :
        !request.formError.empty() ? request.formError : blank(request.detail) ? "Full details required" :
        !allow && valid ? "Read all details to allow." : "";
    ui.one(ui.type.regular, status, {area.x + 332, y, area.width - 332, buttonHeight}, 14, muted);
}

void Menu::Impl::formView(UI &ui, Runtime &runtime, const Snapshot &snapshot, const Request &request, bool valid, Rect area) {
    auto &form = inspector.form;
    if (form.version != request.formVersion) {
        inspector.select(request);
        valid = false;
        documentTop = reviewNext = 0;
        reviewed = false;
    }
    if (!request.formUnavailable.empty()) {
        ui.block(request.formUnavailable, inset(area, 12), 17, muted, 4);
        if (!UI::deviceInput && ui.button({area.x, area.y + 110, 177, 34}, "Open Tower", "form.tower", valid && !snapshot.training))
            send(runtime, "tower");
        return;
    }
    const bool editable = valid && request.canReply();
    if (form.review != Document::None) {
        formReview(ui, runtime, snapshot, request, valid, editable, area);
        return;
    }
    if (form.dirty) form.validate(request);
    const float lineStep = ui.touchLayout ? 54 : 39;
    const float buttonHeight = ui.touchLayout ? 50 : 34;
    const Rect sheet{area.x, area.y, area.width,
                     std::max(lineStep, std::floor((area.height - buttonHeight - 8) / lineStep) * lineStep)};
    const size_t visible = size_t(sheet.height / lineStep);
    const auto textInput = [](const Field &field) {
        return forms::numeric(field) || (field.type == "string" && (!field.hasChoices || field.custom)) ||
            (forms::multiple(field) && field.custom);
    };
    const auto multiline = [](const Field &field) { return !forms::numeric(field); };
    const auto rules = [](const Field &field) {
        return field.pattern || field.minimum || field.maximum || field.minLength || field.maxLength ||
            field.minItems || field.maxItems || !field.format.empty();
    };
    size_t total = !request.detail.empty() || !request.title.empty();
    for (size_t i = 0; i < request.fields.size(); ++i) {
        if (!form.check.visible[i]) continue;
        const auto &field = request.fields[i];
        total += 1;
        if (forms::external(field) || field.type == "boolean") ++total;
        else total += field.choices.size();
        if (textInput(field)) total += multiline(field) ? 2 : 1;
    }
    ui.panel(sheet);
    ui.scroll(sheet, form.top, visible, total, "form.scroll", true, lineStep, {}, false);
    if (focus.id.starts_with("field.")) {
        const size_t limit = total > visible ? total - visible : 0;
        if (UI::pressed(KEY_PAGE_DOWN)) form.top = std::min(limit, form.top + visible - 1);
        if (UI::pressed(KEY_PAGE_UP)) form.top = form.top > visible - 1 ? form.top - visible + 1 : 0;
    }
    if (form.top <= form.reviewedThrough) form.reviewedThrough = std::max(form.reviewedThrough, form.top + visible);
    ui.cut(sheet);
    size_t cursor = 0;
    const auto location = [&](size_t height = 1) {
        const size_t row = cursor;
        cursor += height;
        const float local = float(int(row) - int(form.top));
        return Rect{sheet.x + 7, sheet.y + local * lineStep + 2, sheet.width - 22, height * lineStep - 4};
    };
    const auto onSheet = [&](Rect r) { return r.y < sheet.y + sheet.height && r.y + r.height > sheet.y; };
    const auto beginReview = [&](Document mode, size_t field = 0, size_t choice = 0) {
        clearInput();
        form.review = mode;
        form.field = field;
        form.choice = choice;
        form.copied = false;
        documentTop = reviewNext = 0;
        reviewed = false;
        focus.id = "document";
    };
    if (!request.detail.empty() || !request.title.empty()) {
        const auto intro = location();
        if (onSheet(intro) && ui.button(intro, request.title.empty() ? "Read request" : request.title, "form.intro"))
            beginReview(Document::FormIntro);
    }
    for (size_t i = 0; i < request.fields.size(); ++i) {
        auto &value = form.fields[i];
        if (!form.check.visible[i]) continue;
        const auto &field = request.fields[i];
        const string prefix = fieldPrefix(request, i);
        Rect label = location();
        if (onSheet(label)) {
            if (forms::multiple(field) && !field.required) {
                label.width -= 182;
                if (ui.button({label.x + label.width + 10, label.y, 172, label.height}, "Clear answer", prefix + "clear",
                              editable && value.supplied)) {
                    value = {};
                    form.dirty = true;
                }
            }
            const string fieldTitle = forms::label(field) + (field.required || forms::external(field) ? "  *" : "");
            if (!field.description.empty() || (!forms::external(field) && rules(field)) ||
                ui.measure(ui.type.bold, fieldTitle, 17) > label.width) {
                label.width -= 176;
                if (ui.button({label.x + label.width + 8, label.y, 168, label.height}, "Read details", prefix + "details"))
                    beginReview(forms::external(field) ? Document::FieldDetails : Document::FormField, i);
            }
            ui.one(ui.type.bold, fieldTitle, label, 17);
        }
        if (forms::external(field)) {
            const auto row = location();
            if (!onSheet(row)) continue;
            if (ui.button({row.x, row.y, 210, row.height}, "Review URL", prefix + "review", true, false, value.acknowledged))
                beginReview(Document::FormField, i);
            if (value.acknowledged) {
                ui.one(ui.type.regular, "Acknowledged", {row.x + 225, row.y, 157, row.height}, 15, muted);
                if (ui.button({row.x + 385, row.y, 100, row.height}, "Clear", prefix + "clear", editable)) {
                    value.acknowledged = false;
                    form.dirty = true;
                }
            }
            continue;
        }
        if (field.type == "boolean") {
            const Rect row = location();
            if (!onSheet(row)) continue;
            if (ui.button({row.x, row.y, 143, row.height}, "Yes", prefix + "yes", editable, false,
                          value.supplied && value.edit.text == "true")) {
                value.edit.set("true");
                value.supplied = true;
                form.dirty = true;
            }
            if (ui.button({row.x + 154, row.y, 143, row.height}, "No", prefix + "no", editable, false,
                          value.supplied && value.edit.text == "false")) {
                value.edit.set("false");
                value.supplied = true;
                form.dirty = true;
            }
            if (!field.required && ui.button({row.x + 308, row.y, 105, row.height}, "Clear", prefix + "clear",
                                            editable && value.supplied)) {
                value.supplied = false;
                form.dirty = true;
            }
            continue;
        }
        for (size_t j = 0; j < field.choices.size(); ++j) {
            const auto &choice = field.choices[j];
            const Rect row = location();
            if (!onSheet(row)) continue;
            const auto existing = std::ranges::find(value.selected, choice.value);
            const bool multi = forms::multiple(field);
            const bool checked = multi ? existing != value.selected.end() : value.supplied && value.edit.text == choice.value;
            const string text = (multi ? (checked ? "[x]  " : "[ ]  ") : "") +
                (choice.label.empty() ? choice.value : choice.label);
            const bool reviewChoice = !choice.description.empty() || ui.measure(ui.type.bold, text, 16) > row.width - 22;
            const float buttonWidth = row.width - (reviewChoice ? 175 : 0);
            if (ui.button({row.x, row.y, buttonWidth, row.height}, text, prefix + "choice." + std::to_string(j),
                          editable, false, checked)) {
                value.supplied = multi || !checked || field.required;
                if (!multi) value.edit.set(value.supplied ? choice.value : "");
                else if (checked) value.selected.erase(existing);
                else value.selected.push_back(choice.value);
                form.dirty = true;
            }
            if (reviewChoice &&
                ui.button({row.x + buttonWidth + 7, row.y, 168, row.height}, "Read details", prefix + "choice.details." + std::to_string(j)))
                beginReview(Document::Choice, i, j);
        }
        if (!textInput(field)) continue;
        const bool multipleLines = multiline(field);
        const Rect r = location(multipleLines ? 2 : 1);
        if (!onSheet(r)) continue;
        string placeholder = field.placeholder;
        if (placeholder.empty()) placeholder = forms::multiple(field) ? "Enter one custom value per line" :
            field.custom && !field.choices.empty() ? "Enter a custom value" : "Enter a value";
        if (ui.input(r, value.edit, prefix + "value", placeholder, multipleLines, forms::maxInput, editable)) {
            if (forms::multiple(field)) {
                value.custom.clear();
                for (const auto &span : lines(value.edit.text, int(forms::maxInput), false)) {
                    auto text = value.edit.text.substr(span.begin, span.end - span.begin);
                    if (!text.empty()) value.custom.push_back(std::move(text));
                }
            }
            value.supplied = !value.edit.text.empty() || !value.selected.empty();
            form.dirty = true;
        }
    }
    ui.uncut();
    ui.scrollbar(sheet, form.top, visible, total);
    const bool complete = form.reviewedThrough >= total;
    const bool actionable = editable && form.check.problem.empty() && !form.dirty && complete && form.review == Document::None;
    const float y = area.y + area.height - buttonHeight;
    if (ui.button({area.x, y, 189, buttonHeight}, "Send answer", "form.send", actionable, true, false,
                  Icon::Count, {}, padRequest(request))) {
        send(runtime, "answer", form.check.answer.dump(), request.id, {}, {}, &request);
    }
    const string hint = request.formReply == FormReply::Pending ? "Waiting for OpenCode to confirm the answer…" :
        !request.formError.empty() ? request.formError : !complete ? "Scroll to review the full form." : form.check.problem;
    ui.one(ui.type.regular, hint, {area.x + 200, y, area.width - 200, buttonHeight}, 15,
           request.formError.empty() ? muted : amber);
}

void Menu::Impl::formReview(UI &ui, Runtime &runtime, const Snapshot &snapshot, const Request &request,
                            bool valid, bool editable, Rect area) {
    auto &form = inspector.form;
    const float buttonHeight = ui.touchLayout ? 50 : 34;
    const auto *field = form.field < request.fields.size() ? &request.fields[form.field] : nullptr;
    const bool external = field && form.review == Document::FormField && forms::external(*field);
    const bool fresh = projection && projection->documentFound && projection->query.document == form.review &&
        projection->query.request == request.id && projection->query.formVersion == request.formVersion &&
        projection->query.field == form.field && projection->query.choice == form.choice;
    const float top = area.y + area.height - buttonHeight;
    const float left = area.x;
    const Rect content{left, area.y, area.width, top - area.y - 8};
    if (fresh) document(ui, content, external ? "No destination supplied." : "No additional details.");
    else empty(ui, content, "Reading details…", "");
    if (ui.button({left, top, 171, buttonHeight}, "Back to form", "form.review.back")) {
        const string prefix = fieldPrefix(request, form.field);
        if (form.review == Document::FormIntro) focus.id = "form.intro";
        else if (form.review == Document::Choice) focus.id = prefix + "choice.details." + std::to_string(form.choice);
        else focus.id = prefix + (external ? "review" : "details");
        form.review = Document::None;
        clearInput();
        return;
    }
    if (!external) return;
    const bool allowed = valid && fresh && reviewed && projection->copyableURL;
    const auto current = [&] {
        const auto live = runtime.view();
        const auto *person = live ? binding.validate(*live) : nullptr;
        if (!person || !sameConnection(*live, snapshot)) return false;
        const auto found = std::ranges::find(person->requests, request.id, &Request::id);
        return found != person->requests.end() && !found->permission && found->formVersion == request.formVersion &&
            form.field < found->fields.size() && found->fields[form.field].url == field->url;
    };
    const string identity = padRequest(request) + '\0' + std::to_string(form.field);
    if (ui.button({left + 179, top, 133, buttonHeight}, "Copy URL", "form.url.copy", allowed,
                  false, false, Icon::Count, {}, identity)) {
        if (current()) {
            UI::copy(field->url);
            form.copied = true;
        } else customError = "The external destination changed. Review it again.";
    }
    if (ui.button({left + 320, top, 184, buttonHeight}, "Acknowledge", "form.url.ack",
                  allowed && editable && !form.fields[form.field].acknowledged, true, false, Icon::Count, {}, identity)) {
        if (current()) {
            form.fields[form.field].acknowledged = true;
            form.dirty = true;
            form.review = Document::None;
            focus.id = fieldPrefix(request, form.field) + "review";
            clearInput();
        } else customError = "The external destination changed. Review it again.";
    }
    const string hint = fresh && !projection->copyableURL ? "This URL cannot be copied." :
        form.fields[form.field].acknowledged ? "Acknowledged" :
        !reviewed ? "Read the full destination." :
        form.copied ? "URL copied. Complete the external step." : "Complete the external step first.";
    ui.block(hint, {left + 515, top, area.width - 515, buttonHeight}, 13, muted, 2);
}

bool Menu::Impl::pickerView(UI &ui, Rect area, const string &active, bool enabled, const string &commit) {
    ui.panel(area);
    const bool folders = picker == List::Folders;
    ui.label(folders ? "KNOWN DIRECTORIES" : picker == List::Agents ? "AGENT CATALOG" : "MODEL CATALOG",
             area.x + 17, area.y + 13, amber);
    if (ui.button({area.x + area.width - 115, area.y + 7, 98, ui.touchLayout ? 41.f : 28.f}, "Back", "picker.back")) {
        picker = List::None;
        focus.id.clear();
        clearInput();
        return false;
    }
    const float headerHeight = ui.touchLayout ? 53 : 37;
    const float searchHeight = ui.touchLayout ? 46 : 34;
    const float commitHeight = ui.touchLayout ? 49 : 31;
    const Rect searchArea{area.x + 17, area.y + headerHeight, area.width - 34, searchHeight};
    if (ui.input(searchArea, pickerSearch, "picker.search", "Filter this list", false, 320)) pickerTop = 0;
    const float listY = headerHeight + searchHeight + 8;
    const Rect listArea{area.x + 17, area.y + listY, area.width - 34, area.height - listY - commitHeight - 20};
    const float step = ui.touchLayout ? 59 : 37;
    const size_t visible = size_t(std::max(1.0f, std::floor(listArea.height / step)));
    const size_t total = projection ? projection->items.size() : 0;
    ui.scroll(listArea, pickerTop, visible, total, "picker.list", false, step, {}, false);
    std::optional<size_t> selectionIndex;
    if (focus.id == "picker.list" || focus.id == "picker.search") {
        if (total && (UI::pressed(KEY_UP) || UI::pressed(KEY_DOWN) || UI::pressed(KEY_PAGE_UP) || UI::pressed(KEY_PAGE_DOWN))) {
            const size_t last = total - 1;
            const size_t end = std::min(last, pickerTop + visible - 1);
            size_t position = pickerTop;
            for (size_t i = pickerTop; i <= end; ++i) if (projection->items[i].id == picked) position = i;
            if (UI::pressed(KEY_UP) && position) --position;
            if (UI::pressed(KEY_DOWN) && position < last) ++position;
            if (UI::pressed(KEY_PAGE_UP)) position = position > visible ? position - visible : 0;
            if (UI::pressed(KEY_PAGE_DOWN)) position = std::min(position + visible, last);
            picked = projection->items[position].id;
            selectionIndex = position;
            if (position < pickerTop) pickerTop = position;
            if (position >= pickerTop + visible) pickerTop = position - visible + 1;
        }
    }
    if (!total) ui.one(ui.type.regular, projection && projection->catalogReady ? "No matching entries" :
                       folders ? "Reading…" : "Waiting for the catalog at this directory…",
                       {listArea.x, listArea.y + 6, listArea.width, 26}, 16, muted);
    for (size_t i = pickerTop; i < total && i < pickerTop + visible; ++i) {
        const auto &item = projection->items[i];
        const Rect row{listArea.x, listArea.y + (i - pickerTop) * step, listArea.width - 8, step - 3};
        const bool currentItem = item.id == active;
        if (ui.target(row, "", enabled, false, item.id, "picker.item." + item.id,
                      std::to_string(int(picker)) + '\0' + catalogFolder)) {
            focus.id = "picker.list";
            picked = item.id;
            selectionIndex = i;
        }
        const bool selected = item.id == picked;
        if (selected) selectionIndex = i;
        ui.fill(row, selected ? highlight : ui.over(row) ? tile : deep);
        const float width = row.width - (currentItem ? (ui.touchLayout ? 118 : 83) : 21);
        const Color titleColor = selected ? amber : paper;
        if (item.label == item.id) ui.one(ui.type.regular, item.label, {row.x + 10, row.y, width, row.height}, 16, titleColor);
        else {
            const float line = row.height / 2;
            ui.one(ui.type.bold, item.label, {row.x + 10, row.y, width, line}, 15, titleColor);
            ui.one(ui.type.mono, item.id, {row.x + 10, row.y + line, width, line}, 12, muted);
        }
        if (currentItem) ui.one(ui.type.regular, "Current", {row.x + row.width - (ui.touchLayout ? 105 : 70),
                                row.y, ui.touchLayout ? 100.f : 65.f, row.height}, 13, muted);
    }
    ui.scrollbar(listArea, pickerTop, visible, total);
    const bool canSet = enabled && selectionIndex.has_value() && !picked.empty();
    return ui.button({area.x + 17, area.y + area.height - commitHeight - 11, area.width - 34, commitHeight},
                     commit, "picker.commit", canSet, true, false, Icon::Count, {},
                     std::to_string(int(picker)) + '\0' + catalogFolder + '\0' + picked) ||
        (canSet && focus.id == "picker.list" && ui.enter);
}

void Menu::Impl::spawn(UI &ui, Runtime &runtime, const std::shared_ptr<const Snapshot> &snapshot, const Person *person) {
    const bool connected = binding.connection(*snapshot);
    const bool parent = person && !person->archived && binding.validate(*snapshot);
    const float tabHeight = ui.touchLayout ? 54 : 40;
    const float editHeight = ui.touchLayout ? 48 : 36;
    if (ui.button({24, 105, 229, tabHeight}, "Primary session", "spawn.root", true, false, !child && !spawnProps)) {
        if (child) selectedAgent.clear();
        child = false;
        spawnProps = false;
    }
    if (ui.button({261, 105, 221, tabHeight}, "Child session", "spawn.child", !target.empty(), false, child && !spawnProps)) {
        if (!child) selectedAgent.clear();
        child = true;
        spawnProps = false;
    }
    if (ui.button({490, 105, 262, tabHeight}, "Office props", "spawn.prop", true, false, spawnProps)) spawnProps = true;
    if (spawnProps) {
        if (equipment(ui, true, {})) return;
        footer(ui);
        return;
    }
    const Rect work{24, 170, 746, 412};
    ui.panel(work);
    if (child) {
        ui.one(ui.type.bold, "Parent", {43, 183, 704, 26}, 15, muted);
        ui.one(ui.type.bold, person ? personName(*person) : "Parent unavailable", {43, 207, 704, 36}, 21);
        if (person) ui.one(ui.type.mono, person->directory, {43, 241, 704, 26}, 15, muted);
    } else {
        ui.one(ui.type.bold, "Working directory", {43, 183, 704, 26}, 15, muted);
        if (ui.input({43, 212, 708, editHeight}, folder, "spawn.folder", "/path/to/project", false, 4000)) {
            selectedAgent.clear();
            if (picker == List::Agents) picker = List::None;
        }
        if (!folder.text.empty() && !absoluteDirectory(folder.text))
            ui.one(ui.type.regular, "Start the path with /.", {43, 260, 708, 24}, 14, amber);
    }
    ui.one(ui.type.bold, "Title", {43, 285, 704, 24}, 15, muted);
    ui.input({43, 310, 708, editHeight}, title, "spawn.title", "Optional display title", false, 320);
    ui.one(ui.type.bold, "First task", {43, 360, 704, 26}, 15, muted);
    ui.input({43, 388, 708, 109}, draft, "spawn.task", "Optional", true, 16000, connected && (!child || parent),
             UI::DraftTarget{runtime, binding, child});

    const string directory = child && person ? person->directory : folder.text;
    const bool canCreate = connected && !ui.dictating && (child ? parent : absoluteDirectory(directory));
    const auto selectedStillValid = [&] {
        if (selectedAgent.empty()) return true;
        const auto live = runtime.view();
        return live && binding.connection(*live) && catalogFolder == directory &&
            catalogMatches(*live, List::Agents, directory) &&
            std::ranges::find(live->agents, selectedAgent, &Item::id) != live->agents.end();
    };
    if (ui.button({43, 517, 235, ui.touchLayout ? 50.f : 39.f}, child ? "Hire child" : "Create session", "spawn.commit", canCreate, true)) {
        if (!selectedStillValid()) customError = "Choose an agent from the current catalog or use the default.";
        else {
            const bool sent = child ? send(runtime, "child", {}, title.text, draft.text, selectedAgent) :
                server(runtime, "create", directory, title.text, draft.text, selectedAgent);
            if (sent) {
                close();
                return;
            }
        }
    }
    if (!connected) ui.label("Service unavailable", 295, 540, amber);
    else if (child && !parent) ui.label("The parent is unavailable or changed.", 295, 540, amber, 13);

    const Rect options{790, 170, 386, 412};
    if (picker == List::None) {
        ui.panel(options);
        if (!child && ui.button({807, 203, 352, editHeight}, "Choose directory", "spawn.folders")) {
            picker = List::Folders;
            pickerSearch.set({});
            picked = folder.text;
            pickerTop = 0;
            focus.id = "picker.search";
        }
        ui.one(ui.type.regular, selectedAgent.empty() ? "Agent: service default" : "Agent: " + selectedAgent,
               {807, 281, 352, 32}, 17);
        if (ui.button({807, 322, 352, editHeight}, "Choose agent", "spawn.agents",
                      connected && absoluteDirectory(directory) && (!child || parent))) {
            catalogFolder = directory;
            picker = List::Agents;
            pickerSearch.set({});
            picked = selectedAgent;
            pickerTop = 0;
            focus.id = "picker.search";
            server(runtime, "catalog", directory);
        }
        if (!selectedAgent.empty() && ui.button({807, 379, 352, editHeight}, "Use service default", "spawn.default"))
            selectedAgent.clear();
    } else {
        Query wanted;
        wanted.state = snapshot;
        wanted.listSearch = pickerSearch.text;
        wanted.list = picker;
        if (picker == List::Agents) wanted.catalogDirectory = catalogFolder;
        query(std::move(wanted));
        const auto shown = picker;
        if (pickerView(ui, options, shown == List::Folders ? folder.text : selectedAgent,
                       shown == List::Folders || (connected && catalogMatches(*snapshot, shown, catalogFolder)),
                       shown == List::Folders ? "Use directory" : "Use agent")) {
            if (shown == List::Folders && absoluteDirectory(picked)) {
                if (folder.text != picked) selectedAgent.clear();
                folder.set(picked);
            } else if (shown == List::Agents) selectedAgent = picked;
            picker = List::None;
            focus.id.clear();
        }
    }
    footer(ui);
}

void Menu::Impl::tools(UI &ui, const string &worldFocus) {
    for (int i = 0; i < numberedTools; ++i) {
        if (!ui.ctrl && !ui.alt && IsKeyPressed(KEY_ONE + i)) {
            toolGrid.selected = i;
            result(Action::Equip, {}, i);
            return;
        }
    }
    if (ui.button({24, 105, 178, 54}, "Tools", "equipment.tools", true, false, !spawnProps)) spawnProps = false;
    if (ui.button({210, 105, 218, 54}, "Office props", "equipment.props", true, false, spawnProps)) spawnProps = true;
    if (!equipment(ui, spawnProps, worldFocus)) footer(ui);
}

bool Menu::Impl::equipment(UI &ui, bool showProps, const string &worldFocus) {
    constexpr Rect grid{24, 170, 800, 412};
    constexpr Rect preview{838, 170, 338, 412};
    auto &items = showProps ? propGrid : toolGrid;
    const int count = showProps ? int(props.size()) : int(Tool::Count);
    const int capacity = EquipmentGrid::capacity;
    const bool largeLabels = !showProps && ui.touchLayout;
    const int columns = showProps ? EquipmentGrid::columns :
                        largeLabels ? EquipmentGrid::touchColumns : EquipmentGrid::toolColumns;
    const int delta = int(UI::pressed(KEY_RIGHT)) - int(UI::pressed(KEY_LEFT)) +
                      columns * (int(UI::pressed(KEY_DOWN)) - int(UI::pressed(KEY_UP)));
    if (delta) items.move(delta, count);
    if (IsKeyPressed(KEY_HOME)) items.selected = 0;
    if (IsKeyPressed(KEY_END)) items.selected = count - 1;
    if (delta || IsKeyPressed(KEY_HOME) || IsKeyPressed(KEY_END)) focus.id = items.id(showProps);
    if (showProps) {
        const bool prev = ui.button({778, 105, 151, 54}, "Previous", "props.prev", items.first() > 0);
        const bool next = ui.button({1045, 105, 131, 54}, "Next", "props.next", items.first() + capacity < count);
        int page = int(next || UI::pressed(KEY_PAGE_DOWN)) - int(prev || UI::pressed(KEY_PAGE_UP)) + ui.pad.page();
        if (ui.over(grid)) {
            const float wheel = GetMouseWheelMove();
            page += int(wheel < 0) - int(wheel > 0);
        }
        if (touch.dragged && touch.finger >= 0 && contains(grid, {touch.startX, touch.startY}))
            page += touch.steps(180);
        if (page) {
            items.page(std::clamp(page, -1, 1), count);
            focus.id = items.id(true);
            ui.enter = false;
        }
        ui.center(ui.type.regular, std::to_string(items.first() / capacity + 1) + " of " +
                  std::to_string((count + capacity - 1) / capacity), {929, 105, 116, 54}, 18, muted);
    }

    const auto model = [&](int index, Rect area) {
        if (showProps) ui.type.icons.prop(index, ui.screen(area));
        else ui.type.icons.tool(Tool(index), ui.screen(area));
    };
    ui.panel(grid);
    const int first = showProps ? items.first() : 0;
    const int end = showProps ? std::min(count, first + capacity) : count + 1;
    for (int i = first; i < end; ++i) {
        const int cell = i - first;
        const float stride = (grid.width - 12) / columns;
        const float height = (grid.height - 12) / (largeLabels ? 3 : 2);
        const bool hire = !showProps && i == count;
        const int span = hire ? columns - (cell % columns) : 1;
        const Rect card{grid.x + 10 + (cell % columns) * stride, grid.y + 10 + (cell / columns) * height,
                        stride * span - 8, height - 8};
        const string id = hire ? "tools.hire" : EquipmentGrid{i}.id(showProps);
        const bool clicked = ui.target(card, id, true, hire, {}, id);
        const bool focused = focus.id == id;
        if (hire && clicked) {
            open(Page::Spawn, worldFocus, Page::Tools);
            child = false;
            return true;
        }
        if (!hire && (clicked || (focused && focus.advance))) items.selected = i;
        const bool selected = !hire && items.selected == i;
        const bool pressed = ui.held(card, id);
        ui.bevel(card, selected || pressed ? deep : focused || ui.over(card) ? highlight : tile, selected || pressed);
        const float shift = pressed ? 1.f / ui.scale : 0;
        const string label = hire ? "Hire a session" : showProps ? props[i] : toolName(Tool(i));
        const float fontSize=showProps ? 19.f : 16.f;
        const size_t split = ui.measure(ui.type.bold, label, fontSize) > card.width - 8 ? label.find(' ') : string::npos;
        const float textHeight = split == string::npos ? largeLabels ? 32.f : 41.f : 56.f;
        const Rect image{card.x + 6 + shift, card.y + 4 + shift, card.width - 12, card.height - textHeight - 10};
        if (hire) ui.type.icons.draw(Icon::Hire, ui.screen(inset(image, 16)));
        else model(i, image);
        if (!showProps && !hire && i<numberedTools && !ui.touchLayout) {
            ui.bevel({card.x + 7, card.y + 7, 26, 26}, well, true);
            ui.center(ui.type.mono, std::to_string(i + 1), {card.x + 7, card.y + 7, 26, 26}, 17, muted);
        }
        const Color color = selected || focused ? amber : paper;
        Rect caption{card.x + 4 + shift, card.y + card.height - textHeight - 5 + shift,
                     card.width - 8, textHeight};
        if (split == string::npos) ui.center(ui.type.bold, label, caption, fontSize, color);
        else {
            caption.height *= .5f;
            ui.center(ui.type.bold, label.substr(0, split), caption, fontSize, color);
            caption.y += caption.height;
            ui.center(ui.type.bold, label.substr(split + 1), caption, fontSize, color);
        }
    }
    ui.panel(preview);
    model(items.selected, {848, 177, 318, 223});
    static_assert(std::size(EquipmentGrid::descriptions) == int(Tool::Count));
    const string_view description = showProps ? "Leave room in front of you." : EquipmentGrid::descriptions[items.selected];
    ui.block(description, {856, 411, 302, 92}, 17, muted, 3);
    const string action = showProps ? "Place" : "Equip";
    if (ui.button({852, 509, 310, 59}, action, "apply." + items.id(showProps), true, true) ||
        (ui.enter && focus.id == items.id(showProps))) {
        if (showProps) result(Action::Prop, props[items.selected]);
        else result(Action::Equip, {}, items.selected);
        return true;
    }
    return false;
}

void Menu::Impl::compose(UI &ui, Runtime &runtime, const Snapshot &snapshot, const Person *person) {
    const bool note = current == Page::Note;
    const bool steer = current == Page::Coffee;
    const bool valid = note ? binding.connection(snapshot) : (person && binding.validate(snapshot) && !person->archived);
    ui.panel({24, 117, 1152, 465});
    if (!note) ui.one(ui.type.bold, person ? personName(*person) : "Session unavailable", {43, 132, 1104, 37}, 26);
    const string explanation = note ? "Equip your fists and strike an employee to deliver the note." :
        steer ? "This instruction takes effect before the next model call." :
        "This task waits for the current work to finish.";
    const float top = note ? 136 : 177;
    ui.one(ui.type.regular, explanation, {43, top, 1104, 31}, 18, muted);
    if (focus.id.empty() && valid) focus.id = "compose";
    ui.input({43, top + 44, 1114, 446 - top}, draft, "compose", note ? "Enter the note…" : "Enter an instruction…",
             true, 16000, valid, UI::DraftTarget{runtime, binding, !note});
    if (ui.button({43, 511, 220, ui.touchLayout ? 55.f : 43.f}, note ? "Prepare note" : steer ? "Send steer" : "Queue task", "compose.submit",
                  valid && !ui.dictating && !blank(draft.text), true) ||
        (!UI::deviceInput && !ui.dictating && valid && !blank(draft.text) && focus.id == "compose" && ui.ctrl && ui.enter)) {
        if (note) {
            const auto live = runtime.view();
            if (live) {
                if (auto text = binding.takeNote(*live, draft)) result(Action::Note, std::move(*text));
                else close();
            } else close();
        } else if (send(runtime, steer ? "steer" : "queue", draft.text)) close();
        return;
    }
    if (!valid) ui.label("The target is unavailable or changed.", 280, 528, amber, 14);
    footer(ui);
}

void Menu::Impl::copy(UI &ui, Runtime &runtime, const Snapshot &snapshot, const Person *person) {
    ui.panel({24, 117, 1152, 465});
    ui.one(ui.type.bold, person ? personName(*person) : "Session unavailable", {43, 149, 1104, 45}, 27);
    if (person) ui.one(ui.type.mono, person->directory, {43, 223, 1104, 28}, 16, muted);
    ui.block("The new session keeps the conversation history. It starts without a new task.",
             {43, 287, 904, 70}, 17, muted, 3);
    const bool valid = person && binding.validate(snapshot) && !person->archived;
    if (ui.button({43, 408, 222, ui.touchLayout ? 55.f : 42.f}, "Confirm copy", "copy.confirm", valid, true)) {
        if (send(runtime, "fork")) {
            close();
            return;
        }
    }
    if (ui.button({279,408,273,ui.touchLayout ? 55.f : 42.f},"Compare forks","copy.compare",valid)) {
        compare(snapshot,person->id,back);
        return;
    }
    if (!valid) ui.label("The target is unavailable or changed.", 570, 422, amber);
    footer(ui);
}

void Menu::Impl::compare(const Snapshot &snapshot,const string &source,Page exit,string first) {
    if (source.empty()) {
        open(Page::ChooseSource,{},exit);
        return;
    }
    if (!comparison.connected(snapshot) || comparison.view.source!=source ||
        (!first.empty() && comparison.view.ids[0]!=first && comparison.view.ids[1]!=first))
        comparison.choose(snapshot,source,std::move(first));
    else comparison.reload(snapshot);
    open(Page::Forks,source,exit);
    capture(snapshot,source);
}

void Menu::Impl::forkEditor(UI &ui,Runtime &runtime,const Snapshot &snapshot) {
    auto &c=comparison;
    const bool copy=c.asking>=0;
    const int side=copy ? c.asking : c.writing;
    const string label=side ? "B" : "A";
    const auto *source=c.source.validate(snapshot);
    const auto finish=[&] {
        clearInput();
        c.closeEditor();
        focus.reset();
    };
    const bool valid=copy ? source && !source->archived : c.editable(snapshot);
    if (!valid) {
        finish();
        customError="The session changed. Check the selection before continuing.";
        return;
    }
    const Color accent=side ? rgb(0x9fe0c6) : rgb(0xb6d5f1);
    ui.groove(24,404,1152);
    ui.badge({24,416,58,58},label,accent,31);
    if (copy) {
        ui.one(ui.type.bold,"Copy the source history?",{98,416,772,31},22);
        ui.one(ui.type.regular,"The new fork waits for your instruction.",{98,450,772,32},18,muted);
        if (c.view.member(snapshot,side))
            ui.one(ui.type.regular,"The previous fork will keep its work.",{98,484,772,32},18,muted);
    } else {
        const auto &p=*c.view.member(snapshot,side);
        const string address=p.address.empty() ? suiteAddress(p.slot) : p.address;
        ui.one(ui.type.bold,personName(p),{98,412,638,32},21);
        ui.badge({749,412,125,32},address);
        const auto *other=c.view.member(snapshot,1-side);
        const bool shared=other && other->directory==p.directory;
        const auto *from=snapshot.find(c.view.source);
        const string warning=shared ? "Both forks can edit the same files." :
            from && from->directory==p.directory ? "This fork can edit the source files." :
            "This fork works in a different folder.";
        ui.one(ui.type.regular,warning,{98,446,776,34},18,amber);
        auto &column=c.columns[side];
        ui.input({24,488,850,98},column.draft,"fork.prompt."+label,"Write an instruction…",true,16000,true,
                 UI::DraftTarget{runtime,column.binding,true});
    }
    const bool sendable=copy || (!ui.dictating && !blank(c.columns[side].draft.text));
    if (ui.button({890,copy ? 425.f : 482.f,286,50},copy ? "Create fork "+label : "Queue for "+label,
                  "fork.confirm."+label,sendable,true,false,copy ? Icon::Folder : Icon::Deliver)) {
        const auto live=runtime.view();
        if (live) {
            auto action=copy ? c.create(*live) : c.submit(*live);
            if (action) {
                runtime.submit(std::move(*action));
                customError.clear();
                finish();
                return;
            }
        }
        finish();
        customError="The session changed. Check the selection before continuing.";
        return;
    }
    if (ui.button({890,copy ? 484.f : 540.f,286,50},"Cancel","fork.cancel")) finish();
}

void Menu::Impl::forkPicker(UI &ui,Runtime &runtime,const Snapshot &s) {
    auto &c=comparison;
    const int side=c.picking;
    const string label=side ? "B" : "A";
    const auto group=s.forks.find(c.view.source);
    if (group==s.forks.end() || !c.alternatives(s)) { goBack(); return; }
    const auto &ids=group->second;
    ui.badge({24,106,58,56},label,side ? rgb(0x9fe0c6) : rgb(0xb6d5f1),31);
    ui.one(ui.type.bold,"Choose a fork",{101,106,556,56},24);
    if (ui.button({994,106,182,56},"Cancel","fork.pick.cancel",true,false,false,Icon::Back)) {
        goBack();
        return;
    }
    const Rect list{24,177,1152,404};
    const float step=ui.touchLayout ? 80 : 67;
    const size_t visible=size_t(list.height/step);
    ui.panel(list);
    ui.scroll(list,pickerTop,visible,ids.size(),"fork.choices",true,step,{},false);
    for (size_t i=pickerTop;i<ids.size() && i<pickerTop+visible;++i) {
        const auto &id=ids[i];
        const auto *person=s.find(id);
        if (!person || person->archived || person->fork.source!=c.view.source) continue;
        const int chosen=c.view.ids[0]==id ? 0 : c.view.ids[1]==id ? 1 : -1;
        const Rect row{list.x+4,list.y+4+(i-pickerTop)*step,list.width-19,step-5};
        const string control="fork.pick."+label+"."+id;
        if (ui.target(row,control,chosen<0,true,{},control,padPerson(person))) {
            const auto live=runtime.view();
            if (!live || !c.pick(*live,id)) customError="That fork changed. Choose another office.";
            else customError.clear();
            focus.reset();
            return;
        }
        const bool active=chosen<0 && (ui.over(row) || focus.id==control);
        ui.fill(row,active ? highlight : chosen>=0 ? deep : i%2 ? rgb(0x303235) : well);
        if (chosen>=0) ui.badge({row.x+8,row.y+8,46,row.height-16},chosen ? "B" : "A",
                                chosen ? rgb(0x9fe0c6) : rgb(0xb6d5f1),23);
        const string address=person->address.empty() ? suiteAddress(person->slot) : person->address;
        ui.badge({row.x+68,row.y+(row.height-38)*.5f,118,38},address,paper,19);
        const float x=row.x+201;
        ui.one(ui.type.bold,personName(*person),{x,row.y,690,row.height*.5f},20);
        const auto &hint=person->answer && !person->answer->prompt.empty() ? person->answer->prompt : person->name;
        ui.one(ui.type.regular,hint,{x,row.y+row.height*.5f,690,row.height*.5f},17,muted);
        ui.lamp({row.x+903,row.y,16,row.height},ink(person->duty));
        ui.one(ui.type.bold,replyState(*person),{row.x+927,row.y,202,row.height},16);
    }
    ui.scrollbar(list,pickerTop,visible,ids.size());
}

void Menu::Impl::forks(UI &ui,Runtime &runtime,const std::shared_ptr<const Snapshot> &snapshot) {
    auto &c=comparison;
    const auto &s=*snapshot;
    if (!c.connected(s)) { close(); return; }
    if (c.picking>=0) { forkPicker(ui,runtime,s); return; }
    const auto *original=s.find(c.view.source);
    const bool canCopy=original && !original->archived && c.source.validate(s);
    const bool editing=c.asking>=0 || c.writing>=0;
    const bool idle=c.idle();

    const auto *recipient=c.writing>=0 ? c.view.member(s,c.writing) : nullptr;
    if (editing) {
        const auto *target=c.writing>=0 ? recipient : original;
        if (ui.button({936,105,240,58},c.details ? "Comparison" : "Show details","fork.details",
                      target!=nullptr,false,c.details,c.details ? Icon::Back : Icon::Folder)) {
            c.details=!c.details;
            documentTop=0;
        }
        if (c.details && target) {
            Query wanted;
            wanted.state=snapshot;
            wanted.id=target->id;
            wanted.document=Document::Destination;
            wanted.columns=ui.columns(850,17);
            query(std::move(wanted));
            document(ui,{24,101,898,293},"Destination unavailable.");
            forkEditor(ui,runtime,s);
            return;
        }
    }

    const float field=editing ? 750.f : 636.f;
    ui.panel({24,101,field+148,66});
    ui.one(ui.type.bold,"Source",{40,104,111,30},17,muted);
    ui.one(ui.type.bold,original ? personName(*original) : "Unavailable",{158,103,field,32},23);
    ui.one(ui.type.regular,recipient ? c.writing ? "Folder B" : "Folder A" : "Folder",{40,135,111,28},16,muted);
    const string path=recipient ? recipient->directory : !original ? "Choose another source." :
        original->archived ? "Source archived" : !canCopy ? "Reload to review the changed source." : original->directory;
    ui.path(path,{158,135,field,28},15,recipient ? paper : canCopy ? muted : amber);
    if (!editing && ui.button({821,105,209,58},"Change source","fork.source",idle)) {
        open(Page::ChooseSource,c.view.source,Page::Forks);
        return;
    }
    if (!editing && ui.button({1042,105,134,58},"Reload","fork.refresh",idle,false,false,
                              ui.touchLayout ? Icon::Count : Icon::Restore)) {
        c.reload(s);
        customError.clear();
    }

    if (c.view.ids[0].empty() && c.view.ids[1].empty() && !c.alternatives(s) && canCopy) {
        ui.panel({24,179,1152,editing ? 215.f : 337.f});
        const float split=editing ? 268.f : 344.f;
        const float icon=editing ? 62.f : 86.f;
        ui.type.icons.draw(Icon::Chat,ui.screen({600-icon*.5f,split-icon-16,icon,icon}));
        ui.fill({598,split-14,4,14},quiet);
        ui.fill({307,split,586,4},quiet);
        if (!editing)
            ui.center(ui.type.regular,"Both forks start with the source conversation.",{45,194,1110,39},21,muted);
        for (int side:{0,1}) {
            const string label=side ? "B" : "A";
            const float x=309+582.f*side;
            ui.fill({x-2,split+4,4,23},quiet);
            ui.type.icons.draw(Icon::Folder,ui.screen({x-icon*.5f,split+30,icon,icon}));
            ui.badge({x+icon*.2f,split+icon,42,38},label,side ? rgb(0x9fe0c6) : rgb(0xb6d5f1),24);
            if (editing) continue;
            const bool waiting=c.creating==side;
            if (ui.button({x-285,526,570,56},waiting ? "Creating…" : "New fork "+label,
                          "fork.new."+label,idle,true,false,Icon::Folder) && c.ask(s,side)) {
                customError.clear();
                focus.reset();
                return;
            }
        }
        if (editing) forkEditor(ui,runtime,s);
        else footer(ui);
        return;
    }

    constexpr float width=570, size=19;
    const float line=ui.legible(size)+9;
    Query wanted;
    wanted.state=snapshot;
    wanted.id=c.view.source;
    wanted.compared=c.view.ids;
    wanted.columns=ui.columns(width-64,size);
    query(std::move(wanted));
    for (int side:{0,1}) {
        if (auto request=c.read(s,side)) runtime.submit(std::move(*request));
        const string label=side ? "B" : "A";
        const float x=24+582.f*side;
        const auto *p=c.view.member(s,side);
        const auto &id=c.view.ids[side];
        const Color accent=side ? rgb(0x9fe0c6) : rgb(0xb6d5f1);
        const bool waiting=c.creating==side;
        const bool choose=c.alternatives(s);
        const string status=waiting ? "Creating…" : p ? replyState(*p) : id.empty() ? "" : "Unavailable";
        const float bottom=editing ? 394.f : 516.f;
        ui.panel({x,179,width,bottom-179});
        ui.fill({x+3,182,width-6,77},rgb(0x37393c));
        ui.badge({x+13,192,55,55},label,accent,32);
        if (p) {
            const string address=p->address.empty() ? suiteAddress(p->slot) : p->address;
            const float roomWidth=std::clamp(ui.measure(ui.type.bold,address,17)+23,78.f,175.f);
            ui.badge({x+width-15-roomWidth,189,roomWidth,30},address,paper,17);
            ui.one(ui.type.bold,personName(*p),{x+82,188,width-106-roomWidth,33},22);
            if (p->name!=personName(*p))
                ui.one(ui.type.regular,p->name,{x+82,221,243,29},17,muted);
        } else {
            ui.one(ui.type.bold,id.empty() ? "Empty" : "Previous fork",{x+82,195,255,49},22,muted);
        }
        if (!status.empty()) {
            const Color tint=waiting ? amber : !p ? danger : p->needsYou() ? amber :
                p->answer && !p->answer->text.empty() && !p->running ? rgb(0x9fe0c6) : ink(p->duty);
            const float left=x+width-15-std::min(218.f,ui.measure(ui.type.bold,status,16));
            ui.lamp({left-21,p ? 221.f : 204.f,16,30},tint);
            ui.one(ui.type.bold,status,{left,p ? 221.f : 204.f,x+width-13-left,30},16);
        }
        ui.groove(x+3,258,width-6);

        const Rect text{x+7,267,width-14,bottom-274};
        const auto *reply=projection && p && projection->replies[side].answer==p->answer ?
                          &projection->replies[side] : nullptr;
        if (!waiting && reply && !reply->rows.empty()) {
            auto &top=c.columns[side].top;
            const size_t total=reply->rows.size(),visible=std::max<size_t>(1,size_t(text.height/line));
            ui.scroll(text,top,visible,total,"fork.lines."+label,true,line);
            ui.cut(text);
            for (size_t i=top;i<total && i<top+visible;++i) {
                const auto &row=reply->rows[i];
                const float y=text.y+(i-top)*line;
                if (row.role==Role::Gap) continue;
                if (row.role==Role::Body) {
                    ui.text(ui.type.mono,row.value,text.x+17,y+4,size,paper);
                } else {
                    const bool task=row.role==Role::You;
                    ui.fill({text.x+6,y,text.width-24,line},task ? rgb(0x41403c) : rgb(0x353c42));
                    ui.type.icons.draw(task ? Icon::Note : Icon::Chat,ui.screen({text.x+11,y,line,line}));
                    const bool partial=p->running || p->duty==Duty::Interrupted || p->duty==Duty::Failed;
                    ui.one(ui.type.bold,task ? "Instruction" : partial ? "Partial reply" : "Reply",{text.x+line+17,y,320,line},17,
                           task ? rgb(0xffda9b) : accent);
                }
            }
            ui.uncut();
            ui.scrollbar(text,top,visible,total);
        } else {
            const string hint=waiting ? "Waiting for OpenCode to confirm." :
                !p ? id.empty() ? "Start with a copy of the source." : "Choose another fork." :
                !reply ? "Reading…" : !p->answer ? "Reload to read this conversation." :
                p->running ? "Waiting for a reply…" : p->queuedInstruction ? "Waiting for delivery…" :
                "Write an instruction to start.";
            const float mid=text.y+text.height*.5f;
            const float icon=editing ? 52.f : 78.f;
            ui.type.icons.draw(p ? Icon::Note : Icon::Folder,
                               ui.screen({x+(width-icon)*.5f,mid-icon*.5f-20,icon,icon}));
            ui.center(ui.type.regular,hint,{text.x,mid+icon*.5f-10,text.width,34},19,muted);
        }
        if (editing) continue;
        const float space=choose ? width-178 : width;
        const float createWidth=p ? (space-8)*.5f : space;
        if (ui.button({x,526,createWidth,56},choose ? "New fork" : "New fork "+label,"fork.new."+label,idle && canCopy,!p,
                      false,Icon::Folder)) {
            if (c.ask(s,side)) { customError.clear(); focus.reset(); }
            return;
        }
        if (choose && ui.button({x+createWidth+8,526,170,56},"Choose","fork.choose."+label,idle)) {
            c.picking=side;
            pickerTop=p ? p->fork.position : 0;
            customError.clear();
            focus.reset();
            return;
        }
        if (p && ui.button({x+width-createWidth,526,createWidth,56},"Write to "+label,"fork.write."+label,idle,true,
                           false,choose && ui.touchLayout ? Icon::Count : Icon::Note)) {
            if (c.write(s,side)) {
                customError.clear();
                focus.reset();
                if (!UI::deviceInput) focus.id="fork.prompt."+label;
            }
            return;
        }
    }
    if (editing) forkEditor(ui,runtime,s);
    else footer(ui);
}

void Menu::Impl::help(UI &ui) {
    struct Row {
        const char *control, *description;
        Icon icon = Icon::Count;
        const char *second = nullptr;
    };
    constexpr std::array desktop{
        Row{"Movement", ""},
        Row{"W A S D", "Move"}, Row{"Shift", "Run"}, Row{"Ctrl", "Duck"}, Row{"Space", "Jump"},
        Row{"V", "Toggle noclip"}, Row{"Home", "Return to the atrium"},
        Row{"F5", "Switch between first and third person.", Icon::Camera},
        Row{"F6", "Visit the executive office or return to the atrium."},
        Row{"Lift", "Walk inside. Select a floor and press Go. The crown leads to the executive office."},
        Row{"M", "Arrange the screens from the throne. Select two to swap feeds."},
        Row{"↑", "Raise or lower the throne.", Icon::Count, "↓"},
        Row{"Page Up", "Turn the page on the command wall.", Icon::Count, "Page Down"},
        Row{"Mouse 4", "Go back", Icon::Back, "Backspace"}, Row{"E", "Use or inspect", Icon::Use},
        Row{"G", "Lift an object, including a chair. Press G again to drop it.", Icon::Pickup},
        Row{"E", "Sit on a chair or stand up.", Icon::Sit},
        Row{"E", "Use the defibrillator. Step back so the employee can stand.", Icon::Revive},
        Row{"H", "Toggle hints"},
#if !defined(__ANDROID__)
        Row{"F11", "Toggle fullscreen"},
#endif
        Row{"Esc", "Open Settings or close a menu"}, Row{"F1", "Open Help"},
        Row{"Cart and chairs", ""},
        Row{"B", "Aim at the cart to call Grumbo. Press again to cancel."},
        Row{"E", "Take the handle from behind. Press again to let go."},
        Row{"W", "Push forward or reverse. Turn with the mouse or the movement keys.", Icon::Count, "S"},
        Row{"Ctrl", "Brake the cart or chair."},
        Row{"Lift", "Roll inside with the whole load. Let go before choosing a floor."},
        Row{"Work", ""},
        Row{"Tab", "Open or close Dispatch"}, Row{"T", "Inspect the focused session"}, Row{"F", "Go to the next request"},
        Row{"Q", "Open Equipment"}, Row{"N", "Hire a session"}, Row{"R", "Prepare a note"},
        Row{"Del", "Discard the prepared note"}, Row{"1–9", "Equip a tool"},
        Row{"Alt + 1–9", "Visit a pinned session"}, Row{"Hold C", "Check the watch"},
        Row{"Dispatch", ""},
        Row{"/", "Search sessions"}, Row{"↑", "Select a session", Icon::Count, "↓"},
        Row{"←", "Change the duty filter", Icon::Count, "→"},
        Row{"Enter", "Visit the selected session"}, Row{"Space", "Inspect the selected session"},
        Row{"L", "Show places on this floor"},
        Row{"G", "Sync the floor map"}, Row{"F5–F10", "Select a room or visit a place"},
        Row{"1–9", "Recall a pin"}, Row{"Shift + 1–9", "Pin the selected session"},
        Row{"Menus and conversation", ""},
        Row{"Tab", "Move to the next control"}, Row{"Shift + Tab", "Move to the previous control"},
        Row{"Enter", "Activate a control or add a line in a draft"},
        Row{"Wheel", "Scroll a list or document"}, Row{"Page Up", "Scroll one page", Icon::Count, "Page Down"},
        Row{"Forks", "Open Session in the inspector. Choose Forks and create a copy on each side."},
        Row{"Write", "Give each fork its own instruction. Both forks can edit the same files."},
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
        Row{"Text fields", "Select a field. Press Done to keep the draft. Use Queue or Steer to send it."},
#else
        Row{"Ctrl + Enter", "Queue a message after current work"},
        Row{"Ctrl + Shift + Enter", "Steer before the next model call"},
#endif
        Row{"Dictate", "Speak into a draft. Review the text before sending."},
        Row{"Ctrl + A", "Select all"}, Row{"Ctrl + C", "Copy"},
        Row{"Ctrl + X", "Cut"}, Row{"Ctrl + V", "Paste"},
        Row{"Tools", ""},
        Row{"Service pistol", "Hold the right mouse button to aim. When locked, left-click to interrupt."},
        Row{"Hit markers", "White strokes confirm a hit. Orange marks a head hit."},
        Row{"Pump shotgun", "Click to fire. Hold the right mouse button to narrow the spread."},
        Row{"Impulse cannon", "Click to charge and fire a pressure wave."},
        Row{"Winch", "Hold the left mouse button to lift. Right-click to push or throw."},
        Row{"Winch with load", "Hold E and move the mouse to rotate the load."},
        Row{"Coffee", "Tilt a desk mug with the winch to pour. Sprint with a full mug to spill."},
        Row{"Rubber stamp", "Right-click to change the ink. Click to stamp. Press X to remove a placed prop."},
        Row{"Label maker", "Right-click to choose a destination. Left-click to fit the door."},
        Row{"P", "Switch the label maker between express doors and portals."},
        Row{"Portals", "Aim at clear walls. Left-click for A. Right-click for B. Press X to clear both."},
        Row{"Express door", "Press E to open or close it. Walk through the open door to travel."}
    };
    constexpr std::array mobile{
        Row{"Movement", ""},
        Row{"Left thumb", "Drag the stick to move."},
        Row{"Open space", "Drag to look around."},
        Row{"Camera", "Switch between first and third person.", Icon::Camera},
        Row{"Executive office", "Open Places in Dispatch. Tap the office to visit the command wall."},
        Row{"Command wall", "Aim at a screen and tap Inspect. Use the desk buttons to change pages.", Icon::Inspect},
        Row{"Arrange", "Sit on the throne. Adjust the seat or select two screens to swap feeds."},
        Row{"Lift", "Choose a floor. Tap Go. The crown leads to the executive office."},
        Row{"Call Grumbo", "Aim at the cart and ring the red bell."},
        Row{"Push cart", "Stand behind the handle. Use the stick to steer."},
        Row{"Let go", "Release the cart before you choose a floor."},
        Row{"Use", "Tap the action label or its icon to use the object in view.", Icon::Use},
        Row{"Pick up", "Tap to lift an object, including a chair. Tap Drop to release it.", Icon::Pickup},
        Row{"Sit", "Ride a rolling chair. Tap Jump to get off.", Icon::Sit},
        Row{"Defibrillator", "Tap Revive. Step back so the employee can stand.", Icon::Revive},
        Row{"Menus", ""},
        Row{"Lists and documents", "Drag to scroll. Tap a row or button to choose it."},
        Row{"Forks", "Open Session in the inspector. Tap Forks to compare copies."},
#if defined(__ANDROID__)
        Row{"Android Back", "Return from a review or close the menu."},
#endif
        Row{"Text fields", "Tap to open the system editor. Press Done to keep the draft."},
        Row{"Dictate", "Speak into a draft. Review the text before sending."},
        Row{"Queue", "Send the draft after current work."},
        Row{"Steer", "Send the draft before the next model call."},
        Row{"Tools", ""},
        Row{"Sights", "Hold the sights on the left to aim.", Icon::Aim},
        Row{"Fire", "Tap Fire on the right. Only the aimed service pistol interrupts a session.", Icon::Shot},
        Row{"Hit markers", "White strokes confirm a hit. Orange marks a head hit."},
        Row{"Winch", "Tap Push or Throw to move an object.", Icon::Push},
        Row{"Winch with load", "Hold Rotate and drag to turn the load."},
        Row{"Coffee", "Tilt a desk mug with the winch to pour. Sprint with a full mug to spill."},
        Row{"Rubber stamp", "Tap Mode to change the ink. Tap the stamp to leave an impression."},
        Row{"Remove", "Remove a placed prop with the rubber stamp equipped.", Icon::Remove},
        Row{"Label maker", "Tap Destination to choose a session. Tap Fit to place the door."},
        Row{"Portals", "Tap Portals. Aim at clear walls. Tap A on one wall and B on another."},
        Row{"Clear", "Remove both portals. Tap Doors to fit express doors again."},
        Row{"Express door", "Tap the handle action. Walk through once the door is fully open."}
    };
    constexpr std::array research{
        Row{"Research floor", ""},
        Row{"R&D", "Take the lift to the basement. Use the test hall controls."},
        Row{"3D printer", "Choose a model. Clear the bed, then start the print."},
        Row{"Zero gravity", "Jump to rise. Crouch to descend."},
        Row{"Portals", "Link the doors, then walk or throw an object through one."},
        Row{"Chair race", "Cross the start line and follow the gates in order."},
        Row{"Office games", "Find the stapler, rubber bands, plane and extinguisher in Equipment."}
    };
    constexpr std::array controller{
        Row{"Menus", ""},
        Row{"D-pad or left stick", "Move focus. Press A to select."},
        Row{"B / Start", "Press B to go back. Press Start to close the menu."},
        Row{"Right stick", "Scroll a list or document."},
        Row{"LB / RB", "Adjust a focused slider or turn a page."},
        Row{"Equipment wheel", ""},
        Row{"Hold LB or Z", "Aim with the right stick or mouse."},
        Row{"RB / D-pad ← →", "Turn the page. You can also use the mouse wheel."},
        Row{"Release LB or Z", "Accept the highlighted choice."},
        Row{"B or Escape", "Cancel the wheel."},
        Row{"In the office", ""},
        Row{"Left / right stick", "Move and look. Click the sticks to sprint or inspect."},
        Row{"A / B", "Jump. Crouch or brake."},
        Row{"X / Y", "Interact or rotate a load. Lift or drop."},
        Row{"LT / RT", "Aim or use the alternate action. Use the primary action."},
        Row{"Start / View", "Open Settings or Dispatch."},
        Row{"D-pad ← →", "Cycle tools or adjust reach."},
        Row{"D-pad ↑ / ↓", "Show the watch. Clear portals or remove a placed prop."},
        Row{"RB", "Use the action shown in view or open Equipment."},
    };
    const auto tab = [&](Rect bounds, const char *label, const char *id, bool showPad) {
        if (ui.button(bounds, label, id, true, false, padHelp == showPad) && padHelp != showPad) {
            padHelp = showPad;
            inboxTop = 0;
        }
    };
    tab({24, 104, 221, 47}, ui.touchLayout ? "Touch" : "Keyboard and mouse", "help.standard", false);
    tab({253, 104, 281, 47}, "Gamepad and wheel", "help.gamepad", true);
    const std::span<const Row> rows = padHelp ? std::span<const Row>(controller) :
        ui.touchLayout ? std::span<const Row>(mobile) : std::span<const Row>(desktop);
    constexpr Rect panel{24, 160, 1152, 426};
    const float step = ui.touchLayout ? 55 : 38;
    const size_t visible = size_t((panel.height - 20) / step);
    ui.panel(panel);
    const Rect list = inset(panel, 10);
    const size_t total = rows.size() + research.size();
    ui.scroll(list, inboxTop, visible, total, "help.scroll", true, step);
    for (size_t i = inboxTop; i < total && i < inboxTop + visible; ++i) {
        const float y = list.y + (i - inboxTop) * step;
        const auto &[control, description, icon, second] = i < rows.size() ? rows[i] : research[i-rows.size()];
        if (!*description) {
            ui.bevel({list.x, y, list.width - 11, step - 3}, tile);
            ui.one(ui.type.bold, control, {list.x + 12, y, list.width - 33, step}, 17, paper);
        } else {
            const float labelWidth = ui.touchLayout ? 292 : 315;
            const float size = step - 6;
            if (icon != Icon::Count) ui.type.icons.draw(icon, ui.screen({list.x + 7, y + 3, size, size}));
            const float offset = icon == Icon::Count ? 12 : size + 16;
            if (ui.touchLayout) ui.one(ui.type.bold, control, {list.x + offset, y, labelWidth - offset - 6, step}, 16);
            else {
                float x = list.x + offset;
                for (const char *key : {control, second}) {
                    if (!key) continue;
                    const float w = std::max(40.f, ui.measure(ui.type.bold, key, 16) + 22);
                    ui.badge({x, y + 4, w, step - 8}, key);
                    x += w + 6;
                }
            }
            ui.one(ui.type.regular, description, {list.x + labelWidth, y, list.width - labelWidth - 17, step}, 16, muted);
        }
    }
    ui.scrollbar(list, inboxTop, visible, total);
    footer(ui);
}

void Menu::Impl::settings(UI &ui, const Snapshot &snapshot, Settings &settings) {
    const float rowHeight = ui.touchLayout ? 53 : 44;
    const float gap = ui.touchLayout ? 7 : 8;
    const Rect graphics = ui.touchLayout ? Rect{24, 168, 1152, 414} : Rect{24, 104, 568, 389};
    const Rect controls = ui.touchLayout ? graphics : Rect{608, 104, 568, 389};
    using Layout = Settings::Layout;
    constexpr std::array layouts{Layout::Auto, Layout::Desktop, Layout::Touch};
    constexpr std::array layoutLabels{"Auto", "Desktop", "Touch"};
    constexpr std::array<Rect, 3> layoutButtons{{{382, 21, 102, 54}, {491, 21, 124, 54}, {622, 21, 102, 54}}};
    ui.one(ui.type.bold, "Layout", {285, 21, 90, 54}, 16, muted);
    for (size_t i = 0; i < layouts.size(); ++i) {
        const string id = "layout." + std::to_string(i);
        if (ui.button(layoutButtons[i], layoutLabels[i], id, true, false, settings.layout == layouts[i]) &&
            settings.layout != layouts[i]) {
            settings.layout = layouts[i];
            applyLayout(settings.layout);
            focus.id = id;
            return;
        }
    }
    if (ui.button({736, 21, 119, 54}, "Help", "settings.help", true, false, false, Icon::Help)) {
        open(Page::Help, {}, Page::Settings);
        return;
    }
    if (ui.touchLayout) {
        constexpr std::array groups{"Graphics", "Controls", "Office"};
        for (size_t i = 0; i < groups.size(); ++i) {
            if (ui.button({24 + 386.f * i, 108, 380, 49}, groups[i], "settings.tab." + std::to_string(i),
                          true, false, settingsTab == int(i))) {
                settingsTab = int(i);
                panel = Panel::Main;
            }
        }
    }

    const float labelWidth = ui.touchLayout ? 256 : 174;
    const auto slider = [&](Rect row, const char *label, const char *id, float value, float low, float high,
                            float step, int precision, const char *suffix = "") {
        const float valueWidth = ui.touchLayout ? 106 : 94;
        const Rect target{row.x + labelWidth, row.y, row.width - labelWidth - valueWidth, rowHeight};
        const Rect track{target.x + 10, row.y + (rowHeight - 16) / 2, target.width - 20, 16};
        const bool clicked = ui.target(target, id, true, false);
        const bool focused = focus.id == id;
        const bool dragging = UI::deviceInput ? touch.finger >= 0 && touch.dragged && touch.control == id
                                              : focused && ui.pointerDown && ui.over(target);
        if (clicked || dragging) {
            const float fraction = std::clamp((ui.mouse.x - track.x) / track.width, 0.f, 1.f);
            value = std::clamp(low + step * std::round((high - low) * fraction / step), low, high);
        }
        ui.padTarget(target, id, {}, PadControl::Slider, false);
        const int adjust = ui.pad.adjustment(id);
        if (adjust) value = std::clamp(value + step * adjust, low, high);
        if (focused) {
            if (UI::pressed(KEY_LEFT)) value = std::clamp(value - step, low, high);
            if (UI::pressed(KEY_RIGHT)) value = std::clamp(value + step, low, high);
        }
        ui.one(ui.type.regular, label, {row.x, row.y, labelWidth - 8, rowHeight}, 18);
        ui.bevel(track, deep, true);
        const float fraction = std::clamp((value - low) / (high - low), 0.f, 1.f);
        const float thumb = ui.touchLayout ? 38 : 20;
        ui.bevel({track.x + (track.width - thumb) * fraction, row.y + 6, thumb, rowHeight - 12},
                 focused || ui.over(target) ? muted : rgb(0x858483));
        char formatted[24];
        std::snprintf(formatted, sizeof(formatted), "%.*f%s", precision, value, suffix);
        ui.one(ui.type.mono, formatted, {row.x + row.width - valueWidth + 12, row.y, valueWidth - 12, rowHeight}, 16, muted);
        return value;
    };

    const auto toggle = [&](Rect rect, const char *label, const char *id, bool &value) {
        if (ui.button(rect, label, id, true, false, value)) value = !value;
        const float readout = ui.touchLayout ? 57 : 38;
        ui.one(ui.type.mono, value ? "On" : "Off", {rect.x + rect.width - readout - 8, rect.y, readout, rowHeight}, 14,
               value ? paper : muted);
    };

    if (panel == Panel::Lcd) {
        ui.panel(graphics);
        const Rect body = inset(graphics, 17);
        const float step = rowHeight + gap;
        float y = body.y;
        if (ui.button({body.x, y, body.width, rowHeight}, "Back to Graphics", "lcd.back")) goBack();
        y += step;
        toggle({body.x, y, body.width, rowHeight}, "LCD subpixel pattern", "lcd", settings.lcd);
        const auto effect = [&](const char *name, const char *id, const char *strength, Settings::LcdEffect &value) {
            y += step + (ui.touchLayout ? 8 : 18);
            toggle({body.x, y, body.width, rowHeight}, name, id, value.enabled);
            y += step;
            value.strength = int(slider({body.x, y, body.width, rowHeight}, "Strength", strength,
                                        value.strength, 0, 100, 1, 0, "%"));
        };
        effect("Chromatic aberration", "aberration", "aberration.strength", settings.aberration);
        effect("Image vibration", "vibration", "vibration.strength", settings.vibration);
    } else if (!ui.touchLayout || settingsTab == 0) {
        ui.panel(graphics);
        const Rect body = inset(graphics, 17);
        const float step = rowHeight + gap;
        const float half = (body.width - gap) / 2;
        using Preset = Settings::Preset;
        const Preset active = settings.preset();
        if (!ui.touchLayout) ui.one(ui.type.bold, "Graphics", {body.x, body.y - 7, body.width, 26}, 15, muted);
        if (active == Preset::Custom) {
            const Rect label = ui.touchLayout ? Rect{body.x, body.y - 6, 125, rowHeight} :
                Rect{body.x + body.width - 95, body.y - 7, 95, 25};
            ui.badge(label, "Custom", amber, 15);
        }
        float y = body.y + (ui.touchLayout ? 0 : 25);
        constexpr std::array presetLabels{"Economy", "Balanced", "High"};
        const float presetOffset = ui.touchLayout ? 156 : 0;
        const float presetWidth = (body.width - presetOffset - 2 * gap) / 3;
        for (size_t i = 0; i < presetLabels.size(); ++i) {
            const auto preset = static_cast<Preset>(i);
            if (ui.button({body.x + presetOffset + (presetWidth + gap) * i, y, presetWidth, rowHeight},
                          presetLabels[i], "preset." + std::to_string(i), true, false, active == preset)) settings.applyPreset(preset);
        }

        y += step;
        ui.one(ui.type.regular, "Detail", {body.x, y, labelWidth - 8, rowHeight}, 18);
        constexpr std::array detailLabels{"Low", "Medium", "High"};
        const float detailWidth = (body.width - labelWidth - 2 * gap) / 3;
        for (size_t i = 0; i < detailLabels.size(); ++i) {
            if (ui.button({body.x + labelWidth + i * (detailWidth + gap), y, detailWidth, rowHeight},
                          detailLabels[i], "detail." + std::to_string(i), true, false, settings.quality == int(i)))
                settings.quality = int(i);
        }
        y += step;
        settings.resolution = int(slider({body.x, y, body.width, rowHeight}, "Render scale", "resolution", settings.resolution,
                                         Settings::minResolution, Settings::maxResolution, 1, 0, "%"));
        y += step;
        const float fpsLabel = ui.touchLayout ? 256 : 0;
        ui.one(ui.type.regular, "Frame limit (FPS)", {body.x, y, ui.touchLayout ? fpsLabel - 8 : body.width,
                                                     ui.touchLayout ? rowHeight : 23.f}, 15, muted);
        if (!ui.touchLayout) y += 27;
        float limitX = body.x + fpsLabel;
        const float unlimitedWidth = ui.touchLayout ? 164 : 107;
        const float fpsWidth = (body.width - fpsLabel - unlimitedWidth - 6 * gap) / 6;
        for (int limit : Settings::frameLimits) {
            const float w = limit == 0 ? unlimitedWidth : fpsWidth;
            if (ui.button({limitX, y, w, rowHeight}, limit == 0 ? "Unlimited" : std::to_string(limit),
                          "frame." + std::to_string(limit), true, false, settings.frameLimit == limit)) settings.frameLimit = limit;
            limitX += w + gap;
        }
        y += step;
        toggle({body.x, y, half, rowHeight}, "Shadows", "shadows", settings.shadows);
        toggle({body.x + half + gap, y, half, rowHeight}, "Ambient occlusion", "occlusion", settings.occlusion);
        y += step;
        toggle({body.x, y, half, rowHeight}, "Effects", "effects", settings.effects);
        if (ui.button({body.x + half + gap, y, half, rowHeight}, "LCD settings", "lcd.open")) {
            panel = Panel::Lcd;
            focus.id = "lcd.back";
        }
    }

    const auto volume = [&](Rect row, const char *label, const char *id, float &level) {
        const float percent = level * 100;
        const float next = slider(row, label, id, percent, 0, 100, 1, 0, "%");
        if (next != percent) level = std::round(next) / 100;
    };
    if (panel == Panel::Audio) {
        ui.panel(controls);
        const Rect body = inset(controls, 17);
        const float half = (body.width - gap) / 2;
        if (!ui.touchLayout) ui.one(ui.type.bold, "Audio mixer", {body.x, body.y - 7, body.width, 26}, 15, muted);
        float y = body.y + (ui.touchLayout ? 0 : 25);
        if (ui.button({body.x, y, half, rowHeight}, "Back to Controls", "audio.back")) goBack();
        if (ui.button({body.x + half + gap, y, half, rowHeight}, "Reset mix", "audio.reset")) settings.resetMix();
        const auto channel = [&](const char *label, const char *id, float &level) {
            y += rowHeight + gap;
            volume({body.x, y, body.width, rowHeight}, label, id, level);
        };
        channel("Master", "audio.master", settings.volume);
        channel("Effects", "audio.effects", settings.effectsVolume);
        channel("Ambience", "audio.ambience", settings.ambienceVolume);
        channel("Radio", "audio.radio", settings.radioVolume);
        channel("Alerts", "audio.alerts", settings.alertVolume);
    } else if (!ui.touchLayout || settingsTab == 1) {
        ui.panel(controls);
        const Rect body = inset(controls, 17);
        const float step = rowHeight + gap;
        const float half = (body.width - gap) / 2;
        if (!ui.touchLayout) ui.one(ui.type.bold, "Controls and display", {body.x, body.y - 7, body.width, 26}, 15, muted);
        float y = body.y + (ui.touchLayout ? 0 : 25);
        settings.sensitivity = slider({body.x, y, body.width, rowHeight}, "Look sensitivity", "sensitivity",
                                      settings.sensitivity, .1f, 4.f, .1f, 2);
        y += step;
        settings.fov = slider({body.x, y, body.width, rowHeight}, "Field of view", "fov", settings.fov, 45.f, 110.f, 1.f, 0, "°");
        y += step;
        if (ui.button({body.x, y, labelWidth - gap, rowHeight}, "Audio mixer", "audio.open")) {
            panel = Panel::Audio;
            focus.id = "audio.back";
        }
        volume({body.x, y, body.width, rowHeight}, "", "volume", settings.volume);
        y += step;
        settings.brightness = slider({body.x, y, body.width, rowHeight}, "Brightness", "brightness",
                                     settings.brightness, .4f, 1.8f, .05f, 2);
        y += step + (ui.touchLayout ? 0 : 27);
        toggle({body.x, y, half, rowHeight}, "Head bob", "bob", settings.bob);
        toggle({body.x + half + gap, y, half, rowHeight}, "Invert look", "invert", settings.invert);
        y += step;
        toggle({body.x, y, half, rowHeight}, "Hints", "hints", settings.hints);
        if (!UI::deviceInput) toggle({body.x + half + gap, y, half, rowHeight}, "Fullscreen", "fullscreen", settings.fullscreen);
    }

    if (!ui.touchLayout || settingsTab == 2) {
        const Rect office = ui.touchLayout ? graphics : Rect{24, 505, 1152, 88};
        ui.panel(office);
        const Rect body = inset(office, 17);
        if (!ui.touchLayout) ui.one(ui.type.bold, "Office", {body.x, body.y - 7, body.width, 23}, 15, muted);
        const float y = body.y + (ui.touchLayout ? 0 : 15);
        const float w = ui.touchLayout ? 290 : 159;
        const float second = body.x + w + gap;
        const float third = second + w + gap;
        if (reset) {
            ui.one(ui.type.regular, "Reset layout and placed props?", {body.x, y, 352, rowHeight}, 18);
            if (ui.button({body.x + 372, y, 185, rowHeight}, "Reset office", "reset.confirm", true, true)) result(Action::Reset);
            else if (ui.button({body.x + 565, y, 124, rowHeight}, "Cancel", "reset.cancel")) reset = false;
        } else {
            if (ui.button({body.x, y, w, rowHeight}, "Reset office", "reset")) reset = true;
            if (ui.button({second, y, w, rowHeight}, "Rebuild floor", "rebuild")) result(Action::Rebuild);
            if (!snapshot.online && !snapshot.training &&
                ui.button({third, y, w + 11, rowHeight}, "Start training", "training")) result(Action::Training);
            const float otherY = ui.touchLayout ? y + rowHeight + gap : y;
            const float defaultsWidth = ui.touchLayout ? w : 184;
            const float quitX = ui.touchLayout ? second : body.x + body.width - w;
            const float defaultsX = ui.touchLayout ? body.x : quitX - gap - defaultsWidth;
            if (ui.button({defaultsX, otherY, defaultsWidth, rowHeight}, "Restore defaults", "defaults")) {
                const auto desk=settings.desk;
                settings = {};
                settings.desk=desk;
                applyLayout(settings.layout);
                return;
            }
            if (ui.button({quitX, otherY, w, rowHeight}, "Quit game", "quit", true, false, false, Icon::Power)) result(Action::Quit);
        }
    }
    if (current == Page::Settings) footer(ui);
}

} // namespace office
