#include "player.hpp"

#include <cassert>
#include <iostream>

namespace {

using namespace office;

constexpr float tick = 1.0f / 120.0f;
constexpr float eyeHeight = 1.62f;
constexpr V side{1, 0, 0};

Level fixture() {
    Level level;
    level.solids.push_back({{{0, -0.10f, 0}}, {80, 0.20f, 80}});
    level.solids.push_back({{{0, 1.50f, -3}}, {4, 3, 0.10f}});
    level.solids.push_back({{{-5, 1.35f, -2}}, {2, 0.30f, 2}});
    level.solids.push_back({{{4, 0.09f, -2}}, {1, 0.18f, 1.5f}});
    return level;
}

void advance(Player &player, const Physics &physics, Motion input, int ticks) {
    for (int i = 0; i < ticks; ++i) player.step(physics, input, tick);
}

void view() {
    Player player;
    const Pose destination{{8, 4, -2}, compose(compose(ry(2.4f), rx(0.7f)), rz(0.3f))};
    player.warp(destination);
    assert(Vector3Distance(player.eye().pos, destination.pos) < 0.0001f);
    for (V axis : {front, up, side}) {
        assert(Vector3Distance(rotate(player.eye().rot, axis), rotate(destination.rot, axis)) < 0.0001f);
    }

    const Q vertical = compose(ry(2.1f), rx(PI / 2));
    player.warp({{}, vertical});
    assert(Vector3Distance(rotate(player.eye().rot, up), rotate(vertical, up)) < 0.0001f);

    player.warp({});
    player.turn({160, -100});
    V direction = rotate(player.eye().rot, front);
    assert(direction.x > 0.35f && direction.y > 0.24f && direction.z < -0.88f);
    player.turn({0, -100}, 0.0025f, true);
    assert(std::abs(rotate(player.eye().rot, front).y) < 0.0001f);
    player.kick(0.2f);
    assert(std::abs(rotate(player.eye().rot, front).y - std::sin(0.2f)) < 0.0001f);
}

void arrival() {
    Physics physics;
    physics.reset(fixture());
    Player player;
    const Pose spawn{{8,eyeHeight,8}};
    const Q gaze = compose(ry(-PI / 2), rx(0.35f));
    auto arrive = [&](V position) {
        const Pose result = player.arrival(physics, {position,gaze}, spawn);
        player.warp(result);
        assert(Vector3Distance(rotate(player.eye().rot,front), rotate(gaze,front)) < 0.0001f);
        return result.pos;
    };
    for (float offset : {0.f, 0.018f, -0.01f}) {
        const V clear{1,eyeHeight+offset,1};
        assert(Vector3Distance(arrive(clear), clear) < 0.0001f);
    }
    assert(Vector3Distance(arrive({1,0.95f,1}), V{1,eyeHeight,1}) < 0.001f);
    const V wall = arrive({0,eyeHeight,-3});
    assert(std::abs(wall.z+3) > 0.35f && std::abs(wall.z+3) < 1);
    for (V invalid : {V{100,eyeHeight,100}, V{NAN,eyeHeight,0}, V{0,-100,0}}) {
        assert(Vector3Distance(arrive(invalid), spawn.pos) < 0.001f);
    }
    const Pose invalidView = player.arrival(physics, {{0,eyeHeight,0},{NAN,0,0,0}}, spawn);
    assert(Vector3Distance(rotate(invalidView.rot,front), front) < 0.0001f);

    Entity crate;
    crate.mass = 8;
    crate.bounds = {{{0,0.5f,0}}, {0.8f,1,0.8f}};
    const int index = physics.addObject(crate);
    const V fixed = arrive({0,eyeHeight,0});
    assert(fixed.x > 0.71f && fixed.x < 1);
    assert(Vector3Distance(physics.object(index).pos, crate.bounds.pose.pos) < 0.0001f);
    advance(player, physics, {.forward = 1}, 30);
    assert(player.grounded() && player.eye().pos.x > fixed.x + 0.5f);

    physics.moveObject(index, {{8,0.5f,8}});
    const float distance = Vector3Distance(arrive({100,eyeHeight,100}), spawn.pos);
    assert(distance > 0.71f && distance < 1);
}

void walking(const Physics &physics) {
    Player player;
    player.warp({{0, eyeHeight, 0}});
    advance(player, physics, {}, 5);
    assert(player.grounded());

    advance(player, physics, {.forward = 1}, 100);
    const V stop = player.eye().pos;
    assert(stop.z < -2.50f && stop.z > -2.71f && player.speed() < 0.05f);
    advance(player, physics, {.forward = 1, .right = 0.5f}, 32);
    assert(player.eye().pos.x > 0.25f && player.eye().pos.z > -2.71f);

    player.warp({{9, eyeHeight, 0}});
    advance(player, physics, {}, 5);
    int steps = 0;
    float previousBob = player.eye(true).pos.y;
    for (int i = 0; i < 120; ++i) {
        const Step event = player.step(physics, {.forward = 1, .right = 1}, tick);
        steps += event.foot > 0;
        const float bob = player.eye(true).pos.y;
        assert(event.land == 0 && !event.jumped && std::abs(previousBob - bob) < 0.012f);
        assert(std::abs(bob - player.eye().pos.y) < 0.03f);
        previousBob = bob;
    }
    assert(steps >= 3 && steps <= 5 && player.stride() >= 0 && player.stride() < 2 * PI);
    assert(std::abs(player.speed() - 3.95f) < 0.03f);

    advance(player, physics, {.forward = 1, .right = 1, .run = true}, 36);
    assert(std::abs(player.speed() - 6.6f) < 0.03f);
    advance(player, physics, {.forward = 1, .walk = true}, 36);
    assert(std::abs(player.speed() - 2) < 0.03f);
    advance(player, physics, {.right = 0.4f}, 36);
    assert(std::abs(player.speed() - 0.4f * 3.95f) < 0.03f);
    advance(player, physics, {}, 36);
    assert(player.speed() < 0.01f);
    assert(Vector3Distance(player.eye(true).pos, player.eye().pos) < 0.0001f);
}

void crouching(const Physics &physics) {
    Player player;
    player.warp({{-5, eyeHeight, 0}});
    advance(player, physics, {.forward = 1}, 60);
    assert(player.eye().pos.z > -1);

    const float start = player.eye().pos.y;
    advance(player, physics, {.forward = 1, .crouch = true}, 1);
    assert(player.crouched() && player.eye().pos.y < start && player.eye().pos.y > start - 0.15f);
    advance(player, physics, {.forward = 1, .crouch = true}, 108);
    assert(player.eye().pos.z < -1.7f && player.eye().pos.z > -2.8f);
    assert(std::abs(player.eye().pos.y - 0.95f) < 0.035f);

    advance(player, physics, {}, 60);
    assert(player.crouched() && player.grounded() && player.eye().pos.y < 1.2f);
    advance(player, physics, {.forward = -1}, 150);
    assert(!player.crouched() && player.grounded() && player.eye().pos.z > -0.6f);
    assert(std::abs(player.eye().pos.y - eyeHeight) < 0.035f);
}

void stair(const Physics &physics) {
    Player player;
    player.warp({{4, eyeHeight, 0}});
    advance(player, physics, {}, 5);
    float previous = player.eye().pos.y;
    float highest = previous;
    for (int i = 0; i < 114; ++i) {
        player.step(physics, {.forward = 1}, tick);
        const float y = player.eye().pos.y;
        assert(std::abs(y - previous) < 0.06f);
        previous = y;
        highest = std::max(y, highest);
    }
    assert(highest > eyeHeight + 0.13f && player.eye().pos.z < -3.2f);
    assert(player.grounded() && std::abs(player.eye().pos.y - eyeHeight) < 0.035f);
}

void jumping(const Physics &physics) {
    Player player;
    player.warp({{8, eyeHeight, 0}});
    advance(player, physics, {.forward = 1}, 28);
    const float launch = player.eye().pos.y;
    float apex = launch;
    int jumps = 0, lands = 0;
    for (int i = 0; i < 144; ++i) {
        const Step event = player.step(physics, {.right = i < 25 ? 1.0f : 0.0f, .jump = true}, tick);
        if (i == 0) assert(event.jumped && !player.grounded());
        if (!player.grounded()) assert(event.foot == 0);
        jumps += event.jumped;
        lands += event.land > 0;
        apex = std::max(apex, player.eye().pos.y);
    }
    assert(jumps == 1 && lands == 1 && player.grounded());
    assert(apex > launch + 0.60f && apex < launch + 0.85f);
    assert(player.eye().pos.x > 8.3f && player.eye().pos.z < -2);
    player.step(physics, {}, tick);
    assert(player.step(physics, {.jump = true}, tick).jumped);
}

void flying(const Physics &physics) {
    Player player;
    player.warp({{0, eyeHeight, 0}});
    player.fly(true);
    advance(player, physics, {.forward = 1}, 135);
    assert(player.flying() && !player.grounded() && player.eye().pos.z < -4);
    const float start = player.eye().pos.y;
    advance(player, physics, {.jump = true}, 55);
    const float raised = player.eye().pos.y;
    assert(raised > start + 1.5f);
    advance(player, physics, {.crouch = true}, 72);
    assert(!player.crouched() && player.eye().pos.y < raised - 1.5f);

    player.warp({{5, 4, 0}, rx(PI / 4)});
    advance(player, physics, {.forward = 1}, 100);
    const V moved = player.eye().pos - V{5, 4, 0};
    assert(moved.y > 1.9f && std::abs(moved.y + moved.z) < 0.001f);
    const Pose before = player.eye();
    player.fly(false);
    assert(!player.flying() && Vector3Distance(player.eye().pos, before.pos) < 0.001f);
    advance(player, physics, {}, 150);
    assert(player.grounded() && std::abs(player.eye().pos.y - eyeHeight) < 0.035f);
}

void fastTurn(const Physics &physics) {
    Player player;
    player.warp({{8, eyeHeight, 0}});
    advance(player, physics, {.forward = 1}, 60);
    const V before = player.eye().pos;
    player.turn({PI / (2 * 0.0025f), 0});
    assert(rotate(player.eye().rot, front).x > 0.999f);
    advance(player, physics, {.forward = 1}, 18);
    const V moved = player.eye().pos - before;
    assert(moved.x > 0.30f && moved.z > -0.28f);
    assert(std::abs(player.speed() - 3.95f) < 0.03f);
}

} // namespace

int main() {
    Physics physics;
    physics.reset(fixture());
    view();
    arrival();
    walking(physics);
    crouching(physics);
    stair(physics);
    jumping(physics);
    flying(physics);
    fastTurn(physics);
    std::cout << "Player tests passed\n";
}
