#pragma once

#include "scene.hpp"
#include <optional>

namespace office {

enum class StaffProp { RequestClipboard, Report };

struct StaffPropPlacement {
    StaffProp prop;
    Pose pose; // World pose. The printed face is local +Z.
};

// Build and tessellate each prop once. The meshes contain only fixed office artwork.
Parts makeStaffProp(StaffProp prop);

// Use the same duty as the current animation. Fallen employees drop the gesture.
std::optional<StaffPropPlacement> staffPropPose(const Skeleton &bones, Duty duty, bool fallen = false);

} // namespace office
