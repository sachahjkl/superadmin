#include "game.hpp"
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
#include "device.hpp"
#endif
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace office {
namespace {
Volumes volumes(const Settings &settings) {
    return {settings.volume,settings.effectsVolume,settings.ambienceVolume,settings.radioVolume,settings.alertVolume};
}
bool includes(const Floor &floor,const string &id,const Snapshot &state) {
    const auto *person=state.find(id);
    if (!person) return false;
    const auto *root=person->parent.empty() ? person : state.find(person->root);
    if (!root || !floor.level.hosts(*root)) return false;
    if (person->archived)
        return std::ranges::any_of(floor.level.suites,[&](const Suite &s) { return s.id==root->id; });
    const auto *station=floor.station(id);
    return station && !station->guest;
}
string firstOffice(const Options &options,const Snapshot &state) {
    if (state.find(options.session)) return options.session;
    if (state.find(state.preferred)) return state.preferred;
    if (!state.order.empty()) return state.order.front();
    return state.history.empty() ? "" : state.history.front();
}
}

#if !defined(__EMSCRIPTEN__)
int play(Runtime &runtime,const Options &options) {
    SetTraceLogLevel(LOG_WARNING);
#if defined(__ANDROID__)
    // Let NativeActivity suspend the render thread while its surface is detached.
    InitWindow(0,0,"SUPERADMIN");
#else
    unsigned flags=FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_ALWAYS_RUN;
    if (!options.capture.empty() || !options.scenario.empty()) flags|=FLAG_WINDOW_HIDDEN;
    SetConfigFlags(flags);
    InitWindow(options.width,options.height,"SUPERADMIN");
#endif
    if (!IsWindowReady()) throw std::runtime_error("Cannot initialize the graphics window.");
    struct Window { ~Window() { CloseWindow(); } } window;
#if defined(__ANDROID__)
    device::windowReady(!options.training);
#else
    SetExitKey(KEY_NULL);
    SetWindowMinSize(800,540);
#endif
    if (options.scenario!="performance") SetTargetFPS(Settings::defaultFrameLimit);
    Game game(runtime,options);
    return game.loop();
}
#endif

Game::Game(Runtime &runtime,const Options &args) :
    options(args),service(&runtime),state(runtime.view()),
    builder(!args.capture.empty() || !args.scenario.empty()),audio(args.audio) {
    startAtDesk=!args.session.empty();
    if (args.scenario=="performance") benchmark.emplace();
    blockClick=true;
    captured=false;
    lastTravel=-10;
}

Game::~Game() { finish(); }

void Game::finish() {
    if (renderer && options.capture.empty() && options.scenario.empty()) builder.save(prefs);
    discard();
}

void Game::notify(string text,bool error) {
    if (text.empty()) return;
    if (!notifications.empty() && notifications.back().text==text) {
        notifications.back().until=clock+3.2;
        return;
    }
    if (notifications.size()>=4) notifications.pop_front();
    notifications.push_back({std::move(text),clock+(error ? 5.2 : 3.2),error});
    audio.sound(error ? Sound::Error : Sound::Click,error ? .45f : .18f);
}

void Game::requestFloor(string id,bool force,Arrival mode) {
    if (!state->online) return;
    if (floor && changed) save();
    if (force) {
        resetInput();
        cancelLift();
        arrival=mode;
        destination=std::move(id);
        arriving=true;
        ++ticket;
    }
    preparing=true;
    Job job{state,force ? destination : id,force,floor ? floor->signature : 0,ticket};
    if (floor && !floor->guests.empty() && (!force || mode==Arrival::Teleport)) {
        const auto *root=state->find(job.target);
        if (root && !root->parent.empty()) root=state->find(root->root);
        if (root && floor->level.hosts(*root)) {
            for (const auto &guest:floor->guests) {
                const auto *p=state->find(guest);
                if (p && !p->archived) job.delivery.guests.push_back(guest);
                else job.signature=0;
            }
        }
    }
    builder.prepare(std::move(job));
    nextLayout=clock+.67;
    pendingLayout=false;
}

void Game::observe() {
    auto latest=service->view();
    bool newState=latest!=state || revision==0;
    const bool loadingPassage=arriving && !passage.request.empty() && destination==passage.id;
    const bool connectionChanged=changeConnection(*state,*latest);
    if (loadingPassage && connectionChanged && !history.empty()) history.pop_back();
    if (!arriving && !passage.request.empty() && clock>=passage.deadline) {
        closePassage();
        notify("The door did not connect. Open it to try again.",true);
    }
    if (passage.index>=0 && (connectionChanged || !passage.matches(shortcutDestination(*latest,passage.id)))) {
        closePassage();
        touch.cancel();
    }
    if (connectionChanged) {
        resetInput();
        menu.clearForks();
        cancelLift();
        arrange(false);
        repairTarget=-1;
        loadedNote.clear();
        inspected.clear();
        if (lastOnline && !latest->online) {
            release(false);
            audio.sound(Sound::Error,.45f);
        }
    }
    if (latest->online && latest->serverKey!=buildingKey) {
        if (!buildingKey.empty()) {
            discard();
            menu.close();
            doorTarget.clear();
            loadedNote.clear();
            focus.clear();
            lastRequest.clear();
            inspected.clear();
            notifications.clear();
        }
        buildingKey=latest->serverKey;
    }
    state=latest;
    if (newState) frame.wall.update(*state,0,prefs.desk);
    if (state->online && newState) {
        if (lastOnline && state->attention.size()>pendingCount) {
            audio.sound(Sound::Request,.65f);
            if (const auto *person=state->find(state->attention.front()))
                notify(person->name+" needs you in "+person->address+".");
        }
        pendingCount=state->attention.size();
        revision=state->revision;
        if (!floor && !arriving) {
            focus=firstOffice(options,*state);
            requestFloor(focus,true);
        } else if (floor) {
            pendingLayout=true;
        }
    }
    lastOnline=state->online;
    Notice notice;
    // Visit notices lack an epoch. Drain the bounded backlog at the connection boundary.
    const int noticeLimit=connectionChanged ? 64 : 12;
    for (int i=0;i<noticeLimit && service->notice(notice);++i) {
        if (!notice.passage.empty() && notice.passage!=passage.request) continue;
        if (!notice.source.empty() && !connectionChanged) menu.forkResult(*state,notice);
        if (!notice.visit.empty() && state->online && !connectionChanged) {
            if (notice.passage.empty()) closePassage();
            awaitingVisit=notice.visit;
        }
        if (notice.error || notice.visit.empty()) notify(notice.text,notice.error);
    }
    if (!awaitingVisit.empty() && state->online) {
        const auto *person=state->find(awaitingVisit);
        if (person && (person->desk>=0 || person->archived || person->root.empty())) {
            if (!passage.request.empty()) passage.desk=person->desk;
            auto id=std::exchange(awaitingVisit,{});
            go(id,!returning);
        }
    }
    if (!signs) {
        if (auto art=builder.artwork()) {
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
            auto &icon=art->icon;
            SetWindowIcon({icon.rgba.data(),icon.width,icon.height,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8});
#endif
            signs=std::make_unique<Signs>(*art);
        }
    }
    if (signs && !renderer) {
        if (auto resources=builder.resources()) {
            prefs=resources->settings;
            frame.wall.update(*state,0,prefs.desk);
            catalog=std::move(resources->catalog);
            prefs.fullscreen=prefs.fullscreen || !options.windowed;
            renderer=std::make_unique<Renderer>(*signs,*resources);
            audio.volume(volumes(prefs));
        }
    }
    if (renderer) {
        if (auto prepared=builder.ready()) receive(std::move(prepared));
        if (preparing && builder.flushed()) preparing=false;
    }
    if (auto problem=builder.error();!problem.empty()) {
        if (!renderer || (!floor && !preparing) || !options.capture.empty() || !options.scenario.empty())
            throw std::runtime_error(problem);
        notify(problem,true);
        if (arriving && !preparing) {
            closePassage();
            arriving=false;
            arrival=Arrival::Place;
        }
    }
    if (pendingLayout && floor && !car.busy() && !arriving && !preparing && clock>=nextLayout && state->online &&
        options.capture.empty() && !floor->physics.holding() && floor->pushing<0 && !drivingChair() &&
        floor->grumbo.cartIndex<0) {
        if (!state->find(focus)) {
            for (const auto &room:floor->level.suites) {
                if (state->find(room.id)) { focus=room.id; break; }
            }
        }
        requestFloor(focus,false);
    }
    // Keep the dirty flag until receive() has rejected any older layout.
    if (floor && changed && !preparing && clock>nextSave && !floor->physics.holding()) save();
    while (!notifications.empty() && clock>notifications.front().until) notifications.pop_front();
}

void Game::retire(std::unique_ptr<Floor> old) {
    if (!old) return;
    if (renderer) renderer->forget(*old);
    builder.discard(std::move(old));
}

void Game::save() {
    if (!floor || !changed) return;
    builder.save(floor->save());
    changed=false;
    nextSave=clock+2;
}
void Game::discard() {
    resetInput();
    cancelLift();
    car={};
    closePassage();
    if (floor) {
        release(false);
        save();
        retire(std::move(floor));
    }
    while (!cache.empty()) {
        retire(std::move(cache.front()));
        cache.pop_front();
    }
    cancelTravel();
    history.clear();
}

void Game::activate(std::unique_ptr<Floor> next,bool keepPose) {
    resetInput();
    const bool same=floor && floor->level.key==next->level.key;
    if (arriving) passage.request.clear();
    closePassage();
    if (floor) {
        release(false);
        save();
        if (same && (keepPose || arrival==Arrival::Teleport)) next->resumeVisit(*floor);
        if (!floor->guests.empty() || same || !freight.load.people.empty())
            retire(std::move(floor));
        else {
            // A shortcut can leave an open landing behind in the cache.
            if (car.aperture>0) {
                car.aperture=0;
                slideLift();
            }
            cache.push_back(std::move(floor));
        }
    }
    for (auto it=cache.begin();it!=cache.end();) {
        if ((*it)->level.key==next->level.key) {
            retire(std::move(*it));
            it=cache.erase(it);
        } else ++it;
    }
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    constexpr size_t cachedFloors=0;
#else
    constexpr size_t cachedFloors=2;
#endif
    while (cache.size()>cachedFloors) {
        retire(std::move(cache.front()));
        cache.pop_front();
    }
    lap.cancel();
    seated=false;
    seatIndex=-1;
    floor=std::move(next);
    portals.reset();
    if (same) portals.gates.resume(floor->level,floor->physics);
    else portals.gates.clear();
    portals.gates.laboratory(floor->physics,floor->bench.portals);
    if (floor->bench.name.empty()) floor->bench.select(0,catalog.at(printModels.front()));
    arrange(false);
    moveDesk(0,true);
    repairTarget=-1;
    chase={};
    cup.reset();
    hit={};
    slotHeld=-1;
    inspected.clear();
    effects.reset();
    toys.clear();
    pressureWave={};
    hitMarker={};
    if (sandboxWeapon(tool) || officeToy(tool)) attack=0;
    aim={};
    blockClick=true;
    if (car.busy()) return;
    if (!keepPose) {
        car={};
        arrive();
        return;
    }
    if (car.aperture>0) slideLift();
    if (!player.flying()) {
        const Pose eye=player.eye();
        const Pose safe=player.arrival(floor->physics,eye,floor->level.spawn);
        if (Vector3DistanceSqr(eye.pos,safe.pos)>1e-8f) player.warp(safe);
    }
    if (!state->find(focus) && !floor->level.suites.empty()) focus=floor->level.suites[0].id;
}

void Game::receive(std::unique_ptr<Prepared> built) {
    if (built->ticket!=ticket || !state->online) {
        builder.discard(std::move(built->floor));
        return;
    }
    if (car.busy()) {
        preparing=false;
        if (liftSession.empty() || built->floor->level.projectID!=car.selected.project ||
            built->floor->level.floor!=car.selected.number || !includes(*built->floor,liftSession,*state)) {
            builder.discard(std::move(built->floor));
            cancelLift();
            return;
        }
        renderer->upload(*built);
        landing=std::move(built->floor);
        return;
    }
    const bool same=floor && built->floor->level.key==floor->level.key;
    if (same && arriving && arrival==Arrival::Teleport && changed) {
        builder.discard(std::move(built->floor));
        requestFloor(destination,true,arrival);
        return;
    }
    const bool rebuild=same && !arriving;
    if (!arriving && !rebuild && car.phase!=lift::Phase::Closed) {
        builder.discard(std::move(built->floor));
        pendingLayout=true;
        return;
    }
    if (rebuild && (floor->physics.holding() || floor->pushing>=0 || drivingChair() ||
                    floor->grumbo.cartIndex>=0 || changed)) {
        builder.discard(std::move(built->floor));
        pendingLayout=true;
        return;
    }
    renderer->upload(*built);
    pendingLayout=built->revision!=state->revision;
    activate(std::move(built->floor),rebuild);
    preparing=false;
}

void Game::remember() {
    if (!floor || arriving) return;
    if (history.size()>=32) history.pop_front();
    history.push_back({focus,floor->level.key,seated ? standUp : player.eye(),
                       seated ? flightBeforeSeat : player.flying()});
}

void Game::jump(Pose pose,bool flying,Arrival mode) {
    resetInput();
    cancelLift();
    closePassage();
    pressureWave={};
    hitMarker={};
    if (sandboxWeapon(tool)) attack=muzzle=0;
    arrange(false);
    repairTarget=-1;
    chase={};
    cup.stop();
    lap.cancel();
    seated=false;
    seatIndex=-1;
    release(false);
    if (!flying) pose=player.arrival(floor->physics,pose,floor->level.spawn);
    player.warp(pose);
    player.fly(flying);
    hit={};
    lastTravel=clock;
    const bool teleport=frames && mode==Arrival::Teleport;
    teleportStart=teleport ? clock : -1;
    if (teleport) audio.sound(Sound::Portal,.7f);
}

void Game::arrive() {
    arriving=false;
    focus=destination;
    const auto &level=floor->level;
    Pose pose=level.spawn;
    bool fly=false;
    if (returning && returning->key==level.key) {
        pose=returning->eye;
        fly=returning->flying;
    } else if (startAtDesk || frames>0) {
        if (const auto *station=floor->station(focus)) {
            pose=station->arrival;
            if (!frames && state->training && !level.suites.empty()) {
                auto room=std::ranges::find(level.suites,focus,&Suite::id);
                if (room!=level.suites.end()) pose=room->entry.at({-.5f,1.62f,-.89f},compose(ry(-.12f),rx(-.046f)));
            }
        } else if (const auto *person=state->find(focus)) {
            auto room=std::ranges::find(level.suites,person->root,&Suite::id);
            if (room!=level.suites.end()) pose=room->entry.at({0,1.62f,2.85f});
        }
    }
    returning.reset();
    jump(pose,fly,std::exchange(arrival,Arrival::Place));
    if (const auto *p=state->find(focus)) {
        if (frames) notify("Visiting "+p->title);
        if (state->online && !state->training) {
            service->submit(Command::forPerson("inspect",*state,*p));
            inspected=p->id;
            nextInspect=clock+(p->running ? 2 : 1);
        }
    }
    if (!frames && !options.session.empty() && !state->find(options.session))
        notify("The requested session is unavailable. Open Dispatch to select an office.",true);
    if (!frames && !options.capture.empty()) shots=tour(level,options.panorama);
    if (!frames && state->online && state->people.empty() && options.capture.empty()) open(Page::Spawn);
}

void Game::go(const string &id,bool rememberPosition) {
    cancelLift();
    const auto *p=state->find(id);
    if (!p) { notify("This destination is no longer available.",true); returning.reset(); return; }
    if (p->slot<0 || p->root.empty()) {
        returning.reset();
        notify("No room is assigned. Opening the session record.");
        open(Page::Inspect,id);
        return;
    }
    if (rememberPosition) remember();
    destination=id;
    arrival=Arrival::Teleport;
    if (floor && includes(*floor,id,*state)) {
        ++ticket;
        pendingLayout=true;
        arrive();
        return;
    }
    for (auto it=cache.begin();it!=cache.end();++it) {
        if (!includes(**it,id,*state)) continue;
        auto ready=std::move(*it);
        cache.erase(it);
        ++ticket;
        activate(std::move(ready));
        pendingLayout=true;
        return;
    }
    if (!state->online) {
        arrival=Arrival::Place;
        returning.reset();
        notify("That floor is unavailable while offline.",true);
        return;
    }
    requestFloor(id,true,Arrival::Teleport);
}

void Game::closePassage() {
    if (passage.index<0) return;
    auto &door=floor->objects[passage.index];
    door.switched=false;
    door.time=0;
    if (!passage.request.empty()) {
        if (awaitingVisit==passage.id) awaitingVisit.clear();
        if (arriving && destination==passage.id) {
            cancelTravel();
            if (!history.empty()) history.pop_back();
        }
    }
    passage={};
}

void Game::visit(const string &id,const string &request) {
    if (request.empty()) closePassage();
    cancelLift();
    const auto *p=state->find(id);
    if (!p) { notify("This destination is unavailable.",true); return; }
    if (!state->online) { go(id); return; }
    service->submit(Command::forPerson("visit",*state,*p,request));
}

void Game::back() {
    if (!passage.request.empty()) { closePassage(); return; }
    closePassage();
    if (history.empty()) { notify("No previous position."); return; }
    auto prior=std::move(history.back());
    history.pop_back();
    returning.reset();
    if (floor && floor->level.key==prior.key) {
        if (state->find(prior.session)) focus=prior.session;
        jump(prior.eye,prior.flying);
    } else if (state->find(prior.session)) {
        const auto id=prior.session;
        returning=std::move(prior);
        if (!state->online) go(id,false);
        else visit(id);
    } else {
        notify("The previous office has closed.",true);
    }
}

void Game::landmark(int index,Arrival mode) {
    if (!floor || index<0 || size_t(index)>=floor->level.landmarks.size()) return;
    const auto &place=floor->level.landmarks[index];
    remember();
    jump(place.eye,false,mode);
    notify(place.title);
}

void Game::attention() {
    const auto &ids=state->attention;
    if (ids.empty()) { notify("No requests waiting."); return; }
    auto last=std::ranges::find(ids,lastRequest);
    if (last==ids.end() || ++last==ids.end()) last=ids.begin();
    lastRequest=*last;
    visit(lastRequest);
}

void Game::practiceOffice() {
    if (options.training || state->online) return;
    discard();
    service->stop();
#if defined(__ANDROID__)
    device::enterTraining();
#endif
    options.training=true;
    options.server.clear();
    options.session="ses_training01";
    practice=std::make_unique<Runtime>(options);
    service=practice.get();
    state=service->view();
    revision=0;
    doorTarget.clear();
    loadedNote.clear();
    startAtDesk=true;
    menu.clearForks();
    menu.close();
}

void Game::reset() {
    if (!floor || !state->online) return;
    closePassage();
    release(false);
    changed=false;
    builder.save(SavedFloor{floor->level.key});
    requestFloor(focus,true);
    notify("Facilities is putting the furniture back.");
}

void Game::cursor(bool enabled) {
    const bool layout=prefs.touchLayout();
    if (captured==enabled && usingTouch==layout) return;
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    if (enabled && !layout) DisableCursor();
    else if (captured && !usingTouch) {
        EnableCursor();
        SetMousePosition(GetScreenWidth()/2,GetScreenHeight()/2);
    }
#endif
    // On the web the first button after neutral also resumes play without mouse capture.
    resetInput(!enabled || layout!=usingTouch);
    usingTouch=layout;
    captured=enabled;
}

void Game::open(Page page,string id) {
    release(false);
    cursor(false);
    opened=true;
    menu.open(page,*state,id.empty() ? focus : id);
    audio.sound(Sound::Page,.44f);
}

void Game::decide(const Decision &decision) {
    switch (decision.action) {
        case Action::None: return;
        case Action::Visit: visit(decision.value); break;
        case Action::Landmark: landmark(decision.number); break;
        case Action::Equip: equip(Tool(std::clamp(decision.number,0,int(Tool::Count)-1))); break;
        case Action::DoorTarget:
            if (const auto *p=state->find(decision.value)) {
                doorTarget=p->id;
                portalMode=false;
                equip(Tool::Door);
                notify("The door will lead to "+p->title);
            }
            break;
        case Action::Prop: spawn(decision.value); break;
        case Action::Note:
            loadedNote=decision.value;
            equip(Tool::Hands);
            notify(loadedNote.empty() ? "Note cleared." : "Note ready. Aim at an employee to deliver it.");
            break;
        case Action::Quit: quit=true; break;
        case Action::Reset: reset(); break;
        case Action::Rebuild: if (floor) requestFloor(focus,true); break;
        case Action::Training: practiceOffice(); break;
    }
}

bool Game::runFrame(bool controls) {
    const bool automated=!options.capture.empty() || !options.scenario.empty();
    opened=false;
    float dt=std::clamp(GetFrameTime(),.00001f,.10f);
    clock+=dt;
    observe();
#if !defined(__EMSCRIPTEN__)
    if (!automated && renderer && targetFps!=prefs.frameLimit) {
        targetFps=prefs.frameLimit;
        SetTargetFPS(targetFps);
    }
#endif
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    device::beginFrame();
    backPressed=device::backPressed();
#else
    if (renderer && !automated && prefs.fullscreen!=fullscreen) {
        ToggleBorderlessWindowed();
        fullscreen=prefs.fullscreen;
    }
    if (!automated && IsKeyPressed(KEY_F11)) prefs.fullscreen=!prefs.fullscreen;
#endif
    const bool ready=renderer && floor && menu.page()==Page::Closed && !arriving && !automated;
    const bool focused=renderer && !automated && IsWindowFocused();
    const bool play=ready && controls && focused;
    const bool selecting=wheel.open();
    if (!play) arrange(false);
    cursor(play && !arranging);
    readController(renderer && !automated ? readGamepads() : PadSamples{},focused);
    const TouchContext context{tool, floor && floor->physics.holding(), player.flying(), wrist>0,
                               !loadedNote.empty(), !doorTarget.empty(), !state->attention.empty(), thirdPerson, approved,
                               onThrone(),floor && floor->pushing>=0,portalMode,portals.gates.labelled()};
#if defined(__ANDROID__)
    device::desktopMouse(captured && !usingTouch);
#endif
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    fingers=usingTouch && !padHints && !wheel.open() ? touch.update({float(GetScreenWidth()),float(GetScreenHeight())},context,
                                       device::touches(),captured && !device::cancelled()) : TouchFrame{};
    if (device::cancelled()) fingers.cancelled=true;
#else
    fingers=usingTouch && !padHints && !wheel.open() ? touch.poll(context,captured) : TouchFrame{};
#endif
    if (fingers.cancelled) {
        wheel.cancel();
        aim={};
        aligning=false;
        blockClick=true;
        release(false);
    }
    if (play && arranging) deskInput(dt);
    else if (play) input(dt);
    else if (ready && !selecting && (backPressed || IsKeyPressed(KEY_ESCAPE))) open(Page::Settings);
    else if (!automated && !floor && menu.page()==Page::Closed) {
        if (IsKeyPressed(KEY_ESCAPE) || backPressed || pad.pressed(PadButton::East)) quit=true;
        if (trainingShortcut()) practiceOffice();
        if (renderer && (IsKeyPressed(KEY_F1) || pad.pressed(PadButton::Start))) open(Page::Help);
    }
    if (floor && options.capture.empty()) {
        simulate(dt);
        if (benchmark) measure();
        else if (!options.scenario.empty()) scenario();
        prepareFrame(dt);
    }

    BeginDrawing();
    ClearBackground(rgb(0x202126));
    if (renderer && floor && !options.capture.empty()) {
        capture();
    } else {
        if (renderer && floor) {
            renderer->draw(frame,prefs,*floor,*state,effects);
            if (menu.page()==Page::Closed) {
                if (arranging) deskHud();
                else if (wheel.open()) wheel.draw(renderer->type(),tool,atExecutiveOffice());
                else {
                    hud();
                    if (usingTouch && !padHints) touch.draw(renderer->type());
                }
            }
        } else welcome();
#ifdef SA_PORTABLE_LINUX
        // A menu can close during drawing, after its controls are on screen.
        const bool menuOpen=menu.page()!=Page::Closed;
#endif
        if (renderer && menu.page()!=Page::Closed && !opened) {
            const Page previous=menu.page();
            Decision decision=menu.draw(renderer->type(),*service,state,floor ? &floor->level : nullptr,focus,prefs,
                                        menuNotice(notifications,clock),pad);
            decide(decision);
            if (previous!=menu.page()) gamepads.reset();
            if (!automated && previous==Page::Settings && menu.page()!=previous) builder.save(prefs);
            audio.volume(volumes(prefs));
        }
        if (renderer) overlay();
#ifdef SA_PORTABLE_LINUX
        if (signs) updateNotice.draw(signs->fonts,clock,usingTouch,menuOpen);
#endif
    }
    EndDrawing();
    if (floor && benchmark) {
        benchmark->present(focus,arriving);
        if (benchmark->done()) quit=true;
    }
    if (floor) {
        ++frames;
        if (options.frameLimit && frames>=options.frameLimit) quit=true;
    }
    if (!floor && (automated || options.frameLimit) && clock>36)
        throw std::runtime_error("The office did not finish loading.");
    return !quit;
}

#if !defined(__EMSCRIPTEN__)
int Game::loop() {
    while (!WindowShouldClose() && runFrame(true)) {}
    cursor(false);
    if (benchmark) {
        if (!benchmark->done()) throw std::runtime_error("Performance run ended early.");
        benchmark->report();
    }
    return result;
}
#endif

} // namespace office
