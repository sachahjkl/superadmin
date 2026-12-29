#pragma once
#include "scene.hpp"

namespace office::cart {

// The driver stands behind the handle, facing local -Z. Both drivers use the same contact points.
inline constexpr char name[] = "Grumbo's cart";
inline constexpr V size{.90f,1.06f,1.34f};
inline constexpr float mass = 28;
inline constexpr float floor = -size.y*.5f;
inline constexpr float deck = floor+.248f;
inline constexpr V handle{0,.39f,.609f};
inline constexpr V bell{0,.466f,.609f};
inline constexpr V wheel{.338f,floor+.075f,.485f};
inline constexpr float wheelRadius = .075f;
inline constexpr float rail = .422f;

inline bool upright(Pose pose) {
    return rotate(pose.rot,up).y > .86f;
}

inline float yaw(Pose pose) {
    const auto nose = rotate(pose.rot,front);
    return std::atan2(-nose.x,-nose.z);
}

} // namespace office::cart
