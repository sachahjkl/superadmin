#include "equipment.hpp"

namespace office {
Pose equipment::viewFrame(Tool tool) {
    switch (tool) {
        case Tool::Pistol: return {{.237f,-.174f,-.462f},compose(ry(.407f),rx(.084f))};
        case Tool::Grab: return {{.297f,-.251f,-.619f},compose(ry(.428f),rx(.122f))};
        case Tool::Door: return {{.248f,-.211f,-.541f},compose(ry(.404f),rx(.115f))};
        case Tool::Clipboard: return {{.288f,-.191f,-.585f},compose(ry(-.29f),compose(rx(-.40f),rz(-.12f)))};
        case Tool::Coffee: return {{.193f,-.149f,-.383f},compose(ry(.21f),rx(.045f))};
        case Tool::Baton: return {{.236f,-.145f,-.439f},compose(ry(-.27f),compose(rx(.60f),rz(-.55f)))};
        default: return {};
    }
}

namespace {
void handSign(Parts &parts) {
    constexpr Color board = rgb(0xe4e9e9);
    constexpr Color ink = rgb(0x314453);
    parts.box({0,0,0},{.177f,.112f,.0062f},board,Finish::Enamel,.0024f);
    const Pose print{{0,.003f,.00321f}};
    parts.loft(print,{
        {-.025f,.0084f,.00021f,-.004f},{-.018f,.0123f,.00024f,-.003f},
        {-.007f,.0145f,.00024f,0},{.007f,.0147f,.00024f,.002f},
        {.013f,.0120f,.00024f,.004f}
    },ink,Finish::Ink,20,.68f);
    constexpr float shifts[]{-.0107f,-.0027f,.0057f,.0136f};
    constexpr float heights[]{.0285f,.0385f,.0410f,.0350f};
    constexpr float fan[]{.14f,.02f,-.075f,-.16f};
    for (size_t i = 0; i < 4; ++i) {
        const Pose digit = print.at({shifts[i],.006f,0},rz(fan[i]));
        const float h = heights[i]-.006f;
        parts.loft(digit,{
            {0,.00428f,.00027f},{h-.0046f,.00418f,.00027f},
            {h-.0024f,.00365f,.00027f},{h-.0009f,.00242f,.00024f},{h,.00075f,.00017f}
        },ink,Finish::Ink,16,.76f);
    }
    const Pose thumb = print.at({-.024f,.003f,0},rz(-.80f));
    parts.loft(thumb,{
        {-.004f,.0037f,.00024f},{.001f,.0047f,.00026f},{.018f,.0050f,.00026f},
        {.023f,.0036f,.00024f},{.0254f,.00095f,.00017f}
    },ink,Finish::Ink,18,.77f);
    parts.mark({{0,-.038f,.00331f}},{.065f,.0095f},"HANDS",ink);
}

// Keep the scale and moving parts identical at the counter and in the player's hand.
V rackCentre(const Parts &parts) {
    V minimum{10,10,10},maximum{-10,-10,-10};
    auto include=[&](V v) {
        minimum=Vector3Min(minimum,v);
        maximum=Vector3Max(maximum,v);
    };
    for (auto &piece:parts.pieces) {
        V half=piece.size*.5f;
        for (float x:{-half.x,half.x}) for (float y:{-half.y,half.y}) for (float z:{-half.z,half.z})
            include(piece.pose.point({x,y,z}));
    }
    for (auto &loft:parts.lofts) for (auto &r:loft.rings) {
        for (float x:{-r.radiusX,r.radiusX}) for (float z:{-r.radiusZ,r.radiusZ})
            include(loft.pose.point({x+r.x,r.y,z+r.z}));
    }
    for (const auto &surface:parts.surfaces)
        for (const auto &vertex:surface.vertices) include(vertex.point);
    return (minimum+maximum)*.5f;
}
} // namespace

V toolTip(Tool tool) {
    V point;
    switch (tool) {
        case Tool::Pistol: point={0,.030f,-.100f}; break;
        case Tool::Grab: point={0,.048f,-.310f}; break;
        case Tool::Door: point={0,.048f,-.200f}; break;
        case Tool::Coffee: point={0,.052f,0}; break;
        default: return {};
    }
    return equipment::viewFrame(tool).point(point);
}

Parts makeTool(Tool tool, bool held) {
    using namespace equipment;
    Parts item;
    switch (tool) {
        case Tool::Hands:
            if (!held) handSign(item);
            return item;
        case Tool::Pistol:
            item=sidearm();
            break;
        case Tool::Grab:
            item=magnet();
            break;
        case Tool::Door:
            item=locksmith();
            break;
        case Tool::Clipboard:
            item=clipboard();
            break;
        case Tool::Coffee:
            item=coffee();
            break;
        case Tool::Baton:
            item=stamp();
            break;
        case Tool::Count: return {};
    }
    Parts view;
    view.add(item,held ? viewFrame(tool) : Pose{rackCentre(item)*(-1.f)});
    return view;
}
} // namespace office
