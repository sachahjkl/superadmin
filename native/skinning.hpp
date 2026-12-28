#pragma once

#include "scene.hpp"

namespace office {

struct SkinMesh {
    Geometry geometry;
    RestPose rest;
};

// Two adjacent vec4 uniforms per bone: the real and dual parts of its rigid transform.
using Palette = std::array<Q,2*BoneCount>;
SkinMesh bindSkin(const Staff &staff);
Palette skinPose(const Skeleton &bones,const RestPose &rest);

} // namespace office
