#include "scene.hpp"
#include "keyboard.hpp"
#include <charconv>

namespace office {
namespace {

constexpr float halfWidth = 5.98f;
constexpr float firstDepth = 11.8f;
constexpr float bankDepth = 10.0f;
constexpr float ceiling = 3.45f;
constexpr float doorWidth = 2.26f;
constexpr float desktopY = .754f;
constexpr Color plaster = rgb(0xf5f3ed);
constexpr Color paint = rgb(0xfafaf7);
constexpr Color dark = rgb(0x263336);
constexpr Color rail = rgb(0x526265);
constexpr Color aluminum = rgb(0xa6aeaa);
constexpr Color carpet = rgb(0x778389);
constexpr Color aisle = rgb(0x909a9f);
constexpr Color oak = rgb(0xe1c79f);
constexpr Color graphite = rgb(0x333837);
constexpr Color ink = rgb(0x273630);
constexpr Color paper = rgb(0xfafaf8);
constexpr Color orange = rgb(0xd46a2f);
constexpr Color amber = rgb(0xffcc89);
constexpr Color white = rgb(0xfff7e4);

void box(Level &level, Pose frame, V pos, V size, Color color,
         Finish finish = Finish::Matte, float bevel = 0) {
    level.fixed.box(frame.point(pos), size, color, finish, bevel, frame.rot);
}

void text(Level &level, Pose frame, V pos, Vector2 size, string value,
          Color color = white, bool bold = true, string person = {}) {
    level.signs.push_back({frame.at(pos), size, std::move(value), color, bold, 0, std::move(person)});
}

Entity prop(string key, Pose pose, V size, Use use, string label = {}, float mass = 0) {
    Entity entity;
    entity.key = std::move(key);
    entity.bounds = {pose, size};
    entity.use = use;
    entity.label = std::move(label);
    entity.mass = mass;
    return entity;
}

string keyPart(const string &id) {
    return std::to_string(id.size()) + ":" + id;
}

void plaque(Level &level, Pose frame, float width, float height, Color color) {
    box(level, frame, {}, {width, height, .038f}, rail, Finish::Brushed, .009f);
    box(level, frame, {0, 0, .023f}, {width - .055f, height - .047f, .013f}, color, Finish::Matte, .006f);
}

void frontWall(Level &level, const Suite &suite, const string &key, const Person *lead, Color accent) {
    const Pose frame = suite.entry;
    constexpr float jamb = doorWidth * .5f;
    constexpr float header = 2.48f;
    constexpr float sill = .31f;
    constexpr float division = 3.44f;
    constexpr float outer = 5.55f;

    level.wall(frame, {0, (header + ceiling)*.5f, 0}, {2*halfWidth, ceiling-header, .23f}, plaster);
    for (float side : {-1.f, 1.f}) {
        level.wall(frame, {side*(outer+halfWidth)*.5f, header*.5f, 0},
                   {halfWidth-outer, header, .23f}, plaster);
        level.wall(frame, {side*(outer+jamb)*.5f, sill*.5f, 0},
                   {outer-jamb, sill, .23f}, dark, Finish::Metal);
        for (float x : {jamb+.037f, division, outer}) {
            level.wall(frame, {side*x, (header+sill)*.5f, 0}, {.074f, header-sill, .17f},
                       rail, Finish::Brushed, .008f);
        }
        for (float y : {sill+.038f, header-.038f}) {
            level.wall(frame, {side*(outer+jamb)*.5f, y, 0}, {outer-jamb, .076f, .17f},
                       rail, Finish::Brushed, .008f);
        }
        int index = 0;
        for (const auto edges : {Vector2{jamb+.076f, division-.037f},
                                 Vector2{division+.037f, outer-.037f}}) {
            const float width = edges.y-edges.x;
            const float height = header-sill-.152f;
            Entity pane = prop(key + "/pane/" + (side < 0 ? "left/" : "right/") + std::to_string(index++),
                               frame.at({side*(edges.x+edges.y)*.5f, (sill+header)*.5f, 0}),
                               {width, height, .028f}, Use::Glass, "Office glass");
            pane.parts.box({}, pane.bounds.size, rgb(0xa6c5c6, 48), Finish::Glass);
            for (float y : {-.12f, -.06f}) {
                pane.parts.box({0, y, 0}, {width, .013f, .030f}, rgb(0xd4e1d8, 92), Finish::Glass);
            }
            level.add(std::move(pane));
        }

        for (float z : {-.128f, .128f}) {
            box(level, frame, {side*(outer+jamb)*.5f, .172f, z}, {outer-jamb-.15f, .23f, .026f},
                z > 0 ? rail : accent, Finish::Brushed, .009f);
        }
    }

    box(level, frame, {0, -.014f, .012f}, {doorWidth, .032f, .35f}, aluminum, Finish::Brushed);
    const Pose hallway = frame.at({0, 2.92f, .143f});
    plaque(level, hallway, 3.26f, .57f, dark);
    const string title = lead && !lead->title.empty() ? lead->title
                        : lead && !lead->name.empty() ? lead->name : "Office suite";
    text(level, hallway, {0, .080f, .032f}, {3.03f, .157f}, title);
    const bool archived = lead && lead->archived;
    text(level, hallway, {0, -.137f, .032f}, {2.89f, .105f}, suite.address, rgb(0xd2c7a9));
    const Pose inside = frame.at({0, 2.86f, -.146f}, ry(PI));
    plaque(level, inside, 1.41f, .39f, accent);
    text(level, inside, {0, 0, .032f}, {1.19f, .126f}, "CORRIDOR");
    if (!archived) return;

    level.wall(frame, {0, header*.5f, .005f}, {doorWidth, header, .12f}, rail, Finish::Metal);
    for (int i = 0; i < 22; ++i) {
        const float y = .112f*i+.08f;
        box(level, frame, {0, y, .071f}, {doorWidth-.05f, .075f, .025f}, aluminum, Finish::Brushed, .010f);
        box(level, frame, {0, y, -.062f}, {doorWidth-.05f, .075f, .025f}, aluminum, Finish::Brushed, .010f);
    }
    const Pose shutter = frame.at({0, 1.53f, .102f});
    plaque(level, shutter, 1.52f, .34f, dark);
    text(level, shutter, {0, 0, .032f}, {1.30f, .091f}, "ARCHIVED");
}

void clockFace(Level &level, Pose frame) {
    const Q axis = compose(frame.rot,rx(PI*.5f));
    level.fixed.cylinder(frame.pos,.242f,.066f,graphite,Finish::Bakelite,axis,32);
    level.fixed.cylinder(frame.point({0,0,.034f}),.218f,.006f,paper,Finish::Matte,axis,32);
    for (int i=0; i<12; ++i)
        box(level,frame.at({},rz(i*PI/6)),{0,.186f,.039f},{.012f,.036f,.003f},dark,Finish::Ink);
    level.clocks.push_back(frame.at({0,0,.048f}));
    level.fixed.cylinder(frame.point({0,0,.056f}),.019f,.009f,rail,Finish::Chrome,axis,10);
}

void shades(Level &level, Pose frame, float width, int slats, float height = 0) {
    if (height>0) {
        box(level,frame,{0,-height*.5f,0},{width,height,.05f},rail,Finish::Brushed);
        box(level,frame,{0,-height*.5f,.026f},{width-.1f,height-.1f,.012f},rgb(0xb7d4df),Finish::Window);
        for (int i=-1; i<=1; ++i)
            box(level,frame,{i*width*.24f,-height*.5f,.052f},{.045f,height-.07f,.047f},rail,Finish::Metal);
        if (height>1.f) {
            const auto latch=frame.at({width*.24f,-height+.61f,.088f});
            box(level,latch,{},{.029f,.083f,.024f},graphite,Finish::Bakelite,.006f);
            box(level,latch,{0,.016f,.034f},{.018f,.018f,.055f},rail,Finish::Metal,.004f);
            box(level,latch,{0,-.035f,.055f},{.020f,.123f,.019f},graphite,Finish::Bakelite,.008f);
        }
        box(level,frame,{0,-height,.064f},{width+.08f,.062f,.18f},aluminum,Finish::Brushed);
    }
    box(level,frame,{0,-.04f,.084f},{width,.08f,.118f},rail,Finish::Enamel);
    for (int i=0; i<slats; ++i) {
        const Pose slat = frame.at({0,-.12f-.062f*i,.096f},rx(.49f+.08f*(i%3)));
        box(level,slat,{},{width-.038f,.009f,.082f},i%5 ? paint : aluminum,Finish::Enamel);
    }
    const float drop = .13f+.062f*slats;
    for (float side : {-1.f,1.f})
        box(level,frame,{side*width*.36f,-drop*.5f,.137f},{.012f,drop,.007f},rail,Finish::Canvas);
    box(level,frame,{0,-drop,.102f},{width-.028f,.032f,.081f},aluminum,Finish::Brushed);
}

void utilities(Level &level, Pose frame, float depth, uint32_t seed) {
    for (float side : {-1.f,1.f}) {
        const uint32_t pattern = side<0 ? seed>>3 : seed>>11;
        const bool full = side == (seed&4 ? 1.f : -1.f);
        shades(level,frame.at({side*3.59f,3.32f,-depth+.203f}),4.04f,
               full ? 12+pattern%9 : 4+pattern%7,full ? 2.34f : .78f);
        level.lights.push_back({frame.point({side*3.59f,full ? 2.15f : 2.94f,-depth+.24f}),rgb(0xd0e9ff),
                                11.6f,full ? .97f : .35f,-1,Source::Window,rotate(frame.rot,{0,0,1})});
        shades(level,frame.at({side*4.49f,2.44f,-.105f},ry(PI)),1.99f,3+pattern%12);
        const Pose divider = frame.at({side*5.73f,1.58f,-8.30f-.54f*side},ry(-side*PI*.5f));
        for (int i=0; i<10; ++i)
            box(level,divider,{-.49f+.108f*i,0,0},{.049f,3.14f,.074f},oak,Finish::Wood);
        const Pose vent = frame.at({side*3.68f,2.951f,.133f});
        box(level,vent,{},{1.34f,.384f,.055f},graphite,Finish::Gunmetal);
        for (int i=0; i<7; ++i)
            box(level,vent.at({0,.144f-i*.048f,.037f},rx(.44f)),{},{1.29f,.015f,.059f},aluminum,Finish::Brushed);
    }
    const float side = seed&1 ? 1.f : -1.f;
    const Pose post = frame.at({side*1.173f,1.38f,.123f});
    box(level,post,{0,.548f,-.022f},{.038f,1.098f,.043f},aluminum,Finish::Brushed);
    box(level,post,{0,0,.012f},{.192f,.35f,.078f},rail,Finish::Brushed);
    box(level,post,{0,0,.057f},{.162f,.316f,.021f},aluminum,Finish::Brushed);
    for (int i=0; i<6; ++i) box(level,post,{0,.11f-i*.017f,.069f},{.105f,.008f,.004f},dark);
    level.fixed.mark(post.at({0,-.066f,.069f}),{.134f,.021f},"EXT. "+std::to_string(300+seed%500),ink,true);
    box(level,post,{0,-.112f,.073f},{.09f,.033f,.014f},graphite,Finish::Bakelite);
    clockFace(level,frame.at({-side*2.39f,2.906f,.158f}));
}

void room(Level &level, Pose frame, float depth, Color accent) {
    level.wall(frame, {0, -.096f, -depth*.5f}, {2*halfWidth, .192f, depth}, carpet, Finish::Carpet);
    box(level, frame, {0, .001f, -depth*.5f}, {3.62f, .004f, depth-.03f}, aisle, Finish::Carpet);
    level.wall(frame, {0, ceiling+.075f, -depth*.5f}, {2*halfWidth, .15f, depth}, rail, Finish::Ceiling);
    level.wall(frame, {0, ceiling*.5f, -depth+.085f}, {2*halfWidth, ceiling, .17f}, plaster);
    for (float side : {-1.f, 1.f}) {
        level.wall(frame, {side*(halfWidth-.084f), ceiling*.5f, -depth*.5f},
                   {.168f, ceiling, depth}, plaster);
        box(level, frame, {side*5.786f, .098f, -depth*.5f}, {.06f, .195f, depth-.23f}, aluminum, Finish::Brushed);
        for (float z=-1.85f; z>-depth+1; z-=4.3f)
            box(level,frame,{side*5.796f,1.39f,z},{.057f,1.21f,2.01f},accent,Finish::Cloth,.012f);
        box(level, frame, {side*5.858f, 2.91f, -depth*.5f}, {.148f, .32f, depth-.24f}, paint, Finish::Plaster);
        box(level, frame, {side*5.70f, 3.077f, -depth*.5f}, {.46f, .107f, depth-.28f}, paint, Finish::Plaster);
        box(level, frame, {side*5.64f, 3.138f, -depth*.5f}, {.29f, .022f, depth-.48f}, white, Finish::Light);
        box(level, frame, {side*1.83f, .002f, -depth*.5f}, {.049f, .006f, depth-.20f}, accent, Finish::Carpet);
        for (float z = -2.08f; z > -depth; z -= 4.26f) {
            level.lights.push_back({frame.point({side*5.20f, 3.16f, z}), rgb(0xffe6c6), 5.8f, .34f});
        }
    }

    const int rows = int(std::ceil(depth/1.2f));
    const float pitch = (depth-.20f)/rows;
    for (int row = 0; row < rows; ++row) {
        const float z = -.10f - (row+.5f)*pitch;
        for (int column = 0; column < 10; ++column) {
            const float x = (column-4.5f)*1.13f;
            const auto shade = ((row*3+column*7)%11 == 0) ? rgb(0xecece9) : rgb(0xf1f1ef);
            box(level, frame, {x, 3.431f, z}, {1.112f, .040f, pitch-.017f}, shade, Finish::Ceiling);
        }
        if (row%3 != 1) continue;
        for (float x : {-2.73f, 2.73f}) {
            box(level, frame, {x, 3.384f, z}, {.51f, .064f, .99f}, aluminum, Finish::Brushed, .011f);
            box(level, frame, {x, 3.347f, z}, {.40f, .023f, .87f}, rgb(0xfff8ea), Finish::Light, .009f);
            level.lights.push_back({frame.point({x, 3.22f, z}), rgb(0xfff0da), 6.0f, .59f});
        }
    }
    box(level, frame, {0, .112f, -depth+.182f}, {11.60f, .225f, .041f}, dark, Finish::Metal);
    level.fixed.companySign(frame.at({0,2.025f,-depth+.225f}),2.92f);
}

void foliage(Parts &parts, V root, float scale, uint32_t seed) {
    constexpr Color greens[] = {rgb(0x3e613b), rgb(0x577742), rgb(0x6a8548)};
    const float phase = (seed%31)*.17f;
    for (int i = 0; i < 7; ++i) {
        const float angle = phase+i*2.39996f;
        const V out{std::cos(angle), 0, std::sin(angle)};
        const V tip = root + (out*.135f + up*(.22f+(i%3)*.117f))*scale;
        parts.rod(root, tip, .009f*scale, greens[0], Finish::Matte, 5, .62f);
        const float length = (.29f+.024f*(i%3))*scale;
        const Q orientation = compose(ry(PI*.5f-angle),rx(.32f+.39f*(i%3)));
        parts.loft({tip,orientation}, {
            {0,.009f*scale,.004f*scale}, {length*.28f,.059f*scale,.012f*scale,0,-.021f*scale},
            {length*.64f,.072f*scale,.014f*scale,0,-.015f*scale,.12f},
            {length*.89f,.034f*scale,.008f*scale,0,.026f*scale,.24f},
            {length,.003f*scale,.002f*scale,0,.077f*scale,.35f}
        }, greens[(seed+i)%3], Finish::Matte, 6, 1.f);
    }
}

struct PlantSize {
    string_view prefix;
    float scale;
};
constexpr PlantSize deskPlant{"plant:desk:",.28f}, frontPlant{"plant:front:",.77f},
                    rearPlant{"plant:rear:",1.02f}, cabinetPlant{"plant:cabinet:",.92f};

Entity planter(string key, Pose centre, uint32_t seed, PlantSize size) {
    const float scale = size.scale;
    const bool desktop = scale < .5f;
    const float halfHeight = (desktop ? .54f : .59f)*scale;
    Entity plant = prop(std::move(key), centre,
                        {.96f*scale, 2*halfHeight, .96f*scale}, Use::Plant, "Rubber plant", desktop ? .40f : 5.f);
    plant.model = string(size.prefix)+std::to_string(seed);
    const float pot = .30f*scale;
    const Color glaze = seed&8 ? paint : rgb(0x587479);
    plant.parts.cylinder({0, -halfHeight+pot*.5f, 0}, .205f*scale, pot, glaze,
                         Finish::Ceramic, identity, 20, 1.24f);
    plant.parts.cylinder({0, -halfHeight+pot, 0}, .259f*scale, .038f*scale, glaze,
                         Finish::Ceramic,identity,20);
    plant.parts.cylinder({0, -halfHeight+pot+.020f*scale, 0}, .219f*scale, .012f*scale,
                         rgb(0x43382c), Finish::Stone);
    foliage(plant.parts, {0,-halfHeight+pot,0}, scale, seed);
    return plant;
}

void addPlant(Level &level, Pose frame, V floor, string key, uint32_t seed, PlantSize size) {
    // Glaze, leaf angles and colours repeat every 16, 31 and 3 seeds.
    // Preserve the six cases where the leaf colour calculation wraps at UINT32_MAX.
    if (seed<=UINT32_MAX-6) seed %= 16*31*3;
    Entity plant = planter(std::move(key), {}, seed, size);
    plant.bounds.pose = frame.at(floor+up*(plant.bounds.size.y*.5f));
    level.add(std::move(plant));
}

void notice(Level &level, Pose frame, int design) {
    // Bridge the step from the acoustic panel to the plaster above it.
    box(level,frame,{0,.442f,-.022f},{.78f,.094f,.045f},rail,Finish::Metal);
    box(level,frame,{0,0,.019f},{1.04f,1.22f,.038f},oak,Finish::Wood,.006f);
    box(level,frame,{0,0,.039f},{.984f,1.164f,.006f},aluminum,Finish::Brushed,.002f);
    box(level,frame,{0,0,.043f},{.964f,1.144f,.004f},paper,Finish::Paper);
    level.fixed.marks.push_back({frame.at({0,0,.048f}),{.90f,1.08f},"",WHITE,false,0,0,
                                 Imprint::Face::Notice,design});
}

void poster(Level &level, Pose frame, int design) {
    // The cleat reaches the plaster behind the removable acoustic panels.
    box(level,frame,{0,.442f,-.020f},{.70f,.064f,.052f},rail,Finish::Metal);
    box(level,frame,{0,0,.017f},{.964f,1.26f,.034f},dark,Finish::Metal,.004f);
    box(level,frame,{0,0,.035f},{.928f,1.224f,.006f},paper,Finish::Paper);
    level.fixed.marks.push_back({frame.at({0,0,.040f}),{.888f,1.184f},"",WHITE,false,0,0,
                                 Imprint::Face::Poster,design});
}

constexpr Color fabrics[] = {rgb(0x23282c),rgb(0x2d3539),rgb(0x282e31),rgb(0x35383c)};
constexpr Color accents[] = {rgb(0x529e99), rgb(0x6485ad), rgb(0x95ac72), rgb(0xcd8068)};

Entity chair(string key, Pose centre, unsigned variant) {
    const Color cloth = fabrics[variant];
    Entity object = prop(std::move(key),centre,{.676f,1.07f,.65f},Use::Seat,"Task chair",8.6f);
    object.model = "suite:chair:"+std::to_string(variant);
    Parts &parts = object.parts;
    for (int i=0; i<5; ++i) {
        const float angle = i*2*PI/5;
        const Q turn = ry(angle);
        const V hub{0,-.413f,-.022f};
        const V swivel = hub+rotate(turn,{0,-.057f,.292f});
        parts.rod(hub,swivel,.019f,graphite,Finish::Plastic,6,.60f);
        parts.cylinder(swivel-up*.015f,.011f,.034f,rail,Finish::Metal,identity,8);
        for (float x : {-.012f,.012f}) {
            const V wheel = swivel+rotate(turn,{x,-.037f,.005f});
            parts.cylinder(wheel,.028f,.014f,dark,Finish::Rubber,compose(turn,rz(PI*.5f)),10);
        }
    }
    parts.cylinder({0,-.319f,-.022f},.029f,.232f,graphite,Finish::Metal);
    parts.cylinder({0,-.160f,-.022f},.016f,.105f,aluminum,Finish::Chrome);
    parts.box({0,-.119f,-.022f},{.24f,.045f,.24f},graphite,Finish::Plastic,.009f);
    parts.box({0,-.101f,-.029f},{.46f,.022f,.428f},graphite,Finish::Plastic,.01f);
    parts.box({0,-.071f,-.037f},{.482f,.052f,.456f},cloth,Finish::Cloth,.023f);

    // Keep an open gap above the seat, with the lumbar curve forward of the shoulders.
    parts.loft({},{{.070f,.17f,.008f,0,.191f},{.104f,.205f,.009f,0,.176f},
                  {.18f,.218f,.010f,0,.161f},{.31f,.216f,.009f,0,.201f},
                  {.472f,.228f,.009f,0,.240f},{.515f,.194f,.008f,0,.244f}},
               cloth,Finish::Cloth,12,.54f);
    // Jolt uses pieces only. Inset the cores from the rounded edges and overlap at each bend.
    const auto &back = parts.lofts.back().rings;
    for (size_t i=1; i<back.size(); ++i) {
        const Ring &a = back[i-1], &b = back[i];
        const V span{0,b.y-a.y,b.z-a.z};
        const float length = Vector3Length(span);
        const float bottom = i==1 ? .002f : -.0005f;
        const float top = length-(i+1==back.size() ? .002f : -.0005f);
        const V centre = V{0,a.y,a.z}+span*((bottom+top)*.5f/length);
        const float width = 1.87f*std::min(a.radiusX,b.radiusX);
        const float depth = .8f*std::min(a.radiusZ,b.radiusZ);
        parts.box(centre,{width,top-bottom,depth},cloth,Finish::Cloth,0,rx(std::atan2(span.z,span.y)));
    }
    for (float side : {-1.f,1.f}) {
        V previous{side*.093f,-.108f,.041f};
        for (V end : {V{side*.136f,-.079f,.216f},V{side*.164f,.07f,.196f},
                      V{side*.212f,.18f,.165f},V{side*.223f,.47f,.242f},V{side*.19f,.515f,.244f}}) {
            parts.rod(previous,end,.010f,graphite,Finish::Plastic,7);
            previous=end;
        }
        const float x = side*.275f;
        parts.rod({side*.17f,-.104f,.05f},{x,-.088f,.05f},.011f,graphite,Finish::Metal,6);
        parts.rod({x,-.088f,.05f},{x,.137f,.017f},.012f,rail,Finish::Metal,8);
        parts.box({x,.14f,-.021f},{.057f,.021f,.235f},graphite,Finish::Rubber,.009f);
    }
    parts.rod({-.19f,.515f,.244f},{.19f,.515f,.244f},.010f,graphite,Finish::Plastic);
    return object;
}

void desk(Level &level, Pose seat, Color accent) {
    level.wall(seat,{0,.742f,-.81f},{1.95f,.024f,1.05f},oak,Finish::Matte,.003f);
    for (float x : {-.914f,.914f}) {
        level.wall(seat,{x,.709f,-.81f},{.046f,.042f,.94f},paint,Finish::Enamel);
        for (float z : {-.36f,-1.26f}) {
            level.wall(seat,{x,.351f,z},{.042f,.674f,.04f},paint,Finish::Enamel,.002f);
            box(level,seat,{x,.007f,z},{.044f,.014f,.043f},graphite,Finish::Rubber);
        }
    }
    for (float z : {-.414f,-1.21f})
        level.wall(seat,{0,.711f,z},{1.78f,.038f,.032f},paint,Finish::Enamel);
    level.wall(seat,{0,.559f,-1.265f},{1.55f,.286f,.022f},accent,Finish::Cloth,.008f);
    level.wall(seat,{.689f,.507f,-.702f},{.371f,.37f,.55f},aluminum,Finish::Metal,.004f);
    for (float x : {.53f,.848f})
        box(level,seat,{x,.71f,-.721f},{.024f,.04f,.46f},rail,Finish::Metal);
    for (float y : {.418f,.597f}) {
        box(level,seat,{.689f,y,-.421f},{.362f,.174f,.012f},paint,Finish::Matte,.003f);
        box(level,seat,{.689f,y+.048f,-.409f},{.116f,.012f,.013f},rail,Finish::Brushed);
    }
    const Pose tower = seat.at({-.621f,.217f,-1.036f});
    level.wall(tower,{},{.162f,.434f,.405f},graphite,Finish::Metal,.006f);
    box(level,tower,{0,0,.204f},{.144f,.412f,.008f},dark,Finish::Plastic);
    box(level,tower,{-.044f,.165f,.21f},{.009f,.009f,.004f},rgb(0xa4cd90),Finish::Light);
    for (int i=0; i<7; ++i)
        box(level,tower,{0,-.043f-i*.018f,.209f},{.115f,.006f,.003f},graphite,Finish::Matte);
}

void monitor(Level &level, Pose face, const Person &person, const string &key, Display content) {
    // Separate the stand from the hit box so the space under the panel stays accessible.
    level.wall(face,{0,-.332f,-.057f},{.184f,.008f,.148f},graphite,Finish::Metal,.003f);
    level.wall(face,{0,-.162f,-.069f},{.043f,.332f,.024f},rail,Finish::Brushed,.004f);
    level.wall(face,{0,0,-.039f},{.069f,.066f,.036f},graphite,Finish::Plastic,.004f);
    Entity screen = prop(key,face.at({0,-.0045f,-.010f}),{.543f,.320f,.022f},
                         Use::Screen,content==Display::Desk ? "Session monitor" : "Work monitor");
    screen.person = person.id;
    Parts &parts = screen.parts;
    parts.box({0,0,-.0015f},{.543f,.320f,.019f},graphite,Finish::Plastic,.003f);
    parts.box({0,.0045f,.0085f},{.532f,.300f,.001f},dark,Finish::Matte);
    parts.mark({{0,-.152f,.0086f}},{.054f,.006f},"QHD  24",aluminum,true);
    parts.box({.245f,-.152f,.0086f},{.004f,.002f,.001f},rgb(0x9bdca7),Finish::Light);
    parts.box({.146f,-.067f,-.0115f},{.094f,.032f,.001f},paper,Finish::Tape);
    parts.mark({{.146f,-.067f,-.013f},ry(PI)},{.084f,.014f},
               "IT  "+std::to_string(1000+stableHash(key)%9000),ink,true);
    level.screens.push_back({face,{.531f,.299f},content,person.id});
    const int owner = level.add(std::move(screen));
    level.lights.push_back({face.point({0,0,.13f}),rgb(0xa5ccdc),1.65f,.24f,owner,
                            Source::Screen,rotate(face.rot,{0,0,1})});
}

void peripheralCable(Parts &parts, Pose seat, V start, Vector2 end, float bow) {
    // The sweep runs towards -Z. Ease into the desktop before turning under the stand.
    constexpr float radius = .0019f;
    vector<Ring> rings;
    const float length = start.z-end.y;
    for (int i=0; i<=16; ++i) {
        const float t = i/16.f;
        const float blend = t*t*(3-2*t);
        const float arc = 4*t*(1-t);
        const float lift = std::max(0.f,1.f-t*4);
        const float x = (end.x-start.x)*blend+bow*arc*arc;
        const float mat = std::clamp((start.z-length*t+.71f)/.06f,0.f,1.f);
        const float height = (start.y-matTop-radius)*lift*lift+(matTop-desktopY)*mat;
        rings.push_back({length*t,radius,radius,x,height});
    }
    parts.loft(seat.at({start.x,desktopY+radius,start.z},rx(-PI*.5f)),
               std::move(rings),graphite,Finish::Rubber,6,1);
}

struct DeskColors {
    Color cloth, thread, caps, legend, modifiers, accent, light;
};

// The exposed faces share a surface. Skip the hidden bottoms of switches and keycaps.
void deskQuad(Surface &surface, Pose frame, Color color, V a, V b, V c, V d) {
    const auto first = surface.vertices.size();
    const V normal = rotate(frame.rot,Vector3Normalize(Vector3CrossProduct(b-a,c-a)));
    for (V v : {a,b,c,d}) surface.vertices.push_back({frame.point(v),normal,color});
    for (int i : {0,1,2,0,2,3}) surface.indices.push_back(first+i);
}

void deskMat(Level &level, Pose seat, const DeskColors &colors) {
    const Pose mat = seat.at({.095f,desktopY,-.485f});
    level.fixed.loft(mat,{{0,.350f,.165f},{.002f,.350f,.165f},{matTop-desktopY,.348f,.163f}},
                     colors.cloth,Finish::Cloth,32,.12f);
    level.fixed.lofts.back().open=Loft::Bottom;
    Surface &seam = level.fixed.surfaces.emplace_back();
    seam.finish = Finish::Cloth;
    for (float side : {-1.f,1.f}) {
        auto stitch = [&](float x,float z,float dx,float dz) {
            const float y = matTop-desktopY+.00018f;
            deskQuad(seam,mat,colors.thread,{x-dx,y,z-dz},{x-dx,y,z+dz},{x+dx,y,z+dz},{x+dx,y,z-dz});
        };
        for (int i=-39; i<=39; ++i) stitch(i*.008f,side*.159f,.0028f,.0006f);
        for (int i=-17; i<=17; ++i) stitch(side*.341f,i*.008f,.0006f,.0028f);
    }
    box(level,mat,{.293f,.0033f,.149f},{.037f,.0007f,.015f},colors.accent,Finish::Cloth);
    level.fixed.mark(mat.at({.293f,.0039f,.149f},rx(-PI*.5f)),{.031f,.006f},"ATELIER",dark,true);
}

void mechanicalKeyboard(Level &level, Pose seat, const DeskColors &colors) {
    const Pose board = seat.at({0,matTop,-.47f});
    auto &parts = level.fixed;
    box(level,board,{0,.005f,0},{.300f,.010f,.110f},colors.modifiers,Finish::Brushed,.003f);
    box(level,board,{0,.010f,0},{.289f,.001f,.098f},rgb(0x151b20),Finish::Metal);
    box(level,board,{0,.005f,.0551f},{.258f,.001f,.0005f},colors.accent,Finish::Enamel);
    for (int i=0; i<3; ++i)
        box(level,board,{.132f+i*.004f,.005f,.0551f},{.002f,.001f,.0005f},
            i ? rail : colors.light,Finish::Light);

    constexpr float pitch = .019f;
    constexpr float top = keyTop-matTop;
    Surface &keys = parts.surfaces.emplace_back();
    keys.finish = Finish::Plastic;
    for (int row=0; row<5; ++row) {
        const float z = (row-2)*pitch;
        // The skirts lean towards the home row. All crowns meet the same contact plane.
        const float lean = (2-row)*.00055f;
        float cursor = -7.5f*pitch;
        auto key = [&](float units,Color color) {
            const float x = cursor+units*pitch*.5f;
            cursor += units*pitch;
            const Pose frame = board.at({x,0,z});
            auto section = [](float y,float w,float h,float offset) {
                return std::array<V,4>{{{-w,y,offset-h},{-w,y,offset+h},{w,y,offset+h},{w,y,offset-h}}};
            };
            auto band = [&](const auto &lower,const auto &upper,Color tint) {
                for (int i=0; i<4; ++i) {
                    const int j = (i+1)%4;
                    deskQuad(keys,frame,tint,lower[i],lower[j],upper[j],upper[i]);
                }
            };
            const float w = units*pitch*.5f-.00075f;
            band(section(.0105f,.0065f,.0065f,0),section(.013f,.0065f,.0065f,0),rail);
            const auto skirt = section(.013f,w,.00875f,0);
            const auto shoulder = section(top-.001f,w-.0015f,.0073f,lean);
            const auto crown = section(top,w-.0024f,.0064f,lean);
            band(skirt,shoulder,color);
            band(shoulder,crown,color);
            deskQuad(keys,frame,color,crown[0],crown[1],crown[2],crown[3]);
            return x;
        };
        auto label = [&](float x,float width,const string &text,Color tint) {
            parts.mark(board.at({x,top+.00024f,z+lean},rx(-PI*.5f)),{width,.008f},text,tint,true);
        };
        auto modifier = [&](float units,const char *name,bool accent=false) {
            label(key(units,accent ? colors.accent : colors.modifiers),units*pitch-.007f,name,accent ? dark : white);
        };
        auto letters = [&](string_view text) {
            const float start = cursor;
            string line;
            for (char c : text) {
                key(1,colors.caps);
                if (!line.empty()) line += "   ";
                line += c;
            }
            // Four monospace advances per switch keep long rows centred at 19 mm pitch.
            label((start+cursor)*.5f,line.size()*pitch*.25f,line,colors.legend);
        };
        switch (row) {
            case 0: modifier(1,"Esc",true); letters("1234567890)="); modifier(2,"Retour"); break;
            case 1: modifier(1.5f,"Tab"); letters("AZERTYUIOP^$"); modifier(1.5f,"Suppr"); break;
            case 2: modifier(1.75f,"Verr"); letters("QSDFGHJKLM%"); modifier(2.25f,"Entrée",true); break;
            case 3: modifier(1.25f,"Maj"); letters("<WXCVBN,;:!"); modifier(2.75f,"Maj"); break;
            case 4:
                modifier(1.25f,"Ctrl"); modifier(1.25f,"Sys"); modifier(1.25f,"Alt");
                key(6.25f,colors.caps);
                modifier(1.5f,"AltGr"); modifier(1,"Fn"); modifier(1.25f,"<"); modifier(1.25f,">");
                break;
        }
    }
}

void gamingMouse(Level &level, Pose seat, const DeskColors &colors) {
    const Pose mouse = seat.at({.274f,matTop,-.49f});
    auto &parts = level.fixed;
    parts.loft(mouse,{{0,.029f,.054f},{.004f,.032f,.058f},{.013f,.031f,.058f},
                      {.019f,.030f,.051f},{.026f,.027f,.035f,.002f,.003f}},
               dark,Finish::Rubber,20,.71f);
    parts.lofts.back().open=Loft::Bottom;
    // Lengthwise sections leave a continuous arch between the split buttons and the palm.
    parts.loft(mouse.at({},rx(PI*.5f)),{
        {-.009f,.0298f,.0102f,0,-.0269f},{0,.0304f,.0113f,0,-.028f},
        {.012f,.0314f,.0127f,-.0006f,-.0283f},{.025f,.032f,.0137f,-.0012f,-.0268f},
        {.041f,.0298f,.0129f,-.0014f,-.0221f},{.051f,.0232f,.011f,-.0009f,-.0172f},
        {.057f,.0145f,.0076f,0,-.0133f},{.059f,.0072f,.0045f,0,-.0118f}},
        colors.caps,Finish::Plastic,16,.69f);
    box(level,mouse.at({0,.028f,-.026f},rx(-.21f)),{},{.014f,.012f,.037f},dark,Finish::Rubber);
    for (float side : {-1.f,1.f}) {
        const Pose button = mouse.at({side*.015f,0,0},rx(-PI*.5f));
        parts.loft(button,{{.0097f,.0128f,.010f,side*.002f,.0268f},{.019f,.013f,.0092f,side*.0021f,.0253f},
                           {.034f,.013f,.0083f,side*.0021f,.0216f},{.044f,.014f,.007f,side*.001f,.020f},
                           {.054f,.0127f,.0052f,0,.018f},{.058f,.010f,.003f,0,.017f}},
                   colors.caps,Finish::Plastic,12,.60f);
    }
    const Pose wheel = mouse.at({0,.033f,-.026f},rz(PI*.5f));
    parts.cylinder(wheel.pos,.007f,.006f,graphite,Finish::Rubber,wheel.rot,16);
    for (int i=-3; i<=3; ++i)
        box(level,wheel.at({},ry(i*.38f)),{.007f,0,0},{.0009f,.0062f,.001f},rail,Finish::Rubber);
    box(level,mouse.at({0,.036f,-.014f},rx(-.21f)),{},{.006f,.003f,.009f},colors.accent,Finish::Plastic);
    for (float z : {-.020f,-.005f})
        box(level,mouse.at({-.0306f,.015f-z*.12f,z},rx(.12f)),{},{.004f,.005f,.013f},
            colors.modifiers,Finish::Plastic);
    for (float side : {-1.f,1.f})
        box(level,mouse.at({-.001f+side*.003f,.0411f,.014f},ry(side*.54f)),
            {},{.0014f,.0009f,.010f},colors.light,Finish::Light);
}

void peripherals(Level &level, Pose seat, uint32_t seed) {
    constexpr DeskColors schemes[] = {
        {rgb(0x293d3b),rgb(0x879e90),rgb(0xf1ead7),ink,rgb(0x405655),rgb(0xf39752),rgb(0xffbb73)},
        {rgb(0x293340),rgb(0x778893),rgb(0x455362),white,rgb(0x222936),rgb(0xa6d7bd),rgb(0xacf4d2)},
        {rgb(0x493935),rgb(0xa28b79),rgb(0xeee1cb),ink,rgb(0x584744),rgb(0x9ac4ac),rgb(0xbde9ca)},
        {rgb(0x303636),rgb(0x85877d),rgb(0x383d3f),white,rgb(0x202426),rgb(0xff9852),rgb(0xffb565)}
    };
    const DeskColors &colors = schemes[(seed>>3)%4];
    deskMat(level,seat,colors);
    mechanicalKeyboard(level,seat,colors);
    gamingMouse(level,seat,colors);
    peripheralCable(level.fixed,seat,{-.117f,matTop+.005f,-.525f},{-.071f,-.985f},-.034f);
    peripheralCable(level.fixed,seat,{.274f,matTop+.011f,-.545f},{.482f,-.994f},-.009f);
    for (V plug : {V{-.117f,matTop+.005f,-.531f},V{.274f,matTop+.011f,-.553f}}) {
        box(level,seat,plug,{.008f,.005f,.013f},colors.modifiers,Finish::Rubber);
        box(level,seat,plug+V{0,0,-.005f},{.0082f,.0052f,.002f},colors.accent,Finish::Plastic);
    }
}

void lamp(Level &level, Pose seat, const string &key) {
    Entity task = prop(key,seat.at({-.622f,1.004f,-.975f}),{.341f,.50f,.274f},
                       Use::Lamp,"Task lamp");
    Parts &parts = task.parts;
    const V pivot{-.075f,-.231f,-.026f};
    const V elbow{-.115f,.080f,-.095f};
    const V hinge{.057f,.225f,.022f};
    const V beam = Vector3Normalize(V{.30f,-.92f,.27f});
    const V rim = hinge+beam*.091f;
    const Q shade = QuaternionFromVector3ToVector3(up,Vector3Negate(beam));
    parts.cylinder({pivot.x,-.245f,pivot.z},.086f,.010f,orange,Finish::Enamel,identity,24);
    parts.cylinder({pivot.x,-.239f,.029f},.011f,.002f,graphite,Finish::Rubber,identity,16);
    parts.cylinder({pivot.x,-.237f,.029f},.008f,.002f,aluminum,Finish::Brushed,identity,16);
    for (float x : {-.009f,.009f}) {
        const V offset{x,0,0};
        parts.rod(pivot+offset,elbow+offset,.0045f,orange,Finish::Enamel);
        parts.rod(elbow+offset,hinge+offset,.0045f,orange,Finish::Enamel);
    }
    for (V joint : {pivot,elbow,hinge}) {
        parts.cylinder(joint,.014f,.031f,graphite,Finish::Metal,rz(PI*.5f),12);
        parts.cylinder(joint,.006f,.034f,aluminum,Finish::Brushed,rz(PI*.5f),8);
    }
    parts.loft({rim,shade},{{0,.075f,.075f},{.004f,.075f,.075f},{.062f,.039f,.039f},
                            {.071f,.023f,.023f},{.091f,.018f,.018f}},orange,Finish::Enamel,24,1);
    parts.cylinder(rim+beam*.001f,.072f,.002f,white,Finish::Matte,shade,24);
    parts.cylinder(rim+beam*.003f,.051f,.002f,amber,Finish::Light,shade,20);
    const V where = task.bounds.pose.point(rim+beam*.012f);
    const int owner = level.add(std::move(task));
    level.lights.push_back({where,rgb(0xff9a41),1.88f,1.39f,owner,
                            Source::Task,rotate(seat.rot,beam),int(level.stations.size())});
}

void tray(Level &level, Pose seat, const Person &person, const string &key) {
    Entity inbox = prop(key, seat.at({.737f,.794f,-.623f}), {.264f,.080f,.330f},
                        Use::Tray, "In tray");
    inbox.person = person.id;
    auto &parts = inbox.parts;
    parts.box({0,-.037f,0}, {.264f,.006f,.33f}, graphite, Finish::Plastic, .002f);
    for (float x : {-.129f,.129f}) {
        parts.box({x,0,0}, {.006f,.073f,.326f}, graphite, Finish::Plastic, .002f);
    }
    parts.box({0,0,-.16f}, {.254f,.073f,.006f}, graphite, Finish::Plastic, .002f);
    parts.box({0,-.028f,.004f}, {.21f,.012f,.297f}, paper, Finish::Paper, 0, ry(.026f));
    parts.box({0,-.0215f,.003f}, {.21f,.001f,.297f}, white, Finish::Paper, 0, ry(-.019f));
    parts.box({.041f,-.0205f,.072f}, {.076f,.001f,.076f}, rgb(0xf0d37c), Finish::Paper, 0, ry(-.11f));
    parts.mark({{.041f,-.0196f,.072f},compose(ry(-.11f),rx(-PI*.5f))},{.062f,.009f},"A relire",ink,false);
    level.add(std::move(inbox));
}

void deskItems(Level &level, Pose seat, const string &key, uint32_t seed) {
    level.add(makeProp("Coffee mug", key+"/mug", seat.at({-.352f,.806f,-.657f},ry(.36f+(seed%7)*.078f))));

    addPlant(level, seat, {.823f,.754f,-1.178f}, key+"/plant", seed, deskPlant);
    const Pose tape = seat.at({.509f,desktopY,-.756f},ry((seed%20)*.25f));
    // A 19 mm roll with a 25 mm open core. Overlap the outer corners only.
    constexpr int segments = 32;
    for (int i=0; i<segments; ++i) {
        const Pose strip = tape.at({},ry(i*2*PI/segments));
        box(level,strip,{0,.0095f,.019f},{.0051f,.019f,.012f},rgb(0xd9c699),Finish::Tape);
        box(level,strip,{0,.0095f,.0126f},{.0026f,.019f,.001f},paper,Finish::Paper);
    }
    box(level,tape,{.007f,.0095f,.025f},{.015f,.019f,.0006f},rgb(0xc3ac78),Finish::Tape);

    const Pose pencil = seat.at({-.365f,desktopY+.0035f,-.435f},ry(-.38f));
    auto section = [&](float from,float to,float radius,Color color,Finish finish,float taper=1.f) {
        level.fixed.cylinder(pencil.point({-(from+to)*.5f,0,0}),radius,to-from,color,finish,
                             compose(pencil.rot,rz(PI*.5f)),6,taper);
    };
    section(-.015f,-.008f,.0035f,rgb(0xd07765),Finish::Rubber);
    section(-.008f,.004f,.0035f,aluminum,Finish::Brushed);
    section(.004f,.146f,.0035f,rgb(0xe4a937),Finish::Enamel);
    section(.146f,.162f,.0035f,oak,Finish::Wood,.26f);
    section(.162f,.165f,.00091f,graphite,Finish::Matte,.11f);
    level.fixed.mark(pencil.at({-.047f,.0037f,0},rx(-PI*.5f)),{.031f,.003f},"HB  2",ink,true);
}

void nameplate(Level &level, Pose seat, const Person &person) {
    const Pose frame = seat.at({0,2.38f,-.20f});
    box(level, frame, {}, {1.18f,.31f,.059f}, dark, Finish::Brushed, .014f);
    for (float x : {-.47f,.47f}) {
        box(level, frame, {x,.603f,0}, {.022f,.915f,.025f}, rail, Finish::Metal);
    }
    const string name = person.name.empty() ? person.title : person.name;
    text(level, frame, {0,.024f,.037f}, {1.06f,.100f}, name, white, true, person.id);
    text(level, frame, {0,-.074f,.037f}, {.96f,.058f},
         person.desk == 0 ? "SUITE LEAD" : "DESK  " + std::to_string(person.desk), rgb(0xd2c7a9));
}

void pinboard(Level &level, Pose seat, float distance, uint32_t seed) {
    const Pose frame = seat.at({.61f,1.56f,-distance});
    box(level, frame, {}, {.86f,.61f,.038f}, aluminum, Finish::Brushed, .009f);
    box(level, frame, {0,0,.022f}, {.813f,.554f,.018f}, rgb(0xa5825f), Finish::Cloth);
    const Pose memo = frame.at({-.16f,.027f,.035f}, rz(-.068f));
    box(level, memo, {}, {.315f,.393f,.008f}, paper, Finish::Paper);
    constexpr const char *messages[] = {"REVUE API", "PAUSE CAFE", "REPAS PROJET", "DEMO MARDI"};
    text(level, memo, {0,.061f,.006f}, {.274f,.042f}, messages[seed%4], ink);
    for (int i = 0; i < 3; ++i) {
        box(level, memo, {0,-.007f-i*.044f,.005f}, {.216f-i*.026f,.009f,.002f},
            rgb(0xa39883), Finish::Paper);
    }
    const Pose note = frame.at({.223f,.092f,.037f}, rz(.099f));
    box(level, note, {}, {.209f,.184f,.008f}, rgb(0xe2bf68), Finish::Paper);
    text(level, note, {0,-.007f,.006f}, {.179f,.039f}, "14 h 30", ink, false);
    box(level, frame.at({.155f,-.125f,.037f},rz(-.14f)), {}, {.172f,.110f,.009f},
        rgb(0x98b4af), Finish::Paper);
    for (V pin : {V{-.147f,.205f,.043f}, V{.221f,.175f,.044f}, V{.159f,-.078f,.043f}}) {
        level.fixed.cylinder(frame.point(pin),.010f,.012f,orange,Finish::Plastic,compose(frame.rot,rx(PI*.5f)),6);
    }
}

void paperwork(Level &level, Pose seat, uint32_t seed) {
    auto &parts = level.fixed;
    const Pose pile = seat.at({-.687f,desktopY,-.558f},ry(seed&16 ? -.11f : .07f));
    box(level,pile,{0,.0007f,0},{.222f,.0014f,.310f},rgb(0x86a8b8),Finish::Paper);
    box(level,pile.at({},ry(.028f)),{0,.0034f,0},{.21f,.004f,.297f},paper,Finish::Paper);
    const Pose form = pile.at({0,.0057f,0},ry(-.035f));
    box(level,form,{0,0,.011f},{.21f,.0006f,.275f},paper,Finish::Paper);
    box(level,form.at({0,.001f,-.1374f},rx(.09f)),{},{.21f,.0006f,.022f},paper,Finish::Paper);
    constexpr const char *titles[] = {"PLAN DE TEST","SPRINT  12","ATELIER UX","REVUE API"};
    constexpr const char *items[] = {"Parcours client","Cas limites","Accessibilite","Mise en ligne"};
    const Q flat = rx(-PI*.5f);
    parts.mark(form.at({0,.00065f,-.093f},flat),{.154f,.014f},titles[(seed>>8)%4],ink,true);
    for (int i=0; i<4; ++i) {
        const float z = -.051f+i*.039f;
        const bool done = i<int((seed>>4)%4);
        parts.mark(form.at({-.077f,.00065f,z},flat),{.022f,.009f},done ? "[x]" : "[ ]",rail,true);
        parts.mark(form.at({.009f,.00065f,z},flat),{.119f,.009f},items[i],ink,true);
    }
    parts.mark(form.at({.065f,.00065f,.125f},flat),{.043f,.007f},"PAGE 1",rail,true);
    const Pose personal = seat.at({.215f,desktopY,-.767f},ry(.18f));
    if (seed&32) {
        parts.loft(personal,{{0,.035f,.073f},{.001f,.037f,.075f},{.007f,.037f,.075f},
                             {.008f,.036f,.074f}},rail,Finish::Brushed,24,.21f);
        parts.loft(personal,{{.008f,.036f,.074f},{.0088f,.035f,.073f}},
                   rgb(0x18202a),Finish::Matte,24,.21f);
        box(level,personal,{0,.0089f,-.069f},{.014f,.0004f,.0014f},rail,Finish::Metal);
        parts.cylinder(personal.point({.011f,.0089f,-.069f}),.0016f,.0004f,graphite,
                       Finish::Ink,personal.rot,12);
        box(level,personal,{.037f,.004f,-.017f},{.0012f,.002f,.014f},aluminum,Finish::Brushed);
        box(level,personal,{-.037f,.004f,-.028f},{.0012f,.002f,.023f},aluminum,Finish::Brushed);
        box(level,personal,{0,.004f,.075f},{.009f,.0025f,.0006f},dark,Finish::Rubber);
    } else {
        for (float y : {.0008f,.0128f})
            box(level,personal,{0,y,0},{.145f,.0016f,.096f},rail,Finish::Canvas,.0007f);
        box(level,personal,{0,.0068f,0},{.141f,.0104f,.092f},paper,Finish::Paper);
        box(level,personal,{-.070f,.0068f,0},{.006f,.012f,.096f},rail,Finish::Canvas,.002f);
        box(level,personal,{.054f,.014f,0},{.006f,.0008f,.097f},dark,Finish::Cloth);
        parts.mark(personal.at({-.012f,.014f,0},flat),{.084f,.011f},"IDEES",paper,true);
    }
}

void station(Level &level, Pose seat, const Person &person, const string &suiteKey, Color accent) {
    const uint32_t seed = stableHash(person.id);
    const string key = suiteKey + "/staff/" + keyPart(person.id);
    desk(level, seat, accent);
    const int chairIndex = level.add(chair(key+"/chair", seat.at({0,.535f,.022f}), seed%std::size(fabrics)));
    monitor(level,seat.at({0,1.09f,-.985f}),person,key+"/monitor",Display::Desk);
    monitor(level,seat.at({.545f,1.09f,-.958f},ry(-.42f)),person,key+"/work",Display::Work);
    peripherals(level, seat, seed);
    lamp(level, seat, key+"/lamp");
    tray(level, seat, person, key+"/tray");
    deskItems(level, seat, key, seed);
    paperwork(level,seat,seed);
    nameplate(level, seat, person);
    if (person.desk != 0) pinboard(level, seat, 2.59f, seed);

    const Pose eye = seat.at({0,1.62f,1.04f}, rx(-.24f));
    level.stations.push_back({person.id, seat, chairIndex, eye});
}

void library(Level &level, Pose frame, uint32_t seed) {
    constexpr Color covers[] = {rgb(0x415461),rgb(0xd07854),rgb(0x54968f),rgb(0x718ab1),paint};
    level.wall(frame,{0,.407f,0},{2.34f,.814f,.546f},paint,Finish::Matte);
    box(level,frame,{0,.806f,0},{2.37f,.039f,.56f},oak,Finish::Wood);
    for (float x : {-.765f,0.f,.765f}) {
        box(level,frame,{x,.421f,.277f},{.737f,.671f,.015f},oak,Finish::Wood);
        box(level,frame,{x,.69f,.29f},{.147f,.017f,.012f},rail,Finish::Brushed);
    }
    const int count = 4+(seed>>10)%5;
    for (int i=0; i<count; ++i) {
        const float h=.197f+.021f*((seed+i)%5);
        const Pose book = frame.at({-.87f+i*.049f,.826f+h*.5f,.03f});
        box(level,book,{},{.045f,h,.18f},covers[(seed+i)%5],Finish::Canvas);
        box(level,book,{0,0,.091f},{.041f,h-.018f,.004f},paper,Finish::Paper);
        constexpr const char *titles[] = {"C++","DESIGN","LINUX","DATA","UX"};
        level.fixed.mark(book.at({0,0,.094f},rz(PI*.5f)),{.14f,.023f},titles[i%5],ink,true);
    }
    for (float x : {.38f,.76f}) {
        const Pose pot = frame.at({x,.826f,0});
        level.fixed.loft(pot,{{0,.102f,.102f},{.18f,.13f,.13f},{.194f,.13f,.13f}},
                         paint,Finish::Ceramic,16,1);
        Parts leaves;
        foliage(leaves,{0,.188f,0},.52f,seed+(x>.5f ? 5 : 0));
        level.fixed.add(leaves,pot);
    }
}

void roster(Level &level, Pose frame, uint32_t seed) {
    constexpr const char *jobs[] = {"APPLI MOBILE","PORTAIL RH","CLOUD","EMBARQUE"};
    constexpr const char *memos[] = {"LA PROD ATTENDRA LUNDI","QUI A LE HDMI ?","PAS DE DAILY A MIDI","CA MARCHE EN LOCAL"};
    box(level,frame,{},{2.27f,1.16f,.06f},graphite,Finish::Gunmetal);
    box(level,frame,{0,0,.035f},{2.18f,1.07f,.022f},rgb(0xd0cec0),Finish::Enamel);
    auto &parts = level.fixed;
    parts.mark(frame.at({-.492f,.41f,.048f}),{.98f,.104f},jobs[seed%4],ink,true);
    parts.mark(frame.at({.533f,.412f,.048f}),{.858f,.067f},"SPRINT "+std::to_string(10+seed%30),ink,true);
    for (int i=0; i<6; ++i) {
        box(level,frame,{-.99f+i*.396f,-.076f,.047f},{.008f,.742f,.002f},rail,Finish::Ink);
        box(level,frame,{0,.294f-i*.148f,.047f},{1.98f,.008f,.002f},rail,Finish::Ink);
    }
    constexpr const char *days[] = {"LUN","MAR","MER","JEU","VEN"};
    constexpr const char *tasks[] = {"UX","DEMO","API","TESTS","REVUE","DOC","ATELIER"};
    for (int i=0; i<5; ++i) {
        const float x = -.792f+i*.396f;
        parts.mark(frame.at({x,.218f,.05f}),{.207f,.069f},days[i],ink,true);
        for (int j=0; j<3; ++j) {
            const uint32_t slot = (seed>>(3*i+j))%8;
            if (slot==7) continue;
            const Pose card = frame.at({x,.073f-j*.148f,.054f},rz(.015f*(int(slot)-3)));
            box(level,card,{},{.32f,.107f,.01f},slot%2 ? rgb(0xb5c4ba) : rgb(0xd9b570),Finish::Paper);
            parts.mark(card.at({0,0,.006f}),{.26f,.047f},tasks[slot],ink,true);
        }
    }
    const Pose slip = frame.at({.53f,-.395f,.068f},rz(-.078f));
    box(level,slip,{},{.96f,.189f,.008f},paper,Finish::Paper);
    parts.mark(slip.at({0,0,.006f}),{.875f,.068f},memos[seed%4],ink,true);
    box(level,slip.at({-.38f,.076f,.006f},rz(.27f)),{},{.164f,.067f,.004f},rgb(0xb39b6d),Finish::Tape);
}

void printer(Level &level, Pose frame, uint32_t seed) {
    level.wall(frame,{0,.327f,0},{1.68f,.654f,.595f},paint,Finish::Matte);
    box(level,frame,{0,.645f,0},{1.72f,.035f,.615f},oak,Finish::Wood);
    for (float x : {-.555f,0.f,.555f}) {
        box(level,frame,{x,.334f,.302f},{.535f,.557f,.024f},paint,Finish::Matte);
        box(level,frame,{x,.514f,.324f},{.176f,.018f,.029f},rail,Finish::Brushed);
    }
    const Pose machine = frame.at({seed&64 ? -.31f : .31f,.663f,0});
    level.wall(machine,{0,.18f,0},{.553f,.36f,.51f},paint,Finish::Plastic,.017f);
    box(level,machine,{0,.236f,.256f},{.468f,.112f,.014f},graphite,Finish::Rubber);
    box(level,machine,{0,.188f,.272f},{.303f,.011f,.052f},paper,Finish::Paper);
    box(level,machine,{0,.089f,.256f},{.488f,.115f,.015f},rgb(0xd9dfe1),Finish::Plastic);
    box(level,machine,{0,.122f,.267f},{.176f,.027f,.009f},rail,Finish::Plastic);
    box(level,machine,{0,.382f,0},{.544f,.045f,.505f},graphite,Finish::Plastic,.011f);
    box(level,machine,{0,.41f,0},{.538f,.021f,.486f},paint,Finish::Plastic);
    level.fixed.mark(machine.at({0,.327f,.257f}),{.31f,.026f},"A4 WIFI PRINTER",ink,true);
}

Entity sideboard(string key, Pose centre) {
    Entity cabinet = prop(std::move(key), centre, {1.63f,.82f,.48f},
                          Use::None, "Supply cabinet", 23.f);
    cabinet.model = "suite:cabinet";
    auto &parts = cabinet.parts;
    parts.box({0,-.013f,0}, {1.63f,.792f,.48f}, oak, Finish::Wood, .023f);
    for (float x : {-.41f,.41f}) {
        parts.box({x,-.015f,.243f}, {.768f,.693f,.021f}, dark, Finish::Metal, .019f);
        parts.box({x,.15f,.263f}, {.17f,.033f,.036f}, aluminum, Finish::Brushed, .011f);
    }
    return cabinet;
}

Entity visitorSofa(string key, Pose centre, unsigned variant) {
    const Color accent = accents[variant];
    Entity sofa = prop(std::move(key), centre, {1.96f,.876f,.85f}, Use::Seat, "Visitor sofa", 34.f);
    sofa.model = "suite:sofa:"+std::to_string(variant);
    auto &parts = sofa.parts;
    parts.box({0,-.232f,0}, {1.88f,.231f,.801f}, dark, Finish::Cloth, .041f);
    parts.box({0,.113f,-.303f}, {1.92f,.642f,.225f}, accent, Finish::Cloth, .067f);
    for (float x : {-.456f,.456f}) {
        parts.box({x,-.025f,.058f}, {.872f,.162f,.622f}, accent, Finish::Cloth, .056f);
    }
    for (float x : {-.912f,.912f}) {
        parts.box({x,.050f,.045f}, {.138f,.353f,.720f}, accent, Finish::Cloth, .048f);
        for (float z : {-.285f,.285f}) {
            parts.box({x*.88f,-.391f,z}, {.074f,.094f,.074f}, aluminum, Finish::Brushed, .005f);
        }
    }
    parts.box({-.577f,.211f,-.190f}, {.270f,.294f,.109f}, rgb(0xc38d56), Finish::Cloth, .058f, rz(.21f));
    return sofa;
}

Entity coffeeTable(string key, Pose centre) {
    Entity table = prop(std::move(key), centre, {1.07f,.472f,.612f},
                        Use::None, "Coffee table", 12.f);
    table.model = "suite:table";
    table.parts.box({0,.215f,0}, {1.07f,.042f,.612f}, oak, Finish::Wood, .021f);
    for (float x : {-.44f,.44f}) {
        for (float z : {-.225f,.225f}) {
            table.parts.box({x,-.024f,z}, {.055f,.424f,.055f}, rail, Finish::Metal, .005f);
        }
    }
    table.parts.box({-.23f,.245f,-.052f}, {.26f,.017f,.18f}, rgb(0x9d6a53), Finish::Paper, .004f, ry(.17f));
    return table;
}

constexpr Color cafeFabrics[] = {rgb(0x167d82),rgb(0xe96636)};

Entity cafeChair(string key, Pose centre, unsigned variant) {
    constexpr Color wood = rgb(0xe7c698), trim = rgb(0x41494a), rubber = rgb(0x282e2d);
    const Color fabric = cafeFabrics[variant];
    Entity chair = prop(std::move(key),centre,{.48f,.89f,.51f},Use::Seat,"Café chair",4);
    chair.model = "cafe:chair:"+std::to_string(variant);
    chair.parts.loft({},{{-.04f,.205f,.2f},{-.026f,.23f,.22f},{.029f,.228f,.22f},{.044f,.206f,.202f}},
                     fabric,Finish::Cloth,16,.39f);
    chair.parts.box({0,-.042f,0},{.406f,.025f,.391f},wood,Finish::Wood);
    chair.parts.box({0,.237f,-.19f},{.472f,.364f,.091f},fabric,Finish::Cloth,.039f,rx(-.112f));
    for (float arm : {-.203f,.203f})
        chair.parts.box({arm,.118f,-.045f},{.068f,.191f,.326f},fabric,Finish::Cloth,.025f);
    for (float leg : {-.175f, .175f}) {
        chair.parts.rod({leg, -.020f, -.174f}, {leg * 1.22f, -.411f, -.214f}, .020f, trim, Finish::Metal);
        chair.parts.rod({leg, -.020f, .174f}, {leg * 1.22f, -.411f, .214f}, .020f, trim, Finish::Metal);
        for (float z : {-.214f,.214f})
            chair.parts.cylinder({leg*1.22f,-.424f,z},.023f,.042f,rubber,Finish::Rubber,identity,8);
    }
    return chair;
}

bool parameter(string_view model, string_view prefix, uint32_t &value) {
    if (!model.starts_with(prefix)) return false;
    model.remove_prefix(prefix.size());
    if (model.empty() || (model.size()>1 && model.front()=='0')) return false;
    const char *end = model.data()+model.size();
    const auto result = std::from_chars(model.data(),end,value);
    return result.ec==std::errc{} && result.ptr==end;
}

} // namespace

Entity makeFurniture(string_view model, string key, Pose centre) {
    if (model.empty() || model.size()>128) return {};
    if (model=="suite:cabinet") return sideboard(std::move(key),centre);
    if (model=="suite:table") return coffeeTable(std::move(key),centre);
    uint32_t value;
    if (parameter(model,"suite:chair:",value) && value<std::size(fabrics))
        return chair(std::move(key),centre,value);
    if (parameter(model,"suite:sofa:",value) && value<std::size(accents))
        return visitorSofa(std::move(key),centre,value);
    if (parameter(model,"cafe:chair:",value) && value<std::size(cafeFabrics))
        return cafeChair(std::move(key),centre,value);
    for (PlantSize size : {deskPlant,frontPlant,rearPlant,cabinetPlant})
        if (parameter(model,size.prefix,value)) return planter(std::move(key),centre,value,size);
    Entity entity = makeProp(model,std::move(key),centre);
    if (entity.model.empty()) return {};
    return entity;
}

Pose posterPose(Pose entry,int index) {
    const float wall=index%2 ? 1.f : -1.f;
    // Each noticeboard occupies the right side of the employee's wall bay.
    const float z=(wall<0 ? -1.45f : -4.4f)-bankDepth*(index/2);
    return entry.at({wall*5.767f,1.85f,z},ry(-wall*PI*.5f));
}

void addOffice(Level &level, const Snapshot &snapshot, const Suite &suite) {
    const Person *lead = nullptr;
    vector<const Person *> staff;
    int banks = std::max(1, suite.banks);
    for (const auto &person : snapshot.people) {
        if (person.id == suite.id) {
            lead = &person;
            continue;
        }
        if (person.root != suite.id || person.archived || person.desk <= 0) continue;
        staff.push_back(&person);
        banks = std::max(banks, (person.desk-1)/8+1);
    }
    std::sort(staff.begin(), staff.end(), [](const Person *a, const Person *b) {
        return a->desk < b->desk || (a->desk == b->desk && a->id < b->id);
    });

    const uint32_t seed = stableHash(suite.id);
    const unsigned variant = seed%std::size(accents);
    const Color accent = accents[variant];
    const string key = "suite/"+keyPart(suite.id);
    const float depth = firstDepth+bankDepth*(banks-1);
    frontWall(level, suite, key, lead, accent);
    room(level, suite.entry, depth, accent);
    if (lead && lead->archived) return;

    addPlant(level, suite.entry, {-4.78f,0,-.49f}, key+"/front-plant", seed, frontPlant);
    addPlant(level, suite.entry, {4.72f,0,-depth+.66f}, key+"/rear-plant", seed+1, rearPlant);
    utilities(level,suite.entry,depth,seed);
    const float side = seed&4 ? -1.f : 1.f;
    library(level,suite.entry.at({-side*3.04f,0,-depth+.469f}),seed);
    roster(level,suite.entry.at({side*3.23f,1.76f,-depth+.25f},rz(.012f)),seed>>5);
    clockFace(level,suite.entry.at({0,2.951f,-depth+.22f}));
    printer(level,suite.entry.at({side*3.23f,0,-depth+.539f}),seed);
    const int first = stableHash(suite.address)%posterCount;
    notice(level,suite.entry.at({-5.767f,1.84f,-10.16f},ry(PI*.5f)),first);
    notice(level,suite.entry.at({5.767f,1.84f,-10.16f},ry(-PI*.5f)),(first+1)%4);
    for (int i=0;i<(banks>1 ? posterCount : 2);++i)
        poster(level,posterPose(suite.entry,i),(first+i)%posterCount);
    if (lead && lead->desk == 0) station(level, suite.entry.at({0,0,-8.25f}), *lead, key, accent);
    for (const auto *person : staff) {
        const int index = person->desk-1;
        const float side = index%2 == 0 ? -1.f : 1.f;
        const float z = -1.85f-2.15f*(index%8/2)-bankDepth*(index/8);
        station(level, suite.entry.at({side*3.15f,0,z},ry(-side*PI*.5f)), *person, key, accent);
    }
    if (staff.empty()) {
        const Pose lounge = suite.entry.at({-4.76f,0,-4.88f},ry(PI*.5f));
        level.add(visitorSofa(key+"/lounge/sofa", lounge.at({0,.438f,0}), variant));
        level.add(coffeeTable(key+"/lounge/table", lounge.at({0,.236f,1.23f})));
        level.add(sideboard(key+"/cabinet", suite.entry.at({5.22f,.41f,-4.90f},ry(-PI*.5f))));
        addPlant(level, suite.entry, {5.14f,0,-6.53f}, key+"/cabinet-plant", seed+2, cabinetPlant);
        roster(level,suite.entry.at({-5.718f,1.77f,-4.88f},ry(PI*.5f)),seed+1);
        pinboard(level, suite.entry.at({-.61f,0,-8.25f}), depth-8.25f-.24f, seed);
    }
}

} // namespace office
