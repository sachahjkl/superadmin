#include "portals.hpp"
#include "research.hpp"
#include "cart.hpp"

#include <cassert>
#include <iostream>

namespace {
using namespace office;
using namespace office::research;
constexpr float tick = 1.f/120;
constexpr V boxSize{.4f,.4f,.4f};

Entity block(V centre, V size = boxSize, float mass = 2) {
    Entity entity;
    entity.bounds = {{centre},size};
    entity.mass = mass;
    return entity;
}

struct Lab {
    Physics physics;
    Player player;
    class research::Portals portals;

    Lab() {
        Level level;
        research::build(level);
        physics.reset(level);
        player.warp({arrival});
    }

    void step(int held = -1, int driven = -1, bool walk = true) {
        physics.step(tick);
        portals.step(physics,player,held,driven,walk,tick);
    }

    void empty() const { assert(portals.crossings().empty()); }

    void crossed(int index, V from, V to) const {
        const auto events = portals.crossings();
        assert(events.size()==1 && events[0].index==index);
        assert(Vector3Distance(events[0].from,from)<.0001f);
        assert(Vector3Distance(events[0].to,to)<.0001f);
        assert(std::abs(from.y-to.y)<.0001f && std::abs(from.x-to.x)>18);
    }
};

void walkThrough() {
    Lab lab;
    lab.player.warp({{west.x+1.5f,1.62f,west.z+.35f},ry(PI/2)});
    for (int direction : {-1,1}) {
        Motion input;
        input.forward = -direction;
        input.run = true;
        bool passed = false;
        for (int i=0; i<120; ++i) {
            lab.player.step(lab.physics,input,tick);
            const Pose before = lab.player.eye();
            const float speed = lab.player.speed();
            lab.step();
            if (lab.portals.crossings().empty()) continue;
            const Pose after = lab.player.eye();
            lab.crossed(-1,before.pos,after.pos);
            assert(std::abs(after.pos.z-before.pos.z+4*direction)<.0001f);
            assert(Vector4DotProduct(before.rot,after.rot)>.99999f);
            assert(lab.player.speed()==speed && speed>3);
            lab.player.step(lab.physics,input,tick);
            assert((lab.player.eye().pos.x-after.pos.x)*direction>0);
            lab.step();
            lab.empty();
            passed = true;
            break;
        }
        assert(passed);
    }
}

void playerRestrictions() {
    Lab lab;
    const V start{west.x+.35f,1.62f,west.z};
    lab.player.warp({start});
    lab.step(-1,-1,false);
    lab.empty();
    lab.step(12);
    lab.empty();
    lab.step(-1,15);
    lab.empty();
    lab.player.fly(true);
    lab.step();
    lab.empty();
    lab.player.fly(false);
    const int cargo = lab.physics.addObject(block({0,1,71}));
    assert(lab.physics.grab({HitKind::Object,cargo,Chest,{0,1,71}}));
    lab.step();
    lab.empty();
    lab.physics.release({});
    const int box = lab.physics.addObject(block({east.x-.6f,.2f,east.z}));
    lab.step();
    lab.empty();
    lab.physics.removeObject(box);
    lab.player.warp({start+V{0,0,.96f}});
    lab.step();
    lab.empty();
    lab.player.warp({start+up});
    lab.step();
    lab.empty();
    lab.player.warp({start+up*.37f,ry(.7f)});
    lab.step();
    lab.crossed(-1,start+up*.37f,lab.player.eye().pos);
    lab.portals.reset();
    lab.empty();
    for (int i=0; i<120; ++i) {
        lab.step();
        lab.empty();
    }
}

void throwThrough(float speed) {
    Lab lab;
    auto e = block({east.x-1.6f,1.7f,east.z-.3f},{.6f,.28f,.42f});
    e.bounds.pose.rot = ry(.43f);
    const int id = lab.physics.addObject(e);
    lab.physics.push({HitKind::Object,id,Chest,e.bounds.pose.pos+up*.006f},{speed*e.mass,0,0});
    for (int i=0; i<120; ++i) {
        lab.physics.step(tick);
        const Pose before = lab.physics.object(id);
        const V v = lab.physics.pointVelocity(id,before.pos);
        const V corner = lab.physics.pointVelocity(id,before.point(boxSize*.5f));
        lab.portals.step(lab.physics,lab.player,-1,-1,true,tick);
        if (lab.portals.crossings().empty()) continue;
        const Pose after = lab.physics.object(id);
        lab.crossed(id,before.pos,after.pos);
        assert(std::abs(after.pos.z-west.z+.3f)<.0001f);
        assert(std::abs(Vector4DotProduct(before.rot,after.rot))>.99999f);
        assert(v.x>.95f*speed && Vector3Distance(lab.physics.pointVelocity(id,after.pos),v)<.001f);
        assert(Vector3Distance(lab.physics.pointVelocity(id,after.point(boxSize*.5f)),corner)<.001f);
        std::cout << "Throw: " << v.x << " m/s, x " << before.pos.x << " -> " << after.pos.x << '\n';
        lab.step();
        lab.empty();
        assert(lab.physics.object(id).pos.x>after.pos.x);
        return;
    }
    assert(false);
}

void exclusions() {
    Lab lab;
    const V start{west.x+.26f,.2f,west.z};
    const int id = lab.physics.addObject(block(start));
    assert(lab.physics.grab({HitKind::Object,id,Chest,start}));
    lab.step(id);
    lab.empty();
    lab.physics.release({});
    lab.step(-1,id);
    lab.empty();
    const int load = lab.physics.addObject(block(start+up*.4f));
    lab.step();
    lab.empty();
    lab.physics.removeObject(load);
    lab.player.warp({{east.x-.5f,1.62f,east.z}});
    lab.step();
    lab.empty();
    lab.player.warp({arrival});
    for (float mass : {0.f,1.f}) {
        const int obstacle = lab.physics.addObject(block({east.x-.53f,.2f,east.z},boxSize,mass));
        lab.step();
        lab.empty();
        lab.physics.removeObject(obstacle);
    }
    Skeleton pose;
    std::array<V,BoneCount> sizes;
    sizes.fill({.12f,.12f,.12f});
    for (auto &part : pose) part.pos = {east.x-1.5f,1,east.z};
    pose[LForearm].pos = {east.x-.52f,.25f,east.z};
    lab.physics.staff(0,pose,sizes);
    lab.step();
    lab.empty();
    pose[LForearm].pos = pose[Hips].pos;
    lab.physics.staff(0,pose,sizes);
    const V before = lab.physics.object(id).pos;
    lab.step();
    assert(lab.portals.crossings().size()==1 && lab.portals.crossings()[0].index==id);
    assert(lab.physics.object(id).pos.x>9 && before.x< -9);
    for (int i=0; i<120; ++i) {
        lab.step();
        lab.empty();
    }
}

void oversized() {
    for (V size : {V{.4f,.4f,2.52f},V{.4f,2.8f,.4f},V{3,.4f,.4f}}) {
        Lab lab;
        lab.physics.addObject(block({west.x+size.x*.5f+.06f,size.y*.5f,west.z},size));
        lab.step();
        lab.empty();
    }
}

void nearFrame() {
    for (const bool fromWest : {true,false}) {
        Lab lab;
        const V entry = fromWest ? west : east;
        const V exit = fromWest ? east : west;
        const float inward = fromWest ? 1.f : -1.f;
        const V start{entry.x+inward*.30f,.9f,entry.z+.97f};
        const V target{exit.x-inward*.46f,start.y,exit.z+.97f};
        const int id = lab.physics.addObject(block(start));
        const int obstacle = lab.physics.addObject(block(target,{.08f,.08f,.08f},0));
        lab.step();
        lab.empty();
        assert(std::abs(lab.physics.object(id).pos.x-start.x)<.001f);
        lab.physics.removeObject(obstacle);

        lab.step();
        const V end = lab.physics.object(id).pos;
        lab.crossed(id,{start.x,end.y,start.z},end);
        assert(std::abs(end.x-target.x)<.001f && std::abs(end.z-target.z)<.001f);
        lab.step();
        lab.empty();
    }
}

void simultaneous() {
    Lab lab;
    for (int i=0; i<10; ++i) {
        const V spot{west.x+.12f,.4f,west.z-.9f+.2f*i};
        lab.physics.addObject(block(spot,{.1f,.1f,.1f}));
    }
    lab.step();
    assert(lab.portals.crossings().size()==8);
    lab.step();
    assert(lab.portals.crossings().size()==2);
    lab.step();
    lab.empty();
}

void cartLoad() {
    Lab lab;
    const V centre{west.x+cart::size.x*.5f+.06f,-cart::floor,west.z};
    auto cartBody = block(centre,cart::size,cart::mass);
    cartBody.use = Use::Cart;
    const int id = lab.physics.addObject(cartBody);
    lab.step(-1,id);
    lab.empty();
    const int box = lab.physics.addObject(block(centre+up*(cart::deck+.2f)));
    lab.step();
    lab.empty();
    lab.physics.removeObject(box);
    lab.step();
    assert(lab.portals.crossings().size()==1 && lab.portals.crossings()[0].index==id);
}
} // namespace

int main() {
    walkThrough();
    playerRestrictions();
    throwThrough(5);
    throwThrough(60);
    exclusions();
    oversized();
    nearFrame();
    simultaneous();
    cartLoad();
    std::cout << "Portal tests passed\n";
}
