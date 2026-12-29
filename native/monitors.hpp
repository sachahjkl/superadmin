#pragma once
#include "text.hpp"
#include "research.hpp"
#include "forks.hpp"

namespace office {

// The caller binds the render target. All positions are in the target's pixels.
struct ScreenFrame {
    int width, height, safeDays;
    double seconds;
    const Type &type;
    const Snapshot &snapshot;
    const Panel &panel;
    const research::Bench &bench;
    const ForkView &forks;
    Texture2D image{}, logo{};
};
void paintScreen(const ScreenFrame &frame);
} // namespace office
