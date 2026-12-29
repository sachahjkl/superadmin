#include "cart.hpp"
#include "grumbo_model.hpp"
#include "physics.hpp"

#include <cassert>
#include <iostream>

namespace {
using namespace office;

constexpr float tick = 1.f/120;
constexpr float mat = cart::deck-cart::floor;

Entity prop(V centre, V size, float mass, Use use = Use::None) {
    Entity entity;
    entity.bounds = {{centre},size};
    entity.mass = mass;
    entity.use = use;
    return entity;
}

Level fixture() {
    Level level;
    level.solids.push_back({{{0,-.1f,0}},{30,.2f,30}});
    level.objects.push_back(prop({0,-cart::floor,0},cart::size,cart::mass,Use::Cart));
    return level;
}

void advance(Physics &world, int ticks) {
    for (int i = 0; i < ticks; ++i) world.step(tick);
}

void drive(Physics &world, int ticks, V velocity, float yaw = 0, float dt = tick) {
    for (int i = 0; i < ticks; ++i) {
        world.driveCart(0,velocity,yaw,dt);
        world.step(dt);
    }
}

float loaded(int hz) {
    Physics world;
    auto level = fixture();
    for (int i = 0; i < 2; ++i)
        level.objects.push_back(prop({0,mat+.16f+i*.32f,0},{.52f,.32f,.54f},8));
    world.reset(level);
    advance(world,240);
    const Pose start = world.object(0);
    assert(Vector3Distance(start.pos,level.objects[0].bounds.pose.pos) < .02f);
    const float dt = 1.f/hz;
    float previous = 0;
    float ripple = 0;
    for (int i = 0; i < 3*hz; ++i) {
        const float z = world.object(0).pos.z;
        drive(world,1,front*1.6f,0,dt);
        const float speed = (z-world.object(0).pos.z)/dt;
        assert(speed >= -.01f && speed < 1.65f);
        assert(std::abs(speed-previous) < 5*dt);
        if (i > hz) ripple = std::max(ripple,std::abs(speed-1.6f));
        previous = speed;
    }
    const float distance = -world.object(0).pos.z;
    drive(world,hz,{},0,dt);
    const float braking = -world.object(0).pos.z-distance;
    drive(world,2*hz,{},PI/2,dt);
    const Pose end = world.object(0);
    const V top = end.local(world.object(2).pos);
    std::cout << hz << " Hz: distance " << distance << ", speed error " << ripple
              << ", braking " << braking << ", turn " << cart::yaw(end) << ", load offset "
              << Vector3Distance(top,{0,cart::deck+.48f,0}) << '\n';
    assert(distance > 4 && ripple < .05f && braking > .2f && braking < .65f);
    assert(std::abs(cart::yaw(end)-PI/2) < .06f);
    assert(Vector3Distance(top,{0,cart::deck+.48f,0}) < .08f);
    return distance;
}

void chair() {
    Snapshot snapshot;
    auto &person = snapshot.people.emplace_back();
    person.id = "cart";
    person.desk = 0;
    Level suite;
    addOffice(suite,snapshot,Suite{person.id,{},{}});
    const auto &station = suite.stations.at(0);
    auto level = fixture();
    auto &seat = level.objects.emplace_back(suite.objects.at(station.chair));
    auto &pose = seat.bounds.pose;
    pose.pos = station.seat.local(pose.pos)+up*mat;
    pose.rot = compose(QuaternionInvert(station.seat.rot),pose.rot);
    Physics world;
    world.reset(level);
    advance(world,120);
    drive(world,300,front*1.4f);
    drive(world,180,{});
    const Pose end = world.object(0);
    const Pose load = world.object(1);
    assert(end.pos.z < -2.7f && rotate(load.rot,up).y > .98f);
    assert(Vector3Distance(end.local(load.pos),pose.pos-level.objects[0].bounds.pose.pos) < .1f);
}

void wall() {
    Physics world;
    auto level = fixture();
    level.solids.push_back({{{0,1,-3.05f}},{5,2,.1f}});
    world.reset(level);
    for (int i = 0; i < 480; ++i) {
        drive(world,1,front*3);
        assert(world.object(0).pos.z > -2.37f);
    }
    const Pose stopped = world.object(0);
    assert(stopped.pos.z < -2.30f && cart::upright(stopped));
    assert(Vector3Length(world.pointVelocity(0,stopped.pos)) < .1f);
    drive(world,120,{0,0,1});
    assert(world.object(0).pos.z > -1.65f);
}

void winch() {
    Physics world;
    world.reset(fixture());
    const V bell = world.object(0).point(cart::bell);
    const Hit hit = world.pick({bell-front,front},2);
    assert(hit.kind == HitKind::Object && hit.index == 0 && Vector3Distance(hit.point,bell) < .065f);
    assert(world.grab(hit));
    world.drag(hit.point+up*2);
    advance(world,120);
    const Pose raised = world.object(0);
    assert(raised.pos.y > 1.2f && !cart::upright(raised));
    world.release({});
}

void sensor() {
    Physics world;
    auto level = fixture();
    level.objects.push_back(prop({2,1.5f,0},{.3f,3,.3f},12));
    level.objects.push_back(prop({2,.2f,0},{.1f,.1f,.1f},0));
    world.reset(level);
    Skeleton pose{};
    std::array<V,BoneCount> sizes;
    sizes.fill({.1f,.1f,.1f});
    for (auto &part : pose) part.pos = {2.7f,.7f,0};
    pose[Head].pos.y = 1.8f;
    pose[RForearm].pos = {2.2f,.2f,0};
    world.staff(0,pose,sizes);
    vector<Physics::Occupant> out;
    world.occupants({2,.2f,0},{.2f,.1f,.1f},out);
    assert(out.size() == 2);
    for (const auto &entry : out) {
        if (entry.kind == HitKind::Object) {
            assert(entry.index == 1 && entry.high.y > 2.99f && entry.low.y < .01f);
        } else {
            assert(entry.index == 0 && entry.high.x > 2.74f && entry.high.y > 1.84f && entry.low.y < .16f);
        }
    }
    world.occupants({2,1,0},{1,2,1},out);
    assert(out.size() == 2);
    world.occupants({-2,1,0},{1,2,1},out);
    assert(out.empty());
}

void passenger(int index) {
    Physics world;
    auto level = fixture();
    level.stations.resize(1);
    world.reset(level);
    const Person person{};
    const auto sizes = index ? makeGrumbo().sizes : makeStaff(person).sizes;
    Skeleton pose = index ? animateGrumbo({},0,0,0,Errand::Mop,0,0,0) : animate(person,{},0,1,0,0);
    const Q lying = rx(index ? PI/2 : -PI/2);
    const V centre = pose[Hips].pos;
    for (auto &part : pose)
        part = {V{0,mat+.37f,-.1f}+rotate(lying,part.pos-centre),compose(lying,part.rot)};
    world.staff(index,pose,sizes);
    assert(!world.onCart(index));
    world.topple(index,Hips,{});
    advance(world,120);
    assert(world.onCart(index));
    for (int i = 0; i < 540; ++i) {
        drive(world,1,i < 360 ? front*1.2f : V{});
        assert(world.onCart(index));
    }
    std::cout << "Passenger " << index << ": z " << world.object(0).pos.z << '\n';
    assert(world.object(0).pos.z < -2.5f && world.onCart(index));
    world.moveObject(0,{{5,-cart::floor,0}});
    advance(world,120);
    assert(!world.onCart(index));
}
} // namespace

int main() {
    const float distance = loaded(120);
    for (int hz : {30,60,240}) assert(std::abs(loaded(hz)-distance) < .05f);
    chair();
    wall();
    winch();
    sensor();
    passenger(0);
    passenger(1);
    std::cout << "Cart physics tests passed\n";
}
