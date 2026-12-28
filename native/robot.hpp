#pragma once
#include "scene.hpp"

namespace office {

struct RobotOpening {
    Bone bone;
    V point, normal;
    float age=0;

    V tangent() const {
        const V axis=std::abs(normal.y)>.95f ? front : up;
        return Vector3Normalize(Vector3CrossProduct(axis,normal));
    }
    float radius() const {
        if (bone==Chest || bone==Hips) return .107f;
        if (bone==Head || bone==LThigh || bone==RThigh) return .076f;
        return .057f;
    }
};

class RobotDamage {
    vector<RobotOpening> holes;
public:
    static constexpr float duration=.68f;
    static constexpr size_t capacity=60;

    void hit(Bone target,const Skeleton &pose,V contact,V outward) {
        if (unsigned(target)>=BoneCount) return;
        const Pose &part=pose[target];
        const V local=part.local(contact);
        V n=rotate(QuaternionInvert(part.rot),outward);
        if (!std::isfinite(Vector3LengthSqr(local))) return;
        const float length=Vector3Length(n);
        if (!std::isfinite(length) || length<1e-6f) return;
        const RobotOpening opening{target,local,n/length};
        const float merge=.45f*opening.radius();
        auto it=holes.begin();
        for (;it!=holes.end() && it->bone<=target;++it) {
            if (it->bone==target && Vector3DistanceSqr(it->point,local)<merge*merge &&
                Vector3DotProduct(it->normal,opening.normal)>.5f) {
                it->age=0;
                return;
            }
        }
        if (holes.size()<capacity) holes.insert(it,opening);
    }

    const vector<RobotOpening> &openings() const { return holes; }
    bool active() const { return !holes.empty(); }
    bool sparking() const {
        for (const auto &hole:holes) if (hole.age<duration) return true;
        return false;
    }
    void clear() { holes.clear(); }
    void update(float dt) {
        if (dt>0) for (auto &hole:holes) hole.age=std::min(duration,hole.age+dt);
    }
};

} // namespace office
