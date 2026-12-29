#include "building.hpp"
#include "audio.hpp"
#include "effects.hpp"
#include "cart.hpp"
#include "lift.hpp"
#include <cassert>
#include <cstdio>

using namespace office;

namespace {
void cartRun(V start,float yaw,int hz=60) {
    Snapshot state;
    state.training=true;
    state.serverKey="test";
    Floor floor;
    floor.level=buildLevel(state,{});
    const Pose at{start-up*cart::floor,ry(yaw)};
    auto &objects=floor.level.objects;
    const auto parkedCart=std::ranges::find(objects,Use::Cart,&Entity::use);
    const int object=parkedCart==objects.end() ? floor.level.add(makeProp(cart::name,"test/cart",at))
                                               : int(parkedCart-objects.begin());
    objects[object].bounds.pose=at;
    auto &physics=floor.physics;
    physics.reset(floor.level);
    auto &g=floor.grumbo;
    g.start(floor,makeGrumbo().sizes);
    Audio audio(false);
    Effects effects;
    const float dt=1.f/hz;
    V player{6,1.6f,6};
    float time=0;
    auto tick=[&] {
        const V before=g.feet;
        time+=dt;
        g.update(floor,player,time,dt,-1,effects,audio);
        assert(Vector3Distance(g.feet,before)<=2.36f*dt);
        physics.step(dt);
    };
    g.callCart(floor,object);
    assert(g.cartIndex==object && !g.pushingCart);
    g.callCart(floor,object);
    assert(g.cartIndex==-1);
    g.callCart(floor,object);
    bool pushed=false;
    for (int i=0;i<hz*42 && g.cartIndex>=0;++i) {
        tick();
        pushed|=g.pushingCart;
    }
    const auto parked=physics.object(object);
    const V delta=parked.pos-lift::sill(lift::Deck::Staff);
    std::printf("Cart %.1f %.1f -> %.2f %.2f in %.1f s\n",start.x,start.z,parked.pos.x,parked.pos.z,time);
    assert(pushed && !g.pushingCart && g.cartIndex==-1);
    assert(std::abs(delta.x)<.2f && delta.z<-1.08f && delta.z>-1.55f);
    for (int i=0;i<hz*15 && !g.working;++i) tick();
    assert(g.working && g.stop==0);
    g.callCart(floor,object);
    player=g.cartStand+up*1.6f;
    for (int i=0;i<hz*12 && g.cartIndex>=0;++i) tick();
    assert(g.cartIndex==-1 && !g.pushingCart);
    player={6,1.6f,6};
    floor.pushing=object;
    g.callCart(floor,object);
    assert(g.cartIndex==-1);
    floor.pushing=-1;
    g.callCart(floor,object);
    floor.pushing=object;
    tick();
    assert(g.cartIndex==-1 && !g.pushingCart);
    floor.pushing=-1;
    g.callCart(floor,object);
    physics.removeObject(object);
    tick();
    assert(g.cartIndex==-1 && !g.pushingCart);
}

void rejoinErrand() {
    Floor floor;
    auto &physics=floor.physics;
    floor.level.solids.push_back({{{0,-.1f,5}},{16,.2f,16}});
    floor.level.solids.push_back({{{1.46f,1.1f,5.50f}},{2.8f,2.2f,.15f}});
    physics.reset(floor.level);
    auto &g=floor.grumbo;
    g.start(floor,makeGrumbo().sizes);
    auto &body=floor.staff[g.index];
    const V stop=g.feet;
    const Pose outside{stop+V{0,0,-3.6f}};
    body.bones=animateGrumbo(outside,0,0,0,g.job,0,0,0);
    physics.staff(g.index,body.bones,body.sizes);
    physics.topple(g.index,Chest,{1,2,-9});
    Audio audio(false);
    Effects effects;
    constexpr float dt=1.f/120;
    float time=0;
    auto simulate=[&](V player) {
        time+=dt;
        g.update(floor,player,time,dt,-1,effects,audio);
        physics.step(dt);
    };
    const V watching=stop+up*1.6f;
    for (int i=0;i<480 && !body.recovery;++i) {
        const auto before=physics.pose(g.index);
        simulate(watching);
        if (body.recovery) {
            for (int j=0;j<BoneCount;++j) assert(Vector3Distance(body.bones[j].pos,before[j].pos)<.00001f);
        }
    }
    assert(body.recovery && !g.working && !physics.fallen(g.index));
    for (int i=0;i<62;++i) simulate(watching);
    assert(body.recovery && body.recovery->progress>.4f && !g.working);
    const auto braced=body.bones;
    physics.topple(g.index,RArm,{-6,1,1});
    assert(Vector3Distance(physics.pose(g.index)[RArm].pos,braced[RArm].pos)<.00001f);
    simulate(watching);
    assert(physics.fallen(g.index) && !body.recovery);
    for (int i=0;i<840;++i) simulate(watching);
    assert(!physics.fallen(g.index) && !body.recovery && !g.working);
    assert(g.stop==0 && g.job==Errand::Mop && g.feet.z<5.2f);

    bool around=false;
    for (int i=0;i<2400 && !g.working;++i) {
        const V before=g.feet;
        simulate({6,1.62f,4});
        assert(Vector3Distance(before,g.feet)<.04f);
        if (std::abs(g.feet.z-5.50f)<.1f) {
            assert(std::abs(g.feet.x-1.46f)>1.65f);
            around=true;
        }
    }
    assert(around && g.working && !body.detour && g.stop==0 && g.completed==0);
    assert(Vector3Distance(g.feet,stop)<.001f);
}
}

int main() {
    cartRun({-2,0,10},0);
    cartRun({-2,0,9.3f},PI,30);
    cartRun({0,0,10},0,120);
    cartRun({0,0,5},PI);
    cartRun({-8,0,10},-PI*.5f);
    cartRun({3,0,10},PI*.5f);
    rejoinErrand();
    Snapshot state;
    state.training=true;
    state.serverKey="test";
    Floor floor;
    floor.level=buildLevel(state,{});
    floor.physics.reset(floor.level);
    auto &g=floor.grumbo;
    g.start(floor,makeGrumbo().sizes);
    auto &physics=floor.physics;
    assert(floor.level.stations.empty() && floor.staff.size()==1 && g.index==0);
    auto &body=floor.staff[g.index];
    const V eye=floor.level.spawn.pos;
    const V head=body.bones[Head].pos;
    Hit hit=physics.pick({eye,head-eye},7.f);
    assert(hit.kind==HitKind::Person && hit.index==g.index);
    assert(physics.passage(g.index,g.feet,g.feet,1.38f,.285f));
    assert(!physics.passage(g.index,{0,0,3},{0,0,-1},1.38f,.285f));

    Audio audio(false);
    Effects effects;
    constexpr float dt=1.f/60;
    float time=0;
    const auto tick=[&](int held=-1) {
        time+=dt;
        g.update(floor,eye,time,dt,held,effects,audio);
    };
    assert(g.tease(floor,eye,effects,audio));
    assert(g.pranks==1 && g.hurry>0 && g.laugh>0);
    const V first=g.feet;
    assert(physics.grab(hit));
    for (int i=0;i<240;++i) {
        tick(g.index);
        physics.step(dt);
    }
    assert(physics.fallen(g.index) && physics.holding());
    assert(Vector3DistanceSqr(first,g.feet)<1e-6f);
    physics.release({1,1,1});
    tick();
    assert(!physics.fallen(g.index));
    assert(g.tease(floor,eye,effects,audio));
    assert(g.pranks==2);

    // All four jobs must complete with the player standing still at spawn.
    int seen=0;
    bool wentOut=false;
    for (int k=0;k<60*155;++k) {
        const V before=g.feet;
        tick();
        assert(Vector3Distance(before,g.feet)<.05f);
        if (g.working) seen|=1<<int(g.job);
        if (g.stop>0) wentOut=true;
        if (wentOut && g.stop==0 && g.working) break;
    }
    if (g.stop || !g.working || seen!=15) {
        std::fprintf(stderr,"Grumbo stopped at %zu: %.2f %.2f to %.2f %.2f, jobs %d\n",
                     g.stop,g.feet.x,g.feet.z,g.goal.x,g.goal.z,seen);
        return 1;
    }
    assert(g.completed>=8);
    assert(Vector3Distance(g.feet,first)<.015f);
    assert(state.people.empty());
    std::printf("Grumbo: four errands, %u stops, %.1f metres, safe recovery\n",g.completed,g.distance);
}
