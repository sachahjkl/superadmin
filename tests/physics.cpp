#include "physics.hpp"
#include "grumbo_model.hpp"

#include <cassert>
#include <future>
#include <iostream>

namespace {

using namespace office;

constexpr float tick = 1.0f / 120;
constexpr float eye = 1.66f;
constexpr float radius = 0.30f;

Bounds bounds(V centre, V size) { return {{centre}, size}; }

Entity prop(const char *key, V centre, V size, float mass = 0, bool solid = true) {
    Entity entity;
    entity.key = key;
    entity.bounds = bounds(centre, size);
    entity.mass = mass;
    entity.solid = solid;
    return entity;
}

void advance(Physics &physics, int ticks) {
    for (int i = 0; i < ticks; ++i) physics.step(tick);
}

Level fixture() {
    Level level;
    level.solids.push_back(bounds({0,-0.1f,0}, {20,0.2f,20}));
    level.solids.push_back(bounds({2,1,0}, {0.1f,2,5}));
    level.solids.push_back(bounds({-3,0.85f,1}, {1.8f,0.2f,1.8f}));
    level.solids.push_back(bounds({0,0.08f,2}, {1.5f,0.16f,1.0f}));
    level.objects.push_back(prop("chair", {-1,1.3f,-3}, {0.6f,0.6f,0.6f}, 6));
    level.objects.push_back(prop("glass", {0,1.05f,-2}, {1.4f,2.1f,0.02f}));
    level.objects.push_back(prop("switch", {0,1.45f,-1}, {0.20f,0.20f,0.03f}, 0, false));
    level.objects.back().use = Use::Switch;
    level.stations.resize(1);
    return level;
}

Skeleton employee() {
    Skeleton pose;
    constexpr V centres[] = {
        {0,0.94f,0}, {0,1.22f,0}, {0,1.55f,0},
        {-0.24f,1.22f,0}, {-0.24f,0.97f,0}, {0.24f,1.22f,0}, {0.24f,0.97f,0},
        {-0.105f,0.69f,0}, {-0.105f,0.28f,0}, {0.105f,0.69f,0}, {0.105f,0.28f,0}
    };
    for (int i = 0; i < BoneCount; ++i) pose[i].pos = centres[i] + V{0,0,-3};
    return pose;
}

constexpr std::array<V, BoneCount> sizes = {
    V{0.33f,0.24f,0.26f}, {0.38f,0.39f,0.25f}, {0.24f,0.24f,0.24f},
    {0.12f,0.28f,0.12f}, {0.10f,0.25f,0.11f}, {0.12f,0.28f,0.12f}, {0.10f,0.25f,0.11f},
    {0.16f,0.44f,0.18f}, {0.145f,0.44f,0.16f}, {0.16f,0.44f,0.18f}, {0.145f,0.44f,0.16f},
};

void standing(Physics &physics) {
    const auto floor = physics.standing({0,0.02f,-1}, eye, radius);
    assert(floor && std::abs(floor->y) < 0.001f); // The switch only accepts picks.
    assert(!physics.standing({2,0,0}, eye, radius));
    assert(!physics.standing({0,0,-2}, eye, radius));
    assert(!physics.standing({-3,0,1}, eye, radius));
    assert(!physics.standing({11,0,0}, eye, radius));
    const auto step = physics.standing({0,0,2}, eye, radius);
    assert(step && std::abs(step->y - 0.16f) < 0.001f);

    Physics enclosed;
    Level level;
    level.solids.push_back(bounds({0,-0.1f,0}, {8,0.2f,8}));
    for (float sign : {-1.f,1.f}) {
        level.solids.push_back(bounds({0.5f*sign,1,0}, {0.1f,2,1}));
        level.solids.push_back(bounds({0,1,0.5f*sign}, {1,2,0.1f}));
    }
    enclosed.reset(level);
    assert(!enclosed.standing({}, eye, radius));
}

void walking(Physics &physics) {
    bool grounded = false;
    const V floor = physics.move({0,2,0}, {0,-4,0}, eye, radius, grounded);
    assert(grounded && std::abs(floor.y) < 0.04f);
    const V slide = physics.move(floor, {3,-0.03f,0.9f}, eye, radius, grounded);
    assert(grounded && slide.x > 1.5f && slide.x < 1.67f && slide.z > 0.65f);

    V steps = floor;
    for (int i = 0; i < 17; ++i) {
        steps = physics.move(steps, {0,-0.01f,0.12f}, eye, radius, grounded);
    }
    assert(grounded && steps.y > 0.12f && steps.y < 0.20f && steps.z > 1.8f);

    const V blocked = physics.move({-3,0,-0.5f}, {0,-0.01f,2}, eye, radius, grounded);
    const V crouched = physics.move({-3,0,-0.5f}, {0,-0.01f,2}, 0.68f, radius, grounded);
    assert(blocked.z < 0 && crouched.z > 1.3f);
    const V inside = physics.move(crouched, {0,-0.01f,-0.5f}, eye, radius, grounded);
    assert(grounded && inside.z > 0.8f && inside.z < 1.2f);

    const Ray switchRay{{0,1.45f,0}, front};
    const auto pick = physics.pick(switchRay, 4);
    assert(pick.kind == HitKind::Object && pick.index == 2);
    const V throughSwitch = physics.move(floor, {0,-0.02f,-3}, eye, radius, grounded);
    assert(grounded && throughSwitch.z < -1.5f && throughSwitch.z > -1.72f);
}

void objects(Physics &physics) {
    advance(physics, 300);
    assert(std::abs(physics.object(0).pos.y - 0.30f) < 0.04f);
    const auto hits = physics.contacts();
    assert(std::any_of(hits.begin(), hits.end(), [](const Contact &contact) {
        return contact.object == 0 && contact.speed > 2 && std::abs(contact.point.y) < 0.05f;
    }));
    assert(physics.contacts().empty());
    assert(physics.pick({{0,1,0},{4,0,0}}, 6).kind == HitKind::Wall);
    const auto chair = physics.pick({{-1,0.3f,0},front}, 4);
    assert(chair.kind == HitKind::Object && chair.index == 0);
    assert(physics.grab(chair) && physics.holding());
    physics.drag({-1,1.4f,-1});
    advance(physics, 160);
    assert(physics.object(0).pos.y > 0.8f && physics.object(0).pos.z > -1.7f);
    const auto orientation = physics.object(0).rot;
    physics.turnLoad(ry(PI*.5f));
    advance(physics, 95);
    assert(std::abs(Vector4DotProduct(physics.object(0).rot,compose(ry(PI*.5f),orientation)))>.98f);
    const auto beforeThrow = physics.object(0).pos;
    physics.release({0,0,27});
    assert(!physics.holding());
    advance(physics, 30);
    assert(physics.object(0).pos.z > beforeThrow.z + 0.55f);

    const int crate = physics.addObject(prop("crate", {3,1.2f,0}, {0.4f,0.4f,0.4f}, 2));
    assert(crate == 3 && physics.present(crate));
    advance(physics, 120);
    assert(std::abs(physics.object(crate).pos.y - 0.2f) < 0.03f);
    const auto crateHit = physics.pick({{3,0.2f,1}, front}, 2);
    assert(crateHit.kind == HitKind::Object && crateHit.index == crate);
    physics.push(crateHit, {-25,0,0});
    float nearest = physics.object(crate).pos.x;
    for (int i = 0; i < 55; ++i) {
        physics.step(tick);
        const auto x = physics.object(crate).pos.x;
        assert(x > 2.2f);
        nearest = std::min(nearest, x);
    }
    assert(nearest < 2.85f);
    physics.moveObject(crate, {{5,1.2f,0},ry(0.35f)});
    assert(std::abs(physics.object(crate).pos.x - 5) < 0.001f);
    advance(physics, 110);
    assert(std::abs(physics.object(crate).pos.x - 5) < 0.04f);
    assert(physics.grab(physics.pick({{5,0.2f,1},front}, 2)));
    physics.removeObject(crate);
    assert(!physics.present(crate) && !physics.holding());
    assert(physics.addObject(prop("new crate", {5,2,0}, {0.4f,0.4f,0.4f}, 2)) == 4);
}

void ragdoll(Physics &physics) {
    const auto standing = employee();
    physics.staff(0, standing, sizes);
    const Ray ray{{0,1.22f,0}, front};
    const auto pane = physics.pick(ray, 6);
    assert(pane.kind == HitKind::Object && pane.index == 1 && pane.distance < 2);
    physics.removeObject(pane.index);
    assert(!physics.present(pane.index) && physics.present(2));
    const auto chest = physics.pick(ray, 6);
    assert(chest.kind == HitKind::Person && chest.index == 0 && chest.bone == Chest);
    assert(chest.distance > 2 && chest.normal.z > 0.9f);

    physics.topple(chest.index, chest.bone, {0,0,-45});
    assert(physics.fallen(0));
    advance(physics, 90);
    const auto falling = physics.pose(0);
    assert(falling[Head].pos.y < 1.25f);
    Skeleton newAnimation = standing;
    for (auto &bone : newAnimation) bone.pos.x += 1;
    physics.staff(0, newAnimation, sizes);
    assert(Vector3Distance(falling[Head].pos, physics.pose(0)[Head].pos) < 0.001f);
    advance(physics, 180);
    const auto down = physics.pose(0);
    assert(down[Chest].pos.y < 0.55f && down[Head].pos.y > 0.07f);
    assert(Vector3Distance(down[Head].pos, down[Chest].pos) < 0.45f);
    assert(Vector3Distance(down[LForearm].pos, down[LArm].pos) < 0.32f);
    assert(Vector3Distance(down[RShin].pos, down[RThigh].pos) < 0.46f);
    assert(physics.grab({HitKind::Person,0,LForearm,down[LForearm].pos}));
    assert(!physics.recover(0) && physics.fallen(0) && physics.holding());
    physics.release({});
    assert(physics.recover(0) && !physics.fallen(0));
    assert(!physics.recover(0));
    const auto from = physics.pose(0);
    for (int i=0;i<BoneCount;++i) {
        assert(Vector3Distance(from[i].pos,down[i].pos)<.00001f);
        assert(std::abs(Vector4DotProduct(from[i].rot,down[i].rot))>.99999f);
    }
    physics.staff(0,newAnimation,sizes);
    advance(physics, 30);
    assert(physics.pick({{1,1.22f,0},front}, 6).kind == HitKind::Person);
}

void handoff(Physics &physics) {
    Person person;
    const auto human = makeStaff(person).sizes;
    const auto goblin = makeGrumbo().sizes;
    physics.reset({});
    auto check = [&](const Skeleton &pose, const auto &dimensions) {
        physics.staff(0,pose,dimensions);
        physics.topple(0,Head,{});
        physics.step(tick);
        const auto next = physics.pose(0);
        for (int i = 0; i < BoneCount; ++i) {
            const float speed = Vector3Distance(next[i].pos,pose[i].pos)/tick;
            const auto q = compose(QuaternionInvert(pose[i].rot),next[i].rot);
            const float turn = 2*std::acos(std::min(1.f,std::abs(q.w)));
            assert(speed < .3f && turn < .02f);
        }
        physics.recover(0);
    };
    for (int action = 0; action < 12; ++action) {
        for (int sample = 0; sample < 24; ++sample) {
            const float stand = float(sample % 3)/2, recoil = float(sample % 2);
            const float look = sample < 12 ? -1.23f : 1.23f;
            person.duty = Duty(action % 8);
            const auto pose = action < 8 ? animate(person,{},sample*.31,stand,look,recoil) :
                animateGrumbo({},sample*.31f,sample*.21f,stand,Errand(action-8),1,look,recoil);
            check(pose,action < 8 ? human : goblin);
            if (action < 8) {
                for (float rise : {.18f,.25f,.32f,.4f,.55f,.72f})
                    check(animate(person,{},sample*.31,rise,look,recoil),human);
                check(animate(person,{},sample*.31,1,look,recoil,sample*.07f,1),human);
            }
        }
    }
}

V relativeUp(const Skeleton &pose, int parent, Bone child) {
    return rotate(QuaternionInvert(pose[parent].rot),rotate(pose[child].rot,up));
}

void freeFall(Physics &physics) {
    physics.reset({});
    const auto initial = employee();
    physics.staff(0,initial,sizes);
    physics.topple(0,Chest,{});
    advance(physics,180);
    const auto relaxed = physics.pose(0);
    auto check = [&](Bone parent, Bone child, float degrees) {
        const V axis = relativeUp(relaxed,parent,child);
        assert(std::abs(std::atan2(axis.z,axis.y)*RAD2DEG - degrees) < 3);
    };
    check(Hips,Chest,-7);
    check(Chest,Head,-6);
    check(Chest,LArm,18);
    check(LArm,LForearm,38);
    check(Hips,LThigh,24);
    check(LThigh,LShin,-32);

    // Internal torques must not change the horizontal impulse.
    physics.topple(0,RForearm,{12,0,0});
    physics.step(tick);
    const auto next = physics.pose(0);
    constexpr float masses[] = {10,18,5,2.7f,1.7f,2.7f,1.7f,6,4,6,4};
    float momentum = 0;
    for (int i = 0; i < BoneCount; ++i) {
        momentum += masses[i]*(next[i].pos.x-relaxed[i].pos.x)/tick;
    }
    assert(std::abs(momentum-12) < .05f);
}

void resistance(Physics &physics) {
    Person person;
    person.id="ses_training01";
    person.duty=Duty::Working;
    const auto dimensions=makeStaff(person).sizes;
    const auto upright=animate(person,{},.86,1,0,0);
    auto place=[&](bool floor) {
        Level level;
        if (floor) level.solids.push_back(bounds({0,-.1f,0},{50,.2f,50}));
        physics.reset(level);
        physics.staff(0,upright,dimensions);
    };
    auto bend=[](const Skeleton &pose,Bone parent,Bone child) {
        return Vector3Angle(up,relativeUp(pose,parent,child))*RAD2DEG;
    };

    // Measure the spring without letting the ground catch the arm.
    place(false);
    physics.topple(0,RForearm,{0,0,15});
    advance(physics,49);
    const auto recoil=physics.pose(0);
    assert(bend(recoil,Chest,RArm)<34 && bend(recoil,RArm,RForearm)>18);

    place(true);
    physics.topple(0,Chest,{0,11,-58});
    advance(physics,25);
    const auto struck=physics.pose(0);
    assert(bend(struck,Chest,Head)<25);
    assert(std::abs(struck[Hips].pos.z-upright[Hips].pos.z)>.1f);

    // A knee slows down while it still has room to flex. A hard stop alone fails this check.
    place(true);
    physics.topple(0,Chest,{});
    auto knee=[&](int ticks) {
        advance(physics,ticks);
        return bend(physics.pose(0),LThigh,LShin);
    };
    const float start=knee(31),middle=knee(24),end=knee(24);
    assert(middle-start>25 && end>middle && end<138);
    assert(end-middle < .82f*(middle-start));
    assert(knee(80)<75);

    place(true);
    assert(physics.grab({HitKind::Person,0,RForearm,upright[RForearm].pos}));
    for (int n=0;n<210;++n) {
        const V goal{.45f+1.1f*std::sin(n*tick*7),2.72f,.81f*std::sin(n*tick*11)};
        physics.drag(Vector3Lerp(upright[RForearm].pos,goal,std::min(n/64.f,1.f)));
        physics.step(tick);
    }
    const auto lifted=physics.pose(0);
    assert(lifted[Hips].pos.y>1.3f && lifted[Head].pos.y>1.5f);
    physics.release({});
    advance(physics,450);
    const auto resting=physics.pose(0);
    assert(resting[Hips].pos.y<.35f);
    advance(physics,60);
    const auto settled=physics.pose(0);
    for (int b=0;b<BoneCount;++b)
        assert(Vector3Distance(resting[b].pos,settled[b].pos)<.005f);
}

void falls(Physics &physics) {
    Person person;
    person.duty = Duty::Working;
    const auto human = makeStaff(person).sizes;
    const auto goblin = makeGrumbo().sizes;
    enum Origin { Straight, Seated, Rising, Standing, Walking, Held, Grumbo };
    struct Fall { Origin origin; Bone hit; V impulse; float time; };
    constexpr Fall cases[] = {
        {Straight,Chest,{0,0,-45},0}, {Seated,Chest,{0,0,32},.41f},
        {Standing,Chest,{36,0,0},.82f}, {Held,Chest,{0,0,32},1.23f},
        {Grumbo,Chest,{0,0,32},1}, {Standing,RForearm,{0,11,-58},2.05f},
        {Standing,LShin,{0,0,-86},2.46f}, {Standing,LForearm,{0,53,-137},2.87f},
        {Rising,LForearm,{0,11,-58},.31f}, {Walking,RForearm,{0,11,-58},.205f},
        {Walking,LShin,{0,0,-86},.615f},
    };
    for (auto [origin,hit,impulse,time] : cases) {
        Level level;
        level.solids.push_back(bounds({0,-0.1f,0}, {20,0.2f,20}));
        if (origin == Seated) {
            for (float height : {0.15f,0.395f})
                level.objects.push_back(prop("seat", {0,height,0.08f}, {.55f,.19f,.44f}, 6));
        }
        physics.reset(level);
        const auto initial = origin == Straight ? employee() :
            origin == Grumbo ? animateGrumbo({},time,.3f,1,Errand::Mop,.8f,.3f,0) :
            origin == Rising ? animate(person,{},time,.25f,-1.23f,1) :
            origin == Walking ? animate(person,{},time,1,.5f,0,time,1) :
            animate(person,{},time,origin == Seated ? 0 : 1,.5f,0);
        const auto &dimensions = origin == Straight ? sizes : origin == Grumbo ? goblin : human;
        physics.staff(0,initial,dimensions);
        physics.topple(0,hit,impulse);
        auto prior = initial;
        float early = 0, late = 0;
        for (int frame = 0; frame < 960; ++frame) {
            if (origin == Held && frame == 30) physics.topple(0,RShin,{0,0,-12});
            if (origin == Held && frame == 80) {
                assert(physics.grab({HitKind::Person,0,LForearm,prior[LForearm].pos}));
                physics.drag({-.5f,1.3f,.5f});
            }
            if (origin == Held && frame == 160) physics.release({});
            physics.step(tick);
            const auto pose = physics.pose(0);
            for (int i = 0; i < BoneCount; ++i) {
                const float speed = Vector3Distance(prior[i].pos,pose[i].pos)/tick;
                assert(speed < 50 && pose[i].pos.y > -.05f && pose[i].pos.y < 3);
                if (frame < 120) early += speed*speed;
                if (frame >= 840) late += speed*speed;
                const Q q = compose(QuaternionInvert(prior[i].rot),pose[i].rot);
                assert(std::abs(q.w) > .86f);
            }
            for (Bone end : {LForearm,RForearm,LShin,RShin}) {
                const int start = end-1;
                const V b = relativeUp(pose,start,end);
                const V axis = origin == Straight ? V{end >= LShin ? -1.f : 1.f,0,0} :
                    Vector3Normalize(Vector3CrossProduct(up,relativeUp(initial,start,end)));
                assert(std::abs(Vector3DotProduct(axis,b)) < .12f);
                const V local{0,dimensions[end].y*.5f,0};
                const V anchor = initial[start].local(initial[end].point(local));
                assert(Vector3Distance(pose[start].point(anchor),pose[end].point(local)) < .02f);
                const float bend = std::atan2(Vector3DotProduct(axis,Vector3CrossProduct(up,b)),b.y);
                assert(bend > -.05f && bend < (end >= LShin ? 140 : 150)*DEG2RAD + .07f);
            }
            prior = pose;
        }
        assert(early > 100 && late < early*1.e-6f);
        if (origin == Held) {
            physics.topple(0,LForearm,{0,20,0});
            physics.step(tick);
            assert(physics.pose(0)[LForearm].pos.y > prior[LForearm].pos.y + .005f);
        }
        assert(physics.fallCount() == 1 && !physics.holding());
        physics.recover(0);
    }
}

void compoundChair(Physics &physics) {
    Entity chair = prop("open chair", {4,0.5f,-3}, {0.6f,1,0.6f}, 5);
    chair.use = Use::Seat;
    chair.parts.box({0,0,0}, {0.6f,0.08f,0.6f}, WHITE);
    for (float x : {-0.25f, 0.25f}) {
        for (float z : {-0.25f, 0.25f}) {
            chair.parts.cylinder({x,-0.27f,z}, 0.035f, 0.46f, WHITE);
        }
    }
    const int index = physics.addObject(chair);
    advance(physics, 150);
    assert(Vector3Distance(physics.object(index).pos, chair.bounds.pose.pos) < 0.04f);
    assert(physics.pick({{4,0.25f,-2},front}, 2).kind == HitKind::Miss);
    const auto seat = physics.pick({{4,0.5f,-2},front}, 2);
    assert(seat.kind == HitKind::Object && seat.index == index);
    const Pose moved{{5,1.2f,-3},ry(0.7f)};
    physics.moveObject(index, moved);
    assert(Vector3Distance(physics.object(index).pos, moved.pos) < 0.001f);
    assert(!physics.standing({5,0,-3}, eye, radius));
    assert(physics.standing({4,0,-3}, eye, radius));
    advance(physics, 120);
    assert(std::abs(physics.object(index).pos.y - 0.5f) < 0.04f);
}

void visibility(Physics &physics) {
    vector<int> objects{19}, people{31};
    physics.staff(0, employee(), sizes);
    const V centre{0,1,-2}, radius{4,4,4};
    physics.nearby(centre, radius, objects, people);
    assert(objects == vector<int>{0} && people == vector<int>{0});
    const int crate = physics.addObject(prop("crate", {9,1,1}, {1,1,1}, 2, false));
    physics.moveObject(0, {{-35,1,-3}});
    physics.moveObject(crate, {{0,1,-2}});
    physics.topple(0, Chest, {0,0,-12});
    physics.nearby(centre, radius, objects, people);
    assert(objects == vector<int>{crate} && people == vector<int>{0});
    physics.nearby({-35,1,-3}, radius, objects, people);
    assert(objects == vector<int>{0} && people.empty());
    physics.recover(0);
    physics.removeObject(crate);
    physics.nearby(centre, radius, objects, people);
    assert(objects.empty() && people == vector<int>{0});
    auto otherRoom=employee();
    for (auto &part : otherRoom) part.pos.x-=35;
    physics.staff(0,otherRoom,sizes);
    physics.nearby({-35,1,-3}, radius, objects, people);
    assert(people == vector<int>{0});
    physics.nearby(centre, radius, objects, people);
    assert(people.empty());
}

void removeSupport(Physics &physics) {
    const int shelf = physics.addObject(prop("shelf", {6,1,1}, {0.8f,0.12f,0.9f}));
    const int crate = physics.addObject(prop("raised crate", {6,1.3f,1}, {0.3f,0.3f,0.3f}, 2));
    advance(physics, 240);
    assert(physics.object(crate).pos.y > 1.18f);
    physics.removeObject(shelf);
    advance(physics, 150);
    assert(std::abs(physics.object(crate).pos.y - 0.15f) < 0.03f);
}

} // namespace

int main() {
    const auto level = fixture();
    auto warm = std::async(std::launch::async, [&level] {
        auto physics = std::make_unique<office::Physics>();
        physics->reset(level);
        physics->step(tick);
        return physics;
    });
    office::Physics physics;
    physics.reset(level);
    standing(physics);
    walking(physics);
    objects(physics);
    ragdoll(physics);
    compoundChair(physics);
    removeSupport(physics);
    auto other = warm.get();
    assert(other->present(1) && !other->fallen(0) && !other->present(3));
    other->step(tick);
    physics.reset(level);
    assert(physics.present(1) && !physics.fallen(0) && !physics.present(3));
    assert(physics.contacts().empty());
    visibility(physics);
    falls(physics);
    handoff(physics);
    freeFall(physics);
    resistance(physics);
    std::cout << "Physics tests passed\n";
}
