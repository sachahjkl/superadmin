#include "building.hpp"
#include "audio.hpp"
#include "effects.hpp"
#include <cassert>
#include <cstdio>

using namespace office;

int main() {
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
