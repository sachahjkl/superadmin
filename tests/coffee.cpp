#include "coffee.hpp"
#include "life.hpp"
#include "mug.hpp"
#include "player.hpp"
#include "sip.hpp"
#include <cassert>
#include <cstdio>

namespace {
using namespace office;

void pourFromDesk(Audio &audio) {
    Floor floor;
    floor.level.solids.push_back({{{0,-.1f,0}},{15,.2f,15}});
    const Pose upright{{0,1.3f,0}};
    Entity mug;
    mug.use=Use::Coffee;
    mug.bounds={upright,{.124f,.104f,.092f}};
    mug.mass=.34f;
    floor.level.add(std::move(mug));
    auto &fill=floor.objects.emplace_back().fill;
    auto &physics=floor.physics;
    physics.reset(floor.level);
    Coffee coffee;
    Effects stains;
    constexpr float tick=1.f/120;

    // The mug's box includes the empty space inside its handle.
    const Ray down{upright.pos+up*.5f,up*(-1.f)};
    assert(physics.pick(down,2).kind==HitKind::Object);
    assert(physics.pick(down,2,0).kind==HitKind::Wall);
    coffee.pour(floor,0,audio,1.8f);
    assert(coffee.drops().empty() && fill==.042f);

    const Pose tilted=upright.at({},compose(ry(.72f),rz(-.78f)));
    physics.moveObject(0,tilted);
    const V surface=Coffee::deskSurface(tilted,fill);
    const V normal=rotate(tilted.rot,Vector3Normalize({-surface.x,1,-surface.y}));
    assert(Vector3Distance(normal,up)<1.e-5f && surface.z>.01f && surface.z<.02f);
    coffee.pour(floor,0,audio);
    const auto first=coffee.drops().size();
    assert(first>=2 && first<9 && std::abs(fill-surface.z)<1.e-5f);
    for (const auto &drop:coffee.drops()) {
        const auto p=tilted.local(drop.position);
        assert(drop.source==0 && p.x>.013f && std::abs(p.y-.052f)<.009f);
    }
    coffee.pour(floor,0,audio);
    physics.moveObject(0,upright);
    coffee.pour(floor,0,audio);
    assert(coffee.drops().size()==first && std::abs(fill-surface.z)<1.e-5f);
    for (int i=0;i<180;++i) coffee.step(floor,stains,audio,tick);
    assert(coffee.drops().empty() && stains.count()==first);

    physics.moveObject(0,upright.at({},rx(PI)));
    coffee.pour(floor,0,audio);
    const auto rest=coffee.drops().size();
    assert(fill<-.028f && rest>0);
    physics.moveObject(0,upright);
    coffee.pour(floor,0,audio,7);
    assert(coffee.drops().size()==rest && fill<-.028f);

    fill=.042f;
    physics.push({HitKind::Object,0,Chest,upright.pos},{1.36f,0,0});
    assert(physics.pointVelocity(0,upright.pos).x>3);
    coffee.pour(floor,0,audio,4);
    assert(fill<-.028f && coffee.drops().size()==rest+9);
    assert(coffee.drops().back().velocity.x>2);
    for (int i=0;i<12;++i) {
        fill=.042f;
        coffee.pour(floor,0,audio,4);
    }
    assert(coffee.drops().size()==32);
    for (const auto &drop:coffee.drops()) assert(!drop.launch && drop.source==0);
}

void freeSpin(Audio &audio) {
    Floor floor;
    floor.level.solids.push_back({{{0,-.1f,0}},{15,.2f,15}});
    for (int i=0;i<4;++i) {
        Entity mug;
        mug.use=i==3 ? Use::None : Use::Coffee;
        mug.mass=.34f;
        mug.bounds={{{float(i),.053f,0}},{.124f,.104f,.092f}};
        floor.level.add(std::move(mug));
        floor.objects.emplace_back();
    }
    auto &physics=floor.physics;
    physics.reset(floor.level);
    assert(physics.activeMugs().size()==3);
    physics.removeObject(1);
    assert(physics.activeMugs()==vector<int>({0,2}));
    constexpr float tick=1.f/120;
    for (int i=0;i<360 && !physics.activeMugs().empty();++i) physics.step(tick);
    assert(physics.activeMugs().empty());
    const V centre{2,2,0};
    physics.moveObject(2,{centre});
    // A glancing impact can spin the mug through a complete pour before it lands.
    physics.push({HitKind::Object,2,Chest,centre+up*.046f},{.34f,0,0});
    assert(physics.activeMugs()==vector<int>{2});
    Coffee coffee;
    Effects stains;
    for (int i=0;i<45 && floor.objects[2].fill>-.028f;++i) {
        physics.step(tick);
        coffee.step(floor,stains,audio,tick);
        assert(physics.object(2).pos.y>1);
    }
    assert(!coffee.drops().empty() && stains.count()==0);
    for (const auto &drop:coffee.drops()) assert(drop.source==2);
    assert(floor.objects[2].fill<-.028f && floor.objects[0].fill==.042f);
    physics.moveObject(2,{centre});
    coffee.step(floor,stains,audio,tick);
    assert(floor.objects[2].fill<-.028f);
    physics.removeObject(2);
    assert(physics.activeMugs().empty());
}
}

int main() {
    using namespace office;
    Audio audio(false);
    pourFromDesk(audio);
    freeSpin(audio);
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
    for (int fps:{30,60,120}) {
        const float dt=1.f/fps;
        const Pose model=equipment::viewFrame(Tool::Coffee);
        Coffee run;
        Effects trail;
        int sprays=0;
        float carry=0;
        for (int i=0;i<2*fps;++i) {
            run.step(floor,trail,audio,dt);
            const float t=i*dt;
            const float before=run.surface().z;
            run.move(Pose{{0,1.62f,7-6.6f*t}}*model,2*PI*t*6.6f/2.1f,6.6f,false,dt,audio);
            if (run.surface().z<before) {
                ++sprays;
                assert(!run.drops().empty());
                carry=std::max(carry,-run.drops().back().velocity.z);
            }
        }
        for (int i=0;i<fps;++i) run.step(floor,trail,audio,dt);
        std::printf("%d Hz sprint: %d sprays, %zu marks, %.2f m/s forward\n",fps,sprays,trail.count(),carry);
        assert(sprays==5 && trail.count()==size_t(sprays*5) && carry>4);
        assert(run.surface().z>.01f);

        Coffee turn;
        for (int i=0;i<2*fps;++i) {
            const float t=i*dt;
            const float yaw=std::clamp((t-.3f)*5,0.f,1.f)*PI*.6f;
            turn.move(origin*Pose{{},ry(yaw)}*model,0,0,false,dt,audio);
        }
        assert(!turn.drops().empty() && turn.waves()<.025f);

        Coffee walk;
        for (int i=0;i<4*fps;++i) {
            const float t=i*dt;
            const float distance=std::clamp(2*(t-.5f),0.f,4.f);
            const float phase=2*PI*distance/1.6f;
            const float speed=t>.5f && t<2.5f ? 2.f : 0.f;
            const Pose hand{{.006f*std::sin(phase),1.62f,-distance}};
            if (i==fps) walk.stop();
            walk.move(hand*model,phase,speed,false,dt,audio);
        }
        assert(walk.drops().empty() && walk.surface().z==.042f);

        // Use the player's acceleration and head motion, including the stop.
        for (int direction=0;direction<8;++direction) {
            Player player;
            player.warp(origin);
            Coffee carried;
            const float angle=direction*PI/4;
            for (int i=0;i<2*fps;++i) {
                Motion motion;
                if (i>=fps/4 && i<5*fps/4) {
                    motion.forward=std::cos(angle);
                    motion.right=std::sin(angle);
                }
                for (int j=0;j<120/fps;++j) player.step(floor.physics,motion,tick);
                const Pose eye=player.eye(true);
                carried.move(eye*steadyCup({},eye.rot)*model,player.stride(),player.speed(),false,dt,audio);
            }
            assert(carried.drops().empty() && carried.surface().z==.042f);
        }

        Coffee reversal;
        float rise=0;
        for (int i=0;i<fps;++i) {
            const float t=i*dt;
            reversal.move({{-3*std::abs(t-.5f),1,0}},0,3,false,dt,audio);
            rise=std::max(rise,reversal.surface().x);
        }
        assert(!reversal.drops().empty() && reversal.waves()>.1f);
        assert(rise>.40f && reversal.drops().front().position.x>-1);
        const auto level=reversal.surface().z;
        reversal.stop();
        for (int i=0;i<fps;++i) reversal.move({{10,1,2},rz(.42f)},0,0,false,dt,audio);
        assert(reversal.surface().z==level);

        Coffee cut;
        cut.move(origin,0,0,false,dt,audio);
        cut.stop();
        for (int i=0;i<fps;++i) cut.move({{10,1,2-3.95f*i*dt}},0,3.95f,false,dt,audio);
        assert(cut.drops().empty());

        Coffee jump;
        for (float force:{.76f,1.f}) {
            const auto before=jump.surface().z;
            jump.jolt(force);
            jump.move(origin,0,0,false,dt,audio);
            assert(jump.surface().z<before);
            for (int i=0;i<fps/2;++i) jump.move(origin,0,0,false,dt,audio);
        }
    }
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
        for (int i=0;i<120;++i) {
            cup.step(floor,stains,audio,tick);
            if (stains.count()) {
                for (const auto &drop:cup.drops()) assert(!drop.spray);
            }
        }
        assert(cup.drops().empty() && stains.count()==drops.size());
        for (int i=0;i<320;++i) stains.update(.1f);
        assert(stains.count()==0);
    }
    coffee.reset();
    coffee.refill();
    for (int i=0;i<300;++i) coffee.move(origin,i*.1f,6.6f,false,tick,audio);
    assert(!coffee.drops().empty() && coffee.surface().z<.042f);
    coffee.reset();
    for (int i=0;i<7;++i) coffee.drink();
    assert(coffee.empty() && coffee.drops().empty());
}
