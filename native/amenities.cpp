#include "scene.hpp"

namespace office {
namespace {

constexpr Color paper = rgb(0xfaf9f4);
constexpr Color plaster = rgb(0xf4f5f2);
constexpr Color grout = rgb(0xc5ccc9);
constexpr Color ink = rgb(0x282e2d);
constexpr Color trim = rgb(0x41494a);
constexpr Color steel = rgb(0xa6ada9);
constexpr Color ceramic = rgb(0xfafcfc);
constexpr Color oak = rgb(0xe7c698);
constexpr Color rust = rgb(0xe96636);
constexpr Color teal = rgb(0x167d82);
constexpr Color amber = rgb(0xffbf74);
constexpr float ceiling = 3.45f;
constexpr float rear = 21.82f;

void block(Level &level, V centre, V size, Color color, Finish finish, float bevel = 0) {
    level.wall({}, centre, size, color, finish, bevel);
}

void sign(Level &level, V centre, Vector2 size, string text, Color color = paper,
          bool bold = true, Q rotation = ry(PI)) {
    level.signs.push_back({{centre, rotation}, size, std::move(text), color, bold, 0, {}});
}

Entity fixture(string key, string label, Use use, Pose pose, V size) {
    Entity object;
    object.key = "amenities." + key;
    object.label = std::move(label);
    object.use = use;
    object.bounds = {pose, size};
    return object;
}

struct Room {
    float left, right, door, opening;
    const char *name;
    const char *number;
    Color stripe;
    Color flooring;
    Finish finish;
};

void shell(Level &level, const Room &room) {
    const float width = room.right - room.left;
    const float centre = (room.left + room.right) * .5f;
    const float leftJamb = room.door - room.opening * .5f;
    const float rightJamb = room.door + room.opening * .5f;
    const auto pier = [&](float left, float right) {
        const float span = right - left;
        block(level, {(left + right) * .5f, 1.22f, 12.10f}, {span, 2.44f, .20f}, plaster, Finish::Plaster);
        level.fixed.box({(left + right) * .5f, .09f, 11.996f}, {span, .18f, .015f}, trim, Finish::Metal);
        level.fixed.box({(left + right) * .5f, .99f, 11.99f}, {span, .07f, .022f}, room.stripe, Finish::Tile);
    };
    pier(room.left, leftJamb);
    pier(rightJamb, room.right);
    block(level, {centre, 2.945f, 12.10f}, {width, 1.01f, .20f}, plaster, Finish::Plaster);
    level.fixed.box({room.door, 2.82f, 11.963f}, {room.opening + .40f, .45f, .08f}, room.stripe, Finish::Metal, .035f);
    sign(level, {room.door, 2.885f, 11.919f}, {room.opening + .18f, .175f}, room.name);
    sign(level, {room.door, 2.70f, 11.919f}, {room.opening, .071f}, room.number, paper, false);
    for (float jamb : {leftJamb, rightJamb}) {
        level.fixed.box({jamb, 1.22f, 12.075f}, {.075f, 2.44f, .29f}, room.stripe, Finish::Metal, .012f);
    }
    level.fixed.box({room.door, 2.42f, 12.075f}, {room.opening, .072f, .29f}, room.stripe, Finish::Metal, .012f);

    block(level, {centre, -.12f, 17}, {width, .24f, 10}, room.flooring, room.finish);
    level.fixed.box({room.door, .002f, 12.13f}, {room.opening - .08f, .004f, .26f}, steel, Finish::Brushed);
    block(level, {centre, ceiling + .08f, 17}, {width, .16f, 10}, paper, Finish::Ceiling);
    block(level, {centre, ceiling * .5f, rear + .09f}, {width, ceiling, .18f}, plaster, Finish::Plaster);
}

void wallTrim(Level &level, float left, float right) {
    level.fixed.box({(left + right) * .5f, .09f, rear - .018f}, {right - left, .18f, .036f},
                    trim, Finish::Metal);
}

void troffer(Level &level, V position, Color color) {
    level.fixed.box(position, {1.38f, .13f, .46f}, trim, Finish::Metal, .025f);
    V diffuser = position;
    diffuser.y -= .061f;
    level.fixed.box(diffuser, {1.28f, .025f, .36f}, color, Finish::Light, .012f);
    level.lights.push_back({{position.x, position.y - .16f, position.z}, color, 5.4f, 1.08f});
}

int switchPlate(Level &level, const string &key, Pose pose) {
    auto plate = fixture(key, "Room lights", Use::Lights, pose, {.15f, .23f, .045f});
    plate.parts.box({}, {.15f, .23f, .035f}, paper, Finish::Plastic, .016f);
    plate.parts.box({0, 0, .023f}, {.072f, .115f, .036f}, trim, Finish::Plastic, .012f);
    plate.parts.box({0, .033f, .042f}, {.042f, .013f, .005f}, amber, Finish::Light);
    return level.add(std::move(plate));
}

void rearCabinet(Level &level, float x, float z, float width, Color color) {
    block(level, {x, .48f, z}, {width, .96f, .65f}, color, Finish::Metal, .025f);
    level.fixed.box({x, .97f, z}, {width - .015f, .075f, .72f}, oak, Finish::Wood, .025f);
    for (float side : {-.25f, .25f}) {
        const float door = x + width * side;
        level.fixed.box({door, .51f, z - .327f}, {width * .5f - .035f, .79f, .04f},
                        color, Finish::Metal, .022f);
        level.fixed.box({door, .72f, z - .357f}, {.20f, .024f, .028f}, steel, Finish::Brushed, .008f);
    }
}

void plant(Parts &p, V base, float size, Color pot) {
    p.loft({base},{{0,.15f*size,.15f*size},{.022f*size,.16f*size,.16f*size},
                  {.39f*size,.204f*size,.204f*size},{.41f*size,.20f*size,.20f*size}},
           pot,Finish::Ceramic,16,1);
    p.cylinder(base+up*(.41f*size),.183f*size,.008f*size,rgb(0x443b32),Finish::Matte);
    for (int i=0; i<13; ++i) {
        const float reach=.22f+.043f*(i%5), height=.93f-.099f*(i%6);
        const Pose leaf{base+up*(.41f*size),ry(i*2.4f)};
        const auto section = [&](float t,float width,float bend) {
            return Ring{height*t*size,width*size,.008f*size,0,bend*reach*size};
        };
        p.loft(leaf,{section(0,.006f,.06f),section(.42f,.011f,.25f),section(.62f,.063f,.37f),
                     section(.84f,.077f,.61f),section(1,.003f,1)},
               i%3==0 ? rgb(0x789f46) : i%2 ? rgb(0x387a51) : rgb(0x235f44),Finish::Matte,6,1);
    }
}

void art(Parts &p, Pose frame, Color background, Color accent, string title) {
    p.box(frame.pos,{.89f,1.22f,.054f},oak,Finish::Wood,0,frame.rot);
    p.box(frame.point({0,0,.028f}),{.842f,1.172f,.005f},background,Finish::Paper,0,frame.rot);
    p.cylinder(frame.point({-.096f,.133f,.032f}),.266f,.003f,accent,Finish::Ink,
               compose(frame.rot,rx(PI*.5f)),32);
    for (int i=0; i<6; ++i)
        p.box(frame.point({.117f,.154f-i*.058f,.035f}),{.44f,.024f,.003f},paper,Finish::Ink,0,
              compose(frame.rot,rz(.35f)));
    p.mark(frame.at({0,-.4f,.034f}),{.68f,.088f},title,paper);
}

void paperwork(Parts &p, Pose desk, string title) {
    for (int i = 0; i < 3; ++i) {
        const Pose page = desk.at({.024f*i,.002f+.004f*i,0}, ry(.19f*i));
        p.box(page.pos, {.213f,.004f,.30f}, i == 1 ? rgb(0xe4b697) : paper, Finish::Paper, 0, page.rot);
        if (i != 2) continue;
        p.mark(page.at({0,.003f,-.113f},rx(-PI*.5f)), {.19f,.021f}, title, ink, true);
        for (int row = 0; row < 6; ++row)
            p.box(page.point({0,.0025f,-.073f+.023f*row}), {.175f,.001f,.002f}, trim, Finish::Ink, 0, page.rot);
        p.mark(page.at({.037f,.003f,.099f},compose(rx(-PI*.5f),rz(.18f))), {.101f,.023f}, "APPROVED", teal);
    }
    p.rod(desk.point({-.095f,.018f,.14f}),desk.point({.045f,.018f,.064f}),.006f,ink,Finish::Bakelite);
}

void poster(Parts &parts, Pose wall, int design) {
    parts.box(wall.point({0,0,.018f}),{1.01f,1.19f,.036f},steel,Finish::Brushed,.005f,wall.rot);
    parts.box(wall.point({0,0,.037f}),{.97f,1.15f,.006f},paper,Finish::Paper,0,wall.rot);
    parts.marks.push_back({wall.at({0,0,.043f}),{.90f,1.08f},"",WHITE,false,0,0,
                           Imprint::Face::Notice,design});
}

void reception(Level &level) {
    auto &p = level.fixed;
    const Q left=ry(-PI*.5f), right=ry(PI*.5f);
    poster(p,{{-5.89f,1.73f,14.18f},left},0);
    p.box({-5.931f,1.67f,16.78f},{.08f,3.34f,3.26f},rgb(0x9d7955),Finish::Wood);
    for (int i=0; i<31; ++i)
        p.box({-5.99f,1.67f,15.21f+.105f*i},{.057f,3.34f,.074f},oak,Finish::Wood);
    p.companySign({{-6.062f,2.093f,16.78f},left},2.52f);
    p.box({-6.13f,2.72f,16.78f},{.48f,.058f,2.62f},paper,Finish::Enamel);
    p.box({-6.31f,2.685f,16.78f},{.083f,.022f,2.41f},ceramic,Finish::Light);
    level.lights.push_back({{-6.46f,2.48f,16.78f},rgb(0xffefd7),3.3f,1.16f});
    plant(p,{-6.34f,1.128f,16.014f},.47f,paper);
    paperwork(p,{{-6.56f,1.128f,17.386f},left},"WELCOME KIT");
    const Pose laptop{{-6.44f,1.13f,16.747f},left};
    p.box(laptop.point({0,.008f,0}),{.39f,.016f,.262f},steel,Finish::Brushed,.004f,left);
    p.box(laptop.point({0,.018f,-.044f}),{.351f,.005f,.124f},ink,Finish::Matte,0,left);
    for (int i=0; i<4; ++i)
        p.box(laptop.point({0,.021f,-.085f+i*.028f}),{.326f,.002f,.003f},steel,Finish::Brushed,0,left);
    p.box(laptop.point({0,.018f,.078f}),{.135f,.002f,.083f},trim,Finish::Matte,0,left);
    const Pose display=laptop.at({0,.135f,-.149f},rx(-.18f));
    p.box(display.pos,{.39f,.248f,.013f},ink,Finish::Matte,.004f,display.rot);
    p.box(display.point({0,0,.007f}),{.371f,.23f,.003f},teal,Finish::Light,0,display.rot);
    p.mark(display.at({0,.028f,.01f}),{.32f,.027f},"Forgot your badge?",paper);
    p.mark(display.at({0,-.021f,.01f}),{.33f,.019f},"Try your other jeans.",paper);
    for (int i=0; i<3; ++i) {
        const float z=18.82f+i*.82f;
        block(level,{-11.492f,.522f,z},{.61f,1.044f,.82f},oak,Finish::Wood);
        for (int row=0; row<2; ++row) {
            const float y=.297f+row*.486f;
            p.box({-11.174f,y,z},{.038f,.471f,.799f},(i+row)%3 ? paper : teal,Finish::Enamel);
            p.box({-11.148f,y+.106f,z-.29f},{.018f,.071f,.058f},trim,Finish::Matte);
            p.mark({{-11.152f,y,z},right},{.171f,.069f},"0"+std::to_string(i*2+row+1),
                   (i+row)%3 ? ink : paper,true);
        }
    }
    plant(p,{-11.49f,1.044f,19.01f},.84f,paper);
    plant(p,{-10.96f,1.008f,21.28f},.56f,paper);
    plant(p,{-6.46f,0,19.85f},1.38f,teal);
    level.solids.push_back({{{-6.46f,.28f,19.85f}},{.51f,.56f,.51f}});
    art(p,{{-11.785f,2.042f,19.965f},right},teal,rgb(0xff9556),"Team spirit");
    p.box({-8.8f,2.74f,21.45f},{5.62f,.095f,.67f},oak,Finish::Wood);
    for (float x : {-10.45f,-8.8f,-7.15f})
        p.box({x,2.682f,21.19f},{1.51f,.024f,.085f},ceramic,Finish::Light);
    level.lights.push_back({{-8.8f,2.54f,20.98f},rgb(0xffefd7),3.7f,1.1f});
}

void safetyBoard(Level &level) {
    auto &p=level.fixed;
    constexpr Color green=rgb(0x007549), yellow=rgb(0xffc312), black=rgb(0x101c21);
    const Pose face{{-11.65f,2.08f,16.61f},ry(PI*.5f)};
    auto plate=[&](float x,float y,float depth,float width,float height,float thickness,
                   Color color,Finish finish,float bevel) {
        p.box(face.point({x,y,depth}),{width,height,thickness},color,finish,bevel,face.rot);
    };
    plate(0,0,-.076f,2.82f,1.63f,.15f,black,Finish::Gunmetal,.07f);
    plate(0,0,-.006f,2.79f,1.60f,.078f,steel,Finish::Brushed,.038f);
    plate(0,0,.026f,2.73f,1.54f,.056f,paper,Finish::Enamel,.027f);
    plate(0,.535f,.054f,2.67f,.405f,.026f,green,Finish::Enamel,.012f);
    for (float x : {-1.09f,1.09f}) {
        plate(x,.535f,.070f,.28f,.096f,.012f,ceramic,Finish::Enamel,.004f);
        plate(x,.535f,.071f,.096f,.28f,.012f,ceramic,Finish::Enamel,.004f);
    }
    sign(level,face.point({0,.535f,.072f}),{1.83f,.22f},"DAYS WITHOUT INCIDENT",ceramic,true,face.rot);

    plate(0,-.076f,.068f,1.94f,.758f,.06f,trim,Finish::Brushed,.028f);
    plate(0,-.076f,.096f,1.87f,.703f,.038f,black,Finish::Rubber,.018f);
    for (float x : {-.912f,.912f})
        plate(x,-.076f,.134f,.055f,.70f,.085f,black,Finish::Gunmetal,.012f);
    for (float y : {-.40f,.248f})
        plate(0,y,.134f,1.84f,.055f,.085f,black,Finish::Gunmetal,.012f);
    level.screens.push_back({face.at({0,-.076f,.117f}),{1.78f,.60f},Display::Incident,{}});
    plate(0,.279f,.14f,1.99f,.036f,.23f,green,Finish::Enamel,.012f);
    plate(0,.257f,.216f,1.81f,.009f,.042f,ceramic,Finish::Light,.003f);
    level.lights.push_back({face.point({0,.32f,.38f}),rgb(0xfff5dc),1.45f,.68f});

    plate(0,-.602f,.054f,2.67f,.238f,.026f,yellow,Finish::Enamel,.012f);
    sign(level,face.point({0,-.602f,.071f}),{1.92f,.124f},"THE RESET BUTTON IS YOU.",black,true,face.rot);
    for (float side : {-1.f,1.f}) {
        for (int i=0;i<3;++i)
            p.box(face.point({side*(1.025f+i*.092f),-.602f,.069f}),{.048f,.226f,.006f},black,
                  Finish::Ink,0,compose(face.rot,rz(side*.45f)));
        for (float y : {-.385f,.237f}) {
            const float x=side*1.234f;
            p.rod(face.point({x,y,.054f}),face.point({x,y,.067f}),.045f,trim,Finish::Metal,20);
            p.rod(face.point({x,y,.067f}),face.point({x,y,.087f}),.033f,steel,Finish::Brushed,6);
            p.box(face.point({x,y,.087f}),{.046f,.008f,.003f},black,Finish::Metal,0,compose(face.rot,rz(side*.6f)));
        }
    }
}

void resources(Level &level) {
    reception(level);
    wallTrim(level, -11.9f, -5.9f);
    troffer(level, {-8.90f, 3.38f, 14.85f}, paper);
    troffer(level, {-8.90f, 3.38f, 19.40f}, paper);
    rearCabinet(level, -10.19f, 21.36f, 2.79f, paper);
    rearCabinet(level, -7.40f, 21.36f, 2.79f, paper);

    level.fixed.box({-8.8f, 1.86f, 21.69f}, {5.54f, 1.68f, .20f}, oak, Finish::Wood, .018f);
    level.fixed.box({-8.8f, 1.89f, 21.573f}, {5.37f, 1.49f, .06f}, teal, Finish::Metal, .024f);
    sign(level, {-8.8f, 2.49f, 21.53f}, {4.75f, .13f}, "Equipment loans");
    level.fixed.box({-8.8f, 1.37f, 21.46f}, {5.32f, .025f, .24f}, steel, Finish::Brushed, .01f);
    for (int index = 0; index < int(Tool::Count); ++index) {
        const Tool tool = Tool(index);
        const float x = -11.10f + .77f * float(index);
        constexpr float mountZ = 21.36f;
        const bool sideView = tool == Tool::Pistol || tool == Tool::Grab || tool == Tool::Door ||
                              tool == Tool::Baton;
        const Pose display{{}, ry(sideView ? PI * .5f : PI)};
        Parts model = makeTool(tool, false);
        V extent{};
        float bottom = 0;
        for (Piece &piece : model.pieces) {
            piece.pose = display * piece.pose;
            const V half = piece.size * .5f;
            const V u = rotate(piece.pose.rot, {half.x, 0, 0});
            const V v = rotate(piece.pose.rot, {0, half.y, 0});
            const V w = rotate(piece.pose.rot, {0, 0, half.z});
            const V p = piece.pose.pos;
            extent.x = std::max(extent.x, std::abs(p.x) + std::abs(u.x) + std::abs(v.x) + std::abs(w.x));
            extent.y = std::max(extent.y, p.y + std::abs(u.y) + std::abs(v.y) + std::abs(w.y));
            extent.z = std::max(extent.z, std::abs(p.z) + std::abs(u.z) + std::abs(v.z) + std::abs(w.z));
            bottom = std::min(bottom, p.y - std::abs(u.y) - std::abs(v.y) - std::abs(w.y));
        }
        for (auto &loft : model.lofts) {
            loft.pose = display * loft.pose;
            for (const Ring &ring : loft.rings) {
                for (float dx : {-ring.radiusX, ring.radiusX}) {
                    for (float dz : {-ring.radiusZ, ring.radiusZ}) {
                        const V p = loft.pose.at({ring.x,ring.y,ring.z},ry(ring.turn)).point({dx,0,dz});
                        extent.x = std::max(extent.x,std::abs(p.x));
                        extent.y = std::max(extent.y,p.y);
                        extent.z = std::max(extent.z,std::abs(p.z));
                        bottom = std::min(bottom,p.y);
                    }
                }
            }
        }
        level.fixed.box({x, 1.96f, 21.505f}, {.72f, .78f, .09f}, rgb(0xd5e6e5), Finish::Enamel, .013f);
        level.fixed.box({x, 1.783f, mountZ}, {.68f, .025f, .30f}, steel, Finish::Brushed, .009f);

        auto item = fixture("resources.tool." + std::to_string(index), toolName(tool), Use::Equipment,
                            {{x, 1.96f, mountZ}}, {.70f, .78f, .35f});
        item.value = index;
        const float scale = 1.0f / std::max({1.0f, extent.x / .32f, (extent.y - bottom) / .48f, extent.z / .145f});
        const V offset{0, -.164f - bottom * scale, 0};
        for (Piece &part : model.pieces) {
            part.pose.pos = part.pose.pos * scale + offset;
            part.size = part.size * scale;
            part.bevel *= scale;
        }
        for (auto &loft : model.lofts) {
            loft.pose.pos = loft.pose.pos * scale + offset;
            for (Ring &ring : loft.rings) {
                ring.x *= scale;
                ring.y *= scale;
                ring.z *= scale;
                ring.radiusX *= scale;
                ring.radiusZ *= scale;
            }
        }
        for (auto &mark : model.marks) {
            mark.pose = display * mark.pose;
            mark.pose.pos = mark.pose.pos * scale + offset;
            mark.size = Vector2Scale(mark.size, scale);
        }
        item.parts = std::move(model);
        // The hands slot also works as a return point when the tool has no display model.
        if (item.parts.pieces.empty() && item.parts.lofts.empty()) {
            item.parts.box({}, {.34f, .24f, .055f}, steel, Finish::Brushed, .02f);
            item.parts.rod({-.09f, -.04f, -.034f}, {.09f, -.04f, -.034f}, .018f, trim, Finish::Metal);
        }
        // Keep the readable button and its hit volume in the same entity.
        item.parts.box({0, -.30f, -.025f}, {.64f, .17f, .047f}, paper, Finish::Plastic, .015f);
        sign(level, {x, 1.66f, mountZ - .051f}, {.58f, .075f}, toolName(tool), ink);
        level.add(std::move(item));
    }

    safetyBoard(level);

    block(level, {-6.39f, .54f, 16.78f}, {.84f, 1.08f, 2.12f}, paper, Finish::Enamel, .012f);
    level.fixed.box({-6.39f, 1.10f, 16.78f}, {.91f, .055f, 2.19f}, oak, Finish::Wood, .025f);
    for (float z : {16.03f, 16.78f, 17.53f}) {
        level.fixed.box({-6.818f, .58f, z}, {.03f, .80f, .64f}, teal, Finish::Metal, .02f);
        level.fixed.box({-6.843f, .79f, z}, {.034f, .025f, .18f}, steel, Finish::Brushed, .008f);
    }
    level.fixed.box({-6.39f,.07f,16.78f},{.86f,.14f,2.13f},paper,Finish::Enamel);
    level.fixed.box({-11.79f, 1.39f, 14.21f}, {.05f,.33f,1.69f},paper,Finish::Enamel);
    sign(level, {-11.76f, 1.39f, 14.21f}, {1.51f, .108f},
         "NO LIVE DEMOS IN THE ATRIUM", ink, true, ry(PI * .5f));
}

void lift(Level &level) {
    constexpr float x = -4.3f;
    constexpr float z = 14.51f;
    block(level, {x, 1.72f, z + .24f}, {2.80f, 3.44f, .24f}, trim, Finish::Metal);
    level.fixed.box({x, 1.33f, z - .06f}, {2.78f, 2.66f, .16f}, rgb(0x555e61), Finish::Brushed, .03f);
    auto doors = fixture("lift.doors", "Call lift", Use::Lift, {{x, 1.17f, z - .16f}}, {1.78f, 2.30f, .18f});
    for (float side : {-.45f, .45f}) {
        doors.parts.box({side, 0, 0}, {.884f, 2.30f, .15f}, steel, Finish::Brushed, .028f);
        doors.parts.box({side, -.96f, -.078f}, {.85f, .21f, .015f}, trim, Finish::Metal, .009f);
        doors.parts.box({side, .12f, -.079f}, {.035f, 1.72f, .009f}, rgb(0xc9d2cc), Finish::Brushed);
    }
    doors.parts.companySign({{.45f,.40f,-.094f},ry(PI)},.65f);
    level.add(std::move(doors));

    auto call = fixture("lift.call", "Call lift", Use::Lift, {{x + 1.14f, 1.22f, z - .18f}}, {.17f, .36f, .11f});
    call.parts.box({}, {.17f, .36f, .08f}, trim, Finish::Metal, .022f);
    call.parts.cylinder({0, -.036f, -.044f}, .042f, .025f, amber, Finish::Light, rx(PI * .5f), 18);
    call.parts.box({0, .087f, -.045f}, {.055f, .030f, .01f}, steel, Finish::Brushed);
    level.add(std::move(call));

    constexpr Color gold = rgb(0xffce56);
    constexpr Color velvet = rgb(0x421537);
    const Q axis = rx(PI*.5f);
    Entity royal;
    royal.key = "lift.executive";
    royal.label = "Executive office";
    royal.use = Use::Executive;
    royal.value = 1;
    royal.bounds = {{{x-1.14f,1.45f,z-.20f}}, {.42f,.44f,.12f}};
    Parts &p = royal.parts;
    p.box({0,0,.038f},{.42f,.44f,.044f},gold,Finish::Brushed,.016f);
    p.box({0,0,.013f},{.393f,.413f,.012f},velvet,Finish::Enamel,.005f);
    p.mark({{0,.137f,.004f},ry(PI)},{.36f,.044f},royal.label,gold);
    p.cylinder({0,-.045f,0},.133f,.018f,gold,Finish::Brushed,axis,40);
    p.cylinder({0,-.045f,-.012f},.116f,.009f,ink,Finish::Rubber,axis,40);
    p.cylinder({0,-.045f,-.029f},.106f,.03f,gold,Finish::Metal,axis,40);
    p.cylinder({0,-.045f,-.045f},.087f,.006f,velvet,Finish::Enamel,axis,40);
    p.box({0,-.082f,-.051f},{.096f,.012f,.008f},gold,Finish::Brushed,.003f);
    for (float side : {-1.f,1.f}) {
        const V tip{side*.057f,-.019f,-.051f};
        const V foot{side*.041f,-.068f,-.051f};
        p.rod(tip,foot,.007f,gold,Finish::Brushed);
        p.rod(foot,{0,.006f,-.051f},.007f,gold,Finish::Brushed);
        p.ball(tip,{.019f,.019f,.015f},gold,Finish::Metal);
    }
    p.ball({0,.006f,-.051f},{.021f,.021f,.016f},gold,Finish::Metal);
    level.add(std::move(royal));

    level.fixed.box({x, 2.53f, z - .169f}, {.82f, .285f, .08f}, ink, Finish::Metal, .019f);
    const string number=(level.floor<9 ? "0" : "")+std::to_string(level.floor+1);
    sign(level, {x, 2.53f, z - .212f}, {.66f, .155f}, number, amber);
    level.fixed.box({x, .004f, 13.62f}, {1.95f, .008f, .77f}, teal, Finish::Rubber, .008f);
    sign(level, {x, .012f, 13.62f}, {1.09f, .088f}, "WAIT FOR CHIME", paper, false, rx(-PI * .5f));
    for (float line : {13.32f, 13.91f}) {
        level.fixed.box({x, .010f, line}, {1.86f, .004f, .028f}, amber, Finish::Rubber);
    }
    troffer(level, {x, 3.38f, 13.34f}, rgb(0xffdfae));
}

void cup(Parts &parts, V p, Color color) {
    parts.cylinder(p, .048f, .095f, color, Finish::Tile, identity, 16, 1.22f);
    parts.cylinder(p + V{0, .048f, 0}, .042f, .008f, rgb(0x503225), Finish::Matte, identity, 16);
    parts.rod(p + V{.043f, .028f, 0}, p + V{.075f, .022f, 0}, .011f, color, Finish::Tile);
    parts.rod(p + V{.075f, .022f, 0}, p + V{.068f, -.023f, 0}, .011f, color, Finish::Tile);
    parts.rod(p + V{.068f, -.023f, 0}, p + V{.042f, -.027f, 0}, .011f, color, Finish::Tile);
}

void coffee(Level &level) {
    auto machine = fixture("break.coffee", "Brew coffee", Use::Coffee, {{-.82f, 1.28f, 21.30f}},
                           {.77f, .52f, .50f});
    machine.parts.box({0, -.21f, 0}, {.77f, .11f, .50f}, trim, Finish::Metal, .033f);
    machine.parts.box({0, .025f, .173f}, {.77f, .43f, .15f}, teal, Finish::Metal, .028f);
    machine.parts.box({0, .19f, -.027f}, {.77f, .14f, .46f}, steel, Finish::Brushed, .012f);
    machine.parts.box({.255f,.004f,.003f},{.258f,.289f,.328f},ink,Finish::Enamel,.012f);
    machine.parts.box({.255f,.053f,-.163f},{.196f,.103f,.009f},teal,Finish::Light);
    machine.parts.mark({{.255f,.053f,-.17f},ry(PI)},{.171f,.032f},"Espresso",paper);
    for (int i=0; i<3; ++i)
        machine.parts.cylinder({.183f+i*.072f,-.058f,-.169f},.019f,.017f,steel,Finish::Chrome,rx(PI*.5f));
    machine.parts.cylinder({-.139f,.326f,-.094f},.123f,.13f,rgb(0x5c4232),Finish::Matte,identity,20,1.14f);
    machine.parts.cylinder({-.139f,.397f,-.094f},.143f,.019f,ink,Finish::Plastic,identity,20);
    machine.parts.box({-.14f, -.149f, -.108f}, {.40f, .025f, .22f}, steel, Finish::Brushed, .018f);
    for (int groove = -3; groove <= 3; ++groove) {
        machine.parts.box({-.14f + groove * .046f, -.134f, -.108f},
                          {.012f, .006f, .17f}, ink, Finish::Metal);
    }
    machine.parts.cylinder({-.14f, .086f, -.079f}, .038f, .066f, ink, Finish::Metal);
    machine.parts.box({-.14f, .10f, -.195f}, {.066f, .022f, .19f}, trim, Finish::Plastic, .007f);
    machine.parts.cylinder({.245f, .198f, -.256f}, .037f, .024f, amber, Finish::Light, rx(PI * .5f), 16);
    cup(machine.parts, {-.14f, -.085f, -.10f}, paper);
    sign(level, {-.95f, 1.49f, 21.035f}, {.31f, .052f}, "DEPT. ROAST", ink);
    level.add(std::move(machine));
    cup(level.fixed, {-1.50f, 1.058f, 21.24f}, rust);
    cup(level.fixed, {-1.67f, 1.058f, 21.17f}, ceramic);
}

void vending(Level &level) {
    constexpr float x = -2.02f;
    constexpr float z = 17.0f;
    auto machine = fixture("break.vending", "Choose a snack", Use::Vending, {{x, 1.04f, z}, ry(PI * .5f)},
                           {1.28f, 2.08f, .82f});
    auto &p = machine.parts;
    const auto frame = machine.bounds.pose;
    p.box({}, {1.28f, 2.08f, .82f}, teal, Finish::Metal, .067f);
    p.box({-.15f, .20f, .423f}, {.88f, 1.32f, .032f}, ink, Finish::Plastic, .022f);
    constexpr Color wrappers[] = {rust, rgb(0xdca655), rgb(0x7d8fbc), rgb(0xb4949a)};
    for (int shelf = 0; shelf < 3; ++shelf) {
        float y = .63f - .41f * shelf;
        p.box({-.15f, y - .12f, .455f}, {.82f, .035f, .09f}, steel, Finish::Brushed);
        for (int slot = 0; slot < 4; ++slot) {
            p.box({-.44f + slot * .19f, y, .449f}, {.134f, .202f, .060f},
                  wrappers[(slot + shelf) % 4], Finish::Paper, .018f);
            p.box({-.44f + slot * .19f, y + .021f, .481f}, {.103f, .034f, .008f}, paper, Finish::Paper);
        }
    }
    p.box({.388f, .42f, .434f}, {.237f, .24f, .054f}, trim, Finish::Plastic, .019f);
    level.screens.push_back({frame.at({.388f, .42f, .464f}), {.19f, .16f}, Display::Vending, {}});
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            p.box({.334f + column * .058f, .21f - row * .066f, .448f},
                  {.036f, .038f, .022f}, steel, Finish::Plastic, .005f);
        }
    }
    p.box({-.11f, -.72f, .435f}, {.73f, .245f, .054f}, ink, Finish::Plastic, .018f);
    p.box({-.11f, -.79f, .470f}, {.66f, .044f, .017f}, steel, Finish::Brushed, .006f);
    sign(level, frame.point({0, .936f, .441f}), {1.10f, .108f}, "PETTY CASH & CARRY", paper, true, frame.rot);
    constexpr const char *snacks[] = {"ALIBI WAFERS", "AUDIT NUTS", "DEADLINE CRUNCH"};
    for (int shelf = 0; shelf < 3; ++shelf) {
        sign(level, frame.point({-.15f, .45f - shelf * .41f, .503f}), {.77f, .057f},
             snacks[shelf], paper, true, frame.rot);
        p.box({-.15f, .45f - shelf * .41f, .487f}, {.80f, .098f, .025f}, ink, Finish::Plastic);
    }
    level.add(std::move(machine));
}

void copyAndRadio(Level &level) {
    auto copier = fixture("break.copier", "Copy a page", Use::Copier, {{3.25f, .56f, 20.79f}},
                          {1.00f, 1.12f, .78f});
    copier.parts.box({0, -.19f, .05f}, {.88f, .74f, .68f}, ceramic, Finish::Plastic, .041f);
    copier.parts.box({0, .145f, -.083f}, {.84f, .20f, .50f}, trim, Finish::Plastic, .018f);
    copier.parts.box({0, .328f, 0}, {.99f, .16f, .77f}, steel, Finish::Plastic, .033f);
    copier.parts.box({-.13f, .451f, .033f}, {.66f, .095f, .54f}, ceramic, Finish::Plastic, .020f);
    copier.parts.box({.37f, .423f, -.218f}, {.20f, .068f, .22f}, trim, Finish::Plastic, .010f);
    copier.parts.cylinder({.37f, .461f, -.235f}, .027f, .012f, amber, Finish::Light);
    for (float y : {-.32f, -.11f}) {
        copier.parts.box({0, y, -.295f}, {.80f, .176f, .045f}, paper, Finish::Plastic, .012f);
        copier.parts.box({0, y + .025f, -.324f}, {.25f, .025f, .022f}, trim, Finish::Plastic, .007f);
    }
    copier.parts.box({-.065f, .095f, -.255f}, {.52f, .011f, .271f}, WHITE, Finish::Paper);
    level.add(std::move(copier));

    auto radio = fixture("break.radio", "Toggle radio", Use::Radio, {{1.33f, 1.17f, 21.29f}},
                         {.63f, .31f, .28f});
    radio.parts.box({}, {.63f, .31f, .28f}, oak, Finish::Wood, .038f);
    radio.parts.box({0, 0, -.147f}, {.56f, .25f, .023f}, trim, Finish::Plastic, .022f);
    for (int vent = -3; vent <= 3; ++vent) {
        radio.parts.box({-.109f, .024f * vent, -.163f}, {.212f, .011f, .013f}, steel, Finish::Metal);
    }
    radio.parts.cylinder({.194f, -.025f, -.162f}, .043f, .026f, steel, Finish::Brushed, rx(PI * .5f), 16);
    radio.parts.box({.149f, .070f, -.163f}, {.15f, .032f, .014f}, amber, Finish::Light, .004f);
    radio.parts.rod({.226f, .125f, .07f}, {.294f, .55f, .11f}, .008f, steel, Finish::Brushed);
    level.add(std::move(radio));
}

void servery(Level &level, int lights) {
    auto &p = level.fixed;
    p.box({-.14f,1.39f,21.79f},{4.57f,.76f,.044f},rgb(0xe3ebe8),Finish::Tile);
    p.box({-.15f,1.756f,21.56f},{4.58f,.058f,.48f},oak,Finish::Wood);
    p.box({-.15f,1.709f,21.37f},{4.4f,.038f,.049f},amber,Finish::Light);
    level.lights.push_back({{-.16f,1.61f,21.19f},rgb(0xff9f40),2.1f,.8f,lights});
    for (float x : {-2.25f,.76f,2.f})
        p.rod({x,1.45f,21.77f},{x,1.73f,21.37f},.018f,trim,Finish::Metal);
    constexpr const char *names[]={"TEA","DECAF","SUGAR","SALT"};
    for (int i=0; i<4; ++i) {
        const float x=-.17f+i*.21f;
        p.cylinder({x,1.14f,21.51f},.087f,.255f,i%2 ? paper : rust,Finish::Enamel,identity,16);
        p.cylinder({x,1.278f,21.51f},.092f,.028f,ink,Finish::Bakelite,identity,16);
        p.mark({{x,1.147f,21.419f},ry(PI)},{.121f,.033f},names[i],i%2 ? ink : paper,true);
    }
    for (int i=0; i<3; ++i) {
        const float x=-1.87f+.29f*i;
        p.loft({{x,1.785f,21.54f}},{{0,.104f,.069f},{.08f,.123f,.091f},{.245f,.108f,.072f},{.31f,.113f,.01f}},
               i==1 ? rust : rgb(0xb8834b),Finish::Paper,12,.43f);
        p.mark({{x,1.919f,21.447f},ry(PI)},{.182f,.039f},"ROAST 04",paper);
    }
    for (int i=0; i<7; ++i)
        p.cylinder({-2.077f,1.019f+i*.019f,21.32f},.131f,.022f,ceramic,Finish::Ceramic,identity,16,1.17f);
    for (float x : {.85f,1.12f,1.39f,1.66f,1.93f}) {
        p.cylinder({x,1.835f,21.43f},.057f,.10f,paper,Finish::Ceramic,identity,12,.77f);
        p.rod({x+.048f,1.799f,21.43f},{x+.08f,1.82f,21.43f},.01f,paper,Finish::Ceramic);
        p.rod({x+.08f,1.82f,21.43f},{x+.044f,1.858f,21.43f},.01f,paper,Finish::Ceramic);
    }
    plant(p,{1.882f,1.008f,21.268f},.47f,paper);
    poster(p,{{3.18f,1.83f,rear},ry(PI)},1);
    poster(p,{{-2.71f,1.73f,19.93f},ry(PI*.5f)},2);

    // Keep the banquette clear of the copier tray and the movable chairs.
    block(level,{3.57f,.185f,16.53f},{.6f,.37f,3.8f},oak,Finish::Wood);
    block(level,{3.79f,.786f,16.53f},{.16f,.84f,3.8f},teal,Finish::Cloth);
    for (int i=0; i<4; ++i) {
        const float z=15.116f+i*.939f;
        const Color fabric=i%2 ? rgb(0x149a9a) : teal;
        p.box({3.536f,.423f,z},{.57f,.149f,.927f},fabric,Finish::Cloth,.038f);
        p.box({3.677f,.833f,z},{.164f,.751f,.927f},fabric,Finish::Cloth,.043f,rz(-.104f));
        if (i==0 || i==3)
            p.box({3.444f,.68f,z},{.155f,.392f,.394f},i ? rust : rgb(0xf4b642),
                  Finish::Canvas,.056f,compose(rz(-.28f),rx(.19f)));
    }
    for (float z : {14.68f,18.38f})
        p.box({3.52f,.54f,z},{.61f,.41f,.112f},teal,Finish::Cloth,.027f);
    block(level,{2.977f,.742f,15.78f},{.773f,.063f,1.18f},oak,Finish::Wood,.012f);
    p.cylinder({2.977f,.37f,15.78f},.056f,.74f,steel,Finish::Chrome);
    p.cylinder({2.977f,.025f,15.78f},.288f,.05f,trim,Finish::Gunmetal);
    plant(p,{2.981f,.774f,15.608f},.297f,paper);
    cup(p,{3.095f,.822f,16.079f},teal);
    art(p,{{3.862f,2.042f,15.43f},ry(-PI*.5f)},rust,rgb(0xf7b633),"Pause");
    art(p,{{3.862f,2.042f,16.53f},ry(-PI*.5f)},rgb(0x35668c),teal,"Play");
    art(p,{{3.862f,2.042f,17.63f},ry(-PI*.5f)},teal,rust,"Repeat");
    plant(p,{3.37f,0,19.24f},1.295f,paper);
    level.solids.push_back({{{3.37f,.26f,19.24f}},{.49f,.52f,.49f}});
}

void tableFootball(Level &level) {
    auto &p=level.fixed;
    constexpr float x=-1.737f,z=14.32f;
    level.solids.push_back({{{x,.486f,z}},{1.25f,.972f,1.48f}});
    p.box({x,.731f,z},{.783f,.184f,1.46f},oak,Finish::Wood,.012f);
    p.box({x,.826f,z},{.706f,.012f,1.377f},teal,Finish::Matte);
    p.box({x,.834f,z},{.703f,.003f,.012f},paper,Finish::Ink);
    for (float side : {-1.f,1.f}) {
        p.box({x+.374f*side,.866f,z},{.047f,.217f,1.46f},oak,Finish::Wood);
        p.box({x,.878f,z+.705f*side},{.712f,.19f,.05f},oak,Finish::Wood);
        p.box({x,.882f,z+.678f*side},{.253f,.096f,.007f},ink,Finish::Matte);
        for (float end : {-1.f,1.f})
            p.box({x+.306f*side,.34f,z+.552f*end},{.078f,.698f,.095f},trim,Finish::Enamel,0,rx(-end*.116f));
        p.rod({x-.217f,.993f,z+side*.702f},{x+.217f,.993f,z+side*.702f},.007f,steel,Finish::Chrome);
        for (int i=0; i<5; ++i)
            p.cylinder({x-.166f+.038f*i,.993f,z+side*.702f},.022f,.032f,side>0 ? rust : teal,Finish::Plastic,rz(PI*.5f),8);
        for (float end : {-1.f,1.f})
            p.box({x+.215f*end,.981f,z+.702f*side},{.018f,.04f,.023f},trim,Finish::Enamel);
    }
    for (int i=0; i<8; ++i) {
        const float row=z-.566f+.162f*i;
        const float side=i==0 || i==1 || i==3 || i==5 ? 1.f : -1.f;
        p.rod({x-.49f,.907f,row},{x+.49f,.907f,row},.012f,steel,Finish::Chrome);
        p.cylinder({x+.549f*side,.907f,row},.023f,.157f,ink,Finish::Rubber,rz(PI*.5f),8);
        const int count=i==0 || i==7 ? 1 : i==1 || i==6 ? 2 : i==3 || i==4 ? 5 : 3;
        for (int j=0; j<count; ++j) {
            const float dx=.64f*((j+.5f)/count-.5f);
            p.box({x+dx,.89f,row},{.037f,.105f,.034f},side>0 ? rust : paper,Finish::Enamel);
            p.cylinder({x+dx,.96f,row},.017f,.036f,trim,Finish::Plastic,identity,8);
        }
    }
    p.ball({x+.13f,.851f,z},{.038f,.038f,.038f},paper,Finish::Plastic,identity,8);
    p.mark({{x+.4f,.758f,z},ry(PI*.5f)},{.948f,.076f},"Sprint planning",ink);
}

void cafe(Level &level) {
    level.fixed.cylinder({1.47f, .365f, 17.85f}, .22f, .67f, trim, Finish::Metal, identity, 20);
    level.fixed.cylinder({1.47f, .047f, 17.85f}, .43f, .075f, trim, Finish::Metal, identity, 24);
    level.fixed.cylinder({1.47f, .738f, 17.85f}, .79f, .11f, oak, Finish::Wood, identity, 32);
    // Fit the collision to the centre of the round top to leave room around its corners.
    level.solids.push_back({{{1.47f, .738f, 17.85f}}, {1.12f, .11f, 1.12f}});
    level.solids.push_back({{{1.47f, .365f, 17.85f}}, {.45f, .67f, .45f}});
    cup(level.fixed, {1.30f, .842f, 17.59f}, rust);
    auto &p = level.fixed;
    paperwork(p,{{1.82f,.793f,17.92f},ry(.25f)},"MINUTES");
    p.cylinder({1.18f,.808f,18.066f},.156f,.029f,paper,Finish::Ceramic,identity,20,1.19f);
    for (int i=0; i<4; ++i)
        p.box({1.18f,.836f+.02f*i,18.066f},{.178f,.021f,.152f},
              i==1 ? rgb(0x6f8027) : i==2 ? rgb(0xd0795d) : rgb(0xe4b366),Finish::Matte,.005f,ry(.1f*i));
    p.box({1.53f,.869f,18.25f},{.191f,.152f,.095f},steel,Finish::Chrome,.007f);
    p.box({1.53f,.869f,18.197f},{.129f,.068f,.012f},ink,Finish::Matte);
    p.box({1.53f,.865f,18.176f},{.114f,.016f,.081f},paper,Finish::Paper,0,rx(-.4f));

    for (int side : {-1, 1}) {
        for (int index : {-1, 1}) {
            const Pose pose{{1.47f + .89f * side, .445f, 17.85f + .82f * index},
                            ry(std::atan2(float(-side), float(-index)))};
            auto chair = fixture("break.chair." + std::to_string(side) + "." + std::to_string(index),
                                 "Café chair", Use::Seat, pose, {.48f, .89f, .51f});
            chair.mass = 4;
            chair.parts.loft({},{{-.04f,.205f,.2f},{-.026f,.23f,.22f},{.029f,.228f,.22f},{.044f,.206f,.202f}},
                             side==index ? teal : rust,Finish::Cloth,16,.39f);
            chair.parts.box({0,-.042f,0},{.406f,.025f,.391f},oak,Finish::Wood);
            const Color fabric=side==index ? teal : rust;
            chair.parts.box({0,.237f,-.19f},{.472f,.364f,.091f},fabric,Finish::Cloth,.039f,rx(-.112f));
            for (float arm : {-.203f,.203f})
                chair.parts.box({arm,.118f,-.045f},{.068f,.191f,.326f},fabric,Finish::Cloth,.025f);
            for (float leg : {-.175f, .175f}) {
                chair.parts.rod({leg, -.020f, -.174f}, {leg * 1.22f, -.411f, -.214f}, .020f, trim, Finish::Metal);
                chair.parts.rod({leg, -.020f, .174f}, {leg * 1.22f, -.411f, .214f}, .020f, trim, Finish::Metal);
                for (float z : {-.214f,.214f})
                    chair.parts.cylinder({leg*1.22f,-.424f,z},.023f,.042f,ink,Finish::Rubber,identity,8);
            }
            level.add(std::move(chair));
        }
    }
}

void breakRoom(Level &level) {
    wallTrim(level, -2.70f, 3.90f);
    rearCabinet(level, -1.02f, 21.39f, 2.84f, teal);
    rearCabinet(level, 1.26f, 21.39f, 1.66f, teal);
    const int lights = switchPlate(level, "break.lights", {{1.86f, 1.22f, 12.226f}});
    servery(level,lights);
    tableFootball(level);
    troffer(level, {.55f, 3.38f, 14.45f}, rgb(0xfff6e8));
    troffer(level, {-1.23f, 3.38f, 20.70f}, rgb(0xfff3dd));
    level.lights.back().owner = lights;
    for (float x : {.55f, 2.40f}) {
        level.fixed.rod({x, 3.44f, 17.84f}, {x, 2.58f, 17.84f}, .014f, trim, Finish::Metal);
        level.fixed.cylinder({x,3.41f,17.84f},.094f,.08f,ink,Finish::Bakelite);
        level.fixed.cylinder({x,2.68f,17.84f},.069f,.16f,trim,Finish::Gunmetal);
        level.fixed.loft({{x,2.34f,17.84f}},{{0,.319f,.319f},{.016f,.323f,.323f},{.032f,.30f,.30f},
                         {.224f,.167f,.167f},{.279f,.143f,.143f},{.30f,.076f,.076f}},
                         rgb(0xf16a1d),Finish::Enamel,24,1);
        level.fixed.cylinder({x,2.337f,17.84f},.289f,.012f,rgb(0xffb449),Finish::Light,identity,24);
        level.lights.push_back({{x,2.24f,17.84f},rgb(0xffa04b),4.3f,1.53f,lights,Source::Task,{0,-1,0}});
    }
    level.fixed.box({-.40f, 2.53f, 21.776f}, {3.58f, .824f, .077f}, teal, Finish::Enamel, .012f);
    sign(level, {-.40f, 2.655f, 21.731f}, {3.31f, .23f}, "The Decision Café");
    sign(level, {-.40f, 2.345f, 21.731f}, {3.20f, .11f}, "No minutes will be taken.", paper, false);
    coffee(level);
    vending(level);
    copyAndRadio(level);
    cafe(level);
}

void stallDoor(Level &level, int stall, float centre, float z) {
    constexpr float width = .91f;
    auto door = fixture("wash.stall." + std::to_string(stall), "Stall door", Use::Door,
                        {{centre, 1.167f, z}}, {width, 1.98f, .075f});
    door.parts.box({}, {width, 1.98f, .063f}, teal, Finish::Metal, .026f);
    door.parts.box({0, 0, -.034f}, {.881f, 1.945f, .020f}, rgb(0xb4dbd6), Finish::Enamel, .009f);
    for (float y : {-.67f, .67f}) {
        door.parts.cylinder({-.439f, y, -.041f}, .027f, .19f, steel, Finish::Brushed);
    }
    door.parts.box({.328f, -.076f, -.046f}, {.115f, .23f, .032f}, trim, Finish::Metal, .012f);
    door.parts.rod({.344f, -.064f, -.081f}, {.220f, -.064f, -.081f}, .022f, steel, Finish::Brushed);
    door.parts.box({.328f, .006f, -.067f}, {.039f, .018f, .018f}, rgb(0xa8c58e), Finish::Plastic, .004f);
    auto &p = door.parts;
    p.box({.33f,-.076f,.046f},{.16f,.093f,.032f},steel,Finish::Brushed);
    p.rod({.26f,-.076f,.076f},{.421f,-.076f,.076f},.014f,trim,Finish::Gunmetal);
    p.rod({.28f,-.076f,.076f},{.28f,-.076f,.115f},.013f,steel,Finish::Chrome);
    p.box({-.22f,.643f,.043f},{.064f,.122f,.023f},steel,Finish::Brushed);
    p.rod({-.22f,.617f,.05f},{-.22f,.618f,.117f},.012f,steel,Finish::Chrome);
    p.rod({-.22f,.616f,.117f},{-.22f,.667f,.129f},.012f,steel,Finish::Chrome);
    for (float y : {-.67f,.67f}) {
        p.box({-.39f,y,-.054f},{.109f,.103f,.014f},steel,Finish::Brushed);
        for (float dy : {-.028f,.028f})
            p.cylinder({-.361f,y+dy,-.063f},.009f,.009f,ink,Finish::Gunmetal,rx(PI*.5f),6);
    }
    p.box({0,-.846f,-.049f},{.771f,.131f,.011f},steel,Finish::Brushed);
    p.mark({{0,.268f,.034f}},{.51f,.044f},"Remember your coat.",paper,true);
    level.add(std::move(door));
}

void ellipseRing(Parts &parts, V centre, float width, float depth, float thickness, Color color) {
    constexpr int segments = 22;
    for (int index = 0; index < segments; ++index) {
        const float first = float(index) * 2 * PI / segments;
        const float next = float(index + 1) * 2 * PI / segments;
        const V a = centre + V{width * std::cos(first), 0, depth * std::sin(first)};
        const V b = centre + V{width * std::cos(next), 0, depth * std::sin(next)};
        const V overlap = Vector3Normalize(b-a) * (.24f*thickness);
        parts.rod(a-overlap, b+overlap, thickness, color, Finish::Ceramic, 10);
    }
}

void toilet(Level &level, int stall, float x) {
    constexpr float z = 21.29f;
    auto toilet = fixture("wash.toilet." + std::to_string(stall), "Flush toilet", Use::Toilet,
                          {{x, .47f, z}}, {.56f, .94f, .91f});
    auto &p = toilet.parts;
    p.loft({},{{-.468f,.154f,.224f,0,-.055f},{-.445f,.159f,.23f,0,-.055f},
               {-.403f,.128f,.194f,0,-.037f},{-.29f,.112f,.16f,0,-.041f},
               {-.242f,.147f,.192f,0,-.105f},{-.178f,.203f,.241f,0,-.154f},
               {-.102f,.226f,.263f,0,-.166f},{-.087f,.222f,.26f,0,-.166f}},
               ceramic,Finish::Ceramic,24,.84f);
    p.cylinder({0,-.086f,-.166f},.163f,.006f,rgb(0x758986),Finish::Ceramic,identity,24);
    p.cylinder({0,-.081f,-.166f},.126f,.005f,rgb(0x75afaa),Finish::Water,identity,24);
    ellipseRing(p,{0,-.094f,-.166f},.177f,.216f,.049f,ceramic);
    ellipseRing(p,{0,-.027f,-.166f},.185f,.229f,.029f,paper);
    p.box({0,-.123f,.184f},{.346f,.121f,.352f},ceramic,Finish::Ceramic,.018f);
    p.box({0,-.062f,.241f},{.438f,.06f,.263f},ceramic,Finish::Ceramic,.012f);
    for (float side : {-1.f,1.f}) {
        p.cylinder({side*.087f,-.054f,.106f},.021f,.081f,steel,Finish::Chrome);
        p.rod({side*.087f,-.021f,.106f},{side*.078f,-.021f,.042f},.016f,steel,Finish::Chrome);
        p.cylinder({side*.136f,-.431f,-.082f},.014f,.025f,steel,Finish::Brushed,identity,6);
    }
    p.loft({{0,0,.278f}},{{-.034f,.208f,.111f},{-.009f,.24f,.13f},{.307f,.262f,.141f},
               {.355f,.259f,.139f}},ceramic,Finish::Ceramic,20,.32f);
    p.box({0,.359f,.278f},{.51f,.009f,.269f},trim,Finish::Rubber);
    p.loft({{0,0,.278f}},{{.362f,.265f,.144f},{.369f,.276f,.151f},{.402f,.276f,.151f},
                          {.413f,.262f,.139f},{.417f,.224f,.103f}},ceramic,Finish::Ceramic,20,.32f);
    p.cylinder({.105f,.418f,.225f},.042f,.012f,trim,Finish::Gunmetal,identity,20);
    p.cylinder({.105f,.427f,.225f},.036f,.009f,steel,Finish::Chrome,identity,20);
    p.cylinder({.092f,.434f,.225f},.016f,.007f,trim,Finish::Brushed);
    p.mark({{0,.241f,.134f},ry(PI)},{.153f,.024f},"CIVIC 6L",teal,true);
    p.rod({0,-.342f,.054f},{0,-.342f,.499f},.068f,paper,Finish::Enamel,12);
    p.cylinder({0,-.342f,.46f},.104f,.044f,steel,Finish::Chrome,rx(PI*.5f));
    p.rod({-.187f,.02f,.30f},{-.187f,-.239f,.30f},.014f,steel,Finish::Chrome);
    p.rod({-.187f,-.239f,.30f},{-.39f,-.239f,.30f},.014f,steel,Finish::Chrome);
    p.rod({-.39f,-.239f,.48f},{-.39f,-.239f,.252f},.023f,steel,Finish::Brushed);
    p.cylinder({-.39f,-.239f,.25f},.052f,.023f,rust,Finish::Enamel,rx(PI*.5f),8);
    p.cylinder({-.39f,-.239f,.233f},.012f,.02f,steel,Finish::Chrome,rx(PI*.5f),6);
    level.add(std::move(toilet));

    auto &wall = level.fixed;
    const V roll{x+.77f,.721f,20.79f};
    wall.box(roll+V{.129f,0,0},{.028f,.18f,.255f},steel,Finish::Brushed,.006f);
    for (float side : {-1.f,1.f}) {
        wall.box(roll+V{.046f,0,.095f*side},{.169f,.049f,.018f},steel,Finish::Chrome);
        wall.cylinder(roll+V{.11f,.058f,.093f*side},.009f,.018f,ink,Finish::Gunmetal,rz(PI*.5f),6);
    }
    const float radius=stall==1 ? .042f : .087f;
    wall.cylinder(roll,radius,.14f,paper,Finish::Paper,rx(PI*.5f),20);
    wall.cylinder(roll,.025f,.146f,oak,Finish::Paper,rx(PI*.5f));
    wall.cylinder(roll,.014f,.208f,trim,Finish::Bakelite,rx(PI*.5f));
    wall.box(roll+V{-radius,-.09f,0},{.003f,.18f,.139f},paper,Finish::Paper);
    wall.box(roll+V{.022f,.11f,0},{.208f,.018f,.214f},steel,Finish::Brushed,0,rz(.13f));
    wall.box({x-.616f,1.043f,21.64f},{.405f,.029f,.27f},steel,Finish::Brushed);
    for (int i=0; i<(stall==1 ? 1 : 2); ++i) {
        const V spare{x-.71f+i*.189f,1.128f,21.64f};
        wall.cylinder(spare,.084f,.14f,paper,Finish::Paper,identity,16);
        wall.cylinder(spare+up*.07f,.023f,.002f,oak,Finish::Paper);
        wall.cylinder(spare+up*.072f,.02f,.003f,ink,Finish::Matte);
    }
    constexpr const char *notes[]={"NO FILING","PAPER ONLY","QUICK MEETING"};
    constexpr const char *lines[]={"Shred forms upstairs.","Even if marked urgent.","No standing agenda."};
    wall.box({x,1.392f,21.758f},{.638f,.302f,.015f},paper,Finish::Enamel);
    wall.mark({{x,1.445f,21.75f},ry(PI)},{.563f,.067f},notes[stall],ink);
    wall.mark({{x,1.331f,21.75f},ry(PI)},{.571f,.041f},lines[stall],ink,true);
}

void basin(Level &level, int index, float z) {
    auto sink = fixture("wash.sink." + std::to_string(index), "Run tap", Use::Sink,
                        {{4.47f, .83f, z}, ry(PI * .5f)}, {.83f, .54f, .65f});
    auto &p = sink.parts;
    p.box({0,-.046f,-.21f},{.78f,.16f,.184f},ceramic,Finish::Ceramic,.017f);
    p.loft({{0,0,.036f}},{{-.229f,.083f,.073f},{-.201f,.157f,.123f},{-.117f,.295f,.208f},
                           {-.058f,.352f,.254f},{.008f,.351f,.254f}},
                           ceramic,Finish::Ceramic,20,.71f);
    ellipseRing(p,{0,.006f,.04f},.303f,.212f,.042f,ceramic);
    p.cylinder({0,.012f,.066f},.032f,.009f,steel,Finish::Chrome,identity,16);
    for (int i=-2; i<=2; ++i)
        p.box({i*.009f,.017f,.066f},{.004f,.002f,.044f},ink,Finish::Gunmetal);
    p.loft({{0,0,-.197f}},{{.031f,.048f,.048f},{.047f,.048f,.048f},{.057f,.031f,.031f},
                           {.152f,.029f,.029f},{.177f,.039f,.039f},{.21f,.038f,.038f}},
                           steel,Finish::Chrome,16,1);
    p.loft({{0,.186f,-.196f},rx(PI*.5f)},{{0,.033f,.027f},{.046f,.031f,.023f},
                {.171f,.023f,.016f,0,.013f},{.191f,.021f,.019f,0,.016f}},
                steel,Finish::Chrome,12,.48f);
    p.cylinder({0,.146f,-.026f},.02f,.031f,trim,Finish::Gunmetal);
    p.cylinder({0,.146f,-.026f},.021f,.021f,steel,Finish::Chrome);
    for (float side : {-1.f,1.f}) {
        const float x=.156f*side;
        p.cylinder({x,.067f,-.193f},.036f,.066f,steel,Finish::Chrome);
        p.rod({x,.104f,-.25f},{x,.104f,-.136f},.013f,steel,Finish::Chrome);
        p.rod({x-.057f,.104f,-.193f},{x+.057f,.104f,-.193f},.013f,steel,Finish::Chrome);
        p.cylinder({x,.118f,-.193f},.018f,.016f,side<0 ? rust : teal,Finish::Enamel);
        level.fixed.rod({4.277f,.73f,z-x},{4.277f,.398f,z-x},.014f,steel,Finish::Chrome);
        level.fixed.rod({4.15f,.398f,z-x},{4.304f,.398f,z-x},.022f,steel,Finish::Brushed);
    }
    auto &drain = level.fixed;
    drain.cylinder({4.506f,.438f,z},.047f,.367f,steel,Finish::Chrome);
    drain.cylinder({4.506f,.311f,z},.067f,.152f,steel,Finish::Brushed);
    drain.cylinder({4.506f,.39f,z},.073f,.032f,trim,Finish::Gunmetal,identity,8);
    drain.rod({4.15f,.34f,z},{4.506f,.34f,z},.04f,steel,Finish::Chrome);
    drain.cylinder({4.177f,.34f,z},.087f,.046f,steel,Finish::Brushed,rz(PI*.5f));
    level.add(std::move(sink));

    level.fixed.box({4.181f,1.832f,z},{.076f,1.282f,1.161f},steel,Finish::Brushed,.014f);
    level.fixed.box({4.224f,1.832f,z},{.016f,1.246f,1.131f},rgb(0xd0e2e8),Finish::Chrome,.007f);
    level.fixed.box({4.237f,1.832f,z},{.006f,1.237f,1.12f},rgb(0xc3e0e1,106),Finish::Glass);
    level.fixed.box({4.198f,2.528f,z},{.173f,.063f,1.118f},ceramic,Finish::Light,.01f);

    level.fixed.box({4.21f, 1.18f, z + .55f}, {.12f, .25f, .17f}, paper, Finish::Plastic, .014f);
    level.fixed.box({4.276f, 1.176f, z + .55f}, {.018f, .115f, .094f}, teal, Finish::Plastic, .007f);
    level.fixed.box({4.27f, 1.06f, z + .55f}, {.085f, .037f, .076f}, trim, Finish::Plastic, .010f);
    level.fixed.mark({{4.287f,1.176f,z+.55f},ry(PI*.5f)},{.084f,.032f},"SOAP",paper);
    level.fixed.cylinder({4.288f,1.028f,z+.55f},.014f,.039f,steel,Finish::Chrome);
}

void dryer(Level &level) {
    auto dryer = fixture("wash.dryer", "Dry hands", Use::Dryer, {{11.73f, 1.17f, 16.95f}, ry(-PI * .5f)},
                         {.45f, .44f, .25f});
    dryer.parts.box({}, {.45f, .44f, .25f}, ceramic, Finish::Enamel, .027f);
    dryer.parts.mark({{0,.121f,.127f}},{.289f,.055f},"Airflow",ink);
    for (int i=-4; i<=4; ++i)
        dryer.parts.box({.032f*i,.041f,.126f},{.016f,.047f,.005f},trim,Finish::Gunmetal);
    dryer.parts.box({0, -.145f, .127f}, {.29f, .066f, .024f}, trim, Finish::Plastic, .011f);
    dryer.parts.box({0, -.031f, .128f}, {.044f, .018f, .008f}, amber, Finish::Light, .004f);
    level.add(std::move(dryer));
    level.fixed.box({11.8f,1.745f,16.95f},{.052f,.365f,1.31f},paper,Finish::Enamel);
    sign(level, {11.77f, 1.81f, 16.95f}, {1.12f, .085f}, "AIR DRY  /  12 SECONDS", ink, true, ry(-PI * .5f));
    sign(level, {11.77f, 1.671f, 16.95f}, {1.12f, .06f}, "Then wipe hands on trousers.", ink, false, ry(-PI*.5f));
}

void washroomSupplies(Level &level) {
    auto &p = level.fixed;
    for (float x : {5.36f,10.96f}) {
        const float z = x<8 ? 16.05f : 17.68f;
        p.box({x,.004f,z},{.243f,.004f,.243f},trim,Finish::Gunmetal);
        p.box({x,.007f,z},{.219f,.004f,.219f},steel,Finish::Brushed);
        for (int i=-4; i<=4; ++i)
            p.box({x+.021f*i,.01f,z},{.012f,.003f,.173f},ink,Finish::Gunmetal);
    }
    block(level,{11.56f,.439f,14.61f},{.52f,.878f,1.51f},teal,Finish::Enamel,.012f);
    p.box({11.556f,.888f,14.61f},{.556f,.042f,1.57f},steel,Finish::Brushed);
    for (float z : {14.245f,14.975f}) {
        p.box({11.291f,.47f,z},{.027f,.74f,.718f},paper,Finish::Enamel);
        p.box({11.263f,.721f,z},{.041f,.036f,.19f},steel,Finish::Chrome);
        for (int i=0; i<4; ++i)
            p.box({11.276f,.185f+i*.042f,z},{.009f,.016f,.42f},ink,Finish::Gunmetal);
    }
    plant(p,{11.55f,.909f,14.995f},.621f,paper);
    for (int i=0; i<3; ++i) {
        const float z=14.09f+i*.224f;
        p.loft({{11.59f,.909f,z}},{{0,.079f,.088f},{.026f,.087f,.097f},{.21f,.087f,.097f},
               {.258f,.039f,.034f,0,-.044f},{.278f,.031f,.031f,0,-.044f}},
               i==2 ? rgb(0x9aa99a) : rgb(0xe6b08c),Finish::Plastic,12,.42f);
        p.cylinder({11.59f,1.199f,z-.044f},.038f,.032f,teal,Finish::Bakelite);
        p.mark({{11.501f,1.024f,z},ry(-PI*.5f)},{.146f,.044f},i==2 ? "PINE" : "SOAP",ink);
    }
    p.box({4.375f,.648f,15.62f},{.461f,.285f,3.55f},oak,Finish::Wood,.012f);
    p.box({4.611f,.648f,15.62f},{.015f,.273f,3.546f},paper,Finish::Enamel);
    p.box({4.195f,1.135f,15.62f},{.09f,.026f,3.566f},ceramic,Finish::Light);
}

void washroom(Level &level) {
    washroomSupplies(level);
    // Recess the grout between tiles over the colliding floor slab.
    for (int row = 0; row < 16; ++row) {
        for (int column = 0; column < 13; ++column) {
            const Color shade = (row + 2 * column) % 5 == 0 ? rgb(0xe1e7e6) : rgb(0xe8edeb);
            level.fixed.box({4.40f + .60f * column, -.001f, 12.52f + .60f * row},
                            {.59f, .005f, .59f}, shade, Finish::Tile);
        }
    }
    for (float x : {4.10f, 11.90f}) {
        const float surface = x + (x < 8 ? .019f : -.019f);
        level.fixed.box({surface, .74f, 16.98f}, {.040f, 1.47f, 9.58f}, grout, Finish::Tile);
        for (int row = 0; row < 3; ++row) {
            for (int tile = 0; tile < 19; ++tile) {
                const float face = surface + (x < 8 ? .022f : -.022f);
                level.fixed.box({face, .252f + row * .49f, 12.44f + tile * .5f},
                                {.015f, .480f, .491f}, ceramic, Finish::Tile);
            }
        }
        for (int i=0; i<19; ++i)
            level.fixed.box({surface,1.52f,12.44f+.5f*i},{.066f,.094f,.49f},
                            rgb(0x91c3c0),Finish::Tile);
    }
    level.fixed.box({8, .78f,21.797f},{7.8f,1.56f,.046f},grout,Finish::Tile);
    for (int i=0; i<26; ++i) {
        for (int row=0; row<5; ++row)
            level.fixed.box({4.25f+.30f*i,.15f+.30f*row,21.772f},{.294f,.294f,.015f},
                            (row*3+i)%7 ? ceramic : paper,Finish::Tile);
        level.fixed.box({4.25f+.30f*i,1.551f,21.772f},{.294f,.096f,.015f},
                        rgb(0x91c3c0),Finish::Tile);
    }
    troffer(level, {8, 3.38f, 14.67f}, ceramic);
    troffer(level, {8, 3.38f, 18.42f}, ceramic);
    troffer(level, {8, 3.38f, 20.70f}, ceramic);
    for (int index = 0; index < 3; ++index) {
        basin(level, index, 14.40f + 1.22f * index);
    }
    dryer(level);
    for (float x : {6.22f, 9.78f}) {
        level.fixed.box({x, 2.70f, 21.781f}, {.83f, .29f, .074f}, steel, Finish::Brushed, .014f);
        for (int slit = -2; slit <= 2; ++slit) {
            level.fixed.box({x, 2.70f + .045f * slit, 21.739f}, {.67f, .019f, .018f},
                            trim, Finish::Metal, .004f);
        }
    }

    constexpr float frontZ = 19.32f;
    level.fixed.box({8.35f,2.179f,frontZ},{6.444f,.062f,.136f},steel,Finish::Brushed);
    for (float x : {5.227f,7.357f,9.487f,11.47f}) {
        level.fixed.box({x,2.177f,20.56f},{.17f,.057f,2.38f},steel,Finish::Brushed);
        level.fixed.cylinder({x,.027f,frontZ+.06f},.074f,.046f,trim,Finish::Gunmetal);
        level.fixed.cylinder({x,.13f,frontZ+.06f},.036f,.26f,steel,Finish::Brushed);
        level.fixed.cylinder({x,.13f,21.52f},.036f,.26f,steel,Finish::Brushed);
    }
    for (int stall = 0; stall < 3; ++stall) {
        const float left = 5.15f + 2.13f * stall;
        const float centre = left + 1.065f;
        stallDoor(level, stall, centre, frontZ);
        toilet(level, stall, centre);
        for (float side : {-1.0f, 1.0f}) {
            block(level, {centre + .758f * side, 1.165f, frontZ}, {.588f, 1.98f, .098f},
                  teal, Finish::Metal, .019f);
        }
        const float post = left + .077f;
        block(level, {post, 1.165f, 20.57f}, {.155f, 1.98f, 2.37f}, teal, Finish::Metal, .02f);
        level.fixed.box({centre + .758f, 1.88f, frontZ - .057f}, {.165f, .14f, .02f},
                        paper, Finish::Plastic, .012f);
        sign(level, {centre + .758f, 1.88f, frontZ - .069f}, {.14f, .084f},
             "0" + std::to_string(stall + 1), ink);
    }
    block(level, {11.47f, 1.165f, 20.57f}, {.15f, 1.98f, 2.37f}, teal, Finish::Metal, .02f);

    level.fixed.box({10.88f, 1.74f, 12.238f}, {1.51f, .62f, .047f}, paper, Finish::Paper, .016f);
    sign(level, {10.88f, 1.91f, 12.268f}, {1.34f, .123f}, "WASH YOUR HANDS", ink, true, identity);
    sign(level, {10.88f, 1.72f, 12.268f}, {1.34f, .082f}, "SOAP  /  RINSE  /  DRY", ink, false, identity);
    sign(level, {10.88f, 1.56f, 12.268f}, {1.34f, .067f}, "Gloves are not a loophole.", ink, false, identity);
}

} // namespace

void addAmenities(Level &level, const Snapshot &) {
    constexpr Room rooms[] = {
        {-12, -5.8f, -8.9f, 2.58f, "Human Resources", "S01  /  EQUIPMENT", teal, rgb(0xabbcbe), Finish::Carpet},
        {-5.8f, -2.8f, -4.3f, 2.08f, "Lift", "S02  /  PASSENGERS", trim, rgb(0x626963), Finish::Stone},
        {-2.8f, 4, .60f, 2.24f, "Break room", "S03  /  STAFF", rust, oak, Finish::Wood},
        {4, 12, 8, 2.40f, "Washroom", "S04  /  STAFF", teal, grout, Finish::Tile},
    };
    for (const auto &room : rooms) {
        shell(level, room);
    }
    for (float x : {-11.91f, -5.8f, -2.8f, 4.0f, 11.91f}) {
        block(level, {x, ceiling * .5f, 17.01f}, {.18f, ceiling, 9.62f}, plaster, Finish::Plaster);
    }
    level.fixed.box({0, 3.411f, 11.981f}, {23.99f, .077f, .041f}, trim, Finish::Metal);
    resources(level);
    lift(level);
    breakRoom(level);
    washroom(level);
    level.landmarks.push_back({"Human Resources", {{-8.90f, 1.67f, 13.51f}, ry(PI)}});
    level.landmarks.push_back({"Lift", {{-4.30f, 1.67f, 12.84f}, ry(PI)}});
    level.landmarks.push_back({"Break room", {{.60f, 1.67f, 13.52f}, ry(PI)}});
    level.landmarks.push_back({"Washroom", {{8, 1.67f, 13.68f}, ry(PI)}});
}

} // namespace office
