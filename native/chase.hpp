#pragma once

#include "physics.hpp"

namespace office {

struct Chase {
    float distance = 0;
    std::optional<Pose> view(const Physics &physics, Pose eye, const Hit &hit, float dt);
};

} // namespace office
