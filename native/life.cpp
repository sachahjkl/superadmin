#include "life.hpp"

namespace office {
namespace {

constexpr float fallSeconds = 5;
constexpr float greetRange = 4.1f;
constexpr float sleepRange = 18;

float approach(float value, float goal, float step) {
    return value+std::clamp(goal-value,-step,step);
}

float smooth(float value) {
    value = std::clamp(value,0.0f,1.0f);
    return value*value*(3-2*value);
}

V horizontal(V v) { return {v.x,0,v.z}; }

float yawTo(V direction) {
    return std::atan2(-direction.x,-direction.z);
}

bool unobstructed(const Physics &physics, V from, V to, int employee) {
    const V direction = to-from;
    const Hit hit = physics.pick({from,direction},Vector3Length(direction));
    return hit.kind == HitKind::Miss || (hit.kind == HitKind::Person && hit.index == employee);
}

bool chairAvailable(const Floor &floor, int chair) {
    return chair >= 0 && size_t(chair) < floor.objects.size() && size_t(chair) < floor.level.objects.size() &&
           floor.level.objects[chair].use == Use::Seat && floor.physics.present(chair);
}

bool supportsSeat(const Floor &floor, int chair, bool supported) {
    if (!chairAvailable(floor,chair)) return false;
    const Pose home = floor.objects[chair].home;
    const Pose actual = floor.physics.object(chair);
    const V offset = home.local(actual.pos);
    return Vector3LengthSqr(horizontal(offset)) < (supported ? .0529f : .024f) &&
           std::abs(offset.y) < (supported ? .105f : .065f) &&
           Vector3DotProduct(rotate(home.rot,up),rotate(actual.rot,up)) > (supported ? .90f : .96f);
}

void restoreChair(Floor &floor, int index, V eye, int seatIndex) {
    auto &employee = floor.staff[index];
    const int chair = floor.level.stations[index].chair;
    employee.chairHome = false;
    employee.repairChair = chairAvailable(floor,chair);
    if (!employee.repairChair || seatIndex == chair || floor.physics.holding()) return;

    auto &state = floor.objects[chair];
    const Pose home = state.home;
    const V start = floor.physics.object(chair).pos;
    // Include both ends of the path, even when only the tilt needs correction.
    const V path = horizontal(home.pos-start);
    const V player = horizontal(eye-start);
    const float along = std::clamp(Vector3DotProduct(player,path)/std::max(.000001f,Vector3LengthSqr(path)),0.f,1.f);
    if (eye.y >= home.pos.y-.7f && eye.y <= std::max(start.y,home.pos.y)+2.2f &&
        Vector3LengthSqr(player-path*along) < .78f*.78f) return;
    if (!floor.physics.canRestoreChair(chair,index,home)) return;

    floor.physics.moveObject(chair,home);
    state.changed = true;
    floor.chairRestored = true;
    employee.repairChair = false;
    employee.chairHome = true;
}

bool playerClear(V start, V axis, float distance, V player) {
    if (player.y < -.15f || player.y > 2.65f) return true;
    const V atPlayer = horizontal(player)-start;
    const float along = std::clamp(Vector3DotProduct(axis,atPlayer),0.0f,distance);
    const float closest = Vector3LengthSqr(atPlayer-axis*along);
    return closest >= .68f*.68f || along <= 0;
}

bool clearPath(const Floor &floor, const Station &station, const Employee &employee,
               int index, V goal, V player) {
    const V delta = goal-employee.offset;
    const float distance = Vector3Length(delta);
    if (distance < .012f) return true;
    const V axis = delta/distance;
    if (!playerClear(employee.offset,axis,distance,player)) return false;

    // Cast back from the destination to find obstacles before the worker's own collider.
    const V cross = Vector3CrossProduct(axis,up);
    const V reverse = rotate(station.seat.rot,axis*-1);
    for (float height : {.29f,1.03f}) {
        for (float width : {-.22f,0.0f,.22f}) {
            const V end = station.seat.point(goal+axis*.15f+V{0,height,0}+cross*width);
            const Hit hit = floor.physics.pick({end,reverse},distance+.15f);
            if (hit.kind == HitKind::Miss || (hit.kind == HitKind::Person && hit.index == index)) continue;
            if (hit.kind == HitKind::Object && hit.index == station.chair && employee.chairHome &&
                Vector3LengthSqr(horizontal(station.seat.local(hit.point))) < .40f*.40f)
                continue;
            return false;
        }
    }
    return true;
}

void planWalk(const Floor &floor, const Station &station, Employee &employee, int index,
              Duty duty, V player, float distance, double time, uint32_t seed) {
    const bool clearOfSeat = std::abs(employee.offset.x) > .21f;
    const bool greet = duty == Duty::Permission && distance < greetRange &&
                       (employee.seesPlayer || clearOfSeat);
    const bool pace = duty == Duty::Retrying && distance < 10 && employee.timer > .75f;
    employee.goal = employee.offset;
    if (!greet && !pace) {
        if (clearPath(floor,station,employee,index,{},player)) employee.goal = {};
        return;
    }

    float side = clearOfSeat ? std::copysign(1.0f,employee.offset.x)
                            : (std::abs(player.x) > .18f ? -std::copysign(1.0f,player.x) : (seed & 1 ? 1.f : -1.f));
    const float step = .5f+.5f*float(std::sin(time*1.72+double(seed % 19)));
    const V destination{greet ? .72f : Lerp(.52f,.83f,step),0,greet ? .49f : Lerp(.31f,.68f,step)};
    for (int attempt = 0; attempt < (clearOfSeat ? 1 : 2); ++attempt) {
        const V goal{side*destination.x,0,destination.z};
        if (clearPath(floor,station,employee,index,goal,player)) {
            employee.goal = goal;
            break;
        }
        side = -side;
    }
}

void printReceipt(const Station &station, V eye, int index, const Physics &physics,
                  bool delegated, Effects &effects, Audio &audio) {
    const V output = station.seat.point({.737f,.84f,-.623f});
    const float gain = unobstructed(physics,eye,output,index) ? 1.0f : .30f;
    const V towardAisle = rotate(station.seat.rot,{0,.48f,.88f});
    effects.emit(Effect::Paper,output,towardAisle,delegated ? .57f : .43f,
                 delegated ? rgb(0xf4c579) : rgb(0xe4f6db));
    audio.at(Sound::Printer,output,.60f*gain);
    audio.at(delegated ? Sound::Page : Sound::Success,output,.39f*gain);
}

bool delegating(const Person &person) {
    return person.running && (person.activity == "task" || person.activity.starts_with("task: "));
}

bool observe(const Person *person, const Snapshot &state, const Station &station, Employee &employee,
             int index, const Physics &physics, V eye, float distance, Effects &effects, Audio &audio) {
    if (!person || !state.online || person->archived) {
        employee.connected = false;
        employee.signal = 0;
        return false;
    }

    const Duty duty = person->duty;
    const bool changed = !employee.observed || duty != employee.last;
    const bool delegated = delegating(*person);
    if (changed) employee.timer = 0;
    if (changed || employee.epoch != state.epoch) employee.signal = 0;
    if (distance < 12 && employee.connected && employee.epoch == state.epoch) {
        const V monitor = station.seat.point({.20f,1.13f,-.97f});
        if (changed && duty == Duty::Failed) {
            effects.emit(Effect::Smoke,monitor,up,.84f);
            effects.emit(Effect::Paper,station.seat.point({0,.80f,-.45f}),up,.66f,rgb(0xf2aca0));
            const float gain = unobstructed(physics,eye,monitor,index) ? .63f : .19f;
            audio.at(Sound::Error,monitor,gain);
            employee.signal = .85f;
        }
        if (changed && (duty == Duty::Permission || duty == Duty::Question)) {
            const V position = employee.bones[Head].pos;
            audio.at(Sound::Request,position,unobstructed(physics,eye,position,index) ? .48f : .14f);
        }
        if (employee.wasRunning && !person->running && duty == Duty::Standby)
            printReceipt(station,eye,index,physics,false,effects,audio);

        const bool childStarted = !person->parent.empty() && !employee.wasRunning && person->running;
        const Person *parent = childStarted ? state.find(person->parent) : nullptr;
        const bool parentPrinting = parent && parent->desk >= 0 && parent->root == person->root && delegating(*parent);
        if ((delegated && !employee.delegated) || (childStarted && !parentPrinting))
            printReceipt(station,eye,index,physics,true,effects,audio);
    }

    const bool interrupted = duty == Duty::Interrupted && !person->running &&
                             (changed || employee.wasRunning);
    employee.last = duty;
    employee.wasRunning = person->running;
    employee.observed = employee.connected = true;
    employee.delegated = delegated;
    employee.epoch = state.epoch;
    return interrupted;
}

void moveEmployee(Employee &employee, const Station &station, V player, Duty duty,
                  float dt, Audio &audio) {
    const bool leftSeat = Vector3LengthSqr(employee.offset) > .0003f;
    const bool onWayOut = Vector3LengthSqr(employee.goal) > .0003f;
    const bool standing = !employee.chairHome || duty == Duty::Permission || leftSeat || onWayOut ||
                          (duty == Duty::Retrying && employee.timer > .60f);
    employee.stand = approach(employee.stand,standing ? 1.0f : 0.0f,dt*(standing ? 1.53f : 1.29f));

    const V delta = employee.goal-employee.offset;
    const float remaining = Vector3Length(delta);
    if (employee.stand > .89f && remaining > .0001f) {
        const V axis = delta/remaining;
        const float travelled = std::min(remaining,dt*(duty == Duty::Retrying ? .59f : .48f));
        if (playerClear(employee.offset,axis,travelled,player)) {
            employee.offset = travelled == remaining ? employee.goal : employee.offset+axis*travelled;
            employee.walk += travelled;
        }
        if (employee.walk > .41f) {
            employee.walk -= .41f;
            if (employee.seesPlayer) audio.at(Sound::Carpet,station.seat.point(employee.offset),.24f);
        }
    }

    float target = 0;
    if (duty == Duty::Permission && Vector3LengthSqr(employee.offset) > .17f) {
        target = yawTo(horizontal(player)-employee.offset);
    } else if (duty == Duty::Retrying && onWayOut && Vector3LengthSqr(employee.offset) > .19f) {
        target = std::copysign(.94f,-employee.offset.x);
    }
    employee.turn = std::remainder(employee.turn+std::clamp(std::remainder(target-employee.turn,2*PI),
                                                           -dt*2.9f,dt*2.9f),2*PI);
}

void trackPlayer(Employee &employee, const Pose &anchor, Pose eye, Duty duty,
                 double time, float dt, uint32_t seed) {
    const float period = 5.4f+float(seed % 41)*.081f;
    const float interval = float(std::fmod(time+float((seed >> 8) % 97)*.038f,period));
    float gaze = smooth(interval/.42f)*smooth((1.68f-interval)/.45f);
    if (duty == Duty::Permission || duty == Duty::Question) gaze = 1;
    if (!employee.seesPlayer || duty == Duty::Failed || duty == Duty::Interrupted) gaze = 0;
    const V direction = anchor.local(eye.pos);
    float yaw = yawTo(direction);
    if (direction.z > .1f && std::abs(direction.x) < .20f)
        yaw = std::copysign(PI,std::abs(employee.look) > .1f ? employee.look : (seed & 1 ? 1.f : -1.f));
    employee.look = approach(employee.look,std::clamp(yaw,-1.15f,1.15f)*gaze,dt*2.15f);

    const V headToPlayer = eye.pos-employee.bones[Head].pos;
    const float pitch = std::atan2(headToPlayer.y,Vector3Length(horizontal(headToPlayer)));
    employee.lookUp = approach(employee.lookUp,std::clamp(pitch,-.23f,.33f)*gaze,dt*1.30f);
}

void poseEmployee(Floor &floor, Employee &employee, int index, const Person &person, Pose anchor, double time) {
    employee.bones = animate(person,anchor,time,smooth(employee.stand),employee.look,employee.flinch);
    Pose &head = employee.bones[Head];
    const V neck{0,-employee.sizes[Head].y*.42f,0};
    const V pivot = head.point(neck);
    head.rot = compose(head.rot,rx(employee.lookUp));
    head.pos = pivot-rotate(head.rot,neck);
    floor.physics.staff(index,employee.bones,employee.sizes);
}

void updateGroup(Floor &floor,DeskGroup &group,const Snapshot &state,Pose eye,double time,float dt,
                 int heldPerson,int seatIndex,Effects &effects,Audio &audio,Person &offline) {
    group.sleep = 1;
    const auto end = std::min(group.end,floor.staff.size());
    for (size_t i = group.first; i < end; ++i) {
        const int index = int(i);
        const Station &station = floor.level.stations[i];
        Employee &employee = floor.staff[i];
        employee.damage.update(dt);
        employee.timer = std::min(240.f,employee.timer+group.elapsed);
        employee.probe -= group.elapsed;
        const V player = station.seat.local(eye.pos);
        const float distance = Vector3Length(player-V{0,1.35f,0});
        const Person *person = state.find(station.id);
        const bool interrupt = observe(person,state,station,employee,index,floor.physics,eye.pos,distance,effects,audio);
        const Duty duty = employee.connected ? person->duty : Duty::Standby;
        if (!employee.connected) {
            offline.id = station.id;
            person = &offline;
        }
        employee.timer = std::min(240.0f,employee.timer+dt);
        employee.flinch = approach(employee.flinch,0,dt*2.55f);
        if (employee.signal > 0) {
            employee.signal = std::max(0.0f,employee.signal-dt);
            if (employee.signal == 0 && distance < 12)
                effects.emit(Effect::Smoke,station.seat.point({.20f,1.16f,-.97f}),up,.56f);
        }

        if (!employee.initialized) poseEmployee(floor,employee,index,*person,station.seat,time);
        if (interrupt && !employee.wasFallen && !floor.physics.fallen(index)) {
            const V impulse = rotate(station.seat.rot,{(stableHash(station.id) & 1) ? 3.8f : -3.8f,.42f,6.6f});
            floor.physics.topple(index,Chest,impulse);
        }
        if (floor.physics.fallen(index)) {
            group.sleep = 0;
            if (!employee.wasFallen && employee.down <= 0) employee.down = fallSeconds;
            employee.wasFallen = true;
            employee.initialized = true;
            employee.resting = false;
            employee.down = employee.down <= dt+.0001f ? 0.0f : employee.down-dt;
            employee.bones = floor.physics.pose(index);
            const bool interrupted = employee.last == Duty::Interrupted && !employee.wasRunning;
            if (employee.down > 0 || heldPerson == index || interrupted) continue;
            recoverEmployee(floor,index,eye.pos,seatIndex);
        } else if (employee.repairChair && employee.probe <= dt) {
            restoreChair(floor,index,eye.pos,seatIndex);
        }

        const uint32_t seed = stableHash(station.id);
        const bool distantIdle = distance > sleepRange && duty == Duty::Standby && !person->running;
        employee.probe -= dt;
        if (employee.probe <= 0) {
            employee.probe = (distantIdle ? .39f : .105f)+float(seed & 7)*.006f;
            employee.chairHome = !employee.repairChair && station.chair != seatIndex &&
                                 supportsSeat(floor,station.chair,employee.chairHome);
            employee.seesPlayer = distance < greetRange &&
                unobstructed(floor.physics,eye.pos,employee.bones[Head].pos,index);
            planWalk(floor,station,employee,index,duty,player,distance,time,seed);
        }
        const bool settled = employee.stand == (employee.chairHome ? 0.0f : 1.0f) &&
                             Vector3LengthSqr(employee.offset) == 0 && employee.flinch == 0;
        const bool rest = distantIdle && settled &&
                          (!employee.damage.active() || employee.damage.age >= RobotDamage::duration);
        if (rest && employee.resting) {
            group.sleep = std::min(group.sleep,employee.probe);
            continue;
        }
        group.sleep = 0;
        employee.resting = rest;

        moveEmployee(employee,station,player,duty,dt,audio);
        const Pose anchor = station.seat.at(employee.offset,ry(employee.turn));
        trackPlayer(employee,anchor,eye,duty,time,dt,seed);
        poseEmployee(floor,employee,index,*person,anchor,time);
        employee.initialized = true;
    }
}

} // namespace

bool recoverEmployee(Floor &floor,int index,V eye,int seatIndex) {
    if (index < 0 || size_t(index) >= floor.level.stations.size() || size_t(index) >= floor.staff.size() ||
        !floor.physics.fallen(index)) return false;
    auto &employee = floor.staff[index];
    floor.physics.recover(index);
    employee.bones = floor.physics.pose(index);
    employee.damage.clear();
    employee.wasFallen = employee.resting = false;
    employee.down = employee.flinch = employee.probe = 0;
    restoreChair(floor,index,eye,seatIndex);
    return true;
}

void Floor::indexDesks() {
    deskGroups.clear();
    const auto &stations = level.stations;
    stationIndex.clear();
    stationIndex.reserve(stations.size());
    for (size_t i = 0; i < stations.size(); ++i) {
        const auto &desk = stations[i];
        stationIndex.emplace(desk.id,i);
        if (desk.chair >= 0 && size_t(desk.chair) < level.objects.size())
            level.objects[desk.chair].person = desk.id;
        const V seat = desk.seat.pos;
        if (i%8 == 0) deskGroups.push_back({i,i,seat,seat});
        auto &group = deskGroups.back();
        group.end = i+1;
        group.low = Vector3Min(group.low,seat);
        group.high = Vector3Max(group.high,seat);
    }
}

void updateStaff(Floor &floor,const Snapshot &state,Pose eye,double time,float dt,int heldPerson,
                 Effects &effects,Audio &audio,int seatIndex) {
    Person offline;
    const auto falls = floor.physics.fallCount();
    const bool changed = state.revision != floor.staffRevision || state.epoch != floor.staffEpoch ||
                         state.online != floor.staffOnline || falls != floor.staffFalls;
    floor.staffRevision = state.revision;
    floor.staffEpoch = state.epoch;
    floor.staffOnline = state.online;
    floor.staffFalls = falls;
    for (auto &group : floor.deskGroups) {
        if (!changed && group.elapsed+dt < group.sleep && !group.near(eye.pos,sleepRange+.01f)) {
            group.elapsed += dt;
            continue;
        }
        updateGroup(floor,group,state,eye,time,dt,heldPerson,seatIndex,effects,audio,offline);
        group.elapsed = 0;
    }
}

} // namespace office
