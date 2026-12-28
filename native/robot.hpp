#pragma once
#include "scene.hpp"

namespace office {

struct RobotDamage {
    static constexpr float duration=.68f;
    Bone bone=BoneCount;
    V point{}, normal{}, tangent{};
    float age=0;

    void hit(Bone target,const Skeleton &pose,V contact,V outward) {
        if (unsigned(target)>=BoneCount) return;
        const Pose &part=pose[target];
        const V local=part.local(contact);
        V n=rotate(QuaternionInvert(part.rot),outward);
        if (!std::isfinite(Vector3LengthSqr(local))) return;
        const float length=Vector3Length(n);
        if (!std::isfinite(length) || length<1e-6f) return;
        bone=target;
        point=local;
        normal=n/length;
        const V axis=std::abs(normal.y)>.95f ? front : up;
        tangent=Vector3Normalize(Vector3CrossProduct(axis,normal));
        age=0;
    }

    bool active() const { return bone!=BoneCount; }
    void clear() { *this={}; }
    void update(float dt) {
        if (active() && dt>0) age=std::min(duration,age+dt);
    }
    float radius() const {
        if (bone==Chest || bone==Hips) return .107f;
        if (bone==Head || bone==LThigh || bone==RThigh) return .076f;
        return .057f;
    }
};

} // namespace office
