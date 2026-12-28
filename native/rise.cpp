#include "rise.hpp"

namespace office {
namespace {

float ease(float begin, float end, float t) {
    const float u = std::clamp((t-begin)/(end-begin),0.f,1.f);
    return u*u*(3-2*u);
}

V flat(V v) { return {v.x,0,v.z}; }

Q turn(Q from, Q to, float t) {
    return QuaternionNormalize(QuaternionSlerp(from,to,t));
}

// Solve in the plane of the target and pole. Leave some flexion at both stops.
std::array<Q,2> reach(V delta, V pole, Q yaw, float a, float b, float limit) {
    const V axis = Vector3Normalize(delta);
    const V bend = Vector3Normalize(pole-axis*Vector3DotProduct(axis,pole));
    const float d = std::clamp(Vector3Length(delta),std::sqrt(a*a+b*b+2*a*b*std::cos(limit)),a+b-.001f);
    const float along = (a*a-b*b+d*d)/(2*d);
    const V joint = axis*along+bend*std::sqrt(std::max(0.f,a*a-along*along));
    auto rotation = [yaw](V segment) {
        const V y = Vector3Normalize(segment*(-1.f));
        const V z = Vector3Normalize(Vector3CrossProduct(rotate(yaw,{1,0,0}),y));
        const V x = Vector3CrossProduct(y,z);
        return QuaternionFromMatrix({x.x,y.x,z.x,0,x.y,y.y,z.y,0,x.z,y.z,z.z,0,0,0,0,1});
    };
    return {rotation(joint),rotation(axis*d-joint)};
}

// Sweep the bent limb around the outside instead of passing through the
// floor. Carry its initial roll with it, then unwind the difference locally.
Q sweep(Q from, Q to, V outside, float t) {
    if (t >= 1) return to;
    const V a = rotate(from,up), b = rotate(to,up);
    const V u = Vector3Normalize(flat(a)), v = Vector3Normalize(flat(b));
    if (Vector3LengthSqr(u) < .5f || Vector3LengthSqr(v) < .5f)
        return turn(from,to,t);
    float yaw = std::atan2(Vector3CrossProduct(u,v).y,Vector3DotProduct(u,v));
    if (std::abs(yaw) > 2.67f && Vector3DotProduct(rotate(ry(yaw*.5f),u),outside) > 0)
        yaw -= std::copysign(2*PI,yaw);
    const float pitch = Vector3Angle(up,b)-Vector3Angle(up,a);
    const V axis = Vector3CrossProduct(up,u);
    auto arc = [&](float f) {
        return compose(ry(yaw*f),compose(QuaternionFromAxisAngle(axis,pitch*f),from));
    };
    return compose(arc(t),turn(identity,compose(QuaternionInvert(arc(1)),to),t));
}

Q clearFloor(Q q, V outside, float drop) {
    const V down = rotate(q,up)*(-1.f);
    // The trunk correction below can still lift this joint. Do not flatten a raised arm.
    const float y = -std::clamp(drop,0.f,1.f);
    if (down.y>=y) return q;
    V direction = flat(down);
    if (Vector3LengthSqr(direction) < 1e-8f) direction = outside;
    const V safe = Vector3Normalize(direction)*std::sqrt(1-y*y)+up*y;
    return compose(QuaternionFromVector3ToVector3(down,safe),q);
}

} // namespace

V riseFacing(const Skeleton &fallen, V previous) {
    const Q chest = fallen[Chest].rot;
    const V face = rotate(chest,front);
    const V spine = rotate(chest,up);
    // On the back the feet lead. On the stomach the head leads.
    V heading = flat(face-spine*face.y);
    if (Vector3LengthSqr(flat(spine)) < .04f || Vector3LengthSqr(heading) < .01f)
        heading = flat(previous);
    return Vector3LengthSqr(heading) > .0001f ? Vector3Normalize(heading) : front;
}

Vector2 footPlants(const Skeleton &fallen, float progress) {
    const float lead=ease(.17f,.425f,progress);
    const float rear=ease(.44f,.745f,progress);
    return rightBrace(fallen) ? Vector2{lead,rear} : Vector2{rear,lead};
}

Skeleton risePose(const Skeleton &fallen, const Skeleton &upright,
                  const std::array<V,BoneCount> &sizes, float floorY, float t, bool grumbo) {
    if (t <= .04f) return fallen;
    if (t >= 1) return upright;
    const Pose start = fallen[Hips], end = upright[Hips];
    const Q yaw = end.rot;
    const V forward = rotate(yaw,front), right = rotate(yaw,{1,0,0});
    const V face = rotate(fallen[Chest].rot,front);
    const float side = rightBrace(fallen) ? 1.f : -1.f;
    const float leg = sizes[LThigh].y+sizes[LShin].y;
    const bool high = start.pos.y-floorY > .57f*(end.pos.y-floorY)
                   && rotate(fallen[Chest].rot,up).y > .35f;
    const float gather = ease(.105f,.425f,t);
    const float push = ease(.435f,.89f,t);
    const float settle = ease(.49f,1,t);
    const float balance = ease(.12f,.84f,t);
    const float bounce = ease(.76f,.88f,t)*(1-ease(.88f,1,t));
    const float kneel = sizes[LThigh].z*.59f+.73f*sizes[LThigh].y;
    const V low = end.pos-forward*(leg*.34f)+right*(side*.028f)+up*(floorY+kneel-end.pos.y);
    Skeleton pose;
    Pose &hips = pose[Hips];
    hips.pos = high ? Vector3Lerp(start.pos,end.pos,balance)
                    : Vector3Lerp(Vector3Lerp(start.pos,low,gather),end.pos,push);
    if (grumbo && !high) hips.pos.y -= .028f*ease(.82f,.91f,t)*(1-ease(.91f,1,t));
    const Q tilt = compose(yaw,rx(-.395f));
    hips.rot = high ? turn(start.rot,yaw,balance) : turn(turn(start.rot,tilt,gather),yaw,push);

    // Reconstruct local anchors from both poses. This retains the small residual
    // joint offsets in the last physics step until the worker takes their weight.
    auto anchor = [&](int parent, int child, V offset) {
        return pose[parent].point(Vector3Lerp(fallen[parent].local(fallen[child].point(offset)),
            upright[parent].local(upright[child].point(offset)),gather));
    };
    // Independent world-space turns can twist the neck through half a turn during a roll.
    auto bend = [&](Bone parent, Bone child, Q target, float enter, float leave) {
        auto local = [&](const Skeleton &bones) {
            return compose(QuaternionInvert(bones[parent].rot),bones[child].rot);
        };
        const Q joint = turn(turn(local(fallen),target,enter),local(upright),leave);
        return compose(pose[parent].rot,joint);
    };
    const V waist = up*(grumbo ? -.167f : -sizes[Chest].y*.468f);
    const float curl = ease(.087f,face.y > .45f ? .425f : .365f,t);
    const Q lean = compose(yaw,compose(rx(-1.04f),rz(-side*.095f)));
    const Q support = high ? rx(-.37f) : compose(QuaternionInvert(tilt),lean);
    // Keep weight off the backrest until the worker has leaned forward.
    const float shock = ease(.04f,.107f,t)*(1-(high ? curl : ease(.107f,.205f,t)));
    Q chest = bend(Hips,Chest,support,curl,settle);
    chest = compose(chest,rx((high || face.y > .4f ? -.16f : .16f)*shock+(grumbo ? .15f : .045f)*bounce));
    pose[Chest] = {anchor(Hips,Chest,waist)-rotate(chest,waist),chest};
    const Q gaze = bend(Chest,Head,rx(high ? .22f : .44f),ease(.125f,.425f,t),ease(.54f,1,t));
    pose[Head] = {anchor(Chest,Head,{}),compose(gaze,rx(-(grumbo ? .21f : .07f)*bounce))};

    for (int bone : {LArm,RArm,LThigh,RThigh}) {
        const bool arm = bone < LThigh;
        const float sign = bone == LArm || bone == LThigh ? -1.f : 1.f;
        const bool brace = sign == side;
        const V outside = right*sign;
        const float a = sizes[bone].y, b = sizes[bone+1].y;
        const int parent = arm ? Chest : Hips;
        const V socket = anchor(parent,bone,up*(a*.5f));
        const V local = upright[parent].local(upright[bone].point(up*(a*.5f)));
        std::array<Q,2> goal;
        float enter = ease(.08f,.425f,t), leave = ease(.98f,1,t);
        if (high) {
            leave = arm ? ease(.16f,.92f,t) : balance;
        } else if (arm) {
            const V base = end.local(upright[Chest].point(waist));
            const V shoulder = low+rotate(tilt,base)+rotate(lean,local-waist);
            const V hand = flat(shoulder)+up*(floorY+(brace ? .112f : .205f))
                         +outside*(brace ? .073f : .12f)+forward*(brace ? .09f : .20f);
            goal = reach(hand-shoulder,outside*.72f-forward,yaw,a,b,2.52f);
            enter = ease(.08f,brace ? .36f : .415f,t);
            leave = ease(brace ? .445f : .405f,.84f,t);
        } else {
            const V ankle = upright[bone+1].point(up*(-b*.5f));
            const V hip = low+rotate(tilt,local);
            const V knee = hip+rotate(compose(yaw,rx(std::acos(.73f))),up*(-a));
            const V toe = knee+rotate(compose(yaw,rx(-1.68f)),up*(-b));
            const float step = ease(.455f,.745f,t);
            const V target = brace ? Vector3Lerp(toe,ankle,step)+up*(.046f*4*step*(1-step)) : ankle;
            goal = reach(target-(t < .425f ? hip : socket),forward,yaw,a,b,2.36f);
        }
        V pivot = socket;
        for (int i = 0; i < 2; ++i) {
            const int j = bone+i;
            const float length = sizes[j].y;
            const Q from = high ? fallen[j].rot : sweep(fallen[j].rot,goal[i],outside,enter);
            Q rotation = turn(from,upright[j].rot,leave);
            const V vertical = rotate(QuaternionInvert(rotation),up);
            const float edge = .5f*(sizes[j].x*std::abs(vertical.x)+sizes[j].z*std::abs(vertical.z));
            const float pad = arm && i ? .092f : sizes[j].z*.5f;
            const float plant = !arm && i ? ease(.31f,.425f,t) : 0;
            const float clearance = std::max(edge,pad*(1-plant));
            const float room = (pivot.y-floorY-clearance)/length;
            const float correction = ease(.045f,.19f,t)*(1-ease(.83f,1,t));
            rotation = turn(rotation,clearFloor(rotation,outside,room),correction);
            if (i) {
                // Separate sweeps can fold the hinge beyond its stop between two valid poses.
                const V lower=rotate(rotation,up), upper=rotate(pose[j-1].rot,up);
                const float excess=Vector3Angle(lower,upper)-(arm ? 149.f : 139.f)*DEG2RAD;
                if (excess>0) {
                    const Q open=QuaternionFromAxisAngle(Vector3CrossProduct(lower,upper),excess*ease(.04f,.08f,t));
                    rotation=compose(open,rotation);
                }
                const V gap = fallen[j-1].local(fallen[j].point(up*(length*.5f)))+up*(a*.5f);
                pivot += rotate(pose[j-1].rot,gap)*(1-gather);
            }
            pose[j] = {pivot-rotate(rotation,up*(length*.5f)),rotation};
            pivot = pose[j].point(up*(-length*.5f));
        }
    }
    // Until the first foot plants, contact can move from the shoulder to
    // either hand or knee. Keep the lowest box close to the floor as it rolls.
    if (!high && t < .425f) {
        float gap = leg;
        for (int j = 0; j < BoneCount; ++j) {
            const V axis = rotate(QuaternionInvert(pose[j].rot),up);
            const V size = sizes[j];
            const float radius = .5f*(std::abs(axis.x)*size.x+std::abs(axis.y)*size.y+std::abs(axis.z)*size.z);
            gap = std::min(gap,pose[j].pos.y-floorY-radius);
        }
        const float shift = std::clamp(gap,0.f,.03f)-std::min(gap,.24f);
        const float weight = ease(.04f,.115f,t)*(1-ease(.32f,.425f,t));
        for (Pose &bone : pose) bone.pos.y += weight*shift;
    }
    return pose;
}

} // namespace office
