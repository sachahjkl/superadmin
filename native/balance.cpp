#include "balance.hpp"

namespace office {
namespace {

float ease(float begin, float end, float time) {
    const float t = std::clamp((time-begin)/(end-begin),0.f,1.f);
    return t*t*(3-2*t);
}

V flat(V v) { return {v.x,0,v.z}; }

V limit(V v, float maximum) {
    const float length = Vector3Length(v);
    return length > maximum ? v*(maximum/length) : v;
}

// Exact damped response. A new impulse changes velocity without moving a joint.
void spring(V &position, V &velocity, float frequency, float drag, float dt) {
    const float scale = std::exp(-drag*dt);
    const float cosine = std::cos(frequency*dt)*scale;
    const float sine = std::sin(frequency*dt)*scale;
    const V phase = (velocity+position*drag)*(1/frequency);
    const V next = position*cosine+phase*sine;
    velocity = (phase*cosine-position*sine)*frequency-next*drag;
    position = next;
}

V end(const Pose &bone, float length) {
    return bone.point(up*(-.5f*length));
}

// Carry the original roll into the bend. The signalling arm uses a different roll axis.
void reach(Pose &upper, Pose &lower, float a, float b, V root, V target, V pole, float weight) {
    const V axis = Vector3Normalize(target-root);
    const V bend = Vector3Normalize(pole-axis*Vector3DotProduct(axis,pole));
    const float distance = std::clamp(Vector3Distance(root,target),.32f*(a+b),a+b-.002f);
    const float along = (a*a-b*b+distance*distance)/(2*distance);
    const V joint = axis*along+bend*std::sqrt(std::max(0.f,a*a-along*along));
    auto aim = [weight](Pose &bone, V start, V delta, float length) {
        const Q turn = QuaternionFromVector3ToVector3(rotate(bone.rot,up)*-1.f,Vector3Normalize(delta));
        bone.rot = compose(QuaternionSlerp(identity,turn,weight),bone.rot);
        bone.pos = start-rotate(bone.rot,up)*(.5f*length);
        return end(bone,length);
    };
    const V elbow = aim(upper,root,joint,a);
    aim(lower,elbow,axis*distance-joint,b);
}

bool freeStep(const Physics &physics, int index, V eye, V start, V delta) {
    const V target = start+delta;
    const auto floor = physics.ground(target);
    if (!floor || std::abs(floor->y-target.y) > .035f) return false;
    if (eye.y > target.y && eye.y < target.y+2.3f && Vector3LengthSqr(flat(eye-target)) < .36f*.36f)
        return false;
    return physics.passage(index,start,target,.66f,.126f);
}

} // namespace

void Balance::hit(Bone bone, V blow) {
    const float strength = std::min(1.25f,Vector3Length(blow)/120.f);
    const V direction = flat(blow)*(1.f/std::max(1.f,Vector3Length(blow)));
    const bool low = bone == Hips || bone >= LThigh;
    const V drive = direction*strength;
    velocity += drive*(low ? 3.6f : 5.9f);
    neckSpeed += drive*(bone == Head ? 9.f : -3.1f);
    impulse = limit(impulse*.24f+blow,165.f);
    effort = std::min(1.f,std::max(guard,strength));
    age = 0;
    checkStep = stepTime < 0 && Vector3Length(drive) > .50f;
    load += strength;
    if (load > 1.49f && release < 0) release = .125f;
}

void Balance::advance(const Physics &physics, int index, V eye, Pose anchor, float stand,
                      const std::array<V,BoneCount> &sizes, Skeleton &bones, float dt) {
    age += dt;
    load *= std::exp(-1.35f*dt);
    if (release > 0) release = std::max(0.f,release-dt);
    spring(lean,velocity,8,5.4f,dt);
    spring(recoil,neckSpeed,15,9,dt);

    const V across = rotate(anchor.rot,{1,0,0});
    const V forward = rotate(anchor.rot,front);
    if (checkStep && stand == 1) {
        const V direction = Vector3Normalize(flat(impulse));
        const float side = Vector3DotProduct(direction,across) < 0 ? -1.f : 1.f;
        foot = side < 0 ? LShin : RShin;
        V from = end(start[foot],sizes[foot].y);
        from.y = anchor.pos.y;
        const V stride = direction*(.23f*effort)+across*(side*.036f);
        if (freeStep(physics,index,eye,from,stride)) {
            step = stride;
            stepTime = 0;
        }
    }
    checkStep = false;
    const float phase = age/duration();
    guard += (effort*(1-ease(.33f,.78f,phase))-guard)*(1-std::exp(-14.f*dt));
    if (stepTime >= 0) stepTime += dt;
    const float plant = ease(.065f,.30f,stepTime)-ease(.53f,.84f,stepTime);
    const float lift = 4*plant*(1-plant);
    const float standing = ease(.65f,1,stand);
    const V tilt = limit(lean,.40f)*(1-ease(.78f,1,phase));
    const V shift = (tilt*.20f+step*(.46f*plant)-up*(.047f*guard+.018f*lift))*standing;
    bones = start;
    bones[Hips].pos += shift;

    // The cushion holds the pelvis and the backrest limits backward extension.
    const float back = std::min(-Vector3DotProduct(tilt,forward),Lerp(.105f,.4f,standing));
    const float side = Vector3DotProduct(tilt,across);
    const Q sway = compose(QuaternionFromAxisAngle(across,back),QuaternionFromAxisAngle(forward,side));
    auto pivot = [&](Bone bone, V oldPoint, V newPoint, Q rotation) {
        bones[bone].pos = newPoint+rotate(rotation,start[bone].pos-oldPoint);
        bones[bone].rot = compose(rotation,start[bone].rot);
    };
    const V waist = start[Chest].point(up*(-sizes[Chest].y*.468f));
    pivot(Chest,waist,waist+shift,sway);
    const V neck = start[Head].point(up*(-sizes[Head].y*.42f));
    const V snap = limit(recoil,.32f);
    const Q nod = compose(QuaternionFromAxisAngle(across,-Vector3DotProduct(snap,forward)),
                          QuaternionFromAxisAngle(forward,Vector3DotProduct(snap,across)));
    pivot(Head,neck,bones[Chest].point(start[Chest].local(neck)),
          compose(sway,compose(nod,ry(-Vector3DotProduct(snap,across)))));

    for (bool right : {false,true}) {
        const float sign = right ? 1.f : -1.f;
        const Bone arm = right ? RArm : LArm, lower = Bone(arm+1);
        const float a = sizes[arm].y, b = sizes[lower].y;
        const V shoulder = bones[Chest].point(start[Chest].local(start[arm].point(up*(a*.5f))));
        const float catchSide = std::clamp(.5f+sign*side*2.f,0.f,1.f);
        const V protect = bones[Chest].point({sign*(.155f+.27f*catchSide),.18f-.25f*catchSide,-.31f});
        const V support = anchor.point({sign*.294f,.72f,-.21f});
        const V wrist = Vector3Lerp(support,protect,standing+(1-standing)*(1-catchSide));
        reach(bones[arm],bones[lower],a,b,shoulder,wrist,across*(sign*.65f)-up*.74f-forward*.33f,guard);

        if (standing == 0) continue;
        const Bone thigh = right ? RThigh : LThigh, shin = Bone(thigh+1);
        const float thighLength = sizes[thigh].y, shinLength = sizes[shin].y;
        const V hip = start[thigh].point(up*(thighLength*.5f))+shift;
        V ankle = end(start[shin],shinLength);
        if (shin == foot) ankle += step*plant+up*(.078f*lift);
        reach(bones[thigh],bones[shin],thighLength,shinLength,hip,ankle,forward,1);
    }
}

} // namespace office
