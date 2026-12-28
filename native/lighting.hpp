#pragma once
#include "scene.hpp"
#include <span>

namespace office {

// RG points toward daylight. B is ceiling light. A measures shelter near a wall.
struct Lighting {
    Image field;
    Vector4 coordinates{};
    int columns=0, rows=0;
    vector<vector<int>> nearby;
    std::span<const int> lamps(V eye) const;
};

Lighting bakeLighting(const Level &level);

} // namespace office
