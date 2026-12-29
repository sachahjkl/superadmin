#include "physics.hpp"
#include "cart.hpp"

#include <cassert>
#include <iostream>

namespace {
using namespace office;
constexpr float tick = 1.f/120;
constexpr V crossing{40,0,0};

Entity block(V centre, Finish finish = Finish::Wood, float mass = 2) {
    Entity entity;
    entity.bounds = {{centre},{.4f,.4f,.4f}};
    entity.mass = mass;
    entity.material = finish;
    return entity;
}

Level track() {
    Level level;
    level.solids.push_back({{{0,-.1f,0}},{100,.2f,100}});
    return level;
}

Entity taskChair() {
    Snapshot snapshot;
    auto &person = snapshot.people.emplace_back();
    person.id = "racer";
    person.desk = 0;
    Level suite;
    addOffice(suite,snapshot,Suite{person.id,{},{}});
    const auto &station = suite.stations.at(0);
    auto seat = suite.objects.at(station.chair);
    auto &pose = seat.bounds.pose;
    pose.pos = station.seat.local(pose.pos);
    pose.rot = compose(QuaternionInvert(station.seat.rot),pose.rot);
    return seat;
}

void advance(Physics &world, int ticks) {
    for (int i = 0; i < ticks; ++i) world.step(tick);
}

void race(Entity chair) {
    auto level = track();
    level.objects.push_back(chair);
    level.solids.push_back({{{0,1,-9.05f}},{10,2,.1f}});
    Physics world;
    auto drive = [&](V velocity, float yaw, int ticks) {
        for (int i = 0; i < ticks; ++i) {
            world.driveChair(0,velocity,yaw,tick);
            world.step(tick);
        }
    };
    world.reset(level);
    advance(world,120);
    assert(world.clearChair(0,chair.bounds.pose));
    assert(!world.clearChair(0,{{0,.51f,-9.05f}}));
    float previous = 0;
    for (int i = 0; i < 144; ++i) {
        const V before = world.object(0).pos;
        drive({0,5,-12},0,1);
        const V after = world.object(0).pos;
        const float speed = (before.z-after.z)/tick;
        assert(speed < 6.6f && std::abs(speed-previous) < .15f);
        previous = speed;
    }
    const Pose start = world.object(0);
    assert(previous > 6.35f && std::abs(start.pos.y-chair.bounds.pose.pos.y) < .03f);
    drive({-6.5f,0,0},PI/2,24);
    const Pose drift = world.object(0);
    assert(drift.pos.z < start.pos.z-.85f && drift.pos.x < start.pos.x-.05f);
    drive({-6.5f,0,0},PI/2,144);
    const Pose bend = world.object(0);
    const V nose = rotate(bend.rot,front);
    assert(nose.x < -.99f && rotate(bend.rot,up).y > .98f);
    drive({},PI/2,120);
    const Pose finish = world.object(0);
    const float stop = bend.pos.x-finish.pos.x;
    std::cout << chair.label << ": speed " << previous << ", drift " << start.pos.z-drift.pos.z
              << ", braking " << stop << '\n';
    assert(stop > 1.6f && stop < 2.5f && Vector3Length(world.pointVelocity(0,finish.pos)) < .1f);

    world.reset(level);
    drive(front*6.5f,0,480);
    const Pose blocked = world.object(0);
    std::cout << "Wall: z " << blocked.pos.z << ", up " << rotate(blocked.rot,up).y << '\n';
    assert(blocked.pos.z > -8.85f && blocked.pos.z < -8.45f && rotate(blocked.rot,up).y > .95f);
    drive({0,0,4},0,120);
    assert(world.object(0).pos.z > -6);

    level.objects[0].bounds.pose.rot = ry(PI-.05f);
    world.reset(level);
    drive({},-PI+.05f,60);
    assert(rotate(world.object(0).rot,front).x > .04f);
    level.objects[0] = chair;

    world.reset(level);
    drive(front*4,0,120);
    const Pose release = world.object(0);
    advance(world,390);
    assert(Vector3Length(world.pointVelocity(0,world.object(0).pos)) < .1f);
    assert(release.pos.z-world.object(0).pos.z < 2);
}

void untouched() {
    auto level = track();
    auto sofa = block({0,.2f,0});
    sofa.use = Use::Seat;
    sofa.label = "Visitor sofa";
    level.objects.push_back(sofa);
    level.objects.push_back(block({2,.2f,0}));
    Physics world;
    world.reset(level);
    for (int i = 0; i < 120; ++i) {
        for (int j : {0,1}) world.driveChair(j,front*6,1,tick);
        world.step(tick);
    }
    for (int j : {0,1}) assert(Vector3Distance(world.object(j).pos,level.objects[j].bounds.pose.pos) < .01f);
    world.field({0,0,0},{5,2,2},1,{0,2,0},30);
    world.step(tick);
    assert(std::abs(world.pointVelocity(0,world.object(0).pos).y) < .01f);
}

void gravity() {
    Level level;
    level.objects.push_back(block({0,8,0}));
    level.objects.push_back(block({2,8,0}));
    Physics world;
    for (float scale : {0.f,.16f,1.f,1.8f}) {
        world.reset(level);
        for (int i = 0; i < 30; ++i) {
            world.field({0,8,0},{1,6,1},scale,{},0);
            world.step(2*tick);
        }
        const float drop = 8-world.object(0).pos.y;
        const float normal = 8-world.object(1).pos.y;
        std::cout << "Gravity " << scale << ": drop " << drop << '\n';
        assert(normal > 1.2f && normal < 1.25f && std::abs(drop-scale*normal) < .001f);
        const V point = world.object(0).pos;
        const float speed = world.pointVelocity(0,point).y;
        world.step(tick);
        assert(world.pointVelocity(0,point).y < speed-.07f);
    }

    world.reset(level);
    for (int i = 0; i < 240; ++i) {
        world.field({0,8,0},{1,6,1},0,{},0);
        world.step(tick);
    }
    assert(std::abs(world.object(0).pos.y-8) < .001f);
    advance(world,60);
    assert(world.object(0).pos.y < 7);

    auto floor = track();
    auto mug = block({0,.2f,0},Finish::Ceramic);
    mug.use = Use::Coffee;
    floor.objects.push_back(mug);
    floor.objects.push_back(block({1,.2f,0},Finish::Metal));
    world.reset(floor);
    advance(world,240);
    assert(world.activeMugs().empty());
    world.field({},{2,2,2},1.8f,{1,2,0},25);
    world.step(tick);
    assert(world.activeMugs().empty());
    assert(world.pointVelocity(1,world.object(1).pos).y > .04f);
}

void wakeOnGravityChange() {
    constexpr V lab{0,8,0}, upstairs{0,20,0}, extent{1,1,1};
    Level level;
    level.solids.push_back({{upstairs-up*.3f},{4,.2f,4}});
    for (V centre : {lab,upstairs}) {
        auto mug = block(centre,Finish::Ceramic);
        mug.use = Use::Coffee;
        level.objects.push_back(mug);
    }

    Physics world;
    for (float gravity : {1.f,1.8f}) {
        world.reset(level);
        for (int i = 0; i < 240 && !world.activeMugs().empty(); ++i) {
            world.field(lab,extent,0,{},0);
            world.step(tick);
        }
        assert(world.activeMugs().empty());
        assert(Vector3DistanceSqr(world.object(0).pos,lab) < .000001f);
        const V upstairsRest = world.object(1).pos;

        if (gravity != 1) world.field(lab,extent,gravity,{},0);
        world.step(tick);
        assert(world.activeMugs() == vector<int>{0});
        assert(std::abs(world.pointVelocity(0,world.object(0).pos).y + 9.81f*gravity*tick) < .002f);
        assert(Vector3DistanceSqr(world.object(1).pos,upstairsRest) < .000001f);
    }
}

void magnet() {
    Level level;
    level.objects.push_back(block({-3,0,0},Finish::Chrome,8));
    level.objects.push_back(block({-3,0,1},Finish::Wood));
    level.objects.push_back(block({-3,0,3},Finish::Metal));
    Physics world;
    for (float pull : {12.f,-12.f}) {
        world.reset(level);
        for (int i = 0; i < 240; ++i) {
            world.field({},{6,6,2},0,{},pull);
            world.step(tick);
            if (i == 0) {
                const float speed = world.pointVelocity(0,world.object(0).pos).x;
                assert(std::abs(speed-pull*tick) < .001f);
            }
        }
        const V end = world.object(0).pos;
        std::cout << "Pull " << pull << ": x " << end.x << '\n';
        if (pull > 0) {
            assert(Vector3Length(end) < .04f && Vector3Length(world.pointVelocity(0,end)) < .1f);
        } else assert(end.x < -6);
        assert(Vector3Distance(world.object(1).pos,{-3,0,1}) < .001f);
        assert(std::abs(world.object(2).pos.x+3) < .001f);
    }
}

void portal() {
    Physics world;
    Level level;
    level.objects.push_back(block({}));
    world.reset(level);
    world.push({HitKind::Object,0,Chest,{.1f,.1f,0}},{0,0,-4});
    advance(world,6);
    const Pose start = world.object(0);
    const V edge = start.point({.2f,0,0});
    const V linear = world.pointVelocity(0,start.pos);
    const V spin = world.pointVelocity(0,edge)-linear;
    assert(Vector3Length(spin) > .3f);
    world.translateObject(0,crossing);
    const Pose end = world.object(0);
    assert(Vector3Distance(end.pos,start.pos+crossing) < .0001f);
    assert(std::abs(Vector4DotProduct(start.rot,end.rot)) > .99999f);
    assert(Vector3Distance(linear,world.pointVelocity(0,end.pos)) < .0001f);
    assert(Vector3Distance(linear+spin,world.pointVelocity(0,edge+crossing)) < .0001f);
    assert(!world.occupied(start.pos,{1,1,1}) && world.occupied(end.pos,{1,1,1}));

    auto floor = track();
    floor.objects.push_back(block({0,.2f,0}));
    floor.objects.push_back(block({0,.6f,0}));
    world.reset(floor);
    advance(world,240);
    world.translateObject(0,crossing);
    advance(world,90);
    assert(world.object(1).pos.y < .21f);
}

void prototypes() {
    Physics world;
    for (auto name : {springDuck,cableDrum}) {
        auto level = track();
        level.objects.push_back(makeProp(cart::name,"cart",{{0,-cart::floor,0}}));
        auto load = makeProp(name,"load",{});
        const float radius = load.bounds.size.y*.5f;
        const V bed{2,radius,0};
        const V start{0,cart::deck-cart::floor+radius,0};
        load.bounds.pose.pos = start;
        level.objects.push_back(load);
        level.objects.push_back(makeProp(name,"bed",{bed}));
        world.reset(level);
        advance(world,240);
        assert(Vector3Distance(world.object(1).pos,start) < .035f);
        assert(rotate(world.object(1).rot,up).y > .98f);
        assert(Vector3Distance(world.object(2).pos,bed) < .01f);
        assert(rotate(world.object(2).rot,up).y > .99f);
        world.field(start,{1,1,1},0,start+up*2,12);
        world.step(tick);
        assert(world.pointVelocity(1,start).y > .05f);
    }

    auto level = track();
    level.objects.push_back(makeProp(springDuck,"drop",{{0,2.32f,0}}));
    world.reset(level);
    float rebound = 0;
    bool landed = false;
    for (int i = 0; i < 200; ++i) {
        world.step(tick);
        const float height = world.object(0).pos.y-.32f;
        if (height < .05f) landed = true;
        if (landed) rebound = std::max(rebound,height);
    }
    std::cout << "Duck rebound: " << rebound << " m from 2 m\n";
    assert(rebound > .8f && rebound < 1.6f);

    const V centre{0,.33f,0};
    level.objects[0] = makeProp(cableDrum,"roll",{centre});
    world.reset(level);
    advance(world,120);
    world.push({HitKind::Object,0,Chest,centre},{0,0,36});
    advance(world,90);
    const Pose drum = world.object(0);
    assert(drum.pos.z > .8f && std::abs(drum.pos.y-centre.y) < .015f);
    assert(rotate(drum.rot,up).y < -.7f);
    assert(Vector3Length(world.pointVelocity(0,drum.pos-up*.33f)) < .1f);
}

void passengers() {
    Level level;
    level.stations.resize(1);
    Physics world;
    world.reset(level);
    const Person person{};
    const auto sizes = makeStaff(person).sizes;
    for (int index : {0,1}) {
        const auto bones = animate(person,{{0,3,float(index)*3}},0,1,0,0);
        world.staff(index,bones,sizes);
        world.translatePerson(index,crossing);
        assert(Vector3Distance(world.pose(index)[Hips].pos,bones[Hips].pos) < .001f);
        world.topple(index,Hips,{});
    }
    for (int i = 0; i < 60; ++i) {
        world.field({0,4,1},{5,3,5},0,{10,4,0},8);
        world.step(tick);
    }
    const auto start = world.pose(0);
    const auto goblin = world.pose(1);
    assert(start[Hips].pos.x > .7f && std::abs(goblin[Hips].pos.x) < .05f);
    assert(goblin[Hips].pos.y > 3.65f);
    const V cabin = start[Hips].pos;
    constexpr V half{1,1.5f,1};
    world.translatePerson(0,crossing);
    const auto end = world.pose(0);
    for (int i = 0; i < BoneCount; ++i) {
        assert(Vector3Distance(end[i].pos,start[i].pos+crossing) < .0001f);
        assert(std::abs(Vector4DotProduct(start[i].rot,end[i].rot)) > .99999f);
    }
    vector<Physics::Occupant> out;
    world.occupants(cabin,half,out);
    assert(out.empty() && !world.occupied(cabin,half));
    world.occupants(cabin+crossing,half,out);
    assert(out.size() == 1 && out[0].kind == HitKind::Person && out[0].index == 0);
    for (auto part : end) assert(part.pos.y >= out[0].low.y && part.pos.y <= out[0].high.y);
    assert(world.occupied(cabin+crossing,half));
    advance(world,24);
    const auto moved = world.pose(0);
    assert(world.fallen(0) && world.fallCount() == 2);
    assert(moved[Hips].pos.x > end[Hips].pos.x+.5f);
    for (int i = 0; i < BoneCount; ++i)
        assert(Vector3Distance(moved[i].pos,moved[Hips].pos) < 1.2f);
}
} // namespace

int main() {
    race(makeProp("Office chair","racer",{{0,.515f,0}}));
    race(taskChair());
    untouched();
    wakeOnGravityChange();
    gravity();
    magnet();
    portal();
    prototypes();
    passengers();
    std::cout << "Drive and field tests passed\n";
}
