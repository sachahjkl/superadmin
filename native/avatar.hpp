#pragma once
#include "scene.hpp"
#include <optional>

namespace office::avatar {

enum Part {
    Torso, Head, LeftThigh, RightThigh, LeftShin, RightShin, LeftFoot, RightFoot,
    LeftHand, RightHand, RightGrip, RightFist, LeftGrip, Count
};

struct Motion {
    Pose eye;
    float gait=0, move=0, crouch=0, time=0; // Radians, movement fraction, crouch fraction, seconds.
    bool seated=false;
    Tool tool=Tool::Hands;
    float punch=0, sip=0, use=0; // Each action peaks at 1 on contact.
    bool slap=false;
    float travel=0;
    std::optional<Pose> cart{}; // World pose of the cart under the player's control.
};

struct Frame {
    std::array<Pose,Count> poses;
    Part right;
    Pose tool; // World transform for makeTool(tool,true).
    Part left=LeftHand;
};

// Build on the worker. Draw Torso through RightFoot and the two selected hands.
std::array<Parts,Count> build();
Frame animate(const Motion &motion);

} // namespace office::avatar
