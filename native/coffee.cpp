#include "coffee.hpp"
#include "building.hpp"
#include "audio.hpp"
#include "effects.hpp"
#include "equipment.hpp"
#include "mug.hpp"

namespace office {
namespace {
Vector2 limit(Vector2 v,float max) {
    const float d=Vector2Length(v);
    return d>max ? v*(max/d) : v;
}
}

void Coffee::reset() {
    stop();
    count=0;
    spillDelay=soundDelay=0;
}

void Coffee::stop() {
    following=false;
    velocity={};
    slope=rate={};
    wave=disturbance=0;
}

void Coffee::refill() {
    stop();
    level=full;
}

void Coffee::drink() {
    level=std::max(-.03f,level-.012f);
    rate.y-=.53f;
    wave=.68f;
}

void Coffee::jolt(float strength) {
    disturbance=std::max(disturbance,strength);
    rate=rate+Vector2{2.1f,-4.6f}*strength;
}

V Drop::centre(SpillView view) const {
    if (!launch) return position;
    const float scale=std::tan(view.fov*.5f*DEG2RAD)/std::tan(equipment::field*.5f*DEG2RAD);
    return view.eye.point({launch->x*scale,launch->y*scale,launch->z});
}

void Coffee::spill(Pose vessel,Vector2 edge,float speed,Audio &audio,std::optional<SpillView> view) {
    // Sample the breaking crest across the rolled lip, with the highest bead in the middle.
    struct Bead { float angle,lift,radius; };
    constexpr Bead beads[]={{0,1.05f,.0033f},{-.22f,.40f,.0024f},{.21f,.62f,.0021f},
                            {-.42f,.72f,.0016f},{.39f,.21f,.0017f}};
    for (auto bead:beads) {
        if (count==pool.size()) break;
        const auto radial=Vector2Rotate(edge,bead.angle);
        const auto rim=ceramic::held.point(radial.x*ceramic::held.radius,52,radial.y*ceramic::held.radius);
        const V v=rotate(vessel.rot,{radial.x*speed,bead.lift,radial.y*speed});
        const V point=vessel.point(rim);
        const bool leading=bead.angle==0;
        Drop drop{point,v,bead.radius,1.35f,leading,{}};
        if (view) {
            drop.launch=view->eye.local(point);
            drop.position=drop.centre(*view);
        }
        if (leading) audio.at(Sound::Slosh,drop.position,.54f);
        pool[count++]=drop;
    }
}

void Coffee::tip(Pose vessel,V normal,Audio &audio) {
    if (count==pool.size()) return;
    const V right=rotate(vessel.rot,{1,0,0});
    const V axis=rotate(vessel.rot,up);
    // Launch from outside the collider so drops can reach the desk.
    const V out=Vector3Normalize(axis*.65f+right*.38f+normal*.38f+up*.37f);
    const V at=vessel.pos+out*.102f;
    audio.at(Sound::Slosh,at,.54f);
    for (int i=0;i<9 && count<pool.size();++i) {
        const float angle=2.399963f*(++sequence%610);
        const float variation=.5f+.5f*std::sin(angle*3.47f);
        const V scatter{.44f*std::cos(angle),variation*.87f,.44f*std::sin(angle)};
        const V v=out*1.28f+scatter;
        pool[count++]={at+scatter*.013f,v,.004f+.006f*variation,1.35f,i==0,{}};
    }
}

void Coffee::move(Pose vessel,float stride,float speed,bool sipping,float dt,Audio &audio,
                  std::optional<SpillView> view) {
    if (empty() || dt<=0) return;
    dt=std::min(dt,.1f);
    const Q inverse=QuaternionInvert(vessel.rot);
    const V vertical=rotate(inverse,up);
    const float y=std::max(.25f,vertical.y);
    const auto horizon=limit({-vertical.x/y,-vertical.z/y},.80f);
    if (!following) {
        previous=vessel.pos;
        slope=horizon;
        following=true;
    }
    const V measured=(vessel.pos-previous)/dt;
    previous=vessel.pos;
    const V change=(measured-velocity)*(1-std::exp(-11.f*dt));
    velocity+=change;
    const V acceleration=rotate(inverse,change)/dt;
    const float running=std::clamp((speed-3.8f)*.38f,0.f,1.f);
    const float step=.004f*std::min(5.f,speed)+.18f*running;
    const Vector2 gait{step*std::sin(stride),step*.77f*std::cos(stride*2)};
    const Vector2 inertia=limit(Vector2{-acceleration.x,-acceleration.z}*.012f,.28f);
    const Vector2 target=horizon+(sipping ? Vector2{} : gait+inertia);
    // The first free mode of the surface behaves like a damped oscillator.
    const int ticks=std::max(1,int(std::ceil(dt*120)));
    const float part=dt/ticks;
    for (int i=0;i<ticks;++i) {
        rate=rate+((target-slope)*218.f-rate*7.7f)*part;
        slope=limit(slope+rate*part,.85f);
    }
    const float motion=std::min(1.f,.14f*Vector2Length(rate)+.52f*running+disturbance);
    wave=std::max(motion,wave*std::exp(-3.3f*dt));
    soundDelay-=dt;
    spillDelay-=dt;
    const float tilt=Vector2Length(slope);
    const float crest=level+.0445f*tilt+.005f*wave+.013f*disturbance;
    if (!sipping && spillDelay<=0 && crest>.052f) {
        const Vector2 edge=tilt>.001f ? slope/tilt : Vector2{0,-1};
        spill(vessel,edge,.74f+wave*.58f,audio,view);
        level-=std::min(.009f,std::max(.003f,crest-.050f));
        spillDelay=.23f;
        soundDelay=.38f;
    } else if (motion>.32f && soundDelay<=0) {
        audio.sound(Sound::Slosh,.21f+.24f*motion);
        soundDelay=.31f+.12f*(1-motion);
    }
    disturbance=0;
}

void Coffee::step(const Floor &floor,Effects &effects,Audio &audio,float dt) {
    for (size_t i=0;i<count;) {
        auto &drop=pool[i];
        drop.lifetime-=dt;
        drop.launch.reset();
        const V path=drop.velocity*dt-up*(.5f*9.81f*dt*dt);
        drop.velocity.y-=9.81f*dt;
        const auto hit=floor.physics.pick({drop.position,path},Vector3Length(path));
        if (hit.kind!=HitKind::Miss) {
            effects.stain(hit,floor,drop.splash ? drop.radius*12 : drop.radius*2.35f);
            if (drop.splash) audio.at(Sound::Spill,hit.point,.52f);
        } else if (drop.lifetime>0) {
            drop.position+=path;
            ++i;
            continue;
        }
        drop=pool[--count];
    }
}

} // namespace office
