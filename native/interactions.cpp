#include "game.hpp"
#include "sip.hpp"
#include "shot.hpp"
#include "life.hpp"
#include "cart.hpp"
#include "equipment.hpp"
#include <cmath>
#include <stdexcept>

namespace office {
namespace {

bool valid(const Level &level,int index) { return index>=0 && size_t(index)<level.objects.size(); }
V direction(Pose eye) { return rotate(eye.rot,front); }

bool reserved(const Floor &floor,const Entity &seat,int index) {
    const auto *owner=seat.person.empty() ? nullptr : floor.station(seat.person);
    return owner && Vector3DistanceSqr(floor.physics.object(index).pos,owner->seat.pos)<.89f;
}

} // namespace

bool Game::targetingGrumbo() const {
    return floor && hit.kind==HitKind::Person && hit.index>=0 && hit.index==floor->grumbo.index;
}

void Game::inspectCurrent() {
    if (targetingGrumbo()) {
        const auto &g=floor->grumbo;
        notify("Grumbo finished "+std::to_string(g.completed)+(g.completed==1 ? " chore." : " chores."));
    } else if (hit.kind==HitKind::Person) {
        const auto *person=target();
        if (!person) return;
        if (hit.distance<3.3f && !floor->physics.fallen(hit.index) && state->online && !person->archived) {
            auto &employee=floor->staff[hit.index];
            employee.greeting=2.8f;
            employee.greeted=true;
            employee.probe=0;
            const char *line=employee.route!=WalkPhase::Desk ? "Hi! Just stretching my legs." :
                (stableHash(person->id)&1 ? "Hello! Good to see you." : "Hi! How's the coffee today?");
            notify(person->name+" says, “"+line+"”");
        }
        open(Page::Inspect,person->id);
    } else if (auto p=current()) open(Page::Inspect,p->id);
    else open(Page::Dispatch);
}

const Person *Game::target() const {
    if (!floor || hit.index<0) return nullptr;
    const auto &level=floor->level;
    if (hit.kind==HitKind::Person && size_t(hit.index)<level.stations.size())
        return state->find(level.stations[hit.index].id);
    if (hit.kind==HitKind::Object && valid(level,hit.index)) {
        const auto &e=level.objects[hit.index];
        if (e.use==Use::Screen || e.use==Use::Tray) return state->find(e.person);
        if (e.use==Use::Command && hit.distance<26 && renderer)
            return frame.wall.subject(*state,e.value,renderer->painted(*floor,e.value));
    }
    return nullptr;
}

const Person *Game::current() const {
    if (targetingGrumbo()) return nullptr;
    if (auto *person=target()) return person;
    if (floor && hit.kind==HitKind::Object && valid(floor->level,hit.index) &&
        floor->level.objects[hit.index].use==Use::Command) return nullptr;
    return state->find(focus);
}

TouchTarget Game::interaction() const {
    TouchTarget result;
    if (!floor || floor->physics.holding() || repairTarget>=0) return result;
    const auto *object=hit.kind==HitKind::Object && valid(floor->level,hit.index) && floor->physics.present(hit.index)
                       ? &floor->level.objects[hit.index] : nullptr;
    if (floor->pushing>=0) {
        result.use=result.pushing=true;
        result.object=floor->pushing;
        return result;
    }
    if (object && object->use==Use::Forks && hit.distance<16) {
        result.use=true;
        result.object=hit.index;
        return result;
    }
    if (object && object->use==Use::Command && hit.distance<26) {
        result.command=true;
        result.object=hit.index;
        result.use=target()!=nullptr;
        if (result.use) result.assignment=frame.wall[object->value].assignment;
        return result;
    }
    if (object && object->use==Use::Page && hit.distance<=3.45f) {
        result.object=hit.index;
        result.use=true;
        return result;
    }
    if (seated) {
        result.use=true;
        return result;
    }
    if (hit.kind==HitKind::Person) {
        result.person=hit.index;
        const auto *p=target();
        result.deliver=p && state->online && !p->archived && tool==Tool::Hands && !loadedNote.empty() &&
                       hit.distance<=2.2f;
        result.revive=!targetingGrumbo() && hit.distance<3.3f && floor->physics.fallen(hit.index);
        result.use=hit.distance<3.3f && (result.revive || targetingGrumbo() || p);
        result.pickup=hit.distance<3.45f && !result.deliver;
    } else if (object) {
        result.object=hit.index;
        const auto &prop=floor->objects[hit.index];
        result.recall=(tool==Tool::Door && !portalMode && object->use==Use::Shortcut && hit.distance<7) ||
                      (tool==Tool::Baton && !prop.prop.empty() && hit.distance<19);
        if (hit.distance>3.45f) return result;
        result.pickup=object->mass>0;
        switch (object->use) {
            case Use::Cart:
                result.bell=Vector3DistanceSqr(floor->physics.object(hit.index).local(hit.point),cart::bell)<.011f;
                result.use=true;
                break;
            case Use::Seat: case Use::Throne:
                result.use=result.sit=!reserved(*floor,*object,hit.index);
                break;
            case Use::Shortcut: {
                result.use=shortcutDestination(*state,prop.target) && passage.request.empty() && !arriving;
                break;
            }
            case Use::Screen: case Use::Glass: case Use::Log: case Use::None: break;
            default: result.use=true; break;
        }
    }
    return result;
}

void Game::turnPage(int delta) {
    frame.wall.update(*state,delta,prefs.desk);
    touch.cancel();
    audio.sound(Sound::Page,.64f);
    notify("Monitor page "+std::to_string(frame.wall.number())+" of "+std::to_string(frame.wall.count()));
}

void Game::executive(bool enter) {
    const auto &places=floor->level.landmarks;
    const auto dest=std::ranges::find(places,enter ? "Executive office" : "Atrium",&Destination::title);
    if (dest==places.end()) return;
    landmark(int(dest-places.begin()));
}

void Game::recall() {
    if (tool!=Tool::Baton || !interaction().recall) return;
    effects.emit(Effect::Paper,hit.point,up);
    remove(hit.index);
    audio.sound(Sound::Stamp);
}

void Game::pickUp() {
    equip(Tool::Grab);
    cooldown=0;
    primary();
}

void Game::touchAction() {
    using P=PromptAction;
    auto action=fingers.prompt;
    if (fingers.pressed(TouchAction::Use)) action=P::Use;
    else if (fingers.pressed(TouchAction::Pickup)) action=P::Pickup;
    else if (fingers.pressed(TouchAction::Recall)) action=P::Recall;
    if (action==P::None) return;
    const auto now=touchTarget();
    if (fingers.actionTarget!=now) return;
    switch (action) {
        case P::Use: if (now.use) use(); break;
        case P::Pickup: if (now.pickup) pickUp(); break;
        case P::Ring: if (now.object>=0 && now.use && !now.pushing) ringBell(now.object); break;
        case P::Inspect: inspectCurrent(); break;
        case P::Coffee: if (tool==Tool::Coffee) primary(); break;
        case P::Stamp: if (tool==Tool::Baton) primary(); break;
        case P::Recall: if (now.recall) recall(); break;
        case P::ChooseDoor: if (tool==Tool::Door && !portalMode) open(Page::ChooseDoor); break;
        case P::PlaceDoor: if (tool==Tool::Door && !portalMode) placeDoor(); break;
        case P::RemoveDoor: if (tool==Tool::Door && now.recall) secondary(); break;
        case P::None: break;
    }
}

void Game::look() {
    if (!floor) return;
    Pose eye=player.eye(prefs.bob);
    hit=floor->physics.pick({eye.pos,direction(eye)},70.f);
    for (const auto &room:floor->level.suites) {
        V local=room.entry.local(eye.pos);
        if (std::abs(local.x)<5.97f && local.z<0 && local.z>-(11.8f+10*(room.banks-1))) {
            const auto *person=state->find(focus);
            if (!person || person->root!=room.id) focus=room.id;
            break;
        }
    }
}

void Game::inspectNearby() {
    if (state->training || !state->online || clock<nextInspect || !floor || targetingGrumbo()) return;
    const Person *p=hit.distance<6 ? target() : nullptr;
    if (!p) {
        const auto pose=player.eye();
        float distance=4.8f*4.8f;
        const V ray=direction(pose);
        floor->visibility.staff.query([&](V centre,float radius) {
            const float reach=radius+4.8f;
            return Vector3DistanceSqr(centre,pose.pos)<=reach*reach;
        },[&](int i) {
            const auto &station=floor->level.stations[i];
            V delta=station.seat.point({0,1.05f,-.85f})-pose.pos;
            float d=Vector3LengthSqr(delta);
            if (d>=distance || Vector3DotProduct(ray,delta)<.61f*std::sqrt(d)) return;
            distance=d;
            p=state->find(station.id);
        });
    }
    if (p && (inspected!=p->id || p->running)) {
        service->submit(Command::forPerson(inspected!=p->id ? "inspect" : "messages",*state,*p));
        inspected=p->id;
        nextInspect=clock+(p->running ? 2 : 1);
    } else nextInspect=clock+.38;
}

void Game::equip(Tool value) {
    letGo();
    if (tool==value || repairTarget>=0) return;
    cup.stop();
    release(false);
    aim={};
    aligning=false;
    attack=muzzle=recoil=zoom=0;
    cooldown=.1f;
    equipTime=.32f;
    tool=value;
    audio.sound(Sound::Equip,.58f);
}

void Game::release(bool launch) {
    letGo();
    if (!floor || !floor->physics.holding()) { held={}; slotHeld=-1; return; }
    float mass=16;
    if (held.kind==HitKind::Object && valid(floor->level,held.index)) {
        mass=floor->level.objects[held.index].mass;
        disturbance(held.index);
    }
    if (held.kind==HitKind::Person) {
        const bool caretaker=held.index==floor->grumbo.index;
        floor->staff[held.index].down=caretaker ? 2.8f : 5.f;
        if (caretaker && launch) notify("Grumbo: Express delivery!");
    }
    V impulse=launch ? (direction(player.eye())+up*.08f)*std::min(mass*13.f,540.f) : V{};
    floor->physics.release(impulse);
    audio.sound(launch ? Sound::WinchRelease : Sound::Drop,launch ? .86f : .45f);
    if (launch) attack=.18f;
    held={};
    slotHeld=-1;
}

void Game::disturbance(int i) {
    if (!floor || i<0 || size_t(i)>=floor->objects.size()) return;
    floor->objects[i].changed=true;
    if (!changed) nextSave=clock+2;
    changed=true;
}

void Game::remove(int i) {
    if (!floor || !floor->physics.present(i)) return;
    if (i==passage.index) closePassage();
    if (held.kind==HitKind::Object && held.index==i) release(false);
    if (seatIndex==i) unseat();
    if (floor->pushing==i) letGo();
    if (floor->grumbo.cartIndex==i) floor->grumbo.cancelCart();
    floor->physics.removeObject(i);
    if (!floor->objects[i].target.empty()) std::erase(floor->shortcuts,i);
    disturbance(i);
    if (hit.kind==HitKind::Object && hit.index==i) hit={};
}

void Game::breakGlass(int i,V point,V normal) {
    if (!floor->physics.present(i)) return;
    const auto &pane=floor->level.objects[i];
    if (pane.use!=Use::Glass) return;
    auto pose=floor->physics.object(i);
    remove(i);
    builder.incident(*floor);
    effects.emit(Effect::Glass,point,normal,1.3f);
    effects.emit(Effect::Glass,pose.pos,normal*(-1.f),.86f);
    audio.at(Sound::Shatter,point,.92f);
}

void Game::insert(Entity e,PropState prop) {
    auto &level=floor->level;
    size_t placed=0;
    for (size_t i=0;i<floor->objects.size();++i) {
        auto &v=floor->objects[i];
        placed+=floor->physics.present(int(i)) && (!v.prop.empty() || !v.target.empty());
    }
    if (placed>=384) { notify("This floor has reached its furniture allowance. Remove a prop first.",true); return; }
    do { e.key="added/"+std::to_string(++propSerial); }
    while (std::ranges::find(level.objects,e.key,&Entity::key)!=level.objects.end());
    int index=floor->physics.addObject(e);
    if (index!=int(level.objects.size())) throw std::runtime_error("Physics assigned an inconsistent object index.");
    e.parts={};
    level.add(std::move(e));
    floor->track(index);
    floor->objects.push_back(std::move(prop));
    disturbance(index);
}

void Game::spawn(const string &name,std::optional<Pose> at) {
    if (!floor) return;
    auto def=catalog.find(name);
    if (def==catalog.end()) { notify("This item is out of stock.",true); return; }
    Entity e=def->second;
    auto eye=player.eye();
    V d=direction(eye);
    float radius=.5f*Vector3Length(e.bounds.size);
    Pose p;
    if (at) p=*at;
    else {
        Hit surface=floor->physics.pick({eye.pos,d},4.75f);
        float distance=surface.kind==HitKind::Miss ? 2.8f : std::min(3.75f,surface.distance-radius-.12f);
        if (distance<radius+.49f) { notify("Step back to leave room for the prop.",true); return; }
        p.pos=eye.pos+d*distance;
        p.pos.y=std::max(e.bounds.size.y*.5f+.045f,p.pos.y);
        p.rot=ry(std::atan2(-d.x,-d.z));
    }
    e.bounds.pose=p;
    insert(std::move(e),{name,{},false,true,p});
    audio.at(Sound::Drop,p.pos,.52f);
    effects.emit(Effect::Arrival,p.pos,up,.52f);
}

void Game::placePortal(int side) {
    auto &gates=portals.gates;
    if (gates.straddles(player.eye().pos)) {
        notify("Step out of the opening first.");
        return;
    }
    const auto target=gates.aim(floor->level,floor->physics,hit);
    if (!target.fits(side)) {
        notify(target.error ? target.error : "Leave room between the openings.",true);
        audio.sound(Sound::Error,.28f);
        return;
    }
    gates.ends[side]=target.opening;
    const auto &opening=gates.ends[side];
    portals.reset();
    attack=.25f;
    touch.setTarget({});
    effects.emit(Effect::DoorFit,opening.pose.pos,opening.normal(),.62f);
    audio.sound(Sound::DoorFit,.62f);
    if (gates.linked(side)) audio.at(Sound::Portal,opening.pose.pos,.53f);
}

void Game::clearPortals() {
    auto &gates=portals.gates;
    if (!gates.labelled()) return;
    if (gates.straddles(player.eye().pos)) {
        notify("Step out of the opening first.");
        return;
    }
    gates.clear();
    portals.reset();
    touch.setTarget({});
    audio.sound(Sound::DoorUnfit,.51f);
}

void Game::placeDoor() {
    const auto *p=state->find(doorTarget);
    if (!p) { open(Page::ChooseDoor); return; }
    if (!shortcutDestination(*state,p->id)) { notify("Choose an available office.",true); return; }
    if (hit.kind!=HitKind::Wall || std::abs(hit.normal.y)>.10f || hit.distance>16 || hit.point.y>3.32f) {
        notify("Aim at a clear, upright wall.",true);
        return;
    }
    V n=Vector3Normalize({hit.normal.x,0,hit.normal.z});
    V centre{hit.point.x,1.202f,hit.point.z};
    if (lift::inside(centre+n*.15f-lift::sill(lift::deckAt(centre)))) {
        notify("Place express doors outside the lift.");
        return;
    }
    Pose pose{centre+n*.091f,ry(std::atan2(n.x,n.z))};
    if (portals.gates.covers({pose,-1,.65f,1.20f})) {
        notify("Leave room beside the portal.",true);
        return;
    }
    for (float x:{-.57f,0.f,.57f}) for (float y:{-.88f,.1f,.91f}) {
        V from=pose.point({x,y,.6f});
        auto support=floor->physics.pick({from,n*(-1.f)},.86f);
        if (support.kind!=HitKind::Wall || std::abs(support.distance-.691f)>.12f || Vector3DotProduct(support.normal,n)<.94f) {
            notify("The door needs 1.3 metres of clear wall.",true);
            return;
        }
    }
    const auto count=floor->objects.size();
    auto e=shortcut(pose,{},p->id);
    insert(std::move(e),{{},p->id,false,true,pose});
    if (floor->objects.size()==count) return;
    attack=.25f;
    effects.emit(Effect::DoorFit,pose.point({0,.52f,.13f}),n,1.f);
    audio.at(Sound::DoorFit,pose.pos);
    notify("The new door leads to "+p->address+".");
}

V Game::weaponPoint(V point) const {
    const auto eye=player.eye(prefs.bob);
    if (frame.tool!=tool) return equipment::project(eye,prefs.fov,point);
    if (frame.avatar) return frame.avatar->tool.point(point);
    return equipment::project(eye,frame.fov,frame.weapon.point(point));
}

void Game::impactAudio(const Hit &contact) {
    if (contact.kind==HitKind::Wall) {
        audio.at(Sound::Thud,contact.point,.67f);
    } else if (contact.kind==HitKind::Object) {
        const auto &item=floor->level.objects[contact.index];
        if (item.use==Use::Glass) return;
        const auto sound=impactSound(item);
        audio.at(sound,contact.point,.68f);
        if (sound==Sound::Metal) audio.at(Sound::Ricochet,contact.point,.46f);
    }
}

void Game::shoot() {
    const auto eye=player.eye(prefs.bob);
    const auto d=direction(eye);
    const auto port=equipment::viewFrame(Tool::Pistol).point({.017f,.032f,.001f});
    const auto path=shotPath(floor->physics,eye,weaponPoint(toolTip(tool)),hit);
    const auto &contact=path.contact;
    attack=.235f;
    cooldown=.285f;
    muzzle=path.clear ? 1.f : 0.f;
    recoil+=.038f;
    player.kick(.038f);
    if (path.clear) {
        effects.emit(Effect::Shot,path.origin,Vector3Normalize(path.end-path.origin),.85f);
        effects.trace({path.origin,path.end,rgb(0xffdf98,157),.0021f,true},.046f);
    }
    effects.emit(Effect::Casing,weaponPoint(port),rotate(eye.rot,{.79f,.6f,.13f}));
    audio.sound(Sound::Gun);
    hitMarker.record(contact,clock);
    if (contact.kind==HitKind::Miss) return;
    if (contact.kind==HitKind::Person) {
        const Person *p=path.selected(hit) ? target() : nullptr;
        const int index=contact.index;
        const bool caretaker=index==floor->grumbo.index;
        floor->physics.topple(index,contact.bone,d*58+up*11);
        auto &staff=floor->staff[index];
        if (!caretaker) {
            // The last physics step can move a fallen body beyond the displayed pose.
            staff.damage.hit(contact.bone,floor->physics.pose(index),contact.point,contact.normal);
            audio.at(Sound::ShortCircuit,contact.point,.79f);
        }
        staff.down=caretaker ? 2.8f : 6.f;
        audio.at(Sound::Thud,contact.point,.63f);
        builder.incident(*floor);
        changed=true;
        if (caretaker) {
            effects.emit(Effect::Confetti,contact.point,up,.52f);
            notify("Grumbo: Trick shot! Ten points!");
        } else if (p && p->running && aim.matches(*state,*p) && aligning) {
            aim.interrupted=true;
            service->submit(Command::forPerson("interrupt",*state,*p));
            notify("Asked OpenCode to stop "+p->title);
        } else if (p && p->running) {
            notify(aligning ? "Target changed. Release aim to select this execution." : "Office incident only. Aim first to interrupt.");
        }
        return;
    }
    if (contact.kind==HitKind::Object) {
        const auto &e=floor->level.objects[contact.index];
        if (e.use==Use::Glass) { breakGlass(contact.index,contact.point,contact.normal); return; }
        if (e.mass>0) {
            floor->physics.push(contact,d*std::clamp(e.mass*8.f,.015f,31.f));
            disturbance(contact.index);
        }
    }
    effects.impact(contact,*floor);
    impactAudio(contact);
}

void Game::strike() {
    const bool stamp=tool==Tool::Baton;
    if (!stamp) {
        // A short combination alternates fists and keeps the open palm for the finish.
        constexpr Photo sequence[]{Photo::Fist,Photo::Overhand,Photo::Slap,Photo::Overhand,Photo::Fist,Photo::Slap};
        strikePhoto=sequence[combo];
        combo=(combo+1)%std::size(sequence);
    }
    const bool slap=!stamp && strikePhoto==Photo::Slap;
    const bool heavy=!stamp && strikePhoto==Photo::Overhand;
    attack=stamp ? .33f : strikeDuration(strikePhoto);
    cooldown=attack+.045f;
    audio.sound(stamp ? Sound::Stamp : Sound::Swing,stamp ? .78f : .52f);
    if (hit.kind==HitKind::Miss || hit.distance>2.20f) return;
    const auto eye=player.eye();
    const V d=direction(eye), right=rotate(eye.rot,{1,0,0});
    if (stamp) effects.stamp(hit,*floor,approved,right);
    if (hit.kind==HitKind::Person) {
        auto &staff=floor->staff[hit.index];
        staff.flinch=1;
        const Person *p=target();
        if (!stamp && !targetingGrumbo() && !loadedNote.empty()) {
            if (!p || !state->online || p->archived) {
                notify("This employee cannot receive the note.",true);
                return;
            }
            auto c=Command::forPerson("steer",*state,*p,std::exchange(loadedNote,{}));
            service->submit(std::move(c));
            effects.emit(Effect::Paper,hit.point,up,.77f);
            audio.at(Sound::Paper,hit.point,.75f);
            notify("Delivering the note to "+p->name);
            return;
        } else {
            const V forward=Vector3Normalize(V{d.x,std::max(-.12f,d.y),d.z});
            V impulse=stamp ? d*34.f+up*11.f : forward*(heavy ? 137.f : 109.f)+up*(heavy ? 53.f : 43.f);
            if (slap) impulse=forward*91.f-right*73.f+up*47.f;
            const bool grumbo=targetingGrumbo();
            if (stamp || !brace(*floor,hit.index,hit.bone,impulse)) {
                floor->physics.topple(hit.index,hit.bone,impulse*(grumbo ? .79f : 1.f));
                staff.down=grumbo ? 2.7f : 4.4f;
            }
            if (!stamp) hitMarker.record(hit,clock);
            builder.incident(*floor);
            changed=true;
            if (stamp) effects.emit(Effect::Confetti,hit.point,up,.68f,approved ? rgb(0x54b784) : rgb(0xfe623f));
            if (grumbo) notify(stamp ? "Grumbo: Employee of the minute!" : "Grumbo: My turn next!");
        }
        if (!stamp) audio.at(slap ? Sound::Slap : Sound::Punch,hit.point,slap ? .88f : heavy ? .93f : .72f);
        return;
    }
    if (hit.kind==HitKind::Object) {
        auto &e=floor->level.objects[hit.index];
        if (e.use==Use::Glass && !stamp) { breakGlass(hit.index,hit.point,hit.normal); return; }
        if (e.mass>0) {
            floor->physics.push(hit,(d+up*.36f)*std::min(e.mass*(stamp ? 2.f : 8.f),91.f));
            disturbance(hit.index);
        }
    }
    if (!stamp) effects.emit(Effect::Dust,hit.point,hit.normal,.39f);
    if (!stamp) {
        const Sound surface=hit.kind==HitKind::Object ? impactSound(floor->level.objects[hit.index]) : Sound::Thud;
        audio.at(slap ? Sound::Slap : surface,hit.point,.52f);
    }
}

void Game::primary() {
    if (!floor || cooldown>0 || menu.page()!=Page::Closed || repairTarget>=0 || floor->pushing>=0) return;
    switch (tool) {
        case Tool::Hands: case Tool::Baton: strike(); break;
        case Tool::Pistol: shoot(); break;
        case Tool::Stapler: case Tool::Band: case Tool::Plane: case Tool::Extinguisher:
            launchToy();
            break;
        case Tool::Shotgun:
            attack=.68f;
            cooldown=.74f;
            fireSandbox();
            break;
        case Tool::Cannon:
            attack=.73f;
            cooldown=1.09f;
            audio.sound(Sound::Charge);
            break;
        case Tool::Door:
            if (portalMode) placePortal(0);
            else placeDoor();
            break;
        case Tool::Grab: {
            if (floor->physics.holding()) { release(false); break; }
            if (seated && hit.kind==HitKind::Object && hit.index==seatIndex) {
                notify("Get off the chair before you lift it.");
                break;
            }
            if (hit.distance>19 || !floor->physics.grab(hit)) {
                audio.sound(Sound::Error,.28f);
                notify("Aim at a person or a loose object.");
                break;
            }
            held=hit;
            slotHeld=hit.kind==HitKind::Person ? hit.index : -1;
            reach=std::clamp(hit.distance,1.05f,17.f);
            Pose at=slotHeld<0 ? floor->physics.object(held.index) : floor->physics.pose(slotHeld)[held.bone];
            heldPoint=at.local(hit.point);
            if (slotHeld<0) disturbance(held.index);
            audio.sound(Sound::Grab,.68f);
            effects.emit(Effect::GripContact,hit.point,hit.normal,.55f);
            break;
        }
        case Tool::Clipboard:
            inspectCurrent();
            break;
        case Tool::Coffee:
            if (targetingGrumbo() && hit.distance<3.7f) {
                floor->grumbo.hurry=15;
                audio.at(Sound::Cups,hit.point,.6f);
                effects.emit(Effect::Steam,hit.point,up,.48f);
                notify("Grumbo: Double espresso! Time me!");
                cooldown=.86f;
            } else if (auto p=target();p && hit.distance<3.7f) {
                if (p->running) notify("Already on the clock. Use the in tray to queue work.");
                else open(Page::Coffee,p->id);
            } else {
                if (cup.empty()) cup.refill();
                attack=sipDuration;
                cooldown=sipDuration+.06f;
                audio.sound(Sound::Mug,.64f);
            }
            break;
        default: break;
    }
}

void Game::secondary() {
    if (officeToy(tool)) { equip(Tool::Hands); return; }
    if (tool==Tool::Door) {
        if (portalMode) { placePortal(1); return; }
        if (hit.kind==HitKind::Object && floor->level.objects[hit.index].use==Use::Shortcut && hit.distance<7) {
            effects.emit(Effect::DoorFit,hit.point,hit.normal,.66f);
            remove(hit.index);
            audio.sound(Sound::DoorUnfit,.51f);
            notify("Door removed.");
        } else open(Page::ChooseDoor);
    } else if (tool==Tool::Grab) {
        if (floor->physics.holding()) release(true);
        else if (seated && hit.kind==HitKind::Object && hit.index==seatIndex) return;
        else if (hit.kind==HitKind::Person || hit.kind==HitKind::Object) {
            V impulse=direction(player.eye())+up*.18f;
            if (hit.kind==HitKind::Person) {
                floor->physics.topple(hit.index,hit.bone,impulse*86);
                floor->staff[hit.index].down=5;
                builder.incident(*floor);
                changed=true;
            } else {
                auto &e=floor->level.objects[hit.index];
                if (e.use==Use::Glass) { breakGlass(hit.index,hit.point,hit.normal); return; }
                floor->physics.push(hit,impulse*std::min(e.mass*9.f,230.f));
                disturbance(hit.index);
            }
            effects.emit(Effect::PushContact,hit.point,hit.normal,.84f);
            audio.sound(Sound::WinchPush);
            attack=.18f;
        }
    } else if (tool==Tool::Hands) open(Page::Note);
    else if (tool==Tool::Clipboard) open(Page::Dispatch);
    else if (tool==Tool::Coffee) {
        if (auto p=current()) open(Page::Coffee,p->id);
    } else if (tool==Tool::Baton && attack<=0) {
        approved=!approved;
        audio.sound(Sound::Switch,.78f);
    }
}

void Game::unseat() {
    if (!seated) return;
    if (drivingChair()) {
        lap.cancel();
        if (floor->physics.present(seatIndex)) {
            const auto eye=player.eye();
            standUp={floor->physics.object(seatIndex).pos+up*1.105f,eye.rot};
            flightBeforeSeat=false;
            disturbance(seatIndex);
        }
    }
    arrange(false);
    player.warp(flightBeforeSeat ? standUp : player.arrival(floor->physics,standUp,floor->level.spawn));
    player.fly(flightBeforeSeat);
    seated=false;
    seatIndex=-1;
}

void Game::use() {
    if (repairTarget>=0 || floor->physics.holding()) return;
    if (floor->pushing>=0) { letGo(); return; }
    if (hit.kind==HitKind::Object && valid(floor->level,hit.index) && floor->physics.present(hit.index)) {
        const auto &object=floor->level.objects[hit.index];
        if (object.use==Use::Forks && hit.distance<16) {
            const auto view=menu.forks(*state);
            open(Page::Forks,view.source.empty() ? focus : view.source);
            return;
        }
        if (object.use==Use::Command && hit.distance<26) {
            if (const auto *person=target()) open(Page::Inspect,person->id);
            return;
        }
        if (object.use==Use::Page && hit.distance<=3.45f) {
            turnPage(object.value);
            return;
        }
    }
    if (seated) { unseat(); return; }
    if (hit.kind==HitKind::Person && hit.distance<3.3f) {
        if (targetingGrumbo()) {
            notify(floor->grumbo.tease(*floor,player.eye().pos,effects,audio));
        } else if (floor->physics.fallen(hit.index)) {
            repairTarget=hit.index;
            repairTime=0;
            // Do not let an automatic recovery take the employee away before contact.
            auto &employee=floor->staff[hit.index];
            employee.down=std::max(employee.down,defibrillatorDuration);
            aligning=false;
            aim={};
            attack=0;
            wrist=0;
            blockClick=true;
            audio.sound(Sound::Defibrillator,.86f);
        } else inspectCurrent();
        return;
    }
    if (hit.kind!=HitKind::Object || hit.distance>3.45f || !floor->physics.present(hit.index)) return;
    int i=hit.index;
    if (floor->level.objects[i].use==Use::ClockRelease) i=floor->level.clockCase;
    auto &s=floor->objects[i];
    const auto &e=floor->level.objects[i];
    Pose at=floor->physics.object(i);
    auto toggle=[&] {
        s.switched=!s.switched;
        disturbance(i);
        audio.at(Sound::Switch,at.pos,.6f);
    };
    switch (e.use) {
        case Use::Screen: open(Page::Inspect,e.person); break;
        case Use::Tray: open(Page::Queue,e.person); break;
        case Use::Directory: case Use::Board: open(Page::Dispatch); break;
        case Use::Lift: useLift(e); break;
        case Use::Research: experiment(e.value); break;
        case Use::Cart:
            if (interaction().bell) ringBell(i);
            else takeHandle(i);
            break;
        case Use::Executive: executive(e.value>0); break;
        case Use::Equipment: equip(Tool(std::clamp(e.value,0,int(Tool::Count)-1))); break;
        case Use::HR: open(Page::Tools); break;
        case Use::Toilet:
            if (s.time<=0) {
                s.time=2.2f;
                audio.at(Sound::Flush,at.pos);
                effects.emit(Effect::Splash,at.pos+up*.09f,up,.56f);
            }
            break;
        case Use::Sink: case Use::Fountain:
            if (s.time<=0) {
                s.time=e.use==Use::Sink ? 2.5f : 1.2f;
                audio.at(Sound::Water,at.pos,.85f);
                effects.emit(Effect::Splash,hit.point,up,.54f);
            }
            break;
        case Use::Dryer:
            if (s.time<=0) {
                s.time=2;
                audio.at(Sound::Dryer,at.pos,.8f);
                effects.emit(Effect::Steam,at.pos-up*.18f,up*(-1.f),.55f);
            }
            break;
        case Use::Lamp: case Use::Lights: case Use::Fan: case Use::Radio: case Use::Switch:
            toggle();
            break;
        case Use::Clock:
        case Use::Door:
            toggle();
            audio.at(e.use==Use::Clock ? Sound::Slider : Sound::Door,at.pos);
            break;
        case Use::Coffee:
            audio.at(Sound::Coffee,at.pos,.85f);
            effects.emit(Effect::Coffee,at.pos+up*.05f,up,.55f);
            cup.refill();
            equip(Tool::Coffee);
            break;
        case Use::Vending:
            if (s.time<=0) {
                s.time=1.3f;
                audio.at(Sound::Vending,at.pos);
                V from=at.pos+Vector3Normalize(V{player.eye().pos.x-at.pos.x,0,player.eye().pos.z-at.pos.z})*.72f;
                from.y=std::max(.23f,at.pos.y-.42f);
                spawn("Soda can",Pose{from,rz(1.48f)});
            }
            break;
        case Use::Copier:
            audio.at(Sound::Copier,at.pos);
            effects.emit(Effect::Paper,at.pos+up*.52f,up,.55f);
            if (state->find(focus)) open(Page::Copy,focus); else open(Page::Dispatch);
            break;
        case Use::Shortcut: {
            if (arriving || !passage.request.empty() || !awaitingVisit.empty() || returning) break;
            const auto *p=shortcutDestination(*state,s.target);
            if (!p) { notify("Office closed. Use the label maker to remove this door.",true); break; }
            if (passage.index!=i) {
                closePassage();
                passage={i,p->slot,p->id,p->projectID,p->root,{},at.local(player.eye().pos).z,p->desk};
            }
            s.switched=!s.switched;
            audio.at(Sound::Fold,at.point({-.06f,-.2f,.05f}),.79f);
            break;
        }
        case Use::Intercom: case Use::Bell:
            audio.at(Sound::Bell,at.pos);
            attention();
            break;
        case Use::Bin:
            audio.at(Sound::Bin,at.pos);
            loadedNote.clear();
            notify("Prepared note shredded.");
            break;
        case Use::Paper: open(Page::Note); break;
        case Use::Plant:
            audio.at(Sound::Page,at.pos,.48f);
            effects.emit(Effect::Firefly,at.pos+up*.18f,up,.69f,rgb(0xd9ed7e));
            notify("The plant has no blockers.");
            break;
        case Use::Throne: case Use::Seat: {
            if (reserved(*floor,e,i)) {
                notify("Seat reserved. Try a visitor chair.");
                break;
            }
            if (rollingChair(e) && !cart::upright(at)) {
                notify("Set the chair upright first.");
                break;
            }
            seated=true;
            seatIndex=i;
            standUp=player.eye();
            flightBeforeSeat=player.flying();
            if (e.use==Use::Throne) {
                player.warp({at.pos+up*.79f,rx(std::atan2(1.76f-at.pos.y-.79f,1.89f))});
                frame.wall.update(*state,0,prefs.desk);
            } else if (drivingChair()) {
                player.fly(false);
                player.warp({at.pos+up*.72f,ry(cart::yaw(at))});
                lap.cancel();
            } else player.warp({at.pos+up*.72f,standUp.rot});
            audio.at(Sound::Drop,at.pos,.3f);
            break;
        }
        case Use::FireAlarm:
            alarm=alarm>0 ? 0 : 6;
            audio.at(Sound::Alarm,at.pos);
            break;
        default:
            if (e.mass>0) pickUp();
            break;
    }
}

} // namespace office
