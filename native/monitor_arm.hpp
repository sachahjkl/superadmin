#pragma once
#include "scene.hpp"
#include "desk.hpp"

namespace office {

constexpr Vector2 monitorSize{.592f,.333f};
constexpr float bezel=.012f, caseDepth=.038f;
constexpr float seatStep=.082f;

inline float deskFov(float aspect,bool controls) {
    // At full reach the outer corners span 1.575 horizontally and .680 vertically per metre of depth.
    // Leave the top and bottom control strips clear even on a wide display.
    return 2*RAD2DEG*std::atan(std::max(controls ? .98f : .71f,1.61f/aspect));
}

inline Pose monitorFace(int slot,V shift={}) {
    const float row=1-slot/5;
    const Pose centre{{0,1.76f,37},ry((2-slot%5)*.36f)};
    return centre.at({shift.x,row*.46f+shift.y,-1.89f+shift.z},rx(row*.105f));
}

inline V monitorShift(const Desk::Mount &mount,int slot,float eyeHeight) {
    const float reach=mount.extension*.091f;
    // Keep the centre on the seated sight line even at the ends of the lift.
    const float home=1.76f+(1-slot/5)*.46f;
    return {mount.x*.010f,mount.y*.010f+(eyeHeight-home)*reach/1.89f,reach};
}

inline Pose monitorBody(Pose face) { return face.at({0,0,-caseDepth*.5f}); }
inline V mast(int column) { return {(column-2)*.81f,0,34.93f}; }
inline V elbow(int slot) {
    return mast(slot%5)+V{slot%5<2 ? .235f : -.235f,1.76f+(1-slot/5)*.46f,-.265f};
}

Parts monitorStand(int column);
Parts armSleeve();
Parts seatColumn();

} // namespace office
