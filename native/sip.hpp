#pragma once
#include "equipment.hpp"

namespace office {

namespace equipment {
Parts emptyCup();
}

inline constexpr float sipDuration=1.85f;
inline constexpr float sipSwallow=1.05f;

inline Pose steadyCup(Pose motion,Q eye) {
    // Keep the near lip in place when the wrist compensates for looking up or down.
    const V lip=equipment::viewFrame(Tool::Coffee).point({0,.052f,.0465f});
    const V vertical=rotate(QuaternionInvert(eye),up);
    const Q orientation=compose(QuaternionFromVector3ToVector3(up,vertical),motion.rot);
    return {motion.point(lip)-rotate(orientation,lip),orientation};
}

inline Pose sipPose(float elapsed) {
    if (elapsed<=0 || elapsed>=sipDuration) return {};
    const auto ease=[elapsed](float start,float end) {
        const float u=Clamp((elapsed-start)/(end-start),0.f,1.f);
        return u*u*(3-2*u);
    };
    const float lower=ease(1.17f,sipDuration);
    const float lift=ease(0,.66f)-lower;
    const float tip=ease(.48f,.87f)-ease(1.17f,1.56f);
    const float swallow=ease(.96f,sipSwallow)-ease(sipSwallow,1.17f);
    const Pose rest=equipment::viewFrame(Tool::Coffee);
    const V lip=rest.point({0,.052f,.0465f});
    V target=Vector3Lerp(lip,{0,-.045f,-.116f},lift);
    // Raise before drawing in. Extend the arm before dropping the cup.
    target.y+=.078f*lift*(1-lift)-.002f*swallow;
    target.x-=.10f*lower*(1-lower);
    const Q turn=QuaternionSlerp(identity,QuaternionInvert(rest.rot),lift);
    const Q rotation=compose(rx((26*tip-1.6f*swallow)*DEG2RAD),turn);
    return {target-rotate(rotation,lip),rotation};
}

} // namespace office
