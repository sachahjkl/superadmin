#include "life.hpp"
#include "cart.hpp"
#include <cassert>

namespace {
using namespace office;

constexpr float tick = 1.f/120;
constexpr Pose eye{{0,1.65f,3}};

struct Fixture {
    Floor floor;
    Snapshot state;
    Effects effects;
    Audio audio{false};
    Employee &body = floor.staff.emplace_back();
    double time = 0;

    Fixture(bool seated, bool blocked = false) {
        state.online = true;
        auto &worker = state.people.emplace_back();
        worker.id = "balance";
        worker.duty = Duty::Working;
        state.byId.emplace(worker.id,0);
        body.sizes = makeStaff(worker).sizes;
        floor.level.solids.push_back({{{0,-.1f,0}},{30,.2f,30}});
        if (blocked) floor.level.solids.push_back({{{.4f,.42f,0}},{.1f,.84f,1}});
        if (seated) {
            Entity chair;
            chair.use = Use::Seat;
            chair.bounds = {{{0,.25f,0}},{.56f,.5f,.50f}};
            floor.objects.emplace_back().home = chair.bounds.pose;
            floor.level.add(std::move(chair));
        }
        floor.level.stations.push_back({worker.id,{},seated ? 0 : -1,eye});
        floor.indexDesks();
        floor.physics.reset(floor.level);
        until([&]{ return body.initialized && (seated ? body.typing() : body.stand == 1); });
    }

    V tip(Bone bone) const {
        return body.bones[bone].point(up*(-body.sizes[bone].y*.5f));
    }

    void advance() {
        time += tick;
        updateStaff(floor,state,eye,time,tick,-1,effects,audio);
        floor.physics.step(tick);
    }

    template<class Test>
    void until(Test done) {
        const double deadline = time+10;
        while (!done() && time < deadline) advance();
        assert(done());
    }
};

void single(bool seated, float side, bool blocked = false) {
    Fixture f(seated,blocked);
    auto &body = f.body;
    const auto start = body.bones;
    const Bone foot = side > 0 ? RShin : LShin;
    const Bone support = side > 0 ? LShin : RShin;
    const V plant = f.tip(support), toe = f.tip(foot);
    assert(brace(f.floor,0,Head,{side*150,0,0}));
    assert(!body.typing());
    float lean = 0, step = 0, lift = 0, reach = 0;
    f.until([&]{
        assert(!f.floor.physics.fallen(0));
        assert(Vector3Distance(f.tip(support),plant) < .001f);
        const V delta = f.tip(foot)-toe;
        lean = std::max(lean,side*(body.bones[Head].pos.x-start[Head].pos.x));
        step = std::max(step,side*delta.x);
        lift = std::max(lift,delta.y);
        reach = std::max(reach,Vector3Distance(body.bones[LForearm].pos,start[LForearm].pos));
        for (auto bone : {LArm,RArm,LThigh,RThigh}) {
            const V joint = body.bones[bone+1].point(up*(body.sizes[bone+1].y*.5f));
            assert(Vector3Distance(f.tip(bone),joint) < .001f);
        }
        if (seated) assert(Vector3Distance(body.bones[Hips].pos,start[Hips].pos) < .001f);
        return !body.balance;
    });
    assert(lean > .13f && reach > .09f);
    if (seated || blocked) assert(step < .001f && lift < .001f);
    else assert(step > .19f && lift > .06f);
    assert(Vector3Distance(f.tip(foot),toe) < .001f);
    assert(Vector3Distance(body.bones[Head].pos,start[Head].pos) < .01f);
    f.until([&]{ return seated ? body.typing() : body.gesture == 1; });
}

void repeated(bool seated, float spacing, V slap, int expected) {
    Fixture f(seated);
    for (int hit = 0; hit < 3; ++hit) {
        assert(brace(f.floor,0,Head,slap));
        assert(!f.floor.physics.fallen(0));
        const double next = f.time+spacing;
        f.until([&]{ return f.time >= next || f.floor.physics.fallen(0); });
        if (f.floor.physics.fallen(0)) {
            assert(hit+1 == expected && !f.body.balance && f.body.down > 0);
            assert(!brace(f.floor,0,Chest,slap));
            const auto pose = f.floor.physics.pose(0);
            for (int i = 0; i < BoneCount; ++i)
                assert(Vector3Distance(pose[i].pos,f.body.bones[i].pos) < .07f);
            f.until([&]{ return f.body.recovery.has_value(); });
            f.until([&]{ return !f.body.recovery; });
            assert(!f.floor.physics.fallen(0) && !f.body.wasFallen);
            return;
        }
    }
    assert(false);
}

void passenger() {
    Fixture f(false);
    auto &physics = f.floor.physics;
    Entity cartBody;
    cartBody.use = Use::Cart;
    cartBody.mass = cart::mass;
    cartBody.bounds = {{{0,-cart::floor,0}},cart::size};
    const int cartIndex = physics.addObject(cartBody);
    auto pose = f.body.bones;
    const V centre = pose[Hips].pos;
    const Pose lying{{0,cart::deck-cart::floor+.37f,-.1f},rx(-PI/2)};
    for (auto &part : pose) part = lying.at(part.pos-centre,part.rot);
    physics.staff(0,pose,f.body.sizes);
    physics.topple(0,Hips,{});
    f.until([&]{ return physics.onCart(0); });
    f.body.down = 0;
    assert(!recoverEmployee(f.floor,0,eye.pos,-1));
    f.advance();
    assert(physics.fallen(0) && !f.body.recovery);
    physics.moveObject(cartIndex,{{5,-cart::floor,0}});
    f.until([&]{ return f.body.recovery.has_value(); });
}

void interrupted() {
    Fixture f(false);
    assert(brace(f.floor,0,Chest,{0,0,35}));
    const float z = f.body.bones[Chest].pos.z;
    f.until([&]{ return f.body.bones[Chest].pos.z > z+.018f; });
    f.floor.physics.topple(0,Hips,{0,0,16});
    f.advance();
    assert(!f.body.balance && f.body.wasFallen);
}

} // namespace

int main() {
    for (bool seated : {false,true}) {
        for (float side : {-1.f,1.f}) single(seated,side);
        for (float spacing : {.35f,.48f}) repeated(seated,spacing,{91,47,-73},2);
        repeated(seated,.48f,{0,0,107},3);
    }
    single(false,1,true);
    passenger();
    interrupted();
}
