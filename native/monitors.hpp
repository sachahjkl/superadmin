#pragma once
#include "text.hpp"

namespace office {

// The caller binds the render target. All positions are in the target's pixels.
struct ScreenFrame {
    int width, height, incidents;
    double seconds;
    const Type &type;
    const Snapshot &snapshot;
    const Panel &panel;
    Texture2D image{}, logo{};
};
void paintScreen(const ScreenFrame &frame);
} // namespace office
