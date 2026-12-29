#include "life.hpp"

namespace office {
namespace {

constexpr float fallSeconds = 5;
constexpr float greetRange = 4.1f;
constexpr float sleepRange = 18;
constexpr size_t desksPerGroup = 8;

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

bool supportsSeat(const Floor &floor, int chair, bool supported, float &travel) {
    if (!chairAvailable(floor,chair)) return false;
    const Pose home = floor.objects[chair].home;
    const Pose actual = floor.physics.object(chair);
    // A player can move the chair during a walk and later put it back.
    if (travel > 0 && Vector3DistanceSqr(actual.pos,home.point({0,0,travel})) > .0009f)
        travel = 0;
    const V offset = home.local(actual.pos)-V{0,0,travel};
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
    if (employee.recovery && employee.bones[Hips].pos.y<home.pos.y) {
        // Wait until a body on the floor has cleared the wheels and seat.
        for (auto part : {Hips,Chest,Head}) {
            const V delta=employee.bones[part].pos-home.pos;
            if (delta.y<.60f && Vector3LengthSqr(horizontal(delta))<.55f*.55f) return;
        }
    }
    // Include both ends of the path, even when only the tilt needs correction.
    const V path = horizontal(home.pos-start);
    const V player = horizontal(eye-start);
    const float along = std::clamp(Vector3DotProduct(player,path)/std::max(.000001f,Vector3LengthSqr(path)),0.f,1.f);
    if (eye.y >= home.pos.y-.7f && eye.y <= std::max(start.y,home.pos.y)+2.2f &&
        Vector3LengthSqr(player-path*along) < .78f*.78f) return;
    if (!floor.physics.slideChair(chair,index,home)) return;
    floor.level.objects[chair].bounds.pose = home;
    employee.chairOffset = 0;
    state.changed = true;
    floor.chairRestored = true;
    employee.repairChair = false;
    employee.chairHome = true;
}

bool clearPath(const Floor &floor, const Station &station, const Employee &employee,
               int index, V goal, V player) {
    if (Vector3DistanceSqr(goal,employee.offset) < .012f*.012f) return true;
    if (!clearOfPlayer(employee.offset,goal,player)) return false;

    const bool approachSeat = employee.chairHome && (employee.route!=WalkPhase::Back ||
                              (employee.offset.z<.27f && std::abs(employee.offset.x)<.68f));
    return floor.physics.passage(index,station.seat.point(employee.offset),station.seat.point(goal),
                                 1.81f,.25f,approachSeat ? station.chair : -1);
}

bool canStroll(Duty duty) {
    return duty == Duty::Working || duty == Duty::Standby || duty == Duty::Testing;
}

void stroll(const Floor &floor, const Station &station, Employee &e, int index, V player,
            bool available, uint32_t seed) {
    using Phase = WalkPhase;
    e.goal = e.offset;
    auto headFor = [&](V goal) {
        if (!clearPath(floor,station,e,index,goal,player)) return false;
        e.goal = goal;
        return true;
    };
    if (e.route == Phase::Desk) {
        e.breakIn = 34.f+float(seed%24);
        e.side = seed&1 ? .79f : -.79f;
        if (!headFor({e.side,0,.12f})) {
            e.side = -e.side;
            if (!headFor({e.side,0,.12f})) {
                e.breakIn = 6;
                return;
            }
        }
        e.route = Phase::Leave;
        e.greeted = false;
        return;
    }

    const V corner{e.side,0,.12f};
    const V end{e.side,0,1.8f+.1f*float(seed%4)};
    if (!available) {
        if (e.route == Phase::Leave) e.route = Phase::Sit;
        if (e.route == Phase::Aisle || e.route == Phase::Pause) e.route = Phase::Back;
    }
    if (available && !e.greeted && e.seesPlayer && Vector3LengthSqr(e.offset) > .52f &&
        Vector3LengthSqr(horizontal(player)-e.offset) < 1.65f*1.65f) {
        e.greeting = 2.4f;
        e.greeted = true;
    }
    if (available && e.greeting > 0) return;

    if (e.route == Phase::Leave) {
        if (Vector3DistanceSqr(e.offset,corner) < .0001f) e.route = Phase::Aisle;
        else if (!headFor(corner)) e.route = Phase::Sit;
    }
    if (e.route == Phase::Aisle) {
        if (Vector3DistanceSqr(e.offset,end) < .0001f) {
            e.route = Phase::Pause;
            e.pause = 1.6f;
        } else if (!headFor(end)) e.route = Phase::Back;
    }
    if (e.route == Phase::Pause && e.pause <= 0) e.route = Phase::Back;
    if (e.route == Phase::Back) {
        if (Vector3DistanceSqr(e.offset,corner) < .0001f) e.route = Phase::Sit;
        else if (!headFor(corner)) {
            if (!headFor({-e.side,0,.12f})) {
                if (!e.detour) e.detour.emplace();
                const auto next=e.detour->next(floor.physics,index,station.seat.point(e.offset),
                    station.seat.point(corner),station.seat.point(player),1.81f,.25f);
                if (next) {
                    e.goal=horizontal(station.seat.local(*next));
                    return;
                }
                if (e.detour->searching()) {
                    e.probe=0;
                    return;
                }
                e.probe=.45f;
            }
            e.side=-e.side;
        }
        e.detour.reset();
    }
    if (e.route == Phase::Sit) {
        if (Vector3LengthSqr(e.offset) == 0) e.route = Phase::Desk;
        else headFor({});
    }
}

void planWalk(const Floor &floor, const Station &station, Employee &employee, int index,
              Duty duty, V player, float distance, double time, uint32_t seed) {
    const bool available = employee.connected && canStroll(duty) && distance < 13 && employee.chairHome;
    if (employee.route != WalkPhase::Desk ||
        (available && employee.breakIn <= 0 && employee.stand == 0 && employee.greeting == 0)) {
        stroll(floor,station,employee,index,player,available,seed);
        return;
    }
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

void beginGesture(Employee &employee) {
    employee.gesture=0;
    for (int i=Chest;i<=RForearm;++i) employee.previousGesture[i-Chest]=employee.bones[i].rot;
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
    if (changed) {
        employee.timer = 0;
        employee.probe = 0;
        if (employee.initialized && !employee.wasFallen && !employee.recovery) beginGesture(employee);
    }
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

void rollChair(Floor &floor, int index, V player, int seatIndex, float before, bool probe) {
    auto &employee = floor.staff[index];
    const float target = chairTravel(employee.stand);
    if (!employee.chairHome || target == employee.chairOffset ||
        (before > employee.stand && target > employee.chairOffset)) return;
    if (!probe && std::abs(target-employee.chairOffset)>.012f) return;
    const int chair = floor.level.stations[index].chair;
    if (seatIndex == chair || !chairAvailable(floor,chair) || floor.level.objects[chair].mass <= 0) return;
    const Pose home = floor.objects[chair].home;
    const Pose actual = floor.physics.object(chair);
    if (Vector3DistanceSqr(actual.pos,home.point({0,0,employee.chairOffset})) > .0009f ||
        std::abs(Vector4DotProduct(actual.rot,home.rot)) < .998f) return;
    const float next = approach(employee.chairOffset,target,.012f);
    if (player.y < 2.65f && Vector3LengthSqr(horizontal(player)-V{0,0,next}) < .68f*.68f) return;
    const Pose pose = home.at({0,0,next});
    if (!floor.physics.slideChair(chair,index,pose)) return;
    employee.chairOffset = next;
    if (next != target) employee.probe = 0;
    floor.level.objects[chair].bounds.pose = pose;
}

void moveEmployee(Employee &employee, const Station &station, V player, Duty duty,
                  float dt, Audio &audio) {
    const bool leftSeat = Vector3LengthSqr(employee.offset) > .0003f;
    const bool onWayOut = Vector3LengthSqr(employee.goal) > .0003f;
    const bool standing = !employee.chairHome || duty == Duty::Permission || leftSeat || onWayOut ||
                          (duty == Duty::Retrying && employee.timer > .60f);
    const bool aligned = std::abs(employee.turn) < .05f;
    employee.stand = approach(employee.stand,standing || !aligned ? 1.f : 0.f,dt*(standing ? .98f : .91f));

    const V delta = employee.goal-employee.offset;
    const float remaining = Vector3Length(delta);
    const bool touring = employee.route != WalkPhase::Desk;
    const bool greeting = canStroll(duty) && employee.greeting > 0 && employee.seesPlayer;
    float target = 0;
    if ((greeting && leftSeat) || (duty == Duty::Permission && !touring && Vector3LengthSqr(employee.offset) > .17f))
        target = yawTo(horizontal(player)-employee.offset);
    else if (touring && remaining > .0001f) target = yawTo(delta);
    else if (employee.route == WalkPhase::Pause) target = std::copysign(1.45f,employee.side);
    else if (touring && leftSeat) target = employee.turn;
    else if (duty == Duty::Retrying && onWayOut && Vector3LengthSqr(employee.offset) > .19f)
        target = std::copysign(.94f,-employee.offset.x);
    if (employee.stand < 1) target = 0;
    const float angle = std::remainder(target-employee.turn,2*PI);
    employee.turn = std::remainder(employee.turn+std::clamp(angle,-dt*4.f,dt*4.f),2*PI);
    bool moving = false;
    if (employee.stand == 1 && remaining > .0001f && (!touring || std::abs(angle)<.55f)) {
        const V axis = delta/remaining;
        const float travelled = std::min(remaining,dt*(touring ? 1.04f : .88f));
        if (clearOfPlayer(employee.offset,employee.offset+axis*travelled,player)) {
            employee.offset = travelled == remaining ? employee.goal : employee.offset+axis*travelled;
            moving = true;
            const float next = employee.walk+travelled;
            if (employee.seesPlayer && int(next/.41f) != int(employee.walk/.41f))
                audio.at(Sound::Carpet,station.seat.point(employee.offset),.24f);
            employee.walk = std::fmod(next,.82f);
        }
    }

    employee.stride = approach(employee.stride,moving ? 1.f : 0.f,dt*7);
}

void trackPlayer(Employee &employee, const Pose &anchor, Pose eye, Duty duty,
                 double time, float dt, uint32_t seed) {
    const float period = 5.4f+float(seed % 41)*.081f;
    const float interval = float(std::fmod(time+float((seed >> 8) % 97)*.038f,period));
    float gaze = smooth(interval/.42f)*smooth((1.68f-interval)/.45f);
    if (duty == Duty::Permission || duty == Duty::Question || employee.greeting > 0) gaze = 1;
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

void blendGesture(Employee &employee) {
    auto &bones = employee.bones;
    const Pose chest = bones[Chest];
    const float weight = smooth(employee.gesture);
    auto blend = [&](Bone bone, V pivot, V local) {
        auto &pose = bones[bone];
        pose.rot = QuaternionSlerp(employee.previousGesture[bone-Chest],pose.rot,weight);
        pose.pos = pivot-rotate(pose.rot,local);
    };
    const V waist{0,-employee.sizes[Chest].y*.468f,0};
    blend(Chest,chest.point(waist),waist);
    const V neck{0,-employee.sizes[Head].y*.42f,0};
    blend(Head,bones[Chest].point(chest.local(bones[Head].point(neck))),neck);
    for (Bone arm : {LArm,RArm}) {
        const Bone lower = Bone(arm+1);
        const V half = up*(employee.sizes[arm].y*.5f);
        const V shoulder = chest.local(bones[arm].point(half));
        blend(arm,bones[Chest].point(shoulder),half);
        blend(lower,bones[arm].point(half*-1),up*(employee.sizes[lower].y*.5f));
    }
}

void poseEmployee(Floor &floor, Employee &employee, int index, const Person &person, Pose anchor, double time) {
    employee.bones = animate(person,anchor,time,employee.stand,employee.look,employee.flinch,
                             employee.walk,employee.stride);
    Pose &head = employee.bones[Head];
    const V neck{0,-employee.sizes[Head].y*.42f,0};
    const V pivot = head.point(neck);
    head.rot = compose(head.rot,rx(employee.lookUp));
    head.pos = pivot-rotate(head.rot,neck);
    if (employee.gesture < 1) blendGesture(employee);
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
        const float distance = Vector3Length(player-employee.offset-V{0,1.35f,0});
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
            employee.balance.reset();
            employee.recovery.reset();
            employee.detour.reset();
            if (!employee.wasFallen && employee.down <= 0) employee.down = fallSeconds;
            employee.wasFallen = true;
            employee.initialized = true;
            employee.resting = false;
            employee.down = employee.down <= dt+.0001f ? 0.0f : employee.down-dt;
            employee.bones = floor.physics.pose(index);
            const bool interrupted = employee.last == Duty::Interrupted && !employee.wasRunning;
            if (employee.down > 0 || heldPerson == index || interrupted) continue;
            if (!recoverEmployee(floor,index,eye.pos,seatIndex)) {
                employee.down=.18f;
                continue;
            }
        } else if (employee.repairChair && employee.probe <= dt) {
            restoreChair(floor,index,eye.pos,seatIndex);
        }

        if (employee.recovery) {
            group.sleep=0;
            employee.probe-=dt;
            if (employee.probe<=0) employee.probe=.10f;
            if (employee.route==WalkPhase::Desk) {
                const float before=employee.stand;
                employee.stand=smooth((employee.recovery->progress-.16f)/.66f);
                rollChair(floor,index,player,seatIndex,before,true);
            }
            const auto anchor=station.seat.at(employee.offset,ry(employee.turn));
            const auto upright=standingPose(*person,anchor,time);
            advanceRecovery(floor,index,upright,dt,audio);
            if (!employee.recovery) {
                employee.stand=1;
                employee.probe=0;
                beginGesture(employee);
            }
            continue;
        }

        if (employee.balance) {
            group.sleep = 0;
            auto &balance = *employee.balance;
            const Pose anchor = station.seat.at(employee.offset,ry(employee.turn));
            balance.advance(floor.physics,index,eye.pos,anchor,employee.stand,employee.sizes,employee.bones,dt);
            floor.physics.staff(index,employee.bones,employee.sizes);
            if (balance.release == 0) {
                // Spread the remaining momentum across the trunk instead of snapping the neck.
                floor.physics.topple(index,Chest,balance.impulse*.26f);
                floor.physics.topple(index,Hips,balance.impulse*.12f);
                employee.down = fallSeconds;
                employee.balance.reset();
            } else if (balance.settled()) {
                employee.balance.reset();
                employee.probe = 0;
                beginGesture(employee);
            }
            continue;
        }

        const uint32_t seed = stableHash(station.id);
        const bool distantIdle = distance > sleepRange && duty == Duty::Standby && !person->running;
        if (employee.breakIn < 0) employee.breakIn = 5.f+float(seed%180)*.1f;
        if (distance < 13 && employee.connected && canStroll(duty) && employee.route == WalkPhase::Desk)
            employee.breakIn = std::max(0.f,employee.breakIn-dt);
        employee.pause = std::max(0.f,employee.pause-dt);
        employee.greeting = std::max(0.f,employee.greeting-dt);
        employee.probe -= dt;
        const bool probe = employee.probe <= 0;
        if (probe) {
            employee.probe = (distantIdle ? .39f : .105f)+float(seed & 7)*.006f;
            employee.chairHome = !employee.repairChair && station.chair != seatIndex &&
                                 supportsSeat(floor,station.chair,employee.chairHome,employee.chairOffset);
            employee.seesPlayer = distance < greetRange &&
                unobstructed(floor.physics,eye.pos,employee.bones[Head].pos,index);
            planWalk(floor,station,employee,index,duty,player,distance,time,seed);
        }
        const bool settled = employee.stand == (employee.chairHome ? 0.0f : 1.0f) &&
                             Vector3LengthSqr(employee.offset) == 0 && employee.flinch == 0;
        const bool rest = distantIdle && settled && employee.gesture==1 && !employee.damage.sparking();
        if (rest && employee.resting) {
            group.sleep = std::min(group.sleep,employee.probe);
            continue;
        }
        group.sleep = 0;
        employee.resting = rest;

        const float before = employee.stand;
        const float roll = employee.chairOffset;
        moveEmployee(employee,station,player,duty,dt,audio);
        rollChair(floor,index,player,seatIndex,before,probe);
        if (distance < 7 && (roll < .06f) != (employee.chairOffset < .06f))
            audio.at(Sound::Scrape,station.seat.pos,.53f);
        if (employee.chairHome && employee.stand < before && employee.chairOffset > chairTravel(employee.stand)+.012f)
            employee.stand = before;
        employee.gesture = approach(employee.gesture,1,dt*3.2f);
        const Pose anchor = station.seat.at(employee.offset,ry(employee.turn));
        trackPlayer(employee,anchor,eye,duty,time,dt,seed);
        const Pose left = employee.bones[LForearm], right = employee.bones[RForearm];
        poseEmployee(floor,employee,index,*person,anchor,time);
        if (distance < 4.5f) {
            for (Bone hand : {LForearm,RForearm}) {
                const Pose &previous = hand==LForearm ? left : right;
                if (auto point = employee.keyPress(hand,previous,station.seat.pos.y))
                    audio.at(Sound::Key,*point,employee.seesPlayer ? .42f : .23f);
            }
        }
        employee.initialized = true;
    }
}

} // namespace

bool brace(Floor &floor,int index,Bone bone,V impulse) {
    if (index < 0 || size_t(index) >= floor.level.stations.size() || size_t(index) >= floor.staff.size() ||
        index == floor.grumbo.index || bone < Hips || bone >= BoneCount || floor.physics.fallen(index)) return false;
    auto &employee = floor.staff[index];
    if (!employee.initialized || employee.wasFallen || employee.recovery) return false;
    if (!employee.balance) {
        employee.balance = std::make_unique<Balance>();
        employee.balance->start = employee.bones;
        // Hide papers until the hands have returned to the current duty.
        employee.gesture = 0;
    }
    employee.balance->hit(bone,impulse);
    employee.resting = false;
    const size_t group = index/desksPerGroup;
    if (group < floor.deskGroups.size()) floor.deskGroups[group].sleep = 0;
    return true;
}

bool recoverEmployee(Floor &floor,int index,V eye,int seatIndex) {
    if (index < 0 || size_t(index) >= floor.level.stations.size() || size_t(index) >= floor.staff.size() ||
        !floor.physics.fallen(index) || floor.physics.onCart(index)) return false;
    auto &employee = floor.staff[index];
    const auto anchor=startRecovery(floor,index,eye,seatIndex);
    if (!anchor) return false;
    employee.balance.reset();
    const Pose seat=floor.level.stations[index].seat;
    employee.goal=employee.offset=horizontal(seat.local(anchor->pos));
    employee.turn=yawTo(rotate(compose(QuaternionInvert(seat.rot),anchor->rot),front));
    employee.look=employee.lookUp=0;
    employee.greeting=employee.stride=employee.walk=employee.pause=0;
    employee.gesture=1;
    employee.breakIn = 15;
    const bool desk=Vector3LengthSqr(employee.offset)<.0003f;
    employee.stand=desk ? 0.f : 1.f;
    employee.route=desk ? WalkPhase::Desk : WalkPhase::Back;
    employee.side=std::copysign(.79f,employee.offset.x);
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
        if (i%desksPerGroup == 0) deskGroups.push_back({i,i,seat,seat});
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
