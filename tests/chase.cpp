#include "chase.hpp"
#include "equipment.hpp"

#include <cassert>
#include <iostream>

namespace {

using namespace office;

constexpr float tick = 1.f / 60;
constexpr Pose eye{{0,1.62f,0}};

void centred(Pose view, V target) {
    const V local = view.local(target);
    assert(local.z < 0);
    assert(std::hypot(local.x, local.y) < -local.z * 0.0001f);
}

void framing(Physics &physics) {
    physics.reset({});
    Chase chase;
    const auto view = chase.view(physics, eye, {}, tick);
    assert(view && view->pos.x > 0.5f && view->pos.y > eye.pos.y);
    centred(*view, eye.point(front * 60));
    for (V point : {V{-0.2f,0,0.15f}, V{0.2f,0,0.15f}, V{0,1.83f,0}}) {
        const V p = view->local(point);
        assert(std::abs(p.y) < -p.z * std::tan(equipment::field * DEG2RAD / 2));
    }

    Hit hit{.kind = HitKind::Object, .point = {0.1f,1.51f,-2}};
    const auto near = chase.view(physics, eye, hit, tick);
    assert(near && Vector3Distance(near->pos, view->pos) < 0.0001f);
    centred(*near, hit.point);
    const V head = near->local(eye.pos);
    assert(std::hypot(head.x, head.y) > 0.15f);

    for (float pitch : {-PI / 2, PI / 2, PI / 2 + 0.001f, PI}) {
        Pose turned{eye.pos, compose(compose(ry(1.7f),rx(pitch)),rz(0.35f))};
        hit.point = turned.point(front * 3);
        const auto camera = chase.view(physics, turned, hit, tick);
        assert(camera);
        centred(*camera, hit.point);
        assert(Vector3DotProduct(rotate(camera->rot,up), rotate(turned.rot,up)) > 0.98f);
    }
}

void overheadSign(Physics &physics) {
    Level level;
    level.solids.push_back({{{0,2.965f,7.50f}}, {2.60f,.63f,.226f}});
    physics.reset(level);
    Pose player{{0,1.62f,4.f}};
    Chase chase;
    const auto under = chase.view(physics,player,{},tick);
    assert(under && under->pos.z > 7.7f && under->pos.y < 2.65f);
    player.rot = rx(-.23f);
    const auto blocked = chase.view(physics,player,{},tick);
    assert(blocked && blocked->pos.z < 7.38f);
    centred(*blocked,player.point(front * 60));
}

void signSupport(Physics &physics) {
    constexpr float depth = .045f;
    const float top = depth * std::tan(equipment::field * DEG2RAD / 2);
    for (float pitch : {0.f, -.32f}) {
        const Pose player{eye.pos,rx(pitch)};
        physics.reset({});
        const auto open = Chase{}.view(physics,player,{},tick);
        assert(open);
        const V corner = open->point({top * 20 / 9,top,-depth});
        Level level;
        // A 30 mm hanger intersects the corner but misses the old grid of rays.
        level.solids.push_back({{{corner.x-.009f,corner.y,corner.z}}, {.03f,.18f,.03f}});
        physics.reset(level);
        const auto view = Chase{}.view(physics,player,{},tick);
        assert(view && view->pos.z < corner.z-.015f);
        centred(*view,player.point(front * 60));
    }
}

void doorway(Physics &physics) {
    Level level;
    level.solids.push_back({{{0,1.5f,-3}}, {4,3,0.1f}});
    physics.reset(level);
    Chase chase;
    const Hit target = physics.pick({eye.pos,front}, 60);
    assert(target.kind == HitKind::Wall);
    const auto open = chase.view(physics, eye, target, tick);
    assert(open);

    Entity door;
    door.mass = 8;
    door.bounds = {{{0,1.5f,2}}, {2,3,0.05f}};
    const int index = physics.addObject(door);
    const auto closed = chase.view(physics, eye, target, 0);
    assert(closed && closed->pos.z > 1.7f && closed->pos.z < 1.9f);
    centred(*closed, target.point);
    physics.moveObject(index, {{0,1.5f,0.5f}});
    assert(!chase.view(physics, eye, target, tick));
    physics.moveObject(index, {{0,1.5f,0.1f}});
    assert(!chase.view(physics, eye, target, tick));
    physics.removeObject(index);
    assert(!chase.view(physics, eye, target, tick));
    for (int i = 0; i < 10; ++i) chase.view(physics, eye, target, tick);
    const auto returning = chase.view(physics, eye, target, tick);
    assert(returning && returning->pos.z > 1 && returning->pos.z < open->pos.z);
    for (int i = 0; i < 120; ++i) chase.view(physics, eye, target, tick);
    assert(Vector3Distance(chase.view(physics, eye, target, tick)->pos, open->pos) < 0.001f);

    // A jamb grazes the right edge, leaving the centre ray clear.
    level.solids.push_back({{{0.9f,1.5f,2}}, {1,3,0.05f}});
    physics.reset(level);
    assert(physics.pick({eye.pos, open->pos - eye.pos}, 4).kind == HitKind::Miss);
    const auto edge = chase.view(physics, eye, target, tick);
    assert(edge && edge->pos.z < 1.9f);
}

} // namespace

int main() {
    office::Physics physics;
    framing(physics);
    overheadSign(physics);
    signSupport(physics);
    doorway(physics);
    std::cout << "Chase camera tests passed\n";
}
