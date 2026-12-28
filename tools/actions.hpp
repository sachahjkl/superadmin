#pragma once
#include "icons/actions.hpp"
#include "icons/camera.hpp"
#include "icons/desktop.hpp"
#include "icons/equipment.hpp"
#include "icons/navigation.hpp"

namespace office {

inline Image actionAtlas() {
    Image out{6*256,7*256,{}};
    out.rgba.resize(out.width*out.height*4);
    navigation::render(out);
    actions::render(out);
    equipmentIcons::render(out);
    desktop::render(out);
    cameraIcon::render(out);
    return out;
}

} // namespace office
