#pragma once
#include "scene.hpp"

namespace office::equipment {

// Model frames are metres. The reader sees +Z and the muzzle points down -Z.
Parts sidearm();
Parts magnet();
Parts locksmith();
Parts clipboard();
Parts coffee();
Parts stamp(bool approved=false);
inline constexpr float field = 65.f;
Pose viewFrame(Tool tool);

} // namespace office::equipment
