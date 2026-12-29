#include "grumbo.hpp"
#include "building.hpp"
#include "cart.hpp"
#include "lift.hpp"
#include "audio.hpp"
#include "effects.hpp"
#include "life.hpp"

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

void plan(Grumbo &g,Employee &body,const Physics &physics,V eye) {
    g.probe=.095f;
    if (!body.detour) {
        const V step=g.goal-g.feet;
        const V next=g.feet+Vector3Normalize(step)*std::min(Vector3Length(step),.54f);
        if (clearOfPlayer(g.feet,next,eye) && physics.passage(g.index,g.feet,next,1.38f,.285f)) {
            g.blocked=0;
            return;
        }
        g.blocked+=g.probe;
        if (g.blocked<.28f) return;
        body.detour.emplace();
    }

    const V end=g.cartIndex>=0 ? g.cartStand : route[g.stop].place();
    const auto via=body.detour->next(physics,g.index,g.feet,end,eye,1.38f,.285f);
    if (via) {
        g.goal=*via;
        g.blocked=0;
        if (Vector3DistanceSqr(g.goal,end)<.0001f) body.detour.reset();
    } else {
        g.blocked=.28f;
        g.goal=end;
        g.probe=body.detour->searching() ? 0 : .45f;
        if (g.probe>0) body.detour.reset();
    }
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
    g.working=false;
    g.probe=g.blocked=0;
}

void chuckle(Grumbo &g,V head,Audio &audio) {
    if (g.laugh>0) return;
    audio.at(Sound::Chuckle,head,.65f);
    g.laugh=2.1f;
}

constexpr V parking{lift::sill(lift::Deck::Staff).x,0,lift::sill(lift::Deck::Staff).z-1.30f};
constexpr V turnIn{parking.x,0,10.15f};

V standAt(Pose pose) {
    V point=pose.point(cart::handle+V{0,0,.43f});
    point.y=0;
    return point;
}

bool available(const Floor &floor,int object) {
    return object>=0 && object<int(floor.level.objects.size()) && floor.pushing!=object &&
           floor.level.objects[object].use==Use::Cart && floor.physics.present(object);
}

Pose trackCart(Grumbo &g,Floor &floor,float dt) {
    g.cartTime+=dt;
    if (!g.pushingCart) g.stalled=g.blocked>0 ? g.stalled+dt : 0;
    if (!available(floor,g.cartIndex) || g.cartTime>40.f || g.stalled>4.f) {
        g.cancelCart();
        return {};
    }
    const Pose pose=floor.physics.object(g.cartIndex);
    const V stand=standAt(pose);
    const float drift=Vector3Distance(stand,g.cartStand);
    if (!cart::upright(pose) || std::abs(pose.pos.y+cart::floor)>.12f || (!g.pushingCart && drift>.25f))
        g.cancelCart();
    else if (!g.pushingCart && drift>.025f) {
        g.goal=g.cartStand=stand;
        g.resetPath=true;
        g.probe=g.blocked=0;
    }
    return pose;
}

void steer(Grumbo &g,Physics &physics,Pose pose,V eye,float dt) {
    const V centre{pose.pos.x,0,pose.pos.z};
    V delta=g.cartGoal-centre;
    float range=Vector3Length(delta);
    if (range<.15f && g.cartGoal.z!=parking.z) {
        g.cartGoal=parking;
        delta=parking-centre;
        range=Vector3Length(delta);
        g.bestRange=range;
        g.stalled=0;
    }
    if (range<.09f) {
        physics.driveCart(g.cartIndex,{},PI,dt);
        g.cancelCart();
        return;
    }
    if (range<g.bestRange-.07f) {
        g.bestRange=range;
        g.stalled=0;
    }
    g.stalled+=dt;
    const float angle=std::atan2(-delta.x,-delta.z);
    const float error=std::abs(std::remainder(angle-cart::yaw(pose),2*PI));
    const V direction=delta*(1/range);
    // Keep rolling slowly in a turn to overcome static friction at the wheels.
    const bool clear=clearOfPlayer(centre,centre+direction*1.05f,eye);
    const float speed=clear ? std::min(error<.32f ? 1.12f : .32f,range*2.f) : 0;
    physics.driveCart(g.cartIndex,direction*speed,angle,dt);
}

} // namespace

const char *Grumbo::callCart(Floor &floor,int object) {
    if (cartIndex>=0 && cartIndex==object) {
        cancelCart();
        return "Grumbo: Cancelled! I'll refund the ding.";
    }
    if (index<0 || !available(floor,object) || floor.physics.fallen(index) || floor.staff[index].recovery)
        return "Grumbo: Both hands are booked!";
    const Pose pose=floor.physics.object(object);
    if (!cart::upright(pose) || std::abs(pose.pos.y+cart::floor)>.12f)
        return "Grumbo: Wheels down, please!";
    if (Vector3Distance(feet,pose.pos)>25.f)
        return "Grumbo: That's outside my delivery zone!";
    cartIndex=object;
    pushingCart=working=false;
    cartTime=stalled=probe=blocked=work=0;
    goal=cartStand=standAt(pose);
    floor.staff[index].detour.reset();
    return "Grumbo: One express delivery! I take tips in biscuits.";
}

void Grumbo::cancelCart() {
    if (cartIndex<0) return;
    cartIndex=-1;
    pushingCart=false;
    goal=route[stop].place();
    probe=blocked=0;
    resetPath=true;
}

const char *Grumbo::task() const {
    if (cartIndex>=0) return pushingCart ? "Pushing the cart to the lift" : "Answering the cart bell";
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
        cancelCart();
        body.recovery.reset();
        body.detour.reset();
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
        if (held==index || body.down>0 || physics.onCart(index)) return;
        const auto anchor=startRecovery(floor,index,eye,-1);
        if (!anchor) { body.down=.18f; return; }
        feet=anchor->pos;
        const V facing=rotate(anchor->rot,front);
        yaw=std::atan2(-facing.x,-facing.z);
        goal=route[stop].place();
        working=false;
        probe=blocked=walk=work=look=0;
    }
    if (body.recovery) {
        const auto upright=animateGrumbo({feet,ry(yaw)},time,distance,0,job,0,0,0);
        advanceRecovery(floor,index,upright,dt,audio);
        if (!body.recovery) {
            hurry=3.5f;
            chuckle(*this,body.bones[Head].pos,audio);
        }
        return;
    }
    body.wasFallen=false;
    const V toEye=eye-feet;
    const float eyeYaw=std::atan2(-toEye.x,-toEye.z);
    const bool nearby=Vector3LengthSqr(toEye)<4.0f*4.0f;
    float heading=yaw;
    float travel=0;
    const Pose trolley=cartIndex>=0 ? trackCart(*this,floor,dt) : Pose{};
    if (resetPath) {
        body.detour.reset();
        resetPath=false;
    }
    if (cartIndex>=0 && (pushingCart || Vector3Distance(feet,cartStand)<.025f)) {
        heading=cart::yaw(trolley);
        const V stand=standAt(trolley);
        const float gap=Vector3Distance(feet,stand);
        if (!pushingCart && std::abs(std::remainder(heading-yaw,2*PI))<.08f) {
            pushingCart=true;
            stalled=0;
            body.detour.reset();
            cartGoal=std::abs(trolley.pos.x-parking.x)<.45f && trolley.pos.z>turnIn.z ? parking : turnIn;
            bestRange=Vector3Distance(cartGoal,trolley.pos);
        }
        if (pushingCart) {
            if (gap>.10f || !clearOfPlayer(feet,stand,eye) ||
                !physics.passage(index,feet,stand,1.38f,.285f,cartIndex)) cancelCart();
            else {
                travel=std::min(gap,dt*2.35f);
                feet=feet+Vector3Normalize(stand-feet)*travel;
                steer(*this,physics,trolley,eye,dt);
            }
        }
    } else if (retort>0) heading=eyeYaw;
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
        if (Vector3DistanceSqr(goal,feet)<.015f*.015f) {
            feet=goal;
            if (body.detour) {
                goal=cartIndex>=0 ? cartStand : route[stop].place();
                probe=0;
            } else if (route[stop].seconds>0) startWork(*this,audio,effects);
            else advance(*this,audio);
        } else {
            probe-=dt;
            if (probe<=0) plan(*this,body,physics,eye);
            const V delta=goal-feet;
            const float length=Vector3Length(delta);
            const V axis=Vector3Normalize(delta);
            heading=std::atan2(-axis.x,-axis.z);
            if (blocked==0 && std::abs(std::remainder(heading-yaw,2*PI))<1.12f) {
                travel=std::min(length,dt*(hurry>0 ? 2.45f : job==Errand::Coffee ? 1.15f : 1.47f));
                feet=feet+axis*travel;
            }
        }
    }

    stride+=travel;
    distance+=travel;
    if (stride>=.44f) {
        stride-=.44f;
        if (nearby) audio.at(Sound::Step,feet,.18f);
    }
    yaw=std::remainder(yaw+std::clamp(std::remainder(heading-yaw,2*PI),-dt*5.7f,dt*5.7f),2*PI);
    const float glance=nearby ? std::clamp(std::remainder(eyeYaw-yaw,2*PI),-.84f,.84f) : 0;
    look=toward(look,glance,dt*3.1f);
    walk=toward(walk,travel>0 ? 1.f : 0.f,dt*7.f);
    work=toward(work,working && !retort ? 1.f : 0.f,dt*4.f);
    body.bones=animateGrumbo({feet,ry(yaw)},time,distance,walk,job,work,look,body.flinch,
                             pushingCart ? &trolley : nullptr);
    physics.staff(index,body.bones,body.sizes);
}

} // namespace office
