#pragma once
#include "physics.hpp"

namespace office {

struct Balance {
    Skeleton start;
    V lean{}, velocity{}, recoil{}, neckSpeed{};
    V impulse{}, step{};
    float load = 0, age = 0, guard = 0, effort = 0;
    float stepTime = -1, release = -1;
    Bone foot = LShin;
    bool checkStep = false;

    float duration() const { return stepTime >= 0 ? 1.f : .4f+.6f*effort; }
    bool settled() const { return age >= duration(); }
    void hit(Bone bone, V impulse);
    void advance(const Physics &physics, int index, V eye, Pose anchor, float stand,
                 const std::array<V,BoneCount> &sizes, Skeleton &bones, float dt);
};

} // namespace office
