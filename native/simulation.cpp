#include "game.hpp"
#include "monitor_arm.hpp"
#include "device.hpp"
#include "equipment.hpp"
#include "life.hpp"
#include "sip.hpp"
#include <cmath>

namespace office {
namespace {
constexpr float tick=1.f/120.f;
float smooth(float before,float target,float speed,float dt) {
    return target+(before-target)*std::exp(-speed*dt);
}
void reduce(float &value,float dt) { value=std::max(0.f,value-dt); }
bool down(int key) { return IsKeyDown(key); }
bool pressed(int key) { return IsKeyPressed(key); }
bool alt() { return down(KEY_LEFT_ALT) || down(KEY_RIGHT_ALT); }
using A=TouchAction;
using B=PadButton;
constexpr float radiansPerDot=.00248f;

Vector2 stickLook(Vector2 stick,float dt) {
    // Keep fine movement near the centre, with a full turn in 1.5 seconds at the edge.
    const float speed=(.24f+.76f*Vector2Length(stick))*dt*DEG2RAD/radiansPerDot;
    return {stick.x*240*speed,stick.y*180*speed};
}
}

void Game::input(float dt) {
    // An early return (menu, travel, watch) must also discard a simultaneous tap.
    const auto prompt=std::exchange(fingers.prompt,PromptAction::None);
    if (pad.cancelled && !backPressed) return;
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    const auto &mouse=device::mouse();
#else
    // A visible pointer in Touch mode is one finger. Consume its left click only once.
    const bool direct=!usingTouch;
    const device::Mouse mouse{
        direct ? GetMouseDelta() : Vector2{},GetMouseWheelMove(),
        direct && IsMouseButtonDown(MOUSE_BUTTON_LEFT),IsMouseButtonDown(MOUSE_BUTTON_RIGHT),
        direct && IsMouseButtonPressed(MOUSE_BUTTON_LEFT),IsMouseButtonPressed(MOUSE_BUTTON_RIGHT),
        direct && IsMouseButtonReleased(MOUSE_BUTTON_LEFT),IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE),
        IsMouseButtonPressed(MOUSE_BUTTON_SIDE) || IsMouseButtonPressed(MOUSE_BUTTON_BACK)
    };
#endif
    if (wheelInput(mouse)) return;
    if (pressed(KEY_TAB) || fingers.pressed(A::Dispatch) || pad.pressed(B::View)) { open(Page::Dispatch); return; }
    if (pressed(KEY_ESCAPE) || fingers.pressed(A::Settings) || backPressed || pad.pressed(B::Start)) {
        open(Page::Settings);
        return;
    }
    if (pressed(KEY_F1)) { open(Page::Help); return; }
    if (repairTarget>=0) return;
    const bool lifting=floor->physics.holding();
    const bool desk=onThrone() && !lifting;
    const bool quick=pad.pressed(B::RightBumper);
    if (desk) {
        if (pressed(KEY_M) || fingers.pressed(A::Arrange) || quick) { arrange(true); return; }
        adjustSeat(int(down(KEY_UP) || pad.held(B::Up))-int(down(KEY_DOWN) || pad.held(B::Down)));
    }
    if (pressed(KEY_F5) || fingers.pressed(A::Camera)) {
        choose({WheelAction::Camera});
        return;
    }
    if (pressed(KEY_F6)) {
        choose({WheelAction::Executive});
        return;
    }
    const int cycle=int(pad.pressed(B::Right))-int(pad.pressed(B::Left));
    if (inExecutiveOffice(player.eye().pos) && (pressed(KEY_PAGE_UP) || pressed(KEY_PAGE_DOWN) || (desk && cycle))) {
        turnPage(desk && cycle ? cycle : pressed(KEY_PAGE_DOWN) ? 1 : -1);
        return;
    }
    if (pressed(KEY_Q) || fingers.pressed(A::Tools)) { open(Page::Tools); return; }
    if (pressed(KEY_N)) { open(Page::Spawn); return; }
    if (pressed(KEY_R)) { open(Page::Note); return; }
    if (tool==Tool::Door && !portalMode && fingers.pressed(A::DoorTarget)) { open(Page::ChooseDoor); return; }
    if (pressed(KEY_F) || fingers.pressed(A::Attention)) { attention(); return; }
    if (pressed(KEY_HOME)) { remember(); jump(floor->level.spawn); return; }
    if (pressed(KEY_H)) prefs.hints=!prefs.hints;
    if (pressed(KEY_V) || fingers.pressed(A::Noclip)) {
        choose({WheelAction::Noclip});
        return;
    }
    if (fingers.pressed(A::Back) || pressed(KEY_BACKSPACE) || mouse.back) {
        back();
        return;
    }
    const bool clear=!desk && pad.pressed(B::Down);
    if ((pressed(KEY_DELETE) || (clear && tool!=Tool::Baton && !(tool==Tool::Door && portalMode))) &&
        !loadedNote.empty()) {
        loadedNote.clear();
        notify("Prepared note cleared.");
        return;
    }
    for (int i=0;i<numberedTools;++i) {
        if (!pressed(KEY_ONE+i)) continue;
        if (alt()) {
            if (state->pins[i].empty()) notify("Open Dispatch and use Shift + "+std::to_string(i+1)+" to pin an office.");
            else visit(state->pins[i]);
            return;
        }
        if (i<int(Tool::Count)) equip(Tool(i));
    }

    const bool primaryHeld=mouse.left || fingers.held(A::Primary) || pad.held(B::RightTrigger);
    const bool aimHeld=mouse.right || fingers.held(A::Secondary) || pad.held(B::LeftTrigger);
    if (tool==Tool::Pistol && (pad.held(B::LeftTrigger) || pad.held(B::RightTrigger)) &&
        (mouse.pressed || mouse.left || mouse.right || fingers.pressed(A::Primary) ||
         fingers.held(A::Primary) || fingers.held(A::Secondary))) {
        // A trigger cannot fire through a sight held on another device.
        aim={};
        blockClick=true;
    }
    auto delta=Vector2Add(Vector2Add(mouse.delta,Vector2Scale(fingers.look,1.58f)),stickLook(pad.right,dt));
    if (blockClick) {
        delta={};
        if (!primaryHeld && !aimHeld) blockClick=false;
    }
    if (lifting) {
        const auto turn=down(KEY_E) || pad.held(B::West) ? std::exchange(delta,Vector2{}) : fingers.rotation;
        if (turn.x || turn.y) {
            const Q pitch=QuaternionFromAxisAngle(rotate(player.eye().rot,{1,0,0}),turn.y*.008f);
            floor->physics.turnLoad(compose(ry(turn.x*.008f),pitch));
        }
    }
    const bool reading=floor->pushing<0 && (((down(KEY_C) || fingers.held(A::Watch) ||
                        (!desk && pad.held(B::Up))) && !lifting) || wrist>0);
    const bool aiming=!reading && hasSights(tool) && !blockClick && aimHeld;
    player.turn(delta,radiansPerDot*prefs.sensitivity*(aiming ? .61f : 1.f),prefs.invert);
    mouseX=smooth(mouseX,std::clamp(delta.x*.0018f,-.047f,.047f),17,dt);
    mouseY=smooth(mouseY,std::clamp(delta.y*.0018f,-.047f,.047f),17,dt);
    look();
    if (!aimHeld) aim={};
    if (aiming && hit.kind==HitKind::Person) aim.track(tool,*state,target());
    aligning=aiming;
    if (reading) {
        blockClick=primaryHeld || aimHeld;
        return;
    }
    if (prompt!=PromptAction::None) {
        if (!blockClick && fingers.actionTarget==touchTarget()) fingers.prompt=prompt;
        return;
    }
    if (fingers.pressed(A::Use) || fingers.pressed(A::Pickup) || fingers.pressed(A::Recall)) return;
    if ((fingers.pressed(A::Inspect) || (tool==Tool::Door && fingers.pressed(A::Secondary)) ||
         ((tool==Tool::Baton || tool==Tool::Door) && fingers.pressed(A::Primary)) ||
         (tool==Tool::Coffee && (fingers.pressed(A::Primary) || fingers.pressed(A::Secondary)))) &&
        fingers.actionTarget!=touchTarget()) return;
    if (!lifting && (pressed(KEY_E) || pad.pressed(B::West))) { use(); return; }
    if (floor->pushing>=0) return;
    if (!lifting && !seated && (pressed(KEY_B) || quick) && hit.kind==HitKind::Object && hit.distance<=3.45f &&
        floor->level.objects[hit.index].use==Use::Cart) { ringBell(hit.index); return; }
    if (tool==Tool::Door && (pressed(KEY_P) || fingers.pressed(A::LabelMode) || quick)) {
        portalMode=!portalMode;
        blockClick=true;
        touch.setTarget({});
        audio.sound(Sound::Switch,.63f);
        return;
    }
    if (quick) { open(Page::Tools); return; }
    if (tool==Tool::Door && portalMode && (pressed(KEY_X) || fingers.pressed(A::ClearPortals) || clear)) {
        clearPortals();
        return;
    }
    if (tool==Tool::Baton && (pressed(KEY_X) || clear)) { recall(); return; }
    if (pressed(KEY_T) || fingers.pressed(A::Inspect) || pad.pressed(B::RightStick)) {
        inspectCurrent();
        return;
    }
    if (pressed(KEY_G) || pad.pressed(B::North)) {
        if (floor->physics.holding()) release(false);
        else pickUp();
        return;
    }
    const float scroll=mouse.wheel+float(fingers.pressed(A::ReachFar))-float(fingers.pressed(A::ReachNear));
    if (lifting) reach=std::clamp(reach+scroll*.57f+dt*6*(int(pad.held(B::Right))-int(pad.held(B::Left))),1.05f,17.f);
    else if (cycle || std::abs(scroll)>.1f) {
        const int change=cycle ? cycle : scroll>0 ? -1 : 1;
        equip(Tool((int(tool)+change+int(Tool::Count))%int(Tool::Count)));
        if (cycle) { blockClick=true; return; }
    }
    const bool alternate=mouse.alternate || fingers.pressed(A::Secondary) || pad.pressed(B::LeftTrigger);
    const bool repeat=tool==Tool::Extinguisher || tool==Tool::Stapler;
    const bool fire=mouse.pressed || fingers.pressed(A::Primary) || pad.pressed(B::RightTrigger) || (repeat && primaryHeld);
    const bool drop=mouse.released || fingers.released(A::Primary) || pad.released(B::RightTrigger);
    if (!blockClick && alternate && !hasSights(tool)) secondary();
    else if (!blockClick && fire) {
        // The release frame can include a turn or movement since the last HUD sample.
        if (fingers.pressed(A::Primary) && tool==Tool::Hands && !loadedNote.empty() &&
            (!fingers.matchesNoteTarget(hit.kind==HitKind::Person ? hit.index : -1) ||
             fingers.actionTarget!=touchTarget())) return;
        primary();
    }
    if (floor->physics.holding() && drop) release(false);
    if (!blockClick && mouse.middle) inspectCurrent();
    if (!sandboxWeapon(tool) && !officeToy(tool) && !(tool==Tool::Door && portalMode)) inspectNearby();
}

void Game::tickObjects(float dt) {
    auto &physics=floor->physics;
    auto &level=floor->level;
    V eye=player.eye().pos;
    bool radio=false;
    V radioPosition{};
    float nearest=100;
    for (int i:floor->activeObjects) {
        auto &s=floor->objects[i];
        const Entity &e=level.objects[i];
        if (!physics.present(int(i))) continue;
        if (e.use==Use::Clock) {
            if (s.time==(s.switched ? 1.f : 0.f)) continue;
            if (clockBlocked(s.home,eye)) continue;
            s.time=std::clamp(s.time+(s.switched ? dt : -dt)*.85f,0.f,1.f);
            physics.moveObject(i,slideClock(s.home,s.time));
        } else if (e.use==Use::Door) {
            float goal=s.switched ? 1.f : 0.f;
            if (s.time==goal) continue;
            s.time=std::clamp(s.time+(s.switched ? 1.f : -1.f)*dt*2.7f,0.f,1.f);
            float t=s.time*s.time*(3-2*s.time);
            float half=e.bounds.size.x*.5f;
            auto hinge=s.home.at({-half,0,0},ry(-PI*.5f*t));
            physics.moveObject(int(i),hinge.at({half,0,0}));
        } else if (e.use==Use::Shortcut) {
            if (passage.index!=i) continue;
            if (!passage.matches(shortcutDestination(*state,s.target))) { closePassage(); continue; }
            const V local=s.home.local(eye);
            const float previous=std::exchange(passage.distance,local.z);
            const float before=s.time;
            s.time=std::clamp(before+(s.switched ? dt : -dt)*1.8f,0.f,1.f);
            if (!s.switched && !s.time) {
                audio.at(Sound::Click,s.home.pos,.65f);
                closePassage();
                continue;
            }
            if (before<1 && s.time==1) {
                audio.at(Sound::Success,s.home.pos,.38f);
                effects.emit(Effect::Arrival,s.home.point({0,-1.11f,.12f}),up,.35f);
            }
            if (!s.switched || s.time<1 || previous<=.49f || local.z>.49f || local.z<=0 ||
                std::abs(local.x)>.43f || std::abs(local.y)>1.1f || seated || arriving || returning ||
                !passage.request.empty() || !awaitingVisit.empty() || clock==lastTravel || menu.page()!=Page::Closed) continue;
            if (Vector3DotProduct(rotate(player.eye().rot,front),rotate(s.home.rot,front))<=.36f) continue;
            passage.request=std::to_string(++passageSerial);
            passage.deadline=clock+10;
            audio.at(Sound::Portal,s.home.pos,.44f);
            visit(s.target,passage.request);
        } else if (e.use==Use::Radio && s.switched) {
            const auto pos=physics.object(int(i)).pos;
            float dist=Vector3DistanceSqr(eye,pos);
            if (dist<nearest) { nearest=dist; radioPosition=pos; radio=true; }
        } else if (e.use==Use::Fan && s.switched) {
            if (s.time<=0) {
                effects.emit(Effect::Dust,physics.object(int(i)).pos,rotate(physics.object(int(i)).rot,{0,0,1}),.52f);
                s.time=.27f;
            }
            reduce(s.time,dt);
        } else if (s.time>0) {
            int before=int(s.time*9);
            reduce(s.time,dt);
            if (int(s.time*9)==before) continue;
            if (e.use==Use::Toilet || e.use==Use::Sink || e.use==Use::Fountain) {
                const Pose at=physics.object(int(i));
                V from=e.use==Use::Toilet ? at.point({0,-.055f,-.166f}) : at.pos+up*.08f;
                effects.emit(Effect::Splash,from,up,.24f);
            } else if (e.use==Use::Dryer) {
                effects.emit(Effect::Steam,physics.object(int(i)).pos-up*.19f,up*(-1.f),.24f);
            }
        }
    }
    float courtyard=std::clamp((8.f-std::max(std::abs(eye.x),std::abs(eye.z)))*.28f,0.f,1.f);
    float wash=std::clamp(std::min({eye.x-3.7f,eye.z-11.8f,23.f-eye.z})*.7f,0.f,1.f);
    float busy=0;
    V typing{};
    for (const auto &group:floor->deskGroups) {
        if (!group.near(eye,7)) continue;
        for (size_t i=group.first;i<group.end;++i) {
            const auto &desk=level.stations[i];
            const float d2=Vector3DistanceSqr(eye,desk.seat.pos+up*1.35f);
            if (d2<4.5f*4.5f || d2>49 || !floor->staff[i].typing()) continue;
            const float strength=(49-d2)/29;
            typing+=desk.seat.point({0,.75f,-.47f})*strength;
            busy+=strength;
        }
    }
    if (busy>0) typing=typing/busy;
    audio.update(player.eye(),{1-courtyard,courtyard,wash,std::min(1.f,busy*.53f),radio,physics.holding(),
                              alarm>0,radioPosition,car.speed(),typing});
}

void Game::step(Motion motion,float dt) {
    auto &physics=floor->physics;
    const bool rolling=drivingChair();
    if (seated && ((!rolling && (motion.forward!=0 || motion.right!=0)) || motion.jump || !physics.present(seatIndex)))
        unseat();
    if (motion.jump) letGo();
    drive(motion,dt);
    const V before=drivingChair() ? physics.object(seatIndex).pos : V{};
    const auto &bench=floor->bench;
    if (bench.gravity!=1 || bench.pull!=0)
        physics.field(research::field,research::extent,bench.gravity,research::magnet,bench.pull);
    if (!seated && floor->pushing<0) {
        if (research::inside(player.eye().pos)) motion.gravity=bench.gravity;
        const auto &gates=portals.gates;
        const bool walking=gates.active() && !physics.holding() && !player.flying() &&
                           !car.busy() && repairTarget<0 && !arriving;
        Step foot=player.step(physics,motion,dt,walking ? &gates : nullptr);
        if (foot.portal>=0) {
            // Discard the old aim without interrupting the walking thumb or stride.
            hit={};
            aim={};
            aligning=false;
            chase={};
            touch.setTarget({});
            fingers.prompt=PromptAction::None;
            fingers.actionTarget={};
            blockClick=true;
            cup.stop();
            lap.cancel();
            audio.sound(Sound::Portal,.49f);
        }
        if (foot.foot>0) {
            V eye=player.eye().pos;
            bool carpet=std::abs(eye.x)>12 || eye.z<-12 || (eye.z>28 && eye.z<44 && std::abs(eye.x)<4.8f);
            audio.sound(carpet ? Sound::Carpet : Sound::Step,foot.foot*.72f);
        }
        if (foot.jumped) audio.sound(Sound::Jump,.54f);
        if (foot.land>0) audio.sound(Sound::Land,foot.land*.71f);
        if (tool==Tool::Coffee && (foot.jumped || foot.land>.12f))
            cup.jolt(foot.jumped ? .76f : std::min(1.f,.4f+foot.land));
    }
    auto eye=player.eye();
    if (eye.pos.y< -6.f || Vector3LengthSqr(eye.pos)>3000*3000 || !std::isfinite(eye.pos.y)) {
        jump(floor->level.spawn);
        notify("Facilities returned you to the atrium.");
    }
    if (physics.holding()) physics.drag(eye.point({0,0,-reach}));
    if (repairTarget>=0) {
        const float before=repairTime;
        repairTime+=dt;
        if (before<defibrillatorShock && repairTime>=defibrillatorShock && repairTarget!=slotHeld) {
            if (recoverEmployee(*floor,repairTarget,eye.pos,seatIndex)) {
                audio.at(Sound::Shock,floor->staff[repairTarget].bones[Chest].pos,.95f);
            } else if (physics.fallen(repairTarget)) notify("Make room for the employee to stand.");
        }
        if (repairTime>=defibrillatorDuration) repairTarget=-1;
    }
    updateStaff(*floor,*state,eye,time,dt,slotHeld,effects,audio,seatIndex);
    if (std::exchange(floor->chairRestored,false)) {
        if (!changed) nextSave=clock+2;
        changed=true;
    }
    floor->grumbo.update(*floor,eye.pos,float(time),dt,slotHeld,effects,audio);
    physics.step(dt);
    followVehicle(before,dt);
    if (portals.gates.active() || bench.printing()) stepExperiments(dt);
    for (const auto &c:physics.contacts()) {
        if (c.speed>4.5f && c.previousSpeed<=4.5f) {
            if (c.object>=0 && c.employee<0 && physics.present(c.object) && Vector3DistanceSqr(eye.pos,c.point)<14*14)
                effects.collision(floor->level.objects[c.object],c.point,c.normal*(-1.f),c.speed);
            for (int index:{c.object,c.other}) {
                if (index<0 || !physics.present(index)) continue;
                auto &e=floor->level.objects[index];
                if (e.use==Use::Glass) breakGlass(index,c.point,c.normal);
                else if (e.mass>0) disturbance(index);
            }
        }
        if (c.speed>=Coffee::spillSpeed && c.previousSpeed<Coffee::spillSpeed)
            for (int i:{c.object,c.other}) cup.pour(*floor,i,audio,c.speed);
        if (c.speed>4.5f && c.previousSpeed<=4.5f && c.employee>=0 && c.object>=0 && !physics.fallen(c.employee)) {
            auto &object=floor->level.objects[c.object];
            if (object.mass*c.speed>16.f) {
                V d=c.normal;
                if (Vector3DotProduct(floor->staff[c.employee].bones[Chest].pos-c.point,d)<0) d=d*(-1.f);
                physics.topple(c.employee,Chest,d*std::min(object.mass*c.speed*.58f,77.f)+up*4);
                floor->staff[c.employee].down=4.5f;
                builder.incident(*floor);
                changed=true;
            }
        }
        if (c.previousSpeed<=1.6f && c.speed>1.6f && Vector3DistanceSqr(eye.pos,c.point)<14*14) {
            const int index=c.object>=0 ? c.object : c.other;
            const auto sound=index<0 || c.employee>=0 ? Sound::Thud : impactSound(floor->level.objects[index]);
            audio.at(sound,c.point,std::min(.78f,c.speed*.103f));
        }
    }
    stepToys(dt);
    cup.step(*floor,effects,audio,dt);
    effects.follow(*floor);
    if (auto casing=effects.update(dt,&physics)) audio.at(Sound::Casing,*casing,.66f);
}

void Game::simulate(float dt) {
    if (deskMoving) moveDesk(dt);
    Motion motion{};
    if (captured && menu.page()==Page::Closed && !arriving) {
        motion.forward=float(down(KEY_W))-float(down(KEY_S))+fingers.move.y-pad.left.y;
        motion.right=float(down(KEY_D))-float(down(KEY_A))+fingers.move.x+pad.left.x;
        motion.crouch=down(KEY_LEFT_CONTROL) || down(KEY_RIGHT_CONTROL) || fingers.held(A::Crouch) ||
                      (!wheel.open() && pad.held(B::East) && !blockClick);
        motion.jump=down(KEY_SPACE) || fingers.held(A::Jump) || (!wheel.open() && pad.held(B::South));
        motion.run=down(KEY_LEFT_SHIFT) || down(KEY_RIGHT_SHIFT) || fingers.sprint || pad.held(B::LeftStick);
        motion.walk=aligning || alt();
        motion.caffeinated=coffee>0;
    } else {
        aligning=false;
        if (floor->physics.holding()) release(false);
    }
    reduce(equipTime,dt);
    const auto previousAttack=attack;
    reduce(attack,dt);
    advanceSandbox(dt,previousAttack);
    if (tool==Tool::Coffee && previousAttack>sipDuration-.55f && attack<=sipDuration-.55f)
        audio.sound(Sound::Sip,.8f);
    if (tool==Tool::Coffee && previousAttack>sipDuration-sipSwallow && attack<=sipDuration-sipSwallow) {
        cup.drink();
        coffee=12;
        audio.sound(Sound::Gulp,.91f);
        notify("Coffee makes you sprint faster.");
    }
    reduce(cooldown,dt);
    reduce(alarm,dt);
    reduce(coffee,dt);
    if (recoil>0) {
        auto undo=std::min(recoil,dt*.24f);
        player.kick(-undo*.81f);
        recoil-=undo;
    }
    accumulator=std::min(accumulator+dt,tick*10);
    while (accumulator>=tick) {
        time+=tick;
        step(motion,tick);
        accumulator-=tick;
    }
    // Sample prop positions at a low rate so a throw is saved at rest, including objects it knocked over.
    if (time>=nextContact) {
        nextContact=time+.5;
        for (int i:floor->movable) {
            if (!floor->physics.present(i)) continue;
            auto pose=floor->physics.object(i);
            auto &o=floor->objects[i];
            if (pose.pos.y< -10.f || !std::isfinite(pose.pos.y) || Vector3LengthSqr(pose.pos)>2000*2000) {
                if (!o.prop.empty()) remove(i);
                else {
                    floor->physics.moveObject(i,o.home);
                    disturbance(i);
                }
                continue;
            }
            auto &saved=floor->level.objects[i].bounds.pose;
            if (Vector3DistanceSqr(pose.pos,saved.pos)>.0036f || std::abs(Vector4DotProduct(pose.rot,saved.rot))<.998f) {
                saved=pose;
                disturbance(i);
            }
        }
    }
    tickLift(dt);
    tickObjects(dt);
    if (menu.page()==Page::Closed) {
        look();
        if (captured && !arriving && !wheel.open()) touchAction();
    }
}

void Game::prepareFrame(float dt) {
    const bool checking=captured && menu.page()==Page::Closed && !wheel.open() &&
                        (down(KEY_C) || fingers.held(A::Watch) || (pad.held(B::Up) && !onThrone())) &&
                        !floor->physics.holding() && floor->pushing<0 && repairTarget<0;
    wrist=std::clamp(wrist+dt*(checking ? 3.65f : -4.7f),0.f,1.f);
    zoom=smooth(zoom,aligning ? 1.f : 0.f,18,dt);
    swing=smooth(swing,std::min(player.speed()*.18f,1.f),10,dt);
    const float bob=prefs.bob ? swing : 0;
    const float gait=player.stride();
    const float cycle=std::sin(float(time)*1.97f)*.0023f;
    const float lower=std::pow(equipTime/.32f,2.f);
    V offset{std::sin(gait)*bob*.013f-mouseX*.44f,cycle-std::abs(std::cos(gait))*bob*.018f+mouseY*.46f-lower*.23f,
             lower*.095f};
    Q rotation=compose(ry(mouseX*.49f),rx(mouseY*.46f-lower*.65f));
    const float pump=tool==Tool::Shotgun ? std::clamp(1-std::abs(attack-.338f)/.151f,0.f,1.f) : 0;
    const float charge=tool==Tool::Cannon && attack>.4f ? (.73f-attack)/.33f : 0;
    const float kick=tool==Tool::Shotgun ? std::max(0.f,(attack-.47f)/.21f) :
                     tool==Tool::Cannon && attack<=.4f ? std::max(0.f,(attack-.17f)/.23f) : 0;
    frame.travel=.062f*pump+.113f*charge;
    frame.pressure=pressureWave.origin;
    frame.pressureDistance=pressureWave.active ? pressureWave.distance : 0;
    if (hasSights(tool)) {
        const auto sight=equipment::viewFrame(tool);
        rotation=compose(rotation,QuaternionSlerp(identity,QuaternionInvert(sight.rot),zoom));
        const auto centre=rotate(rotation,sight.pos);
        const float height=tool==Tool::Cannon ? .113f : tool==Tool::Shotgun ? .061f : .052f;
        offset=offset+(V{0,-height,-.453f}-centre)*zoom;
        // The grip stays at the wrist while the tip rises.
        const float phase=1.f-std::clamp(tool==Tool::Pistol ? attack/.235f : kick,0.f,1.f);
        const float impulse=std::min(1.f,phase*8.f)*(1-phase)*(1-phase);
        rotation=compose(compose(rx(.17f*impulse-.05f*pump),rz(-.115f*pump)),rotation);
        offset+=centre-rotate(rotation,sight.pos)+V{0,.011f,.039f}*impulse;
        offset.z+=.016f*charge;
    } else if (tool==Tool::Baton) {
        float extension=std::sin(std::min(1.f,attack/.33f)*PI);
        offset=offset+V{-.15f,.088f,-.268f}*extension;
        rotation=compose(rotation,compose(ry(extension*.19f),rz(extension*.28f)));
    } else if (tool==Tool::Coffee) {
        if (attack>0) {
            const auto pose=sipPose(sipDuration-attack);
            const float still=1-std::min(1.f,std::min(sipDuration-attack,attack)*3.1f);
            offset=pose.pos+offset*still;
            rotation=compose(pose.rot,QuaternionSlerp(identity,rotation,still));
        }
    } else if (officeToy(tool)) {
        const float t=std::clamp(attack/toyInterval(tool),0.f,1.f);
        const float motion=std::sin(PI*t);
        if (tool==Tool::Plane) {
            offset+=V{-.088f,.061f,-.21f}*std::sin(std::min(1.f,(1-t)*4)*PI);
            offset.y-=motion*.32f;
            rotation=compose(rotation,rz(motion*.48f));
        } else if (tool==Tool::Extinguisher) {
            offset+=V{.002f*std::sin(float(time)*53),.003f*motion,t*.01f};
        } else {
            const float kick=tool==Tool::Band ? .115f : .066f;
            offset.z+=kick*.32f*motion;
            rotation=compose(rotation,rx(motion*kick));
        }
    } else if (tool!=Tool::Hands) offset.z+=attack*.13f;
    frame.eye=player.eye(prefs.bob);
    frame.car=car;
    frame.bench=floor->bench;
    frame.gates=portals.gates;
    frame.portalMode=tool==Tool::Door && portalMode;
    frame.preview={};
    if (frame.portalMode && menu.page()==Page::Closed && !arriving && wrist==0)
        frame.preview=frame.gates.aim(floor->level,floor->physics,hit);
    frame.forks=menu.forks(*state);
    frame.cart.reset();
    if (floor->pushing>=0) frame.cart=floor->physics.object(floor->pushing);
    if (car.phase==lift::Phase::Moving)
        frame.eye.pos.y-=.022f*(car.end>car.start ? 1 : -1)*std::sin(2*PI*car.fraction());
    frame.fov=prefs.fov-zoom*std::min(19.f,prefs.fov*.28f)+(coffee>0 && player.speed()>6.7f ? 5 : 0);
    frame.time=time;
    frame.local=builder.wallTime();
    frame.safeDays=floor->safety->days(builder.unixSeconds());
    frame.wrist=wrist*wrist*(3-2*wrist);
    frame.strikePhoto=strikePhoto;
    const float phase=1.f-std::min(1.f,attack/strikeDuration(strikePhoto));
    const float contact=strikePhoto==Photo::Slap ? .49f : .38f;
    const float stroke=phase<contact ? phase/contact : (1-phase)/(1-contact);
    frame.strike=tool==Tool::Hands ? stroke*stroke*(3-2*stroke) : 0;
    frame.subject.clear();
    if (tool==Tool::Clipboard) {
        if (auto *p=current()) frame.subject=p->id;
    } else if (tool==Tool::Door && !portalMode) frame.subject=doorTarget;
    frame.tool=tool;
    frame.missiles=toys.flying();
    frame.thrown=tool==Tool::Plane && attack>.19f;
    frame.weapon={offset,rotation};
    frame.showWeapon=menu.page()==Page::Closed;
    const float aspect=float(GetScreenWidth())/std::max(1,GetScreenHeight());
    if (onThrone() && !aligning) frame.fov=std::max(frame.fov,deskFov(aspect,false));
    if (arranging) {
        frame.showWeapon=false;
        frame.eye.rot=rx(std::atan2(1.76f-frame.eye.pos.y,1.89f));
        frame.fov=deskFov(aspect,true);
        if (readingMonitor) {
            const auto &panel=floor->level.screens[floor->level.firstMonitor+selectedMount];
            const V delta=panel.pose.pos-frame.eye.pos;
            const float distance=Vector3Length(delta);
            frame.eye.rot=compose(ry(std::atan2(-delta.x,-delta.z)),rx(std::asin(delta.y/distance)));
            frame.fov=2*RAD2DEG*std::atan(std::max(.29f,.38f/aspect)/distance);
        }
    }
    frame.approved=approved;
    frame.repair=repairTarget>=0 ? repairTime : -1;
    const bool hadAvatar=frame.avatar.has_value();
    frame.avatar.reset();
    frame.portalAvatar.reset();
    const bool chaseAllowed=thirdPerson && (!seated || drivingChair()) && repairTarget<0 &&
                            wrist==0 && !aligning && frame.showWeapon;
    if (chaseAllowed || frame.gates.active()) {
        const auto outside=chaseAllowed ? chase.view(floor->physics,frame.eye,hit,dt) : std::nullopt;
        if (outside || frame.gates.active()) {
            const float sip=tool==Tool::Coffee && attack>0 ? std::sin(PI*attack/sipDuration) : 0;
            const float use=tool==Tool::Baton ? std::sin(PI*std::min(1.f,attack/.33f)) :
                            tool==Tool::Pistol ? attack/.235f : kick;
            auto &actor=outside ? frame.avatar : frame.portalAvatar;
            actor=avatar::animate({player.eye(),gait,swing,float(player.crouched()),float(time),seated,
                                   tool,frame.strike,sip,use,strikePhoto==Photo::Slap,frame.travel,frame.cart});
            if (outside) {
                frame.eye=*outside;
                frame.showWeapon=false;
            }
        }
    }
    if (tool==Tool::Coffee && (frame.avatar || frame.showWeapon) && repairTarget<0) {
        if (hadAvatar!=frame.avatar.has_value()) cup.stop();
        if (!frame.avatar) frame.weapon=steadyCup(frame.weapon,frame.eye.rot);
        auto weapon=frame.weapon;
        weapon.pos.y-=frame.wrist*.88f;
        const auto hand=frame.avatar ? frame.avatar->tool : frame.eye*weapon;
        std::optional<SpillView> view;
        if (!frame.avatar) view=SpillView{frame.eye,frame.fov};
        cup.move(hand*equipment::viewFrame(tool),gait,player.speed(),attack>0 || equipTime>0,dt,audio,view);
        frame.surface=cup.surface();
        frame.wave=cup.waves();
    } else cup.stop();
    frame.drops=cup.drops();
    // Even a long frame must show the first instant of the flash.
    frame.muzzle=muzzle;
    reduce(muzzle,dt*17.f);
    frame.alarm=alarm>0 ? (.38f+.25f*std::sin(float(time)*8)) : 0;
    frame.teleport=Teleport::at(clock-teleportStart);
    frame.highlight=hit.kind==HitKind::Object && ((tool==Tool::Grab && hit.distance<19) || hit.distance<2.8f) ? hit.index : -1;
    if (arranging) frame.highlight=selectedMount<0 ? -1 : floor->level.firstArm+selectedMount;
    if (floor->physics.holding()) {
        // The carried model has a fixed field of view. Project the cable onto its actual winch tip.
        const auto origin=frame.heldPoint(toolTip(Tool::Grab));
        Pose end=slotHeld<0 ? floor->physics.object(held.index) : floor->physics.pose(slotHeld)[held.bone];
        effects.cable(origin,end.point(heldPoint));
    } else effects.clearCable();
}

} // namespace office
