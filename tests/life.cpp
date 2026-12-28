#include "life.hpp"

#include <cassert>

namespace {

using namespace office;

constexpr float dt = 1.0f/120.0f;
constexpr Pose defaultEye{{0,1.62f,2.25f}};

struct Fixture {
    Floor floor;
    Snapshot state;
    Effects effects;
    Audio audio{false};
    Pose eye = defaultEye;
    double time = 0;
    int chair = -1;

    explicit Fixture(bool blocked = false, bool screen = false) {
        state.online = true;
        state.epoch = 1;
        state.people.emplace_back();
        person().id = "test-staff";
        state.byId.emplace(person().id,0);
        floor.level.solids.push_back({{{0,-.10f,0}},{50,.20f,50}});
        if (blocked) {
            floor.level.solids.push_back({{{-.51f,.82f,.40f}},{.12f,1.64f,.95f}});
            floor.level.solids.push_back({{{.51f,.82f,.40f}},{.12f,1.64f,.95f}});
        }
        if (screen) floor.level.solids.push_back({{{0,1.10f,1.04f}},{2.4f,2.2f,.12f}});
        Entity taskChair;
        taskChair.key = "chair";
        taskChair.bounds = {{{0,.532f,.036f}},{.70f,1.064f,.60f}};
        taskChair.use = Use::Seat;
        taskChair.parts.box({0,-.073f,-.045f},{.50f,.062f,.48f},GRAY);
        taskChair.parts.box({0,.294f,.224f},{.45f,.40f,.08f},GRAY);
        taskChair.parts.box({0,-.46f,0},{.40f,.14f,.38f},GRAY);
        chair = floor.level.add(std::move(taskChair));
        floor.objects.emplace_back().home = floor.level.objects[chair].bounds.pose;
        floor.level.stations.push_back({person().id,{},chair,defaultEye});
        floor.indexDesks();
        employee().sizes = makeStaff(person()).sizes;
        assert(floor.station(floor.level.objects[chair].person)==&floor.level.stations.front());
        assert(floor.station("unknown")==nullptr);
        floor.physics.reset(floor.level);
    }

    Person &person() { return state.people.front(); }
    Employee &employee() {
        if (floor.staff.empty()) floor.staff.emplace_back();
        return floor.staff.front();
    }

    void simulate(int ticks, int held = -1) {
        for (int i = 0; i < ticks; ++i) {
            advance(held);
            floor.physics.step(dt);
            effects.update(dt);
        }
    }

    void advance(int held = -1, int seatIndex = -1) {
        time += dt;
        updateStaff(floor,state,eye,time,dt,held,effects,audio,seatIndex);
    }

    void duty(Duty value, bool running = false) {
        person().duty = value;
        person().running = running;
        if (!running) person().activity.clear();
    }
};

void proximityAndMovement() {
    Fixture fixture;
    fixture.advance();
    assert(fixture.employee().stand == 0);
    const V seated = fixture.employee().bones[Hips].pos;
    fixture.duty(Duty::Question,true);
    fixture.simulate(45);
    assert(fixture.employee().stand == 0);
    const auto &asked = fixture.employee().bones;
    assert(asked[RForearm].pos.y > asked[LForearm].pos.y+.20f);

    fixture.duty(Duty::Permission,true);
    fixture.advance();
    assert(fixture.employee().stand > 0 && fixture.employee().stand < .05f);
    fixture.simulate(310);
    assert(fixture.employee().stand == 1);
    assert(std::abs(fixture.employee().offset.x) > .55f);
    assert(fixture.employee().offset.z > .30f);
    assert(fixture.employee().bones[Hips].pos.y > seated.y+.20f);
    const V face = rotate(fixture.employee().bones[Head].rot,front);
    const V toPlayer = Vector3Normalize(fixture.eye.pos-fixture.employee().bones[Head].pos);
    assert(Vector3DotProduct(face,toPlayer) > .68f);

    fixture.duty(Duty::Working,true);
    fixture.simulate(320);
    assert(Vector3Length(fixture.employee().offset) < .024f);
    assert(fixture.employee().stand == 0);

    fixture.duty(Duty::Retrying,true);
    fixture.simulate(360);
    assert(fixture.employee().stand == 1);
    const V pace = fixture.employee().offset;
    fixture.simulate(100);
    assert(Vector3Length(pace-fixture.employee().offset) > .05f);
    assert(Vector3Length(fixture.employee().offset) < 1.12f);
}

void occlusionAndChair() {
    Fixture blocked(true);
    blocked.advance();
    blocked.duty(Duty::Permission,true);
    blocked.simulate(360);
    assert(blocked.employee().stand == 1);
    assert(Vector3Length(blocked.employee().offset) < .15f);

    Fixture hidden(false,true);
    hidden.advance();
    hidden.duty(Duty::Permission,true);
    hidden.simulate(300);
    assert(!hidden.employee().seesPlayer);
    assert(hidden.employee().look == 0);
    assert(Vector3Length(hidden.employee().offset) < .15f);

    Fixture close;
    close.eye.pos = {.39f,1.62f,.35f};
    close.advance();
    close.duty(Duty::Permission,true);
    close.simulate(300);
    assert(close.employee().offset.x <= 0);
    if (Vector3Length(close.employee().offset) > .1f)
        assert(Vector3Distance(close.employee().offset,{.39f,0,.35f}) >= .64f);

    Fixture fixture;
    fixture.advance();
    fixture.floor.physics.moveObject(fixture.chair,{{1.1f,.532f,.036f}});
    fixture.simulate(160);
    assert(fixture.employee().stand == 1);
    assert(!fixture.employee().chairHome);
    fixture.floor.physics.moveObject(fixture.chair,fixture.floor.level.objects[fixture.chair].bounds.pose);
    fixture.simulate(160);
    assert(fixture.employee().chairHome && fixture.employee().stand == 0);
    fixture.floor.physics.removeObject(fixture.chair);
    fixture.simulate(160);
    assert(fixture.employee().stand == 1);
}

void periodicAttention() {
    Fixture fixture;
    fixture.eye.pos = {1.2f,1.76f,-.15f};
    bool looked = false, returned = false;
    for (int tick = 0; tick < 1050; ++tick) {
        fixture.simulate(1);
        if (fixture.employee().look < -.28f && fixture.employee().lookUp > .08f) looked = true;
        if (looked && std::abs(fixture.employee().look) < .02f) returned = true;
    }
    assert(looked && returned);
}

void statusCues() {
    Fixture fixture;
    fixture.duty(Duty::Working,true);
    fixture.advance();
    assert(fixture.effects.count() == 0);
    fixture.duty(Duty::Standby);
    fixture.advance();
    assert(fixture.effects.count() == 8);
    fixture.advance();
    assert(fixture.effects.count() == 8);

    fixture.effects.reset();
    fixture.duty(Duty::Working,true);
    fixture.person().activity = "task: review client";
    fixture.advance();
    assert(fixture.effects.count() == 8);
    fixture.advance();
    assert(fixture.effects.count() == 8);

    fixture.effects.reset();
    fixture.duty(Duty::Failed);
    fixture.advance();
    assert(fixture.effects.count() >= 17);
    const auto count = fixture.effects.count();
    fixture.advance();
    assert(fixture.effects.count() == count);
    fixture.simulate(460);
    assert(fixture.effects.count() == 0);

    fixture.duty(Duty::Working,true);
    fixture.advance();
    fixture.state.online = false;
    fixture.duty(Duty::Standby);
    fixture.advance();
    assert(fixture.effects.count() == 0);
    fixture.state.online = true;
    fixture.state.epoch++;
    fixture.advance();
    assert(fixture.effects.count() == 0);

    fixture.person().parent = "test-supervisor";
    fixture.person().activity.clear();
    fixture.duty(Duty::Working,true);
    fixture.advance();
    assert(fixture.effects.count() == 8);
}

void fallsAndRecovery() {
    Fixture fixture;
    fixture.advance();
    fixture.employee().flinch = 1;
    fixture.advance();
    assert(fixture.employee().flinch > .90f && fixture.employee().flinch < 1);
    fixture.simulate(60);
    assert(fixture.employee().flinch == 0);

    fixture.floor.physics.topple(0,Chest,{0,0,9});
    auto &damage = fixture.employee().damage;
    damage.hit(Chest,fixture.employee().bones,fixture.employee().bones[Chest].pos,front);
    fixture.simulate(120);
    const auto actual = fixture.floor.physics.pose(0);
    damage.hit(Head,actual,actual[Head].pos,up);
    fixture.advance();
    assert(Vector3Distance(actual[Head].pos,fixture.employee().bones[Head].pos) < 1e-5f);
    assert(fixture.employee().down > 3 && fixture.employee().down < 5);
    const V chest = fixture.floor.physics.pose(0)[Chest].pos;
    assert(fixture.floor.physics.grab({HitKind::Person,0,Chest,chest}));
    fixture.simulate(560,0);
    assert(fixture.employee().down == 0 && fixture.floor.physics.fallen(0));
    assert(damage.openings().size() == 2 && !damage.sparking());
    fixture.floor.physics.release({});
    fixture.advance();
    assert(!fixture.floor.physics.fallen(0) && !damage.active());

    fixture.duty(Duty::Working,true);
    fixture.advance();
    fixture.duty(Duty::Interrupted);
    fixture.advance();
    assert(fixture.floor.physics.fallen(0));
    fixture.simulate(640);
    assert(fixture.employee().down == 0 && fixture.floor.physics.fallen(0));
    fixture.state.online = false;
    fixture.simulate(40);
    assert(fixture.floor.physics.fallen(0));
    fixture.state.online = true;
    assert(recoverEmployee(fixture.floor,0,fixture.eye.pos,-1));
    fixture.simulate(100);
    assert(!fixture.floor.physics.fallen(0));

    fixture.duty(Duty::Working,true);
    fixture.advance();
    fixture.duty(Duty::Interrupted);
    fixture.simulate(640);
    assert(fixture.floor.physics.fallen(0));
    fixture.duty(Duty::Working,true);
    fixture.advance();
    assert(!fixture.floor.physics.fallen(0));
}

void fieldRepairs() {
    Fixture fixture;
    auto &floor = fixture.floor;
    auto &physics = floor.physics;
    auto &employee = fixture.employee();
    const int chair = fixture.chair;
    const Pose home = floor.objects[chair].home;
    const Pose away{{2,.65f,.036f},rz(1.3f)};
    auto &task = floor.level.objects[chair];
    task.mass = 8.6f;
    Entity visitor = task;
    visitor.key = "visitor";
    visitor.bounds.pose = {{-1,.532f,0}};
    const int other = floor.level.add(visitor);
    floor.objects.emplace_back().home = visitor.bounds.pose;
    physics.reset(floor.level);
    physics.moveObject(chair,away);
    floor.level.objects[chair].bounds.pose = away;
    fixture.advance();
    assert(!employee.chairHome);
    assert(!recoverEmployee(floor,-1,fixture.eye.pos,-1));
    assert(!recoverEmployee(floor,0,fixture.eye.pos,-1));
    assert(!recoverEmployee(floor,1,fixture.eye.pos,-1));

    physics.topple(0,Chest,{0,0,4});
    employee.damage.hit(Chest,employee.bones,employee.bones[Chest].pos,front);
    fixture.advance();
    assert(employee.damage.active() && employee.damage.openings().front().age == dt);
    employee.damage.hit(Chest,employee.bones,employee.bones[Chest].point(up*.12f),front);
    assert(employee.damage.openings().size() == 2);
    physics.push({HitKind::Object,chair,Chest,away.point({.2f,.4f,0})},{0,32,12});
    assert(recoverEmployee(floor,0,fixture.eye.pos,-1));
    assert(!physics.fallen(0) && !employee.damage.active() && employee.down == 0);
    assert(employee.chairHome && !employee.repairChair);
    assert(Vector3Distance(physics.object(chair).pos,home.pos) < .001f);
    assert(QuaternionEquals(physics.object(chair).rot,home.rot));
    assert(Vector3Distance(physics.object(other).pos,visitor.bounds.pose.pos) < .001f);
    assert(floor.chairRestored && floor.objects[chair].changed && !floor.objects[other].changed);
    const auto saved = floor.save();
    assert(saved.changes.size() == 1 && saved.changes.front().key == "chair");
    assert(Vector3Distance(saved.changes.front().pose.pos,home.pos) < .001f);
    physics.step(dt);
    assert(Vector3Distance(physics.object(chair).pos,home.pos) < .003f);
    assert(Vector4DistanceSqr(physics.object(chair).rot,home.rot) < .00001f);

    floor.chairRestored = false;
    physics.topple(0,Chest,{0,0,4});
    physics.moveObject(chair,home);
    physics.push({HitKind::Object,chair,Chest,home.pos},{16,15,0});
    employee.down = dt;
    fixture.advance();
    assert(!physics.fallen(0) && employee.chairHome && floor.chairRestored);
    physics.step(dt);
    assert(Vector3Distance(physics.object(chair).pos,home.pos) < .003f);

    floor.chairRestored = false;
    physics.moveObject(chair,away);
    physics.topple(0,Chest,{0,0,4});
    assert(physics.grab({HitKind::Object,chair,Chest,away.pos}));
    assert(recoverEmployee(floor,0,fixture.eye.pos,-1));
    assert(physics.holding() && employee.repairChair && !employee.chairHome);
    physics.release({});
    for (int i = 0; i < 30; ++i) fixture.advance(-1,chair);
    assert(!floor.chairRestored && employee.repairChair);
    fixture.eye.pos = {1,1.62f,0};
    for (int i = 0; i < 30; ++i) fixture.advance();
    assert(!floor.chairRestored && employee.repairChair);
    fixture.eye.pos = {0,1.62f,0};
    for (int i = 0; i < 30; ++i) fixture.advance();
    assert(!floor.chairRestored && employee.repairChair);
    fixture.eye = defaultEye;
    physics.moveObject(other,home);
    for (int i = 0; i < 30; ++i) fixture.advance();
    assert(!floor.chairRestored && employee.repairChair);
    assert(Vector3Distance(physics.object(chair).pos,away.pos) < .001f);
    physics.moveObject(other,visitor.bounds.pose);
    for (int i = 0; i < 30 && employee.repairChair; ++i) fixture.advance();
    assert(floor.chairRestored && employee.chairHome && !employee.repairChair);
    assert(Vector3Distance(physics.object(chair).pos,home.pos) < .001f);
    fixture.simulate(160);
    assert(employee.stand == 0);
}

void officeChair() {
    Fixture fixture;
    auto &floor = fixture.floor;
    fixture.person().desk = 0;
    floor.level = {};
    addOffice(floor.level,fixture.state,Suite{fixture.person().id});
    floor.objects.clear();
    for (const auto &entity : floor.level.objects)
        floor.objects.emplace_back().home = entity.bounds.pose;
    floor.indexDesks();
    floor.physics.reset(floor.level);
    const auto &station = floor.level.stations.at(0);
    fixture.eye = station.seat.at({0,1.62f,2});
    fixture.advance();
    floor.physics.topple(0,Chest,{0,0,4});
    floor.physics.moveObject(station.chair,station.seat.at({1,.54f,0},rx(1)));
    fixture.employee().down = dt;
    fixture.advance();
    assert(floor.chairRestored && fixture.employee().chairHome);
    const Pose home = floor.objects[station.chair].home;
    const Pose restored = floor.physics.object(station.chair);
    assert(Vector3Distance(restored.pos,home.pos) < .001f);
    assert(QuaternionEquals(restored.rot,home.rot));
    auto &worker = fixture.employee();
    fixture.eye = station.seat.at({0,1.62f,5});
    worker.breakIn = 0;
    for (int tick=0; tick<600 && worker.offset.z<1.25f; ++tick) fixture.simulate(1);
    assert(worker.offset.z>1.2f && worker.chairOffset>.32f);
    const auto saved = floor.save();
    assert(saved.changes.size()==1 && Vector3Distance(saved.changes.front().pose.pos,home.pos)<.001f);
    fixture.simulate(1200);
    assert(worker.stand==0 && worker.chairOffset==0 && worker.chairHome);
    assert(Vector3Distance(floor.physics.object(station.chair).pos,home.pos)<.025f);
    fixture.duty(Duty::Permission,true);
    fixture.simulate(160);
    assert(worker.chairOffset>.32f);
    const auto away = home.at({1.5f,0,0});
    floor.physics.moveObject(station.chair,away);
    fixture.duty(Duty::Working,true);
    fixture.simulate(60);
    assert(!worker.chairHome && worker.chairOffset==0 && worker.stand==1);
    assert(Vector3Distance(floor.physics.object(station.chair).pos,away.pos)<.025f);
    floor.physics.moveObject(station.chair,home);
    fixture.simulate(200);
    assert(worker.chairHome && worker.stand==0);
}

void reverseSeatTransfer() {
    Fixture fixture;
    fixture.duty(Duty::Working,true);
    fixture.advance();
    auto &employee = fixture.employee();
    auto advance = [&](Duty duty, int ticks) {
        fixture.duty(duty,true);
        for (int tick=0; tick<ticks; ++tick) {
            const auto prior = employee.bones;
            fixture.advance();
            for (int bone=0; bone<BoneCount; ++bone) {
                assert(Vector3Distance(prior[bone].pos,employee.bones[bone].pos)<.046f);
                assert(std::abs(Vector4DotProduct(prior[bone].rot,employee.bones[bone].rot))>.98f);
            }
        }
    };
    advance(Duty::Permission,74);
    const float halfway = employee.stand;
    assert(halfway>.5f && halfway<.7f);
    advance(Duty::Working,18);
    assert(employee.stand<halfway);
    advance(Duty::Permission,23);
    assert(employee.stand>halfway);
    advance(Duty::Working,125);
    assert(employee.stand==0 && employee.gesture==1);
}

void aisleConversation(bool training) {
    Fixture fixture;
    fixture.state.training = training;
    fixture.eye.pos.z = 5;
    if (!training) fixture.duty(Duty::Working,true);
    auto &employee = fixture.employee();
    auto &floor = fixture.floor;
    for (int tick=0; tick<3600 && employee.offset.z<1.3f; ++tick) fixture.advance();
    assert(employee.route == WalkPhase::Aisle && employee.stride > .9f);
    const V chest = employee.bones[Chest].pos;
    fixture.eye.pos = chest+V{0,.23f,1.25f};
    const Hit hit = floor.physics.pick({fixture.eye.pos,Vector3Normalize(chest-fixture.eye.pos)},2);
    assert(hit.kind == HitKind::Person && hit.index == 0);
    assert(fixture.state.find(floor.level.stations[hit.index].id) == &fixture.person());
    fixture.simulate(45);
    assert(employee.greeted && employee.greeting > 0 && employee.stride == 0);
    const V stopped = employee.offset;
    fixture.simulate(90);
    assert(Vector3Distance(employee.offset,stopped) < .001f);
    assert(rotate(employee.bones[Head].rot,front).z > .75f);
    fixture.eye.pos = {0,1.62f,5};
    fixture.simulate(1200);
    assert(employee.route == WalkPhase::Desk && employee.stand == 0);
    assert(Vector3LengthSqr(employee.offset) == 0 && employee.chairHome);
}

void blockedWalk() {
    Fixture fixture(true);
    fixture.employee().breakIn = 0;
    fixture.simulate(360);
    assert(fixture.employee().route == WalkPhase::Desk && fixture.employee().stand == 0);

    Fixture wall(false,true);
    wall.employee().breakIn = 0;
    wall.eye.pos.z = 5;
    float reach = 0;
    for (int tick=0; tick<960; ++tick) {
        wall.advance();
        reach = std::max(reach,std::abs(wall.employee().offset.x));
        assert(wall.employee().offset.z < .7f);
    }
    assert(reach > .7f && wall.employee().stand == 0);
}

void aisleRecovery() {
    Fixture fixture;
    auto &employee = fixture.employee();
    fixture.eye.pos.z = 5;
    employee.breakIn = 0;
    for (int tick=0; tick<600 && employee.offset.z<1.25f; ++tick) fixture.advance();
    assert(employee.offset.z > 1.2f);
    fixture.floor.physics.topple(0,Chest,{0,0,4});
    fixture.advance();
    assert(recoverEmployee(fixture.floor,0,fixture.eye.pos,-1));
    assert(employee.route == WalkPhase::Back);
    fixture.simulate(900);
    assert(employee.route == WalkPhase::Desk && employee.stand == 0);
}

void sleepingGroups() {
    Fixture fixture;
    auto &floor = fixture.floor;
    fixture.eye.pos.z = 24;
    fixture.simulate(5);
    assert(floor.deskGroups.front().elapsed > 0);
    fixture.duty(Duty::Working,true);
    ++fixture.state.revision;
    fixture.advance();
    assert(fixture.employee().wasRunning && !fixture.employee().resting);

    fixture.duty(Duty::Standby);
    ++fixture.state.revision;
    fixture.simulate(5);
    assert(floor.deskGroups.front().elapsed > 0);
    fixture.eye = defaultEye;
    fixture.advance();
    assert(!fixture.employee().resting);

    fixture.eye.pos.z = 24;
    fixture.simulate(5);
    floor.physics.moveObject(fixture.chair,{{1.1f,.532f,.036f}});
    fixture.simulate(190);
    assert(!fixture.employee().chairHome && fixture.employee().stand == 1);
    assert(fixture.employee().resting);
    floor.physics.topple(0,Chest,{0,0,9});
    fixture.advance();
    assert(fixture.employee().wasFallen && fixture.employee().down > 4);
}

void deskBounds() {
    Floor floor;
    for (int i = 0; i < 9; ++i)
        floor.level.stations.push_back({{},{{-float(i),0,3.f*i}},-1,{}});
    floor.indexDesks();
    assert(floor.deskGroups.size() == 2);
    const auto &first = floor.deskGroups.front();
    assert(first.first == 0 && first.end == 8);
    assert(first.near({-14,0,21},7) && !first.near({-14.1f,0,21},7));
    const auto &last = floor.deskGroups.back();
    assert(last.first == 8 && last.end == 9);
    assert(last.near({-8,0,31},7) && !last.near({-8,0,31.1f},7));
}

void distantAndAbsent() {
    Fixture fixture;
    fixture.eye.pos.z = 24;
    fixture.simulate(10);
    const auto distant = fixture.employee().bones[Head].rot;
    fixture.simulate(100);
    assert(QuaternionEquals(distant,fixture.employee().bones[Head].rot));
    fixture.state.byId.clear();
    fixture.state.people.clear();
    fixture.state.online = false;
    fixture.eye = defaultEye;
    fixture.simulate(10);
    assert(!fixture.floor.physics.fallen(0));

    Floor empty;
    updateStaff(empty,fixture.state,{},0,dt,-1,fixture.effects,fixture.audio);
}

} // namespace

int main() {
    proximityAndMovement();
    occlusionAndChair();
    periodicAttention();
    statusCues();
    fallsAndRecovery();
    fieldRepairs();
    officeChair();
    reverseSeatTransfer();
    aisleConversation(true);
    aisleConversation(false);
    blockedWalk();
    aisleRecovery();
    deskBounds();
    sleepingGroups();
    distantAndAbsent();
}
