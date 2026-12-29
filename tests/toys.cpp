#include "toys.hpp"

#include <cassert>
#include <iostream>

namespace {
using namespace office;

constexpr float tick = 1.f/120;
constexpr V muzzle{0,1.5f,0};
constexpr Tool tools[]{Tool::Stapler,Tool::Band,Tool::Plane,Tool::Extinguisher};

ToyImpact firstContact(Toys &toys, const Physics &world) {
    for (int i = 0; i < 400 && !toys.flying().empty(); ++i) {
        toys.step(world,tick);
        if (!toys.impacts().empty()) return toys.impacts().front();
    }
    assert(false);
    return {};
}

void targets() {
    Physics world;
    Level room;
    room.stations.resize(1);
    Entity target;
    target.bounds = {{{0,1.5f,-3}},{2,2,.1f}};
    target.mass = 4;
    room.objects.push_back(target);
    room.solids.push_back({{{0,1.5f,-1.031f}},{2,2,.012f}});
    world.reset(room);
    Toys toys;
    for (auto tool : tools) {
        toys.clear();
        assert(toys.launch(tool,muzzle,front));
        const auto impact = firstContact(toys,world);
        assert(impact.tool == tool && impact.hit.kind == HitKind::Wall);
        assert(std::abs(impact.hit.point.z+1.025f) < .001f);
        assert(impact.velocity.z < 0 && impact.hit.normal.z > .99f);
        assert(impact.bounced == (tool == Tool::Band));
        if (impact.bounced) {
            const auto &band = toys.flying().front();
            assert(band.velocity.z > 0 && band.velocity.z < -impact.velocity.z);
            assert(band.point.z > impact.hit.point.z);
        }
        toys.step(world,0);
        assert(toys.impacts().empty());
    }

    room.solids.clear();
    world.reset(room);
    toys.clear();
    assert(toys.launch(Tool::Stapler,muzzle,front));
    auto hit = firstContact(toys,world).hit;
    assert(hit.kind == HitKind::Object && hit.index == 0 && std::abs(hit.point.z+2.95f) < .001f);

    Skeleton pose;
    std::array<V,BoneCount> sizes;
    sizes.fill({.3f,.4f,.3f});
    for (int i = 0; i < BoneCount; ++i) pose[i].pos = {float(i+2),1,0};
    pose[Head].pos = {0,1.46f,-2};
    world.staff(0,pose,sizes);
    for (auto tool : tools) {
        toys.clear();
        assert(toys.launch(tool,muzzle,front));
        const auto contact = firstContact(toys,world);
        assert(contact.hit.kind == HitKind::Person && !contact.bounced);
        assert(contact.hit.index == 0 && contact.hit.bone == Head);
        assert(!world.fallen(0));
    }
}

void rebounds() {
    Level room;
    for (float z : {-.025f,.025f}) room.solids.push_back({{{0,1.5f,z}},{2,2,.01f}});
    Physics world;
    world.reset(room);
    Toys toys;
    for (size_t i = 0; i < Toys::capacity; ++i) assert(toys.launch(Tool::Band,muzzle,front));
    assert(!toys.launch(Tool::Band,muzzle,front));
    toys.step(world,2*tick);
    assert(toys.flying().empty());
    assert(toys.impacts().size() == 3*Toys::capacity);
    size_t bounced = 0;
    for (const auto &contact : toys.impacts()) {
        assert(contact.hit.kind == HitKind::Wall);
        assert(contact.hit.point.z*contact.velocity.z > 0);
        if (contact.bounced) ++bounced;
    }
    assert(bounced == 2*Toys::capacity);
}

void flight(Tool tool, float minimum, float maximum) {
    Physics world;
    world.reset({});
    Toys toys;
    assert(toys.launch(tool,muzzle,front));
    float range = 0, drop = 0, time = 0;
    bool left = false, right = false;
    for (int i = 0; i < 420 && !toys.flying().empty(); ++i) {
        const auto m = toys.flying().front();
        if (m.point.y >= 0) range = -m.point.z;
        left |= m.velocity.x < -.15f;
        right |= m.velocity.x > .15f;
        drop = muzzle.y-m.point.y;
        toys.step(world,tick);
        time += tick;
        assert(toys.impacts().empty());
        if (!toys.flying().empty()) assert(Vector3Distance(toys.flying().front().previous,m.point) < .0001f);
    }
    std::cout << "Tool " << int(tool) << ": range " << range << " m, lifetime " << time
              << " s, final drop " << drop << " m" << std::endl;
    assert(toys.flying().empty() && drop > .5f);
    assert(range >= minimum && range <= maximum);
    if (tool == Tool::Plane) assert(left && right && drop > 1.5f);
}

void spray() {
    Physics world;
    world.reset({});
    Toys burst, split;
    for (auto *toys : {&burst,&split}) {
        assert(toys->launch(Tool::Extinguisher,muzzle,front));
        assert(toys->launch(Tool::Extinguisher,muzzle,front));
        assert(toys->flying().size() == 6);
    }
    assert(Vector3Distance(burst.flying()[1].velocity,burst.flying()[4].velocity) > 2);
    for (int i = 0; i < 12; ++i) {
        burst.step(world,4*tick);
        for (int j = 0; j < 8; ++j) split.step(world,tick*.5f);
    }
    const auto foam = burst.flying();
    assert(foam.size() == 6 && split.flying().size() == 6);
    for (size_t i = 0; i < foam.size(); ++i)
        assert(Vector3Distance(foam[i].point,split.flying()[i].point) < .00001f);
    const float width = foam[1].point.x-foam[2].point.x;
    std::cout << "Foam at 0.4 s: width " << width << " m, drift " << foam[0].point.x << " m\n";
    assert(width > .7f && width < .95f && foam[0].point.x > .1f);
    assert(foam[0].velocity.z > -7.f);
    burst.clear();
    assert(burst.flying().empty() && burst.impacts().empty());
    assert(burst.launch(Tool::Extinguisher,muzzle,up));
    burst.step(world,tick);
    for (auto &m : burst.flying()) assert(std::isfinite(Vector3Length(m.point)));
}

void limits() {
    Physics world;
    world.reset({});
    Toys toys;
    assert(!toys.launch(Tool::Hands,muzzle,front));
    assert(!toys.launch(Tool::Plane,muzzle,{}));
    for (size_t i = 0; i < Toys::capacity-1; ++i) assert(toys.launch(Tool::Plane,muzzle,front));
    assert(!toys.launch(Tool::Extinguisher,muzzle,front));
    assert(toys.flying().size() == Toys::capacity-1);
    toys.step(world,99);
    assert(std::abs(toys.flying().front().age-8*tick) < .00001f);
    toys.clear();
    for (int i = 0; i < 60; ++i) {
        assert(toys.launch(Tool::Extinguisher,muzzle,front));
        toys.step(world,8*tick);
    }
}

} // namespace

int main() {
    targets();
    rebounds();
    flight(Tool::Stapler,9,10);
    flight(Tool::Band,8,10);
    flight(Tool::Plane,14,18);
    flight(Tool::Extinguisher,4,6);
    spray();
    limits();
}
