#pragma once
#include "scene.hpp"

namespace office {

// Each value is the cell of a rendered object in the action atlas.
enum class Icon {
    Dispatch, Tools, Settings, Back, Noclip, Watch, Jump, Crouch, Attention,
    Inspect, Use, Pickup, Sit, Revive, Shot, Aim, Push, Throw,
    Deliver, Note, Remove, Offer, Rotate, Near, Far, DoorTarget, Hook,
    Hire, Folder, Chat, Approve, Inbox, Power, Help, Restore, Hands,
    Camera, Count
};

struct Icons {
    Texture actions{}, models{};

    void draw(Icon name,Rectangle bounds,Color tint=WHITE) const {
        tile(actions,int(name),6,bounds,tint);
    }
    void tool(Tool item,Rectangle bounds,Color tint=WHITE) const {
        if (item==Tool::Hands) draw(Icon::Hands,bounds,tint);
        else tile(models,int(item)-1,6,bounds,tint);
    }
    void prop(size_t index,Rectangle bounds) const {
        tile(models,int(Tool::Count)-1+int(index),6,bounds,WHITE);
    }
private:
    static void tile(Texture texture,int index,int columns,Rectangle area,Color tint) {
        if (!texture.id) return;
        const float side=std::min(area.width,area.height),size=float(texture.width)/columns;
        const Rectangle source{(index%columns)*size,(index/columns)*size,size,size};
        const Rectangle dest{std::round(area.x+(area.width-side)*.5f),
                             std::round(area.y+(area.height-side)*.5f),side,side};
        DrawTexturePro(texture,source,dest,{},0,tint);
    }
};

} // namespace office
