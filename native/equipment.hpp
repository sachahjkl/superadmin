#pragma once
#include "scene.hpp"

namespace office::equipment {

// Model frames are metres. The reader sees +Z and the muzzle points down -Z.
Parts sidearm();
Parts sandboxBody(Tool tool);
Parts sandboxSlide(Tool tool);
inline constexpr V shotgunTip{0,.032f,-.488f}, cannonTip{0,.034f,-.299f};
Parts stapler();
Parts bandLauncher();
Parts paperPlane();
Parts extinguisher();
inline constexpr V stapleSlot{0,.004f,-.156f}, forkCentre{0,.086f,-.143f};
inline constexpr V planeNose{0,.010f,-.194f}, hornMouth{0,.022f,-.354f};
inline constexpr V staplerGrip{0,0,.026f}, bandGrip{0,-.055f,.015f};
inline constexpr V planeGrip{0,-.021f,.044f}, extinguisherGrip{0,-.042f,.067f};
inline V supportGrip(Tool tool,float travel) {
    if (tool==Tool::Extinguisher) return {-.018f,.012f,-.184f};
    return {-.022f,-.035f,(tool==Tool::Shotgun ? -.279f+travel : -.152f)};
}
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
