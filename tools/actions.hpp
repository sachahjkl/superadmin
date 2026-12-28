#pragma once
#include "icons/actions.hpp"
#include "icons/camera.hpp"
#include "icons/desktop.hpp"
#include "icons/equipment.hpp"
#include "icons/navigation.hpp"

namespace office {

inline Image actionAtlas(const Image &logo) {
    Image out{6*256,7*256,{}};
    out.rgba.resize(out.width*out.height*4);
    navigation::render(out);
    actions::render(out);
    equipmentIcons::render(out);
    desktop::render(out);
    cameraIcon::render(out);
    renderToolIcon(out,int(Icon::Door),Tool::Door,logo);
    renderToolIcon(out,int(Icon::Mug),Tool::Coffee,logo);
    renderToolIcon(out,int(Icon::Stamp),Tool::Baton,logo);
    return out;
}

} // namespace office
