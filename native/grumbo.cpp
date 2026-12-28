#include "grumbo.hpp"
#include "building.hpp"
#include "audio.hpp"
#include "effects.hpp"

namespace office {
namespace {

struct Stop {
    float x,z;
    Errand job;
    float seconds=0, yaw=0;
    V place() const { return {x,0,z}; }
};
using enum Errand;

// Only the service rooms have the same entrances on every floor. The return lane misses the lift arrival.
constexpr Stop route[]{
    {1.46f,7.19f,Mop,4.6f,2.63f}, {-1.19f,5.46f,Mop,2.6f,.37f}, {-.92f,2.05f,Mop,3.8f,-.5f},
    {1.18f,4.03f,Mop}, {.95f,9.12f,Collect}, {.79f,12.95f,Collect}, {-.36f,15.78f,Collect},
    {-.52f,19.94f,Collect}, {2.86f,20.04f,Collect,2.6f,-2.62f},
    {-.52f,19.94f,Deliver}, {-.36f,15.78f,Deliver}, {.79f,12.95f,Deliver}, {.88f,9.39f,Deliver},
    {-8.90f,9.56f,Deliver}, {-8.94f,13.55f,Deliver}, {-7.44f,16.79f,Deliver,2.55f,-PI*.5f},
    {-9.23f,15.10f,Mop,2.2f,.37f}, {-8.88f,10.03f,Mop}, {-5.20f,8.35f,Mop,3.5f,1.67f},
    {.90f,9.10f,Collect}, {.79f,12.95f,Collect}, {-.36f,15.78f,Collect},
    {-.69f,20.42f,Collect,2.7f,PI}, {-.36f,15.78f,Coffee}, {.79f,12.95f,Coffee},
    {.85f,9.35f,Coffee}, {-3.72f,6.32f,Coffee,3.4f,0}
};

float toward(float value,float target,float step) {
    return value+std::clamp(target-value,-step,step);
}

bool pass(const Physics &physics,int index,V from,V to,V eye) {
    if (eye.y>0 && eye.y<2.8f) {
        const V step=to-from;
        const V d=V{eye.x,0,eye.z}-from;
        const float u=std::clamp(Vector3DotProduct(d,step)/std::max(.0001f,Vector3LengthSqr(step)),0.f,1.f);
        if (Vector3LengthSqr(d-step*u)<.69f*.69f && (u>0 || Vector3LengthSqr(step)<.0001f)) return false;
    }
    return physics.passage(index,from,to,1.38f,.285f);
}

bool stepAside(Grumbo &g,const Physics &physics,V eye,V direction) {
    const V side=Vector3CrossProduct(direction,up);
    for (float lateral : {1.0f,-1.0f,1.55f,-1.55f}) {
        const V corner=g.feet+side*lateral+direction*.10f;
        const V ahead=corner+direction*1.14f;
        if (pass(physics,g.index,g.feet,corner,eye) && pass(physics,g.index,corner,ahead,eye)) {
            g.goal=corner;
            g.detour=true;
            return true;
        }
    }
    return false;
}

bool recover(Grumbo &g,Floor &floor,V eye) {
    const auto clear=[&](V at) { return pass(floor.physics,g.index,at,at,eye); };
    // A thrown caretaker can land in a locked room. Choose a safe point on the interrupted path.
    if (!clear(g.feet)) {
        const size_t last=(g.stop+std::size(route)-1)%std::size(route);
        V safe=g.feet;
        for (int i=1;i<=8;++i) {
            safe=Vector3Lerp(g.feet,route[last].place(),i*.125f);
            if (clear(safe)) break;
        }
        if (!clear(safe)) {
            safe=route[g.stop].place();
            if (!clear(safe)) return false;
        }
        g.feet=safe;
        g.working=false;
    }
    floor.physics.recover(g.index);
    g.goal=route[g.stop].place();
    g.detour=false;
    g.probe=g.blocked=0;
    return true;
}

void startWork(Grumbo &g,Audio &audio,Effects &effects) {
    const auto &stop=route[g.stop];
    g.working=true;
    g.remaining=stop.seconds;
    g.swish=0;
    const V at=g.feet+rotate(ry(stop.yaw),{0,.92f,-.46f});
    if (g.job==Collect) {
        const bool coffee=route[(g.stop+1)%std::size(route)].job==Coffee;
        audio.at(coffee ? Sound::Coffee : Sound::Copier,at,.62f);
        effects.emit(coffee ? Effect::Steam : Effect::Paper,at,up,.45f);
    } else if (g.job==Deliver) {
        audio.at(Sound::Stamp,at,.52f);
        effects.emit(Effect::Paper,at,up,.33f);
    } else if (g.job==Coffee) audio.at(Sound::Cups,at,.50f);
}

void advance(Grumbo &g,Audio &audio) {
    if (g.working) ++g.completed;
    g.stop=(g.stop+1)%std::size(route);
    const auto &next=route[g.stop];
    if (g.job!=Coffee && next.job==Coffee) audio.at(Sound::Cups,g.feet+up,.53f);
    g.goal=next.place();
    g.job=next.job;
    g.working=g.detour=false;
    g.probe=g.blocked=0;
}

void chuckle(Grumbo &g,V head,Audio &audio) {
    if (g.laugh>0) return;
    audio.at(Sound::Chuckle,head,.65f);
    g.laugh=2.1f;
}

} // namespace

const char *Grumbo::task() const {
    switch (job) {
        case Errand::Mop: return working ? "Polishing the floor" : "On mop patrol";
        case Errand::Collect: return stop<=8 ? "Collecting copies" : "Picking up coffee";
        case Errand::Deliver: return "Delivering paperwork to HR";
        case Errand::Coffee: return "Coffee for the night shift";
    }
    return "";
}

void Grumbo::start(Floor &floor,const std::array<V,BoneCount> &sizes) {
    index=int(floor.staff.size());
    const auto &stop=route[0];
    feet=goal=stop.place();
    yaw=stop.yaw;
    job=stop.job;
    working=true;
    remaining=stop.seconds;
    work=1;
    auto &body=floor.staff.emplace_back();
    body.sizes=sizes;
    body.bones=animateGrumbo({feet,ry(yaw)},0,0,0,job,work,0,0);
    floor.physics.staff(index,body.bones,body.sizes);
}

const char *Grumbo::tease(Floor &floor,V eye,Effects &effects,Audio &audio) {
    auto &body=floor.staff[index];
    chuckle(*this,body.bones[Head].pos,audio);
    ++pranks;
    if (floor.physics.fallen(index)) {
        body.down=.01f;
        return "Grumbo: Again! Higher this time!";
    }
    body.flinch=.75f;
    hurry=6.f;
    retort=.86f;
    if (pranks%2==0) {
        const V start=body.bones[RForearm].pos;
        const V d=Vector3Normalize(eye-start);
        effects.emit(Effect::Paper,start,d,.65f);
        return "Grumbo: Paperwork! Catch!";
    }
    if (job==Errand::Mop) {
        effects.emit(Effect::Splash,eye+Vector3Normalize(feet-eye)*.58f,up,.73f);
        audio.at(Sound::Mop,eye,.54f);
        return "Grumbo: Now you're spotless!";
    }
    return job==Errand::Coffee ? "Grumbo: Last one there buys croissants!" : "Grumbo: Race you to the lift!";
}

void Grumbo::update(Floor &floor,V eye,float time,float dt,int held,Effects &effects,Audio &audio) {
    if (index<0 || dt<=0) return;
    auto &body=floor.staff[index];
    auto &physics=floor.physics;
    for (auto *timer:{&hurry,&retort,&laugh,&body.flinch}) *timer=std::max(0.f,*timer-dt);
    if (physics.fallen(index)) {
        if (!body.wasFallen) {
            body.wasFallen=true;
            const V at=body.bones[Chest].pos;
            chuckle(*this,body.bones[Head].pos,audio);
            if (job==Errand::Coffee) audio.at(Sound::Cups,at,.68f);
            effects.emit(job==Errand::Coffee ? Effect::Coffee : job==Errand::Mop ? Effect::Splash : Effect::Paper,
                         at,up,.95f);
            if (body.down<=0) body.down=2.7f;
        }
        body.bones=physics.pose(index);
        body.down=std::max(0.f,body.down-dt);
        if (held==index || body.down>0 || !recover(*this,floor,eye)) return;
        hurry=3.5f;
        body.flinch=.48f;
        walk=work=0;
    }
    body.wasFallen=false;
    const V toEye=eye-feet;
    const float eyeYaw=std::atan2(-toEye.x,-toEye.z);
    const bool nearby=Vector3LengthSqr(toEye)<4.0f*4.0f;
    float heading=yaw;
    float travel=0;
    if (retort>0) heading=eyeYaw;
    else if (working) {
        heading=route[stop].yaw;
        if (job==Errand::Mop && (swish-=dt)<=0) {
            swish=PI/7.2f;
            if (nearby) {
                const auto head=burdenPose(body.bones,job).pos;
                audio.at(Sound::Mop,head,.40f);
                effects.emit(Effect::Splash,head,up,.15f);
            }
        }
        remaining-=dt;
        if (remaining<=0) advance(*this,audio);
    } else {
        const V delta=goal-feet;
        const float length=Vector3Length(delta);
        if (length<.015f) {
            feet=goal;
            if (detour) {
                goal=route[stop].place();
                detour=false;
                probe=0;
            } else if (route[stop].seconds>0) startWork(*this,audio,effects);
            else advance(*this,audio);
        } else {
            const V axis=delta/length;
            heading=std::atan2(-axis.x,-axis.z);
            probe-=dt;
            if (probe<=0) {
                probe=.095f;
                const V next=feet+axis*std::min(length,.54f);
                if (pass(physics,index,feet,next,eye)) blocked=0;
                else {
                    blocked+=probe;
                    if (blocked>=.28f && stepAside(*this,physics,eye,axis)) probe=0;
                }
            }
            if (blocked==0 && std::abs(std::remainder(heading-yaw,2*PI))<1.12f) {
                travel=std::min(length,dt*(hurry>0 ? 2.45f : job==Errand::Coffee ? 1.15f : 1.47f));
                feet=feet+axis*travel;
                stride+=travel;
                distance+=travel;
                if (stride>=.44f) {
                    stride-=.44f;
                    if (nearby) audio.at(Sound::Step,feet,.18f);
                }
            }
        }
    }

    yaw=std::remainder(yaw+std::clamp(std::remainder(heading-yaw,2*PI),-dt*5.7f,dt*5.7f),2*PI);
    const float glance=nearby ? std::clamp(std::remainder(eyeYaw-yaw,2*PI),-.84f,.84f) : 0;
    look=toward(look,glance,dt*3.1f);
    walk=toward(walk,travel>0 ? 1.f : 0.f,dt*7.f);
    work=toward(work,working && !retort ? 1.f : 0.f,dt*4.f);
    body.bones=animateGrumbo({feet,ry(yaw)},time,distance,walk,job,work,look,body.flinch);
    physics.staff(index,body.bones,body.sizes);
}

} // namespace office
