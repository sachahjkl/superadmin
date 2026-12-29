#include "scene.hpp"
#include "sign.hpp"
#include "cabin.hpp"
#include "comparison_room.hpp"
#include "research.hpp"
#include "race.hpp"

namespace office {
namespace {

constexpr int desksPerBank = 8;
constexpr float ceilingHeight = 3.45f;
constexpr float eyeHeight = 1.62f;
constexpr Color plaster = rgb(0xf6f7f5);
constexpr Color dark = rgb(0x29343e);
constexpr Color oak = rgb(0xe4c393);
constexpr Color aluminium = rgb(0xc8d1d6);
constexpr Color paper = rgb(0xfafcff);

bool primary(const Person &p) {
    return p.root == p.id || (p.root.empty() && p.parent.empty());
}

bool assigned(const Person &p) {
    return !p.id.empty() && primary(p) && p.slot >= 0;
}

const Person *roomFor(const Snapshot &snapshot, const string &id) {
    const Person *p = snapshot.find(id);
    if (p && !primary(*p)) p = snapshot.find(p->root);
    return p && assigned(*p) ? p : nullptr;
}

string displayName(string_view name) {
    if (name.empty() || name.starts_with('/') || name.starts_with('\\') ||
        name.find("://") != string_view::npos || std::ranges::any_of(name, [](unsigned char ch) {
            return ch < 32 || ch == 127;
        })) return "Administration";
    return string(name);
}

string floorNumber(int floor) {
    return (floor < 9 ? "0" : "") + std::to_string(floor + 1);
}

string keyPart(string_view value) {
    return std::to_string(value.size()) + ":" + string(value);
}

Pose roomFrame(int slot) {
    constexpr V centres[] = {{-12,0,6}, {-12,0,-6}, {-6,0,-12}, {6,0,-12}, {12,0,-6}, {12,0,6}};
    if (slot < 2) return {centres[slot],ry(PI/2)};
    if (slot > 3) return {centres[slot],ry(-PI/2)};
    return {centres[slot]};
}

void sign(Level &level, Pose pose, Vector2 size, string text, Color color = paper, bool bold = true) {
    level.signs.push_back({pose,size,std::move(text),color,bold,0,{}});
}

void solid(Level &level, V centre, V size, Color color, Finish finish) {
    level.wall({},centre,size,color,finish);
}

void shutter(Level &level, Pose frame, int slot) {
    level.wall(frame,{0,ceilingHeight/2,-0.17f},{11.96f,ceilingHeight,0.34f},plaster,Finish::Plaster);
    const auto panel = [&](V p, V size, Color color, Finish finish) {
        level.fixed.box(frame.point(p),size,color,finish,0,frame.rot);
    };
    panel({0,1.41f,.017f},{4.1f,2.82f,.034f},dark,Finish::Enamel);
    for (float side : {-1.f,1.f}) {
        panel({side,1.18f,.05f},{1.97f,2.29f,.038f},oak,Finish::Wood);
        panel({side*.15f,1.1f,.089f},{.035f,.72f,.043f},dark,Finish::Enamel);
    }
    panel({0,2.56f,0.05f},{4.02f,0.43f,0.062f},dark,Finish::Enamel);
    panel({-1.66f,2.56f,.088f},{.32f,.32f,.014f},paper,Finish::Enamel);
    sign(level,frame.at({-1.66f,2.56f,.099f}),{.25f,.22f},string(1,char('A' + slot)),dark);
    sign(level,frame.at({.21f,2.56f,.084f}),{3.12f,.18f},"RESERVED SUITE");
}

void paving(Level &level) {
    constexpr Color stone[] = {rgb(0xe2e3e1),rgb(0xe7e6e3),rgb(0xe5e6e4),rgb(0xe1e2e0)};
    constexpr Color terrace[][3] = {
        {rgb(0xd9d3c9),rgb(0xded8cd),rgb(0xbab4aa)},
        {rgb(0xcbd6d6),rgb(0xd0dbdc),rgb(0xa6babc)},
        {rgb(0xd0d5dd),rgb(0xd5d9de),rgb(0xb2bbca)}
    };
    const unsigned seed = stableHash(level.projectID);
    const auto &tile = terrace[(seed >> 12)%3];
    level.solids.push_back({{{0,-0.18f,0}},{24,0.36f,24}});
    level.fixed.box({0,-0.202f,0},{24,0.316f,24},rgb(0xb6b9ba),Finish::Matte);
    for (int z = 0; z < 16; ++z) {
        for (int x = 0; x < 16; ++x) {
            const bool outside = x >= 4 && x < 12 && z >= 4 && z < 12;
            const V centre{-11.25f + 1.5f*x,-0.022f,-11.25f + 1.5f*z};
            const unsigned shade = (13*x + 7*z + x*z) % 4;
            const int band = std::max(std::abs(2*x-15),std::abs(2*z-15));
            const bool border = seed & 8 ? band==7 : x==4 || x==11;
            level.fixed.box(centre,{1.494f,0.044f,1.494f},outside ? tile[border ? 2 : shade%2] : stone[shade],
                            Finish::Ceramic);
        }
    }
    for (float side : {-6.0f,6.0f}) {
        for (float x : {-2.25f,2.25f}) {
            const V drain{x,0,side*.92f};
            level.fixed.box(drain,{1.16f,.008f,.13f},dark,Finish::Enamel);
            for (int i = -8; i <= 8; ++i) {
                level.fixed.box(drain+V{.065f*i,.007f,0},{.052f,.009f,.135f},aluminium,Finish::Brushed);
            }
        }
    }
}

void balcony(Level &level, Pose edge) {
    auto strip = [&](V p, V size, Color color, Finish finish) {
        level.fixed.box(edge.point(p),size,color,finish,0,edge.rot);
    };
    strip({0,3.65f,.02f},{11.84f,.4f,.12f},plaster,Finish::Plaster);
    strip({0,3.88f,.02f},{11.84f,.08f,.095f},dark,Finish::Enamel);
    strip({0,4.87f,.02f},{11.84f,.064f,.105f},oak,Finish::Wood);
    for (int i = -4; i <= 4; ++i) {
        strip({1.31f*i,4.38f,.02f},{1.294f,.94f,.023f},rgb(0xb7dbe4,54),Finish::Glass);
    }
    for (float x : {-5.88f,-1.965f,1.965f,5.88f}) {
        strip({x,4.38f,.02f},{.042f,.96f,.05f},dark,Finish::Enamel);
    }
    strip({0,3.51f,.086f},{11.65f,.032f,.018f},paper,Finish::Light);
    const int fins = stableHash(level.projectID) & 32 ? 7 : 4;
    for (int i=0; i<fins; ++i) {
        strip({0,3.4f,-.12f-.115f*i},{11.65f,.10f,.054f},oak,Finish::Wood);
    }
    for (float x : {-4.95f,4.95f}) {
        strip({x,3.435f,-1.64f},{1.15f,.04f,.25f},aluminium,Finish::Brushed);
        for (int j=-1;j<=1;++j) strip({x,3.412f,-1.64f+j*.059f},{1.1f,.01f,.019f},dark,Finish::Enamel);
    }
    level.solids.push_back({edge.at({0,4.34f,0.02f}),{11.75f,1.02f,0.14f}});
}

void upperGallery(Level &level, Pose frame) {
    auto panel = [&](V p, V size, Color color, Finish finish) {
        level.fixed.box(frame.point(p),size,color,finish,0,frame.rot);
    };
    const unsigned seed = stableHash(level.projectID + std::to_string(int(frame.pos.x*2+frame.pos.z)));
    panel({0,4.02f,0},{23.72f,.09f,.12f},dark,Finish::Enamel);
    panel({0,6.11f,0},{23.72f,.09f,.12f},dark,Finish::Enamel);
    for (int bay = -6; bay <= 6; ++bay) {
        const float x = 1.8f*bay;
        panel({x,5.065f,0},{1.77f,2.f,.03f},rgb(0xb6d6e8,72),Finish::Glass);
        panel({x+.9f,5.065f,0},{.057f,2.f,.13f},dark,Finish::Enamel);
        const unsigned blind = (seed >> (bay+6))%8;
        if (blind<3) {
            const float length = .45f + .47f*blind;
            panel({x,6.08f-length*.5f,.081f},{1.72f,length,.012f},rgb(0xe4e9e9),Finish::Cloth);
            panel({x,6.08f-length,.095f},{1.73f,.031f,.04f},aluminium,Finish::Brushed);
        }
        if (bay%4==0) {
            panel({x+.9f,5.065f,.16f},{.12f,2.14f,.38f},oak,Finish::Wood);
        }
    }
    panel({-11.7f,5.065f,0},{.057f,2.f,.13f},dark,Finish::Enamel);
}

void shell(Level &level) {
    constexpr float slabY = ceilingHeight + 0.20f;
    for (float side : {-1.0f,1.0f}) {
        solid(level,{9*side,slabY,0},{6,0.40f,24},plaster,Finish::Ceiling);
        solid(level,{0,slabY,9*side},{12,0.40f,6},plaster,Finish::Ceiling);
        for (float cross : {-1.0f,1.0f}) {
            solid(level,{6*side,ceilingHeight/2,6*cross},{0.43f,ceilingHeight,0.43f},plaster,Finish::Plaster);
            level.fixed.box({6*side,.045f,6*cross},{.45f,.09f,.45f},aluminium,Finish::Brushed);
            solid(level,{11.99f*side,ceilingHeight/2,11.99f*cross},{0.26f,ceilingHeight,0.26f},
                  plaster,Finish::Plaster);
            solid(level,{11.87f*side,5.08f,11.87f*cross},{.36f,2.46f,.36f},plaster,Finish::Plaster);
        }
        for (float y : {3.935f,6.23f}) {
            level.fixed.box({12*side,y,0},{.54f,.17f,24.54f},plaster,Finish::Plaster);
            level.fixed.box({0,y,12*side},{23.46f,.17f,.54f},plaster,Finish::Plaster);
        }
        level.solids.push_back({{{12*side,5.08f,0}},{.28f,2.46f,24.27f}});
        level.solids.push_back({{{0,5.08f,12*side}},{23.7f,2.46f,.28f}});
        upperGallery(level,{{0,0,11.86f*side},ry(side > 0 ? PI : 0)});
        upperGallery(level,{{11.86f*side,0,0},ry(-side*PI/2)});
        balcony(level,{{0,0,6*side},ry(side > 0 ? PI : 0)});
        balcony(level,{{6*side,0,0},ry(-side*PI/2)});
        solid(level,{12*side,ceilingHeight/2,0},{0.33f,ceilingHeight,0.21f},plaster,Finish::Plaster);
    }
    solid(level,{0,ceilingHeight/2,-12},{0.21f,ceilingHeight,0.33f},plaster,Finish::Plaster);
    for (int slot = 0; slot < suitesPerFloor; ++slot) {
        const Pose frame = roomFrame(slot);
        for (float x : {-3.6f,-1.2f,1.2f,3.6f}) {
            level.fixed.box(frame.point({x,3.44f,2.7f}),{1.24f,.024f,.64f},aluminium,Finish::Enamel,0,frame.rot);
            level.fixed.box(frame.point({x,3.425f,2.7f}),{1.2f,.012f,.60f},paper,Finish::Light,0,frame.rot);
        }
        level.lights.push_back({frame.point({0,3.18f,2.7f}),rgb(0xfff9f2),6.4f,.82f});
    }
    level.fixed.box({0,3.42f,9.8f},{17.3f,.06f,.20f},plaster,Finish::Enamel);
    for (float x : {-6.0f,0.0f,6.0f}) {
        level.fixed.box({x,3.385f,9.8f},{5.25f,.015f,.11f},paper,Finish::Light);
    }
}

void skyline(Level &level, uint32_t seed) {
    constexpr Color towers[] = {rgb(0xd0d8dd),rgb(0xedece8),rgb(0xdcdedc),rgb(0xbcced9),rgb(0xe4e1d9)};
    for (int i = 0; i < 17; ++i) {
        const float x = 8.0f*(i - 8);
        const uint32_t detail = stableHash(std::to_string(seed) + ":" + std::to_string(i));
        const float height = 12.0f + float((detail >> 8) % 22);
        const float width = 4.2f + float(detail % 4)*0.7f;
        const float z = -44.0f - float((detail >> 19) % 17);
        const Color color = towers[i % std::size(towers)];
        level.fixed.box({x,height/2 - 3,z},{width,height,6},color,Finish::Concrete);
        level.fixed.box({x,height - 2.4f,z},{width*0.68f,1.2f,4.5f},color,Finish::Concrete);
        level.fixed.box({x,height-3,z},{width+.24f,.27f,6.2f},dark,Finish::Metal);
        for (float side : {-1.f,1.f}) {
            level.fixed.box({x+side*width*.26f,height/2-3,z+3.1f},{.22f,height,.3f},color,Finish::Concrete);
        }
        if (detail & 16) {
            level.fixed.box({x,height-.55f,z},{.13f,3.5f,.13f},dark,Finish::Metal);
            level.fixed.box({x,height+1.15f,z},{.18f,.21f,.18f},rgb(0xff5634),Finish::Light);
        }
        for (float y = 8; y < height - 4; y += 3.0f) {
            level.fixed.box({x,y,z + 3.016f},{width*.93f,detail & 8 ? 1.5f : .89f,.042f},
                            rgb(0x7796a7),Finish::Enamel);
        }
    }
    for (float x : {-14.4f,14.4f}) {
        level.fixed.box({x,7.85f,-15.0f},{3.6f,3.1f,4.8f},plaster,Finish::Plaster);
        level.fixed.box({x,9.46f,-15.0f},{3.8f,0.18f,5.0f},dark,Finish::Metal);
        for (int i = 0; i < 4; ++i) {
            level.fixed.box({x,7.65f + 0.31f*i,-12.56f},{2.65f,0.13f,0.15f},aluminium,Finish::Brushed);
        }
    }
}

void wayfinding(Level &level, bool training) {
    auto &fixed = level.fixed;
    constexpr Color navy = rgb(0x102843);
    constexpr Color badge = rgb(0xffcd53);
    constexpr float z = 7.50f;
    for (int i = -1; i <= 1; ++i) {
        const float x = 2.64f*i;
        const Pose panel{{x,2.965f,z}};
        fixed.box(panel.pos,{2.60f,.63f,.125f},aluminium,Finish::Brushed,.027f);
        // Include the raised badges and arrows on both faces.
        level.solids.push_back({panel,{2.60f,.63f,.226f}});
        for (float dx : {-.93f,.93f}) {
            fixed.rod({x+dx,3.27f,z},{x+dx,ceilingHeight,z},.015f,dark,Finish::Brushed);
            fixed.cylinder({x+dx,3.424f,z},.044f,.052f,dark,Finish::Enamel);
            level.solids.push_back({{{x+dx,3.36f,z}},{.03f,.18f,.03f}});
            level.solids.push_back({{{x+dx,3.424f,z}},{.088f,.052f,.088f}});
        }
        for (bool reverse : {false,true}) {
            const Pose face = panel.at({0,0,reverse ? -.071f : .071f},ry(reverse ? PI : 0));
            fixed.box(face.pos,{2.56f,.59f,.026f},navy,Finish::Enamel,.01f,face.rot);
            const int direction = reverse ? -i : i;
            const float edge = direction > 0 ? 1.f : -1.f;
            directionArrow(fixed,face.at({edge,0,.013f},rz(-direction*PI/2)));
            if (!reverse) {
                const float code = -.79f*edge;
                fixed.box(face.point({code,0,.024f}),{.78f,.42f,.026f},badge,Finish::Light,.011f);
                sign(level,face.at({code,0,.042f}),{.67f,.292f},i < 0 ? "A–B" : i > 0 ? "E–F" : "C–D",navy);
                sign(level,face.at({.19f*edge,0,.019f}),{1.04f,.277f},"Suites",WHITE);
            } else if (direction > 0) {
                sign(level,face.at({-.24f,.128f,.019f}),{1.83f,.209f},"Lift",WHITE);
                sign(level,face.at({-.24f,-.12f,.019f}),{1.83f,.209f},"Human Resources",WHITE);
            } else {
                sign(level,face.at({.24f,0,.019f}),{1.84f,.269f},direction < 0 ? "Washroom" : "Break room",WHITE);
            }
        }
    }

    for (float x : {-1.965f,1.965f})
        level.wall({},{x,4.76f,-5.875f},{.104f,2.30f,.16f},aluminium,Finish::Brushed,.009f);
    constexpr V logo{0,5.04f,-5.66f};
    courtyardSign(fixed,logo);
    // The backing extends 140 mm behind the face and the raised symbol projects 229 mm.
    level.solids.push_back({{logo+V{0,0,.045f}},{8.56f,2.88f,.37f}});
    const Pose beam{{0,3.05f,-5.95f}};
    constexpr V size{11.52f,.72f,.19f};
    fixed.box(beam.pos,size,navy,Finish::Enamel,.022f);
    level.solids.push_back({beam,size});
    for (bool reverse : {false,true}) {
        const Pose face = beam.at({0,0,reverse ? -.102f : .102f},ry(reverse ? PI : 0));
        sign(level,face.at({-.88f,.10f,0}),{8.72f,.299f},level.project,WHITE);
        sign(level,face.at({-.88f,-.184f,0}),{8.72f,.128f},training ? "Training office" : "Department of Operations",
             rgb(0xdbe4ec),false);
        fixed.box(face.point({4.65f,0,.009f}),{1.72f,.61f,.043f},badge,Finish::Light,.017f,face.rot);
        sign(level,face.at({4.65f,0,.036f}),{1.52f,.498f},floorNumber(level.floor),navy);
    }
}

void directory(Level &level) {
    Entity kiosk;
    kiosk.key = "atrium/directory";
    kiosk.bounds = {{{-3.72f,1.02f,5.35f}},{1.83f,2.04f,0.50f}};
    kiosk.use = Use::Directory;
    kiosk.label = "Floor directory";
    kiosk.parts.box({0,0,0},{1.83f,2.04f,0.36f},plaster,Finish::Enamel,0.055f);
    kiosk.parts.box({0,-0.944f,0},{1.83f,0.152f,0.50f},dark,Finish::Enamel,0.028f);
    kiosk.parts.box({0,0.287f,0.181f},{1.69f,1.33f,0.13f},dark,Finish::Enamel,0.038f);
    kiosk.parts.box({0,0.218f,0.246f},{1.54f,0.96f,0.008f},rgb(0x0e2328),Finish::Matte);
    for (int i=-11;i<=11;++i) {
        kiosk.parts.box({i*.073f,-.658f,.189f},{.05f,.39f,.026f},oak,Finish::Wood);
    }
    level.screens.push_back({kiosk.bounds.pose.at({0,0.218f,0.252f}),{1.54f,0.96f},Display::Directory,{}});
    sign(level,kiosk.bounds.pose.at({0,0.794f,0.249f}),{1.54f,0.105f},"FLOOR DIRECTORY");
    sign(level,kiosk.bounds.pose.at({0,-0.34f,0.249f}),{1.50f,0.07f},"TOUCH TO LOOK UP STAFF",rgb(0xb7d7cc),false);
    level.add(std::move(kiosk));

    Entity intercom;
    intercom.key = "atrium/intercom";
    intercom.bounds = {{{-2.48f,0.7875f,5.35f}},{0.32f,1.575f,0.30f}};
    intercom.use = Use::Intercom;
    intercom.label = "Courtyard intercom";
    intercom.parts.box({0,-0.75f,0},{0.32f,0.075f,0.30f},dark,Finish::Metal,0.016f);
    intercom.parts.box({0,-0.28f,0},{0.095f,0.88f,0.10f},aluminium,Finish::Brushed);
    intercom.parts.box({0,0.4625f,0},{0.26f,0.65f,0.25f},dark,Finish::Enamel,0.027f);
    for (int i = 0; i < 5; ++i) {
        intercom.parts.box({0,0.49f + 0.045f*i,0.127f},{0.15f,0.016f,0.007f},rgb(0x637b75),Finish::Metal);
    }
    intercom.parts.cylinder({0,0.32f,0.128f},0.043f,0.024f,aluminium,Finish::Brushed,rx(PI/2));
    intercom.parts.cylinder({0,0.32f,0.142f},0.026f,0.007f,rgb(0xb0f2aa),Finish::Light,rx(PI/2));
    level.add(std::move(intercom));
}

struct Garden {
    uint32_t seed;
    float draw(float low, float high) {
        seed = 1664525u*seed + 1013904223u;
        return low + (high-low)*float(seed >> 8)/16777216.f;
    }
};

V radial(float angle, float radius, float height) {
    return {radius*std::cos(angle),height,radius*std::sin(angle)};
}

void leaf(Parts &parts, V stem, float angle, float tilt, float length, float width, Color color) {
    // The thin central fold catches light from either side of the walkway.
    const Pose frame{stem,compose(ry(-angle),compose(rz(-tilt),ry(PI/2)))};
    parts.loft(frame,{{0,.004f,.002f},{length*.42f,width,.012f,0,length*.09f},
                      {length,.002f,.002f,0,-length*.12f}},color,Finish::Grass,4,1);
}

void tree(Level &level, V base, int index) {
    constexpr Color foliage[][5] = {
        {rgb(0x263e2b),rgb(0x405e39),rgb(0x587742),rgb(0x75914c),rgb(0xa6ae65)},
        {rgb(0x263e39),rgb(0x38594b),rgb(0x54755b),rgb(0x78966c),rgb(0x9cad85)},
        {rgb(0x403e22),rgb(0x586129),rgb(0x788137),rgb(0xa39c43),rgb(0xc69d42)}
    };
    const unsigned seed = stableHash(level.projectID);
    Garden garden{seed + 7919u*index};
    const unsigned variety = (seed >> 5)%3;
    const auto &green = foliage[variety];
    const bool round = seed & 256;
    Entity plant;
    plant.key = "courtyard/planter-" + std::to_string(index);
    plant.bounds = {{base + V{0,0.26f,0}},{1.15f,0.52f,1.15f}};
    plant.use = Use::Plant;
    plant.label = variety == 0 ? "Courtyard laurel" : variety == 1 ? "Silver olive" : "Golden bay";
    const float profile = round ? 1.f : .38f;
    plant.parts.loft({},{{-.26f,.43f,.43f},{-.22f,.43f,.43f},{-.21f,.5f,.5f},
                         {-.18f,.52f,.52f},{.22f,.575f,.575f},{.26f,.55f,.55f}},
                     round ? plaster : rgb(0xd5e1df),Finish::Ceramic,24,profile);
    plant.parts.loft({},{{.258f,.49f,.49f},{.265f,.485f,.485f}},rgb(0x40352a),Finish::Stone,20,profile);
    level.add(std::move(plant));
    auto &fixed = level.fixed;
    const float phase = garden.draw(0,2*PI);
    const Pose trunk{base,ry(phase)};
    constexpr Color bark = rgb(0x65503a);
    fixed.loft(trunk,{{.5f,.19f,.15f},{.67f,.102f,.094f,-.04f,.03f},{1.12f,.074f,.082f,.064f},
                      {1.38f,.085f,.071f,.04f,-.03f},{1.72f,.06f,.058f,-.066f},
                      {2.1f,.044f,.04f,.052f,.05f},{2.32f,.023f,.022f,.115f}},
               bark,Finish::Wood,9,1);
    for (int i = 0; i < 9; ++i) {
        const float a = phase + i*.698f;
        const V root = base + radial(a,garden.draw(.23f,.4f),.52f);
        fixed.rod(trunk.point({-.04f,.65f,.03f}),root,.052f,bark,Finish::Wood,5,.23f);
        for (int j = 0; j < 4; ++j) {
            const float tilt = garden.draw(.2f,1.62f);
            const float length = garden.draw(.15f,.34f);
            leaf(fixed,root,a+j*1.6f,tilt,length,.035f,green[(i+j)%4]);
        }
    }
    // Each pair of limbs starts at a bend in the trunk. Short upper limbs leave gaps for daylight.
    constexpr V forks[] = {{.04f,1.38f,-.03f},{-.066f,1.72f,0},{.052f,2.1f,.05f},{.115f,2.32f,0}};
    for (int i = 0; i < 7; ++i) {
        const V fork = trunk.point(forks[i/2]);
        const float a = phase + i*2.4f + garden.draw(-.23f,.23f);
        const float reach = garden.draw(.69f,.91f) - .065f*i;
        const V elbow = fork + radial(a+.29f,reach*.48f,garden.draw(.31f,.55f));
        const V tip = elbow + radial(a-.24f,reach*.52f,garden.draw(.18f,.38f));
        fixed.rod(fork,elbow,.046f-.004f*i,bark,Finish::Wood,6,.68f);
        fixed.rod(elbow,tip,.032f-.0028f*i,bark,Finish::Wood,5,.43f);
        for (int j = 0; j < 4; ++j) {
            const V start = Vector3Lerp(elbow,tip,j/3.f);
            const float heading = a + (j%2 ? 1.f : -1.f)*garden.draw(.48f,1.86f);
            const float rise = garden.draw(.10f,.43f);
            const V twig = radial(heading,garden.draw(.26f,.48f),rise);
            fixed.rod(start,start+twig,.014f,bark,Finish::Wood,4,.27f);
            for (int k = 0; k < 10; ++k) {
                const float angle = heading + (k%2 ? 1.f : -1.f)*garden.draw(.27f,1.77f);
                const float tilt = garden.draw(.45f,2.08f);
                const float length = garden.draw(.2f,.34f);
                const int shade = int(garden.draw(0,3)) + (rise>.27f) + (k>6);
                leaf(fixed,start+twig*(.19f+.09f*k),angle,tilt,length,length*(variety==1 ? .21f : .3f),green[shade]);
            }
        }
    }
}

void bench(Level &level, V base, int index) {
    Entity seat;
    seat.key = "courtyard/seat-" + std::to_string(index);
    seat.bounds = {{base + V{0,0.25f,0},ry(PI/2)},{2.32f,0.50f,0.58f}};
    seat.use = Use::Seat;
    seat.label = "Courtyard bench";
    for (float x : {-0.77f,0.77f}) {
        for (float z : {-.21f,.21f}) {
            seat.parts.box({x,-.045f,z},{.075f,.41f,.045f},dark,Finish::Enamel,.006f);
        }
        for (float y : {-.23f,.135f}) {
            seat.parts.box({x,y,0},{.075f,.04f,.46f},dark,Finish::Enamel,.006f);
        }
    }
    for (int slat = -2; slat <= 2; ++slat) {
        seat.parts.box({0,0.20f,0.111f*slat},{2.32f,0.10f,0.103f},oak,Finish::Wood,0.013f);
    }
    level.add(std::move(seat));
}

unsigned projectMotif(const Level &level) {
    return 2 + stableHash(level.projectID) % 4;
}

void pigeon(Parts &parts, Pose perch) {
    constexpr Color slate = rgb(0x515969);
    constexpr Color feet = rgb(0xb36249);
    parts.loft(perch,{{.045f,.035f,.055f},{.081f,.074f,.136f,0,-.021f},
                      {.128f,.08f,.135f,0,-.019f},{.169f,.065f,.081f,0,.022f},
                      {.197f,.044f,.047f,0,.055f}},rgb(0x8d9394),Finish::Cloth,12,1);
    parts.loft(perch,{{.142f,.062f,.068f,0,.051f},{.19f,.048f,.047f,0,.065f},
                      {.23f,.034f,.036f,0,.071f}},rgb(0x355e59),Finish::Cloth,12,1);
    const Pose head = perch.at({0,.222f,.073f},ry(-.57f));
    parts.loft(head,{{-.016f,.035f,.036f},{.01f,.048f,.051f},{.041f,.039f,.041f},
                     {.052f,.021f,.02f}},slate,Finish::Cloth,12,1);
    parts.rod(head.point({0,.009f,.041f}),head.point({0,-.007f,.092f}),.015f,dark,Finish::Gunmetal,8,.06f);
    parts.box(perch.point({0,.108f,-.161f}),{.084f,.018f,.16f},slate,Finish::Cloth,0,compose(perch.rot,rx(.2f)));
    for (float side : {-1.f,1.f}) {
        const Pose wing = perch.at({.061f*side,.112f,.035f},rx(-1.43f));
        parts.loft(wing,{{0,.006f,.022f},{.06f,.024f,.052f},{.13f,.019f,.04f},
                         {.225f,.004f,.009f,-.019f*side}},slate,Finish::Cloth,8,1);
        const Pose eye = head.at({.043f*side,.019f,.016f},rz(side*PI/2));
        parts.cylinder(eye.pos,.009f,.009f,rgb(0xe2a451),Finish::Enamel,eye.rot,8);
        parts.cylinder(eye.point({0,-.005f,0}),.005f,.002f,dark,Finish::Enamel,eye.rot,8);
        const V foot = perch.point({side*.024f,.005f,0});
        parts.rod(foot,perch.point({side*.027f,.073f,-.01f}),.005f,feet,Finish::Matte,5);
        parts.rod(foot,perch.point({side*.032f,.001f,.042f}),.005f,feet,Finish::Matte,5,.25f);
        parts.rod(perch.point({side*.048f,.187f,.076f}),perch.point({0,.115f,.135f}),.005f,
                  rgb(0xa63627),Finish::Canvas,5);
    }
    const Pose badge = perch.at({0,.093f,.135f});
    parts.box(badge.pos,{.073f,.048f,.005f},paper,Finish::Plastic,0,badge.rot);
    parts.mark(badge.at({0,0,.003f}),{.063f,.018f},"STAFF",dark,true);
}

} // namespace

void addCourtyard(Level &level, const Snapshot &) {
    level.landmarks.push_back({"Courtyard",{{0,eyeHeight,3.95f}}});
    for (int i = 0; i < 4; ++i) {
        tree(level,{i < 2 ? -4.78f : 4.78f,0,i % 2 == 0 ? -3.72f : 3.72f},i);
    }
    bench(level,{-4.78f,0,0},0);
    bench(level,{4.78f,0,0},1);

    constexpr float basinZ = -0.75f;
    const Pose basin{{0,0,basinZ}};
    Entity fountain;
    fountain.key = "courtyard/fountain";
    fountain.bounds = {basin.at({0,0.225f,0}),{4.0f,0.45f,3.05f}};
    fountain.use = Use::Fountain;
    fountain.label = "Reflection pool";
    fountain.parts.box({0,-0.10f,0},{4.0f,0.25f,3.05f},rgb(0x96a6a9),Finish::Ceramic,0.035f);
    for (float side : {-1.0f,1.0f}) {
        fountain.parts.box({1.91f*side,0.105f,0},{0.18f,0.24f,3.05f},plaster,Finish::Ceramic,0.022f);
        fountain.parts.box({0,0.105f,1.435f*side},{3.64f,0.24f,0.18f},plaster,Finish::Ceramic,0.022f);
    }
    fountain.parts.box({0,0.114f,0},{3.64f,0.025f,2.69f},rgb(0x74c3d6,220),Finish::Water);
    level.add(std::move(fountain));

    auto &fixed = level.fixed;
    solid(level,{0,.35f,basinZ},{1.34f,.7f,.92f},plaster,Finish::Ceramic);
    fixed.box({0,.705f,basinZ},{1.21f,.025f,.84f},aluminium,Finish::Brushed,.008f);
    const unsigned ribbons = projectMotif(level);
    const unsigned seed = stableHash(level.projectID);
    const float sweep = (seed & 64 ? -1.f : 1.f)*(2.2f+.18f*((seed >> 11)%7));
    // Keep the entire sweep inside the basin so the sculpture cannot obstruct a walkway.
    for (unsigned i=0; i<ribbons; ++i) {
        const float phase = 2*PI*i/ribbons;
        const float height = 1.65f+.19f*std::cos(phase);
        vector<Ring> rings;
        for (int j=0; j<=24; ++j) {
            const float t = j/24.f;
            const float angle = phase+sweep*t;
            const float radius = .28f+.24f*t+.14f*std::sin(2*PI*t);
            rings.push_back({.71f+t*height,.16f-.086f*t,.035f,
                             radius*std::cos(angle),radius*std::sin(angle),PI/2-angle});
        }
        fixed.loft(basin,std::move(rings),i%2 ? level.accent : aluminium,
                   i%2 ? Finish::Enamel : Finish::Brushed,12,.39f);
    }
    constexpr const char *titles[] = {"PAIR PROGRAMMING","THREE-WAY MERGE","FOUR THREADS","FIVE NINES"};
    fixed.mark(basin.at({0,.54f,.462f}),{1.08f,.062f},titles[ribbons-2],dark,true);

    solid(level,{3.21f,0.72f,4.54f},{0.055f,1.44f,0.055f},aluminium,Finish::Brushed);
    solid(level,{3.21f,1.35f,4.54f},{1.14f,0.39f,0.08f},dark,Finish::Enamel);
    sign(level,{{3.21f,1.425f,4.584f}},{1.04f,0.105f},"COURTYARD");
    sign(level,{{3.21f,1.29f,4.584f}},{1.05f,0.059f},"PIGEONS NEED BADGES",paper,false);
    pigeon(fixed,{{3.48f,1.545f,4.54f},ry(-.36f)});
    level.lights.push_back({{-3.2f,4.65f,0.9f},rgb(0xfffaf2),12.f,.95f});
    level.lights.push_back({{2.8f,4.8f,-2.0f},rgb(0xe4f1ff),10.f,.75f});
    level.lights.push_back({{0,.54f,basinZ+.97f},rgb(0xdbf8ff),3.7f,.36f});
}

Level buildLevel(const Snapshot &snapshot, const string &focus) {
    const Person *selected = roomFor(snapshot,focus);
    if (!selected) selected = roomFor(snapshot,snapshot.preferred);
    if (!selected) {
        const auto first = std::ranges::find_if(snapshot.people,[](const Person &p) {
            return !p.archived && assigned(p);
        });
        if (first != snapshot.people.end()) selected = &*first;
    }

    Level level;
    if (selected) {
        level.projectID = selected->department();
        const auto project = std::ranges::find(snapshot.projects,level.projectID,&Item::id);
        level.project = displayName(selected->project.empty() && project != snapshot.projects.end()
                                    ? project->label : selected->project);
        level.floor = selected->floorIndex();
    } else if (!snapshot.projects.empty()) {
        level.projectID = snapshot.projects.front().id;
        level.project = displayName(snapshot.projects.front().label);
    } else {
        level.project = "Administration";
    }
    level.key = "floor/" + keyPart(snapshot.serverKey.empty() ? snapshot.server : snapshot.serverKey)
              + "/" + keyPart(level.projectID)
              + "/" + std::to_string(level.floor);
    const uint32_t seed = stableHash(level.projectID);
    constexpr Color accents[] = {rgb(0x326b60),rgb(0x9b543c),rgb(0x415e7e),rgb(0x735876),
                                 rgb(0x827143),rgb(0x47777a),rgb(0x626d49)};
    level.accent = accents[seed % std::size(accents)];
    level.spawn = {{0,eyeHeight,10.56f}};
    level.landmarks.push_back({"Atrium",level.spawn});

    std::array<const Person *,suitesPerFloor> rooms{};
    for (const Person &p : snapshot.people) {
        if (!assigned(p) || !level.hosts(p)) continue;
        auto &room = rooms[p.slot % suitesPerFloor];
        if (!room || p.id < room->id) room = &p;
    }
    std::array<int,suitesPerFloor> banks;
    banks.fill(1);
    for (const Person &p : snapshot.people) {
        if (p.desk <= 0 || p.archived) continue;
        for (int slot = 0; slot < suitesPerFloor; ++slot) {
            if (rooms[slot] && p.id != rooms[slot]->id && p.root == rooms[slot]->id) {
                banks[slot] = std::max(banks[slot],(p.desk - 1)/desksPerBank + 1);
                break;
            }
        }
    }

    paving(level);
    shell(level);
    skyline(level,seed);
    wayfinding(level,snapshot.training);
    directory(level);
    addCourtyard(level,snapshot);
    for (int slot = 0; slot < suitesPerFloor; ++slot) {
        const Pose frame = roomFrame(slot);
        if (const Person *p = rooms[slot]) {
            const string address = p->address.empty() ? floorNumber(level.floor) + char('A' + slot) : p->address;
            level.suites.push_back({p->id,address,frame,p->slot,banks[slot]});
        } else {
            shutter(level,frame,slot);
        }
    }
    for (const Suite &suite : level.suites) addOffice(level,snapshot,suite);
    addAmenities(level,snapshot);
    addExecutive(level);
    research::build(level);
    lift::cabin(level,lift::Deck::Research);
    level.landmarks.push_back({"Research lab",{research::arrival}});
    comparisonRoom(level);
    race::build(level);
    return level;
}

} // namespace office
