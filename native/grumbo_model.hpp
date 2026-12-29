#pragma once

#include "scene.hpp"

namespace office {

enum class Errand { Mop, Collect, Deliver, Coffee };

Staff makeGrumbo();
Parts makeBurden(Errand job);
Skeleton animateGrumbo(Pose feet, float time, float distance, float walk, Errand job,
                       float work, float look, float flinch, const Pose *cartPose = nullptr);
Pose burdenPose(const Skeleton &bones, Errand job);

} // namespace office
