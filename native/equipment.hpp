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

// Match the fixed projection of the hands at the depth of the point being released.
inline V project(Pose eye,float fov,V point) {
    const float scale=std::tan(fov*.5f*DEG2RAD)/std::tan(field*.5f*DEG2RAD);
    return eye.point({point.x*scale,point.y*scale,point.z});
}
Pose viewFrame(Tool tool);

} // namespace office::equipment
