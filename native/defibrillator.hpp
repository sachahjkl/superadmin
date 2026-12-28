#pragma once

#include "hands.hpp"

namespace office {

inline constexpr float defibrillatorDuration = .80f;
inline constexpr float defibrillatorShock = .42f;

struct Resuscitation {
    Pose left, right;
    Hands hands;
    float flash;
};

Parts makePaddle(bool right);
Resuscitation defibrillate(Vector2 screen, float seconds);

} // namespace office
