#include "coffee.hpp"
#include "life.hpp"
#include "mug.hpp"
#include "sip.hpp"
#include <cassert>

int main() {
    using namespace office;
    Audio audio(false);
    Coffee coffee;
    const Pose origin{{0,1.62f,0}};
    constexpr float tick=1.f/120;
    for (int i=0;i<260;++i) {
        const auto pose=origin*sipPose(i*tick)*equipment::viewFrame(Tool::Coffee);
        coffee.move(pose,0,0,i*tick<sipDuration,tick,audio);
        if (i==126) coffee.drink();
        assert(coffee.drops().empty());
    }
    assert(std::abs(coffee.surface().z-.03f)<.001f);
    for (float pitch:{-PI*.5f,-.5f,.5f,PI*.5f}) {
        const Pose gaze{{0,1.62f,0},compose(ry(.72f),rx(pitch))};
        const Pose model=equipment::viewFrame(Tool::Coffee);
        const V rim{0,.052f,.0465f};
        Coffee cup;
        for (int i=-45;i<260;++i) {
            const float elapsed=i*tick;
            const Pose gesture=sipPose(elapsed);
            const Pose hand=steadyCup(gesture,gaze.rot);
            assert(Vector3Distance(hand.point(model.point(rim)),gesture.point(model.point(rim)))<.00001f);
            cup.move(gaze*hand*model,0,0,i>=0 && elapsed<sipDuration,tick,audio,SpillView{gaze,65});
            if (i==126) cup.drink();
            assert(cup.drops().empty());
        }
        assert(std::abs(cup.surface().z-.03f)<.001f);
    }
    coffee.refill();
    Pose tilted{{0,1,0},rz(.12f)};
    for (int i=0;i<300;++i) coffee.move(tilted,0,0,false,tick,audio);
    assert(std::abs(coffee.surface().x+std::tan(.12f))<.001f);
    assert(coffee.drops().empty());
    coffee.jolt(.99f);
    coffee.move(tilted,0,0,false,tick,audio);
    assert(!coffee.drops().empty());
    for (const auto &drop:coffee.drops()) {
        assert(!drop.launch);
        assert(std::abs(tilted.local(drop.position).y-.052f)<.00001f);
    }
    Floor floor;
    floor.level.solids.push_back({{{0,-.1f,0}},{30,.2f,30}});
    floor.physics.reset(floor.level);
    Effects effects;
    for (int i=0;i<200;++i) coffee.step(floor,effects,audio,tick);
    assert(coffee.drops().empty() && effects.count()>0);
    const Pose eye{{2,1.62f,-3},compose(ry(.78f),rx(-.12f))};
    const Pose held=equipment::viewFrame(Tool::Coffee);
    const auto project=[](V point,float field) {
        return Vector2{point.x,point.y}/(-point.z*std::tan(field*.5f*DEG2RAD));
    };
    for (float fov:{48.f,equipment::field,82.f,105.f}) {
        Coffee cup;
        Effects stains;
        cup.jolt(1);
        cup.move(eye*held,0,0,false,1.f/60,audio,SpillView{eye,fov});
        const auto drops=cup.drops();
        assert(drops.size()==5 && drops.front().splash);
        for (const auto &drop:drops) {
            assert(drop.launch && drop.radius<.004f);
            const V rim=held.local(*drop.launch);
            assert(std::abs(rim.y-.052f)<.00001f);
            assert(std::abs(std::hypot(rim.x,rim.z)-ceramic::held.radius*.001f)<.00001f);
            const auto target=project(*drop.launch,equipment::field);
            assert(Vector2Distance(project(eye.local(drop.position),fov),target)<.00001f);
            const auto capture=drop.centre({eye,67});
            assert(Vector2Distance(project(eye.local(capture),67),target)<.00001f);
            for (const auto &other:drops)
                if (&other!=&drop) assert(Vector3Distance(drop.position,other.position)>drop.radius+other.radius);
        }
        const Drop first=drops.front();
        cup.step(floor,stains,audio,tick);
        assert(cup.drops().size()==drops.size() && !drops.front().launch);
        const V expected=first.position+first.velocity*tick-up*(.5f*9.81f*tick*tick);
        assert(Vector3Distance(drops.front().centre({origin,90}),expected)<.00001f);
        for (int i=0;i<120;++i) cup.step(floor,stains,audio,tick);
        assert(cup.drops().empty() && stains.count()==drops.size());
        for (int i=0;i<320;++i) stains.update(.1f);
        assert(stains.count()==0);
    }
    for (int i=0;i<12;++i) coffee.tip(tilted,up,audio);
    assert(coffee.drops().size()==32);
    for (const auto &drop:coffee.drops()) assert(!drop.launch);
    coffee.reset();
    coffee.refill();
    for (int i=0;i<300;++i) coffee.move(origin,i*.1f,6.6f,false,tick,audio);
    assert(!coffee.drops().empty() && coffee.surface().z<.042f);
    coffee.reset();
    for (int i=0;i<7;++i) coffee.drink();
    assert(coffee.empty() && coffee.drops().empty());
}
