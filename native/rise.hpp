#pragma once
#include "scene.hpp"

namespace office {

// Keep the body's natural heading through the roll. Use the previous heading for a vertical fall.
V riseFacing(const Skeleton &fallen, V previous);
inline bool rightBrace(const Skeleton &fallen) {
    return rotate(fallen[Chest].rot,{1,0,0}).y < 0;
}
Vector2 footPlants(const Skeleton &fallen, float progress);

// Both endpoints use world coordinates. Progress runs from contact (0) to full balance (1).
Skeleton risePose(const Skeleton &fallen, const Skeleton &upright,
                  const std::array<V,BoneCount> &sizes, float floorY, float progress, bool grumbo);

} // namespace office
