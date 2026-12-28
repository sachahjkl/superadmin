#pragma once

#include "scene.hpp"

namespace office {

struct SkinMesh {
    Geometry geometry;
    RestPose rest;
};

// Two adjacent vec4 uniforms per bone: the real and dual parts of its rigid transform.
using Palette = std::array<Q,2*SkinCount>;
SkinMesh bindSkin(const Staff &staff);
Palette skinPose(const Skeleton &bones,const RestPose &rest,Vector2 planted={1,1});

} // namespace office
