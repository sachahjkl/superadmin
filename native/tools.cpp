#include "equipment.hpp"

namespace office {
namespace equipment {
namespace {
constexpr Color iron=rgb(0x29303a), blue=rgb(0x414f60), black=rgb(0x151b21), steel=rgb(0x9caab1);
constexpr Color walnut=rgb(0x9f4b24), ochre=rgb(0xf39b23), ice=rgb(0x58faff);

void receiver(Parts &p,bool pump) {
    p.box({0,-.055f,.044f},{.038f,.12f,.054f},black,Finish::Rubber,.009f,rx(-.23f));
    for (int i=0;i<6;++i)
        p.box({0,-.039f-.012f*i,.041f+.0028f*i},{.04f,.005f,.056f},pump ? walnut : blue,Finish::Matte,.002f,rx(-.23f));
    p.box({0,-.034f,-.012f},{.017f,.006f,.065f},iron,Finish::Metal,.002f);
    p.box({0,-.014f,-.043f},{.017f,.043f,.007f},iron,Finish::Metal,.002f,rx(-.17f));
    p.box({0,-.012f,-.005f},{.009f,.026f,.008f},ochre,Finish::Enamel,.002f,rx(.28f));
    p.box({0,.021f,-.032f},{.047f,.057f,.188f},iron,Finish::Gunmetal,.008f);
}

void pumpBarrel(Parts &p) {
    p.rod({0,.032f,-.105f},shotgunTip,.014f,blue,Finish::Gunmetal,24);
    p.rod(shotgunTip,shotgunTip+V{0,0,.013f},.016f,iron,Finish::Brushed,24);
    p.rod(shotgunTip+front*.0003f,shotgunTip+V{0,0,.004f},.011f,black,Finish::Matte,24);
    p.rod({0,0,-.103f},{0,0,-.422f},.013f,steel,Finish::Brushed,18);
    p.rod({0,0,-.388f},{0,0,-.429f},.016f,iron,Finish::Gunmetal,18);
    p.box({0,.016f,-.402f},{.034f,.064f,.012f},iron,Finish::Metal,.005f);
    p.box({0,.051f,-.296f},{.008f,.004f,.36f},iron,Finish::Brushed,.001f);
    for (int i=0;i<10;++i)
        p.box({0,.047f,-.133f-.037f*i},{.006f,.008f,.012f},blue,Finish::Metal);
    p.rod({0,.056f,-.472f},{0,.056f,-.45f},.003f,rgb(0xff5726),Finish::Light);
    p.box({0,.018f,.081f},{.041f,.052f,.055f},walnut,Finish::Wood,.009f,rx(.16f));
    p.box({0,.013f,.11f},{.043f,.054f,.012f},black,Finish::Rubber,.004f,rx(.16f));
    for (float side:{-1.f,1.f}) {
        p.box({side*.01f,.053f,.009f},{.007f,.012f,.02f},iron,Finish::Metal,.002f);
        p.ball({side*.01f,.055f,.019f},{.003f,.003f,.002f},ochre,Finish::Light);
        p.box({side*.0235f,.024f,-.062f},{.002f,.025f,.086f},black,Finish::Metal,.001f);
        p.box({side*.024f,.025f,-.057f},{.002f,.018f,.062f},steel,Finish::Brushed,.001f);
        for (float z:{.024f,-.006f,-.113f})
            p.cylinder({side*.0235f,.015f,z},.004f,.003f,blue,Finish::Chrome,rz(PI/2));
    }
}

void compressor(Parts &p) {
    p.rod({0,.034f,-.032f},cannonTip,.047f,iron,Finish::Gunmetal,24);
    p.rod(cannonTip,cannonTip+V{0,0,.032f},.058f,blue,Finish::Brushed,24);
    p.rod(cannonTip+front*.0005f,cannonTip+V{0,0,.01f},.042f,ice,Finish::Light,24);
    p.rod(cannonTip+front*.001f,cannonTip+V{0,0,.01f},.035f,black,Finish::Matte,24);
    p.box({0,.034f,-.016f},{.116f,.116f,.167f},ochre,Finish::Enamel,.019f);
    p.box({0,.036f,.065f},{.105f,.099f,.028f},iron,Finish::Rubber,.011f);
    p.box({0,.053f,.079f},{.079f,.034f,.006f},black,Finish::Metal,.002f);
    for (int i=-3;i<=3;++i)
        p.box({i*.01f,.053f,.083f},{.006f,.017f,.002f},ice,Finish::Light);
    p.box({0,-.024f,-.155f},{.064f,.046f,.13f},blue,Finish::Rubber,.009f);
    for (int i=0;i<6;++i) {
        const float z=-.114f-.026f*i;
        p.cylinder({0,.034f,z},.054f,.014f,steel,Finish::Brushed,rx(PI/2),24);
        p.cylinder({0,.034f,z-.012f},.049f,.006f,ice,Finish::Light,rx(PI/2),24);
    }
    for (float s:{-1.f,1.f}) {
        p.rod({s*.054f,.034f,-.071f},{s*.054f,.034f,-.287f},.009f,ochre,Finish::Enamel,12);
        p.box({s*.057f,.034f,-.019f},{.009f,.064f,.108f},blue,Finish::Metal,.004f);
        for (int i=0;i<5;++i)
            p.box({s*.062f,.034f,-.056f+i*.018f},{.005f,.044f,.009f},black,Finish::Matte,.002f,rx(.31f));
        for (float y:{.003f,.068f})
            p.cylinder({s*.039f,y,.079f},.005f,.004f,steel,Finish::Brushed,rx(PI/2),6);
    }
}
} // namespace

Parts sandboxBody(Tool tool) {
    Parts p;
    receiver(p,tool==Tool::Shotgun);
    if (tool==Tool::Shotgun) pumpBarrel(p);
    else compressor(p);
    return p;
}

Parts sandboxSlide(Tool tool) {
    Parts p;
    if (tool==Tool::Shotgun) {
        p.box({0,-.008f,-.279f},{.047f,.044f,.142f},walnut,Finish::Wood,.009f);
        for (int i=0;i<12;++i)
            p.box({0,-.009f,-.343f+.0115f*i},{.05f,.046f,.006f},rgb(0x743516),Finish::Wood,.0025f);
        for (float z:{-.35f,-.208f})
            p.box({0,-.008f,z},{.049f,.045f,.009f},iron,Finish::Brushed,.004f);
    } else {
        for (int i=0;i<12;++i) {
            const float a=i*PI/6;
            p.box({-.061f*std::sin(a),.034f+.061f*std::cos(a),-.25f},
                  {.031f,.009f,.021f},ice,Finish::Light,.003f,rz(a));
        }
    }
    return p;
}
} // namespace equipment

Pose equipment::viewFrame(Tool tool) {
    switch (tool) {
        case Tool::Pistol: return {{.237f,-.174f,-.462f},compose(ry(.407f),rx(.084f))};
        case Tool::Shotgun: return {{.221f,-.17f,-.522f},compose(ry(.38f),rx(.105f))};
        case Tool::Cannon: return {{.238f,-.19f,-.546f},compose(ry(.407f),rx(.124f))};
        case Tool::Stapler: return {{.184f,-.145f,-.386f},compose(ry(.55f),rx(.26f))};
        case Tool::Band: return {{.202f,-.183f,-.505f},compose(ry(.42f),rx(.17f))};
        case Tool::Plane: return {{.178f,-.121f,-.436f},compose(ry(.44f),compose(rx(.21f),rz(-.14f)))};
        case Tool::Extinguisher: return {{.248f,-.133f,-.622f},compose(ry(.45f),rx(.19f))};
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
        case Tool::Shotgun: point=equipment::shotgunTip; break;
        case Tool::Cannon: point=equipment::cannonTip; break;
        case Tool::Stapler: point=equipment::stapleSlot; break;
        case Tool::Band: point=equipment::forkCentre; break;
        case Tool::Plane: point=equipment::planeNose; break;
        case Tool::Extinguisher: point=equipment::hornMouth; break;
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
        case Tool::Stapler: item=stapler(); break;
        case Tool::Band: item=bandLauncher(); break;
        case Tool::Plane: item=paperPlane(); break;
        case Tool::Extinguisher: item=extinguisher(); break;
        case Tool::Shotgun: case Tool::Cannon:
            item=sandboxBody(tool);
            item.add(sandboxSlide(tool),{});
            break;
        case Tool::Count: return {};
    }
    Parts view;
    view.add(item,held ? viewFrame(tool) : Pose{rackCentre(item)*(-1.f)});
    return view;
}
} // namespace office
