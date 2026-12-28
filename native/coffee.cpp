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
    previous.reset();
    trackingVelocity=false;
    velocity={};
    slope=rate={};
    wave=disturbance=0;
}

void Coffee::refill() {
    stop();
    spillDelay=0;
    level=full;
}

void Coffee::drink() {
    level=std::max(-.03f,level-.012f);
    rate.y-=.53f;
    wave=.68f;
}

void Coffee::jolt(float strength) {
    disturbance=std::max(disturbance,strength);
    rate=rate+Vector2{3.8f,-8.6f}*strength;
}

V Drop::centre(SpillView view) const {
    if (!launch) return position;
    return equipment::project(view.eye,view.fov,*launch);
}

void Coffee::spill(Pose vessel,Vector2 edge,float volume,Audio &audio,std::optional<SpillView> view) {
    // Sample the breaking crest across the rolled lip, with the highest bead in the middle.
    struct Bead { float angle,lift,radius; };
    constexpr Bead beads[]={{0,1.05f,.0039f},{-.23f,.84f,.0028f},{.22f,.92f,.0026f},
                            {-.45f,.66f,.0018f},{.43f,.52f,.0021f}};
    const float speed=.78f+wave*.63f;
    const float scale=std::cbrt(volume/.004f);
    const V carry=velocity*std::min(.90f,7.f/std::max(1.f,Vector3Length(velocity)));
    ++spray;
    for (auto bead:beads) {
        if (count==pool.size()) break;
        const auto radial=Vector2Rotate(edge,bead.angle);
        const auto rim=ceramic::held.point(radial.x*ceramic::held.radius,52,radial.y*ceramic::held.radius);
        const V v=carry+rotate(vessel.rot,{radial.x*speed,bead.lift,radial.y*speed});
        const V point=vessel.point(rim);
        const bool leading=bead.angle==0;
        Drop drop{point,v,bead.radius*scale,1.65f,leading,{},spray};
        if (view) {
            drop.launch=view->eye.local(point);
            drop.position=drop.centre(*view);
        }
        if (leading) audio.at(Sound::Slosh,drop.position,.54f);
        pool[count++]=drop;
    }
}

V Coffee::deskSurface(Pose vessel,float fill) {
    const auto vertical=rotate(QuaternionInvert(vessel.rot),up);
    if (vertical.y<=0) return {0,0,-.03f};
    const V slope=vertical*(-1.f/vertical.y);
    const float lip=.050f-ceramic::desk.inner(50)*.001f*std::hypot(slope.x,slope.z);
    return {slope.x,slope.z,std::max(-.03f,std::min(fill,lip))};
}

void Coffee::pour(Floor &floor,int index,Audio &audio,float impact) {
    const auto &physics=floor.physics;
    if (!physics.present(index)) return;
    const auto &item=floor.level.objects[index];
    if (item.use!=Use::Coffee || item.mass<=0) return;
    auto &fill=floor.objects[index].fill;
    if (fill<-.028f) return;
    const Pose mug=physics.object(index);
    const float remaining=impact>=spillSpeed ? -.03f : deskSurface(mug,fill).z;
    // Collect slow drips into a spray so a small turn cannot trigger a sound every tick.
    if (fill-remaining<.008f && remaining>=-.028f) return;
    const float portion=(fill-remaining)/.072f;
    fill=remaining;
    if (count==pool.size()) return;
    const V axis=rotate(mug.rot,up);
    const V low=axis*axis.y-up;
    const V radial=Vector3LengthSqr(low)>.0001f ? Vector3Normalize(low) : rotate(mug.rot,{1,0,0});
    const V at=mug.point(ceramic::desk.point(0,52,0))+radial*(ceramic::desk.radius*.001f);
    const V motion=physics.pointVelocity(index,at);
    const V carry=motion*std::min(.89f,5.f/std::max(1.f,Vector3Length(motion)));
    const V out=axis*.82f+radial*.52f+up*.40f;
    const float scale=std::cbrt(portion);
    audio.at(Sound::Slosh,at,.54f*scale);
    ++spray;
    const int drops=std::clamp(int(9*portion+.5f),2,9);
    for (int i=0;i<drops && count<pool.size();++i) {
        const float angle=2.399963f*(++sequence%610);
        const float variation=.5f+.5f*std::sin(angle*3.47f);
        const V scatter{.44f*std::cos(angle),variation*.87f,.44f*std::sin(angle)};
        const V v=carry+out+scatter*scale;
        pool[count++]={at+scatter*.009f,v,(.004f+.006f*variation)*scale,1.65f,i==0,{},spray,index};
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
    if (!previous) slope=horizon;
    const Pose last=previous.value_or(vessel);
    // Keep the travelling wave in world space as the handle turns underneath it.
    const V axis=rotate(inverse,rotate(last.rot,{1,0,0}));
    const float turn=std::atan2(axis.z,axis.x);
    slope=Vector2Rotate(slope,turn);
    rate=Vector2Rotate(rate,turn);
    const V measured=(vessel.pos-last.pos)/dt;
    // Two displacements are necessary to measure acceleration after a camera cut.
    if (!trackingVelocity) velocity=measured;
    trackingVelocity=previous.has_value();
    previous=vessel;
    const V change=(measured-velocity)*(1-std::exp(-14.f*dt));
    velocity+=change;
    const V acceleration=rotate(inverse,change)/dt;
    const float running=std::clamp((speed-4.f)/2.6f,0.f,1.f);
    const float step=.004f*std::min(4.f,speed)+.32f*running;
    const Vector2 gait{step*std::sin(stride),step*.54f*std::cos(stride*2)};
    // The wrist absorbs a walking start. A hard reversal outruns that correction.
    const Vector2 lateral{-acceleration.x,-acceleration.z};
    const float shock=std::clamp((Vector2Length(lateral)-32.f)/15.f,0.f,1.f);
    const Vector2 inertia=limit(lateral*(.0033f+.012f*shock),.62f);
    const Vector2 twist{std::clamp(turn*.017f/dt,-.24f,.24f),0};
    const Vector2 target=horizon+(sipping ? Vector2{} : gait+inertia+twist);
    // The first free mode of the surface behaves like a damped oscillator.
    const int ticks=std::max(1,int(std::ceil(dt*120)));
    const float part=dt/ticks;
    for (int i=0;i<ticks;++i) {
        rate=rate+((target-slope)*270.f-rate*6.8f)*part;
        slope=limit(slope+rate*part,.85f);
    }
    const float motion=std::min(1.f,.14f*Vector2Length(rate)+.52f*running+disturbance);
    wave=std::max(motion,wave*std::exp(-3.3f*dt));
    soundDelay-=dt;
    spillDelay-=dt;
    const float tilt=Vector2Length(slope);
    const float crest=level+.0445f*tilt+.004f*wave+.022f*disturbance;
    // A held tilt alone cannot keep feeding the crest. Leave a sip in the cup.
    if (!sipping && count<pool.size() && spillDelay<=0 && level>-.016f &&
        (motion>.18f || Vector2Length(slope-horizon)>.12f) && crest>.052f) {
        const Vector2 edge=tilt>.001f ? slope/tilt : Vector2{0,-1};
        const float volume=std::min(level+.016f,.002f+.002f*motion);
        spill(vessel,edge,volume,audio,view);
        level-=volume;
        spillDelay=.20f;
        soundDelay=.38f;
    } else if (motion>.32f && soundDelay<=0) {
        audio.sound(Sound::Slosh,.21f+.24f*motion);
        soundDelay=.31f+.12f*(1-motion);
    }
    disturbance=0;
}

void Coffee::step(Floor &floor,Effects &effects,Audio &audio,float dt) {
    for (int index:floor.physics.activeMugs()) pour(floor,index,audio);
    for (size_t i=0;i<count;) {
        auto &drop=pool[i];
        drop.lifetime-=dt;
        drop.launch.reset();
        const V path=drop.velocity*dt-up*(.5f*9.81f*dt*dt);
        drop.velocity.y-=9.81f*dt;
        const auto hit=floor.physics.pick({drop.position,path},Vector3Length(path),drop.source);
        if (hit.kind!=HitKind::Miss) {
            const float size=drop.splash ? std::min(.24f,drop.radius*40) : std::min(.092f,drop.radius*17);
            effects.stain(hit,floor,size);
            if (drop.spray) {
                audio.at(Sound::Spill,hit.point,.52f);
                const unsigned landed=drop.spray;
                for (auto &other:std::span(pool).first(count))
                    if (other.spray==landed) other.spray=0;
            }
        } else if (drop.lifetime>0) {
            drop.position+=path;
            ++i;
            continue;
        }
        drop=pool[--count];
    }
}

} // namespace office
