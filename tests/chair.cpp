#include "physics.hpp"

#include <cassert>
#include <iostream>
#include <limits>

using namespace office;

namespace {

constexpr float tick = 1.f / 120;

float bottom(const Entity &chair, Pose pose) {
    float lowest = pose.pos.y;
    for (const auto &piece : chair.parts.pieces) {
        const Pose frame = pose.at(piece.pose.pos, piece.pose.rot);
        const V axis = rotate(QuaternionInvert(frame.rot), up);
        const V size = piece.size;
        const float width = piece.shape == Shape::Cylinder ? std::hypot(axis.x, axis.z) * size.x :
            std::abs(axis.x) * size.x + std::abs(axis.z) * size.z;
        lowest = std::min(lowest, frame.pos.y - (std::abs(axis.y) * size.y + width) * .5f);
    }
    return lowest;
}

void fall(Physics &physics, const Level &level, const Person &person) {
    physics.reset(level);
    const auto sizes = makeStaff(person).sizes;
    const auto &chair = level.objects.front();
    const Pose home = chair.bounds.pose;
    int sounds = 0;
    bool stronger = false;
    Pose rest{};
    for (int i = 0; i < 1200; ++i) {
        physics.staff(0, animate(person, {}, i * tick, 0, 0, 0), sizes);
        if (i == 120) physics.topple(0, Chest, {0,11,-58});
        if (i == 220) {
            const V point = physics.object(0).point({.19f,.43f,.23f});
            physics.push({HitKind::Object, 0, Chest, point}, rotate(ry(1.75f * PI), front) * 31);
        }
        physics.step(tick);
        const Pose pose = physics.object(0);
        if (i < 120) {
            assert(Vector3Distance(pose.pos, home.pos) < .003f);
            assert(Vector4DistanceSqr(pose.rot, home.rot) < .00001f);
        }
        if (i == 960) rest = pose;
        if (i > 960) {
            assert(Vector3DistanceSqr(rest.pos, pose.pos) == 0);
            assert(Vector4DistanceSqr(rest.rot, pose.rot) == 0);
        }
        bool floorHit = false, employeeHit = false;
        for (const auto &contact : physics.contacts()) {
            assert(i >= 120 && i < 720);
            assert(contact.speed > contact.previousSpeed);
            if (contact.previousSpeed > 0) stronger = true;
            if (contact.object != 0) continue;
            bool &seen = contact.employee == 0 ? employeeHit : floorHit;
            assert(!seen);
            seen = true;
            if (contact.speed > 1.6f && contact.previousSpeed <= 1.6f) ++sounds;
        }
    }
    assert(physics.fallen(0) && std::abs(rotate(rest.rot, up).y) < .8f);
    assert(bottom(chair, rest) > -.003f);
    assert(stronger && sounds >= 1 && sounds <= 6);

    // Restore while the chair has both linear and angular momentum.
    physics.push({HitKind::Object, 0, Chest, rest.point({.2f,.4f,0})}, {0,32,12});
    physics.recover(0);
    physics.moveObject(0, home);
    for (int i = 0; i < 480; ++i) {
        physics.staff(0, animate(person, {}, i * tick, 0, 0, 0), sizes);
        physics.step(tick);
        assert(physics.contacts().empty());
        const Pose pose = physics.object(0);
        assert(Vector3Distance(pose.pos, home.pos) < .003f);
        assert(Vector4DistanceSqr(pose.rot, home.rot) < .00001f);
    }
}

void clearance(Physics &physics, Level &suite, const Person &person) {
    const auto &station = suite.stations.at(0);
    const int chair = station.chair;
    const Pose home = suite.objects.at(chair).bounds.pose;
    suite.solids.push_back({station.seat.at({0,-.1f,0}), {10,.2f,10}});
    physics.reset(suite);
    const auto sizes = makeStaff(person).sizes;
    physics.staff(0, animate(person, station.seat, 0, 0, 0, 0), sizes);
    assert(physics.canRestoreChair(chair, 0, home));
    assert(physics.grab({HitKind::Object, chair, Chest, home.pos}));
    assert(!physics.canRestoreChair(chair, 0, home));
    physics.release({});
    assert(!physics.canRestoreChair(-1, 0, home));
    assert(!physics.canRestoreChair(chair, -1, home));
    assert(!physics.canRestoreChair(chair, 1, home));
    Pose invalid = home;
    invalid.pos.z = std::numeric_limits<float>::quiet_NaN();
    assert(!physics.canRestoreChair(chair, 0, invalid));
    assert(physics.canRestoreChair(chair, 0, home.at({0,-.002f,0})));
    assert(!physics.canRestoreChair(chair, 0, home.at({0,-.02f,0})));

    physics.moveObject(chair, home.at({2,0,0}));
    physics.topple(0, Chest, {0,0,4});
    assert(physics.canRestoreChair(chair, 0, home));
    Entity item;
    item.mass = 1;
    item.bounds = {home.at({.17f,-.07f,0}), {.05f,.05f,.05f}};
    const int box = physics.addObject(item);
    assert(!physics.canRestoreChair(box, 0, home));
    assert(!physics.canRestoreChair(chair, 0, home));
    // The opening below the pan is inside the bounds but outside the chair.
    physics.moveObject(box, home.at({.17f,-.25f,0}));
    assert(physics.canRestoreChair(chair, 0, home));
    physics.removeObject(box);

    // A shallow overlap under the seat pan is not a floor contact.
    Entity shelf;
    shelf.bounds = {home.at({.17f,-.135f,0}), {.05f,.05f,.05f}};
    const int support = physics.addObject(shelf);
    assert(!physics.canRestoreChair(chair, 0, home));
    physics.removeObject(support);

    item.solid = false;
    const int held = physics.addObject(item);
    assert(physics.canRestoreChair(chair, 0, home));
    assert(physics.grab({HitKind::Object, held, Chest, item.bounds.pose.pos}));
    assert(!physics.canRestoreChair(chair, 0, home));
    physics.release({});
    physics.removeObject(held);

    auto other = animate(person, station.seat.at({3,0,0}), 0, 0, 0, 0);
    other[LForearm] = item.bounds.pose;
    physics.staff(1, other, sizes);
    assert(!physics.canRestoreChair(chair, 0, home));
    physics.topple(1, Chest, {0,0,4});
    assert(!physics.canRestoreChair(chair, 0, home));
    physics.removeObject(chair);
    assert(!physics.canRestoreChair(chair, 0, home));
}

void landings(Physics &physics, Level level) {
    Entity chair = level.objects.front();
    level.objects.front().bounds.pose.pos = {-2,.65f,0};
    chair.bounds.pose.pos = {2,.65f,0};
    level.objects.push_back(chair);
    // Both sets of wheels hit together. Reset before the previous impacts expire.
    for (int run = 0; run < 2; ++run) {
        physics.reset(level);
        for (int i = 0; i < 2; ++i)
            physics.push({HitKind::Object, i, Chest, physics.object(i).pos}, {0,-18,0});
        for (int i = 0; i < 10; ++i) physics.step(tick);
        const auto contacts = physics.contacts();
        assert(contacts.size() == 2);
        assert(contacts[0].object != contacts[1].object);
        for (const auto &contact : contacts) {
            assert(contact.speed > 2 && contact.previousSpeed == 0);
        }
    }
    for (int i = 0; i < 240; ++i) physics.step(tick);
    assert(physics.contacts().empty());
    physics.push({HitKind::Object, 0, Chest, physics.object(0).pos}, {0,31,0});
    for (int i = 0; i < 240; ++i) physics.step(tick);
    const auto contacts = physics.contacts();
    assert(!contacts.empty());
    assert(contacts.front().object == 0 && contacts.front().previousSpeed == 0);
    assert(contacts.front().speed > 2);
}

void corner(Physics &physics) {
    // Both surfaces have the architecture tag. The same object must hit each one.
    Level level;
    level.solids.push_back({{{0,-.1f,0}}, {10,.2f,10}});
    level.solids.push_back({{{-.1f,2,0}}, {.2f,4,10}});
    auto &box = level.objects.emplace_back();
    box.mass = 1;
    box.bounds = {{{.3f,.3f,0}}, {.4f,.4f,.4f}};
    physics.reset(level);
    physics.push({HitKind::Object, 0, Chest, box.bounds.pose.pos}, {-5,-5,0});
    for (int i = 0; i < 10; ++i) physics.step(tick);
    const auto contacts = physics.contacts();
    assert(contacts.size() == 2);
    assert(std::abs(Vector3DotProduct(contacts[0].normal, contacts[1].normal)) < .01f);
}

} // namespace

int main() {
    Snapshot snapshot;
    auto &person = snapshot.people.emplace_back();
    person.id = "chair";
    person.desk = 0;
    Level suite;
    addOffice(suite, snapshot, Suite{person.id, {}, {{}, ry(PI * .5f)}});
    const auto &station = suite.stations.at(0);
    Level level;
    level.stations.push_back({person.id, {}, 0});
    level.solids.push_back({{{0,-.1f,0}}, {40,.2f,40}});
    auto &chair = level.objects.emplace_back(suite.objects.at(station.chair));
    chair.bounds.pose.pos = station.seat.local(chair.bounds.pose.pos);
    chair.bounds.pose.rot = compose(QuaternionInvert(station.seat.rot), chair.bounds.pose.rot);
    Physics physics;
    clearance(physics, suite, person);
    fall(physics, level, person);
    landings(physics, level);
    corner(physics);
    std::cout << "Chair tests passed\n";
}
