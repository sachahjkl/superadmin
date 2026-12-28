#include "life.hpp"
#include "rise.hpp"

namespace office {
namespace {

bool clearOfPlayer(V at,V eye) {
    const V d=eye-at;
    return d.y<-.15f || d.y>2.65f || d.x*d.x+d.z*d.z>=.64f*.64f;
}

std::optional<Pose> support(const Physics &physics,int index,const Skeleton &bones,V eye,
                            const Station *station,int seatIndex,V previous) {
    const float height=station ? 1.81f : 1.38f;
    const float radius=station ? .25f : .285f;
    const int chair=station ? station->chair : -1;
    const V hips=bones[Hips].pos;
    const V origin{hips.x,station ? station->seat.pos.y : 0.f,hips.z};

    // A worker slumped in the chair can push off it without rolling down onto the floor.
    if (station && hips.y-origin.y>.36f && Vector3DistanceSqr(origin,station->seat.pos)<.30f*.30f &&
        (chair<0 || seatIndex!=chair) && clearOfPlayer(station->seat.pos,eye) &&
        physics.ground(station->seat.pos) &&
        physics.passage(index,station->seat.pos,station->seat.pos,height,radius,chair))
        return station->seat;

    const V facing=riseFacing(bones,previous);
    const Q turn=ry(std::atan2(-facing.x,-facing.z));
    const V back=facing*(station ? -standingReach : 0.f);
    auto place=[&](V target)->std::optional<Pose> {
        const auto ground=physics.ground(target);
        if (!ground || !clearOfPlayer(*ground,eye)) return {};
        const V base=*ground+back;
        if (!physics.passage(index,*ground,base,height,radius)) return {};
        // Do not pull a body through a wall to reach a clear point on the other side.
        if (Vector3DistanceSqr(origin,target)>.0001f &&
            !physics.passage(index,origin,*ground,.24f,.105f,chair)) return {};
        return Pose{base,turn};
    };
    if (auto here=place(origin)) return here;
    // A low shelf or the player's legs can block the point directly under the hips.
    for (float distance : {.29f,.54f,.79f}) {
        for (int step : {0,1,-1,2,-2,3,-3,4}) {
            if (auto near=place(origin+rotate(ry(step*PI/4),facing)*distance)) return near;
        }
    }
    return {};
}

} // namespace

std::optional<Pose> startRecovery(Floor &floor,int index,V eye,int seatIndex) {
    auto &physics=floor.physics;
    if (!physics.fallen(index)) return {};
    auto &body=floor.staff[index];
    const bool grumbo=index==floor.grumbo.index;
    const auto *station=grumbo ? nullptr : &floor.level.stations[index];
    const V heading=rotate(grumbo ? ry(floor.grumbo.yaw) : compose(station->seat.rot,ry(body.turn)),front);
    const auto anchor=support(physics,index,physics.pose(index),eye,station,seatIndex,heading);
    if (!anchor || !physics.recover(index)) return {};
    body.bones=physics.pose(index);
    body.recovery.emplace(body.bones);
    body.detour.reset();
    body.damage.clear();
    body.wasFallen=body.resting=false;
    body.down=body.flinch=body.probe=0;
    return anchor;
}

void advanceRecovery(Floor &floor,int index,const Skeleton &upright,float dt,Audio &audio) {
    auto &body=floor.staff[index];
    auto &rise=*body.recovery;
    const bool grumbo=index==floor.grumbo.index;
    const float ground=grumbo ? floor.grumbo.feet.y : floor.level.stations[index].seat.pos.y;
    const float before=rise.progress;
    rise.progress=std::min(1.f,before+dt/(grumbo ? 1.13f : 1.56f));
    body.bones=risePose(rise.fallen,upright,body.sizes,ground,rise.progress,grumbo);
    floor.physics.staff(index,body.bones,body.sizes);
    if (before<.36f && rise.progress>=.36f && rise.fallen[Hips].pos.y-ground<.36f)
        audio.at(Sound::Thud,body.bones[Hips].pos,.18f);
    if (before<.745f && rise.progress>=.745f) {
        const Bone rear=rightBrace(rise.fallen) ? RShin : LShin;
        audio.at(grumbo ? Sound::Step : Sound::Carpet,body.bones[rear].pos,.31f);
    }
    if (rise.progress==1) body.recovery.reset();
}

} // namespace office
