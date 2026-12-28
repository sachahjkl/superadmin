#include "scene.hpp"

namespace office {
namespace {

constexpr Color walnut = rgb(0x48251e);
constexpr Color mahogany = rgb(0x79422b);
constexpr Color ebony = rgb(0x201820);
constexpr Color gold = rgb(0xe4ab48);
constexpr Color gilt = rgb(0xffda80);
constexpr Color bronze = rgb(0x996028);
constexpr Color marble = rgb(0xf1dfbf);
constexpr Color midnight = rgb(0x142440);
constexpr Color wine = rgb(0x821634);
constexpr Color flame = rgb(0xffdfa0);

// The dimensions describe the opening. All mouldings grow outwards.
void border(Parts &parts, V centre, float width, float height, float rail, float depth,
            Color color, Finish finish = Finish::Metal) {
    for (float side : {-1.f,1.f}) {
        parts.box(centre + V{side*(width+rail)*.5f,0,0},{rail,height,depth},color,finish);
        parts.box(centre + V{0,side*(height+rail)*.5f,0},{width+2*rail,rail,depth},color,finish);
    }
}

void commandWall(Level &level) {
    level.wall({}, {0,3.37f,26.21f},{18.4f,6.74f,.42f},ebony,Finish::Wood);
    border(level.fixed,{0,3.38f,26.46f},18,6.26f,.09f,.12f,gold);
    constexpr Vector2 size{3.44f,1.935f};
    for (int slot=0;slot<15;++slot) {
        Entity screen;
        screen.key = "executive/screen/"+std::to_string(slot);
        screen.use = Use::Command;
        screen.label = "Command screen";
        screen.value = slot;
        const Pose centre{{(slot%5-2)*3.58f,3.38f+(1-slot/5)*2.075f,26.51f}};
        // Enclose the sides and back of the command target with non-interactive geometry.
        constexpr float rim=.055f;
        constexpr V housing{size.x+2*rim,size.y+2*rim,.18f};
        const Pose face=centre.at({0,0,.105f});
        screen.bounds = {face.at({0,0,-.015f}),{size.x,size.y,.03f}};
        level.solids.push_back({centre.at({0,0,-.0075f}),{housing.x,housing.y,.165f}});
        for (float side : {-1.f,1.f}) {
            level.solids.push_back({screen.bounds.pose.at({side*(size.x+rim)*.5f,0,0}),{rim,housing.y,.03f}});
            level.solids.push_back({screen.bounds.pose.at({0,side*(size.y+rim)*.5f,0}),{size.x,rim,.03f}});
        }
        screen.parts.box({0,0,-.09f},housing,bronze,Finish::Metal,.023f);
        screen.parts.box({0,0,-.008f},{3.526f,2.021f,.034f},rgb(0x10141b),Finish::Gunmetal,.009f);
        border(screen.parts,{0,0,.01f},size.x,size.y,.008f,.004f,rgb(0x9bcee2),Finish::Light);
        level.screens.push_back({face,size,Display::Command,{},slot});
        const int owner = level.add(std::move(screen));
        level.lights.push_back({centre.point({0,0,.32f}),rgb(0xb2d9ff),3.7f,.28f,owner,Source::Screen});
    }
}

void floorAndCeiling(Level &level) {
    level.wall({}, {0,-.12f,36},{20,.24f,20},rgb(0x201d25),Finish::Stone);
    level.wall({}, {0,6.92f,36},{20,.24f,20},walnut,Finish::Wood);
    Parts &p = level.fixed;
    for (int i=-4;i<=4;++i) for (int j=-4;j<=4;++j) {
        const bool onyx=(i+j)%2!=0;
        p.box({i*2.f,-.017f,36+j*2.f},{1.992f,.04f,1.992f},
              onyx ? rgb(0x161922) : rgb(0xece7df),onyx ? Finish::Onyx : Finish::Pearl);
    }
    Parts inlay;
    border(inlay,{},18,18,.04f,.012f,gold);
    border(inlay,{},18.28f,18.28f,.018f,.012f,gilt);
    p.add(inlay,{{0,0,36},rx(-PI*.5f)});

    p.box({0,.011f,36},{9.62f,.021f,14.42f},wine,Finish::Carpet);
    p.marks.push_back({{{0,.026f,36},rx(-PI*.5f)},{9.6f,14.4f},"",WHITE,false,0,0,Imprint::Face::Rug});
    for (float end : {-1.f,1.f}) for (int i=0;i<192;++i) {
        p.box({(i-95.5f)*.05f,.009f,36+end*7.26f},{.034f,.009f,.15f+.018f*(i%3)},marble,Finish::Cloth);
    }

    Parts coffer;
    coffer.box({0,0,-.02f},{3.64f,3.64f,.08f},midnight,Finish::Plaster);
    border(coffer,{0,0,.03f},3.44f,3.44f,.055f,.06f,gold);
    border(coffer,{0,0,.065f},3.55f,3.55f,.11f,.16f,mahogany,Finish::Wood);
    border(coffer,{0,0,.115f},3.77f,3.77f,.028f,.12f,bronze);
    coffer.box({0,0,.04f},{.46f,.46f,.05f},gold,Finish::Metal,0,rz(PI*.25f));
    coffer.box({0,0,.074f},{.33f,.33f,.04f},flame,Finish::Light,0,rz(PI*.25f));
    for (int i=-2;i<=2;++i) for (int j=-2;j<=2;++j) {
        p.add(coffer,{{i*4.f,6.76f,36+j*4.f},rx(PI*.5f)});
    }
}

void painting(Parts &p, Imprint::Face subject, float w, float h) {
    p.box({0,0,.073f},{w+.44f,h+.44f,.14f},walnut,Finish::Wood,.028f);
    p.marks.push_back({{{0,0,.148f}},{w,h},"",WHITE,false,0,0,subject});
    border(p,{0,0,.15f},w,h,.035f,.055f,gilt);
    border(p,{0,0,.155f},w+.07f,h+.07f,.04f,.038f,bronze);
    border(p,{0,0,.164f},w+.15f,h+.15f,.105f,.095f,gold);
    border(p,{0,0,.168f},w+.36f,h+.36f,.023f,.12f,gilt);
    for (float x : {-1.f,1.f}) for (float y : {-1.f,1.f}) {
        const V at{x*(w*.5f+.13f),y*(h*.5f+.13f),.225f};
        p.box(at,{.18f,.18f,.037f},bronze,Finish::Metal,.01f,rz(PI*.25f));
        p.cylinder(at+V{0,0,.027f},.081f,.024f,gilt,Finish::Metal,rx(PI*.5f),8,.54f);
        for (int i=1;i<=5;++i) {
            for (V axis : {V{-x,0,0},V{0,-y,0}}) {
                p.box(at+axis*(.098f*i),{.06f,.06f,.03f},gilt,Finish::Metal,0,rz(PI*.25f));
            }
        }
    }
    const float top = h*.5f+.38f;
    p.rod({0,top,.06f},{0,top,.46f},.033f,bronze,Finish::Metal);
    p.rod({-.58f,top,.46f},{.58f,top,.46f},.064f,gold,Finish::Metal,12);
    p.box({0,top-.051f,.447f},{1.08f,.034f,.06f},flame,Finish::Light);
}

void pilaster(Level &level, Pose at) {
    Parts p;
    p.box({0,3.3f,.095f},{.8f,6.6f,.19f},mahogany,Finish::Wood);
    p.box({0,.38f,.285f},{.81f,.76f,.57f},marble,Finish::Stone,.026f);
    for (float y : {.11f,.72f,5.94f,6.22f}) {
        p.box({0,y,.31f},{.89f,.13f,.62f},gold,Finish::Metal,.021f);
    }
    p.loft({{0,0,.23f}},{{.78f,.39f,.39f},{.89f,.39f,.39f},{1.02f,.316f,.316f},
           {5.58f,.282f,.282f},{5.84f,.39f,.39f},{5.93f,.39f,.39f}},marble,Finish::Stone,24,1);
    for (int i=-5;i<=5;++i) {
        const float angle = i*PI/11;
        const V axis{std::sin(angle),0,std::cos(angle)};
        p.rod(V{0,1,.23f}+axis*.314f,V{0,5.6f,.23f}+axis*.28f,.033f,
              rgb(0xffedcd),Finish::Stone,7);
    }
    for (float y : {.88f,1.f,5.61f,5.82f}) {
        p.cylinder({0,y,.23f},y==1.f || y==5.61f ? .355f : .411f,.071f,gold,Finish::Metal,identity,24);
    }
    p.box({0,6.09f,.295f},{.79f,.24f,.56f},walnut,Finish::Wood);
    for (int i=-3;i<=3;++i) p.box({i*.105f,6.09f,.59f},{.065f,.18f,.07f},gilt,Finish::Metal);
    p.box({0,2.66f,.59f},{.23f,.74f,.12f},bronze,Finish::Metal,.045f);
    p.rod({0,2.4f,.62f},{0,2.53f,.91f},.047f,gold,Finish::Metal);
    p.loft({{0,0,.91f}},{{2.56f,.16f,.16f},{2.64f,.19f,.19f},{3.1f,.12f,.12f}},
           flame,Finish::Light,12,1);
    for (float y : {2.55f,3.11f}) p.cylinder({0,y,.91f},y<3 ? .18f : .13f,.06f,gold,Finish::Metal);
    level.fixed.add(p,at);
    level.solids.push_back({at.at({0,3.15f,.315f}),{.89f,6.3f,.63f}});
    level.lights.push_back({at.point({0,2.82f,1}),flame,5.6f,.88f});
}

// Gather each pleat at the belt and fan it out again at the hem.
void curtain(Parts &p, float side, Color velvet) {
    for (int i=0;i<9;++i) {
        const float t = (i-4)*.25f;
        const float fold = i%2 ? .03f : -.03f;
        p.loft({{side*1.52f,0,.38f}},{
            {.077f,.129f,.104f,side*(t*.76f-.19f),fold},
            {.19f,.124f,.11f,side*(t*.73f-.17f),fold},
            {1.94f,.054f,.079f,side*t*.26f,fold},
            {2.24f,.069f,.09f,side*t*.36f,fold+.055f},
            {4.92f,.129f,.12f,side*(t*.8f-.41f),fold+.089f},
            {5.97f,.15f,.14f,side*(t*.96f-.48f),fold}},velvet,Finish::Cloth,8,1);
    }
    p.loft({{side*1.52f,0,.38f}},{{1.89f,.345f,.147f},{1.99f,.34f,.15f},{2.05f,.375f,.17f}},
           gold,Finish::Metal,16,1);
    const V knot{side*1.29f,1.94f,.51f};
    p.rod(knot,knot+V{-.14f*side,-.42f,.08f},.024f,gilt,Finish::Cloth);
    p.cylinder(knot+V{-.14f*side,-.5f,.08f},.09f,.22f,gold,Finish::Cloth,identity,10,.37f);
    p.ball(knot+V{-.14f*side,-.36f,.08f},{.117f,.13f,.117f},gilt,Finish::Metal);
}

void archive(Parts &p) {
    Parts king;
    painting(king,Imprint::Face::YellowKing,1.20f,1.50f);
    p.add(king,{{0,3.54f,0}});
    p.box({0,2.29f,.095f},{1.59f,.27f,.10f},gold,Finish::Brushed,.018f);
    p.mark({{0,2.29f,.151f}},{1.45f,.142f},"Le Roi en jaune",ebony);
    p.mark({{0,5.19f,.054f}},{2.54f,.29f},"ARCHIVES",gilt);
    p.box({0,1.57f,.155f},{3.29f,.75f,.31f},walnut,Finish::Wood);
    p.box({0,1.96f,.18f},{3.37f,.066f,.36f},gold,Finish::Brushed);
    for (int i=-3;i<=3;++i) for (float y:{1.413f,1.750f}) {
        p.box({.46f*i,y,.306f},{.434f,.31f,.04f},mahogany,Finish::Wood);
        p.box({.46f*i,y+.035f,.329f},{.171f,.082f,.018f},gold,Finish::Metal);
        p.box({.46f*i,y+.035f,.341f},{.139f,.052f,.01f},marble,Finish::Paper);
        p.box({.46f*i,y-.063f,.351f},{.132f,.033f,.06f},gold,Finish::Metal);
    }
}

void bookcase(Parts &p,int seed) {
    constexpr Color binding[]{wine,midnight,rgb(0x24463e),rgb(0x56372e),rgb(0x907042),rgb(0x423050)};
    p.box({0,3.54f,.046f},{3.29f,3.97f,.085f},ebony,Finish::Wood);
    border(p,{0,3.54f,.18f},3.18f,3.85f,.12f,.36f,walnut,Finish::Wood);
    border(p,{0,3.54f,.369f},3.21f,3.88f,.024f,.026f,gold);
    for (int row=0;row<6;++row) {
        float y=1.644f+row*.644f;
        p.box({0,y,.225f},{3.18f,.058f,.306f},mahogany,Finish::Wood);
        p.box({0,y+.021f,.382f},{3.18f,.014f,.012f},bronze,Finish::Metal);
        float left=-1.574f;
        for (int i=0;;++i) {
            const int volume=17*row+seed*3+i;
            const float w=.112f+.016f*((volume*7)%6);
            if (left+w>1.578f) break;
            const float x=left+w*.5f, h=.402f+.034f*((volume/4+row)%5), z=.29f+.009f*(volume%5);
            p.box({x,y+.03f+h*.5f,z-.102f},{w-.006f,h,.204f},binding[(volume/3+i/4)%6],Finish::Leather);
            p.box({x,y+h-.062f,z+.003f},{w-.016f,.021f,.008f},volume%3 ? gold : bronze,Finish::Brushed);
            left+=w;
        }
    }
}

void longcase(Parts &p) {
    p.box({0,1.92f,.11f},{1.17f,3.84f,.22f},walnut,Finish::Wood);
    p.box({0,.74f,.24f},{1.12f,1.44f,.38f},mahogany,Finish::Wood,.02f);
    border(p,{0,.77f,.435f},.84f,1.02f,.034f,.038f,gold);
    p.box({0,.77f,.449f},{.44f,.44f,.03f},walnut,Finish::Wood,0,rz(PI*.25f));
    p.cylinder({0,.77f,.475f},.17f,.036f,bronze,Finish::Metal,rx(.5f*PI),16);
    p.cylinder({0,.77f,.52f},.048f,.09f,gilt,Finish::Metal,rx(.5f*PI));
    p.box({0,.77f,.562f},{.23f,.065f,.036f},gold,Finish::Metal,.01f,rz(.4f));
    p.box({0,.104f,.26f},{1.2f,.208f,.52f},walnut,Finish::Wood,.018f);
    p.box({0,.2f,.263f},{1.2f,.036f,.526f},gold,Finish::Metal);
    for (float side : {-1.f,1.f}) {
        p.cylinder({side*.483f,2.65f,.31f},.071f,2.38f,mahogany,Finish::Wood);
        for (float y : {1.56f,3.78f})
            p.cylinder({side*.483f,y,.31f},.088f,.1f,gilt,Finish::Metal);
    }
    p.box({0,2.98f,.152f},{.96f,3.12f,.294f},walnut,Finish::Wood,.028f);
    p.box({0,2.68f,.311f},{.72f,2.18f,.061f},ebony,Finish::Wood);
    border(p,{0,2.68f,.353f},.74f,2.18f,.032f,.037f,gold);
    for (float y:{1.45f,3.882f,4.848f})
        p.box({0,y,.22f},{1.20f,.105f,.436f},gold,Finish::Metal,.019f);
    p.box({0,4.357f,.208f},{1.06f,.89f,.416f},mahogany,Finish::Wood);
    const V dial{0,4.36f,.42f};
    p.cylinder(dial,.402f,.082f,gold,Finish::Metal,rx(.5f*PI),36,.85f);
    p.cylinder(dial+V{0,0,.056f},.252f,.053f,marble,Finish::Ceramic,rx(.5f*PI),36);
    for (int i=0;i<12;++i) {
        const Q angle=rz(i*PI/6);
        p.box(dial+rotate(angle,{0,.217f,.086f}),{.019f,i%3 ? .032f : .054f,.009f},ebony,Finish::Ink,0,angle);
    }
    for (int i=-1;i<=1;++i) {
        p.cylinder({i*.42f,5.f,.21f},.082f,.228f,bronze,Finish::Metal);
        p.ball({i*.42f,5.158f,.21f},{.154f,.21f,.154f},gold,Finish::Metal,identity,8);
    }
}

enum class Bay { Library, Founder, Clock, Trophies, Archives, Landscape, Standard };

void gallery(Level &level, Pose wall, std::array<Bay,4> bays) {
    const bool secret=bays[2]==Bay::Clock;
    const float centre=secret ? 2.275f : -2.275f;
    const float half=secret ? .53f : 1.28f, height=secret ? 2.67f : 3.65f;
    for (float side : {-1.f,1.f}) {
        const float width=10-side*centre-half;
        const Pose span=wall.at({side*(10-width*.5f),0,0});
        level.wall(span,{0,3.4f,-.1f},{width,6.8f,.2f},walnut,Finish::Wood);
        Parts trim;
        trim.box({0,3.61f,.029f},{width,4.96f,.058f},midnight,Finish::Cloth);
        const float skip=secret ? (side>0 ? 1.29f : .08f) : 0;
        for (float y : {.16f,1.15f,6.07f,6.48f}) {
            const float gap=y<2 ? skip : 0;
            trim.box({side*gap*.5f,y,.087f},{width-gap,.2f,.174f},mahogany,Finish::Wood);
            trim.box({side*gap*.5f,y+.04f,.18f},{width-gap,.031f,.033f},gold,Finish::Metal);
        }
        level.fixed.add(trim,span);
        level.solids.push_back({span.at({side*skip*.5f,.625f,.09f}),{width-skip,1.25f,.18f}});
        if (secret) {
            // Close the sightline behind the skirting when the case covers the opening.
            level.fixed.box(wall.point({centre+side*.56f,.565f,.029f}),{.06f,1.13f,.058f},
                            walnut,Finish::Wood,0,wall.rot);
        }
    }
    level.wall(wall,{centre,(6.8f+height)*.5f,-.1f},{2*half,6.8f-height,.2f},walnut,Finish::Wood);
    Parts lintel;
    lintel.box({0,(6.09f+height)*.5f,.029f},{2*half,6.09f-height,.058f},midnight,Finish::Cloth);
    for (float y : {6.07f,6.48f}) {
        lintel.box({0,y,.087f},{2*half,.2f,.174f},mahogany,Finish::Wood);
        lintel.box({0,y+.04f,.18f},{2*half,.031f,.033f},gold,Finish::Metal);
    }
    level.fixed.add(lintel,wall.at({centre,0,0}));
    for (int i=-2;i<=2;++i) pilaster(level,wall.at({4.55f*i,0,0}));
    for (int i=0;i<4;++i) {
        const Pose bay = wall.at({(i-1.5f)*4.55f,0,.06f});
        if (bays[i]==Bay::Clock) {
            Entity clock;
            clock.key="executive.clock";
            clock.label="Grandfather clock";
            clock.use=Use::Clock;
            clock.bounds={bay.at(clockCentre),{1.2f,5.3f,.58f}};
            Parts casework;
            longcase(casework);
            clock.parts.add(casework,{clockCentre*(-1.f)});
            level.clockCase=level.add(std::move(clock));
            continue;
        }
        if (bays[i]==Bay::Trophies) {
            Parts portal;
            for (float side : {-1.f,1.f}) {
                portal.box({side*1.41f,1.86f,.046f},{.26f,3.72f,.2f},mahogany,Finish::Wood);
                portal.box({side*1.34f,1.86f,.156f},{.05f,3.72f,.04f},gold,Finish::Metal);
                level.solids.push_back({bay.at({side*1.41f,1.86f,.06f}),{.26f,3.72f,.24f}});
            }
            portal.box({0,4,.05f},{3.35f,.7f,.23f},walnut,Finish::Wood);
            border(portal,{0,4,.17f},3.12f,.54f,.045f,.05f,gold);
            portal.mark({{0,4,.18f}},{2.85f,.28f},"TROPHY ROOM",gilt);
            level.fixed.add(portal,bay);
            continue;
        }
        Parts p;
        for (float side : {-1.f,1.f}) {
            border(p,{side*.91f,.615f,.02f},1.53f,.58f,.065f,.077f,mahogany,Finish::Wood);
            border(p,{side*.91f,.615f,.056f},1.49f,.54f,.02f,.029f,bronze);
        }
        border(p,{0,3.62f,.012f},3.75f,4.39f,.026f,.036f,gold);
        level.fixed.add(p,bay);
        Parts art;
        switch (bays[i]) {
        case Bay::Founder:
            painting(art,Imprint::Face::Founder,2.88f,3.60f);
            level.fixed.add(art,bay.at({0,3.52f,0}));
            break;
        case Bay::Landscape:
            painting(art,Imprint::Face::Landscape,3.12f,2.08f);
            level.fixed.add(art,bay.at({0,3.47f,0}));
            break;
        case Bay::Library:
            bookcase(art,i);
            level.fixed.add(art,bay);
            break;
        case Bay::Clock: case Bay::Trophies: break;
        case Bay::Archives:
            archive(art);
            level.fixed.add(art,bay);
            break;
        case Bay::Standard:
            art.rod({-1.42f,5.58f,.24f},{1.42f,5.58f,.24f},.045f,gilt,Finish::Metal);
            art.box({0,3.77f,.23f},{2.28f,3.62f,.074f},wine,Finish::Cloth);
            border(art,{0,3.77f,.272f},2.12f,3.46f,.028f,.018f,gold);
            art.companySign({{0,3.86f,.29f}},1.85f);
            for (int k=-18;k<=18;++k)
                art.box({k*.061f,1.889f,.229f},{.046f,.162f,.035f},gold,Finish::Cloth);
            level.fixed.add(art,bay);
            break;
        }
        level.solids.push_back({bay.at({0,3.48f,.19f}),{3.48f,4.36f,.38f}});
    }
}

// Local +Z leads away from the office. The first 20 cm complete the floor under the jambs.
Pose wing(Level &level, bool bunker) {
    const float side=bunker ? 1.f : -1.f;
    const Pose room{{10.2f*side,0,wingCentre},ry(side*PI*.5f)};
    const float h=bunker ? 3.35f : 4.55f;
    const Color wall=bunker ? rgb(0x69716c) : midnight;
    const Finish surface=bunker ? Finish::Concrete : Finish::Cloth;
    level.wall(room,{0,-.12f,3.9f},{8,.24f,8.2f},bunker ? rgb(0x40474a) : walnut,
               bunker ? Finish::Concrete : Finish::Wood);
    level.wall(room,{0,h+.1f,4},{8,.2f,8},wall,Finish::Ceiling);
    level.wall(room,{0,h*.5f,8.1f},{8,h,.2f},wall,surface);
    Parts trim;
    for (float s : {-1.f,1.f}) {
        level.wall(room,{4.1f*s,h*.5f,4},{.2f,h,8},wall,surface);
        trim.box({3.96f*s,.17f,4},{.08f,.34f,8},bunker ? ebony : mahogany,Finish::Metal);
        trim.box({3.94f*s,h-.16f,4},{.12f,.1f,8},bunker ? bronze : gold,Finish::Metal);
        trim.box({s*1.35f,.004f,4},{.04f,.008f,7.99f},bunker ? rgb(0xffad29) : gilt,Finish::Metal);
    }
    if (!bunker) trim.box({0,.005f,3.87f},{2.63f,.01f,7.9f},wine,Finish::Carpet);
    for (float z : {1.5f,4.f,6.5f}) {
        trim.box({0,h-.065f,z},{7.98f,.13f,.23f},bunker ? ebony : mahogany,Finish::Metal);
        trim.box({0,h-.16f,z},{2.86f,.08f,.42f},bunker ? rgb(0x272e33) : gold,Finish::Metal);
        trim.box({0,h-.206f,z},{2.69f,.02f,.32f},bunker ? rgb(0xbde9ff) : flame,Finish::Light);
        level.lights.push_back({room.point({0,h-.33f,z}),bunker ? rgb(0xc9f2ff) : flame,5,.86f});
    }
    level.fixed.add(trim,room);
    return room;
}

void trophy(Parts &p,int index) {
    constexpr Color silver=rgb(0xd5e9f4), jade=rgb(0x40b398);
    switch (index) {
    case 0:
        p.loft({},{{0,.31f,.31f},{.08f,.29f,.29f},{.17f,.08f,.08f},{.45f,.075f,.075f},
                    {.55f,.29f,.29f},{.78f,.39f,.39f},{1.13f,.43f,.43f},{1.16f,.46f,.46f},
                    {1.2f,.46f,.46f}},gold,Finish::Metal,20,1);
        p.cylinder({0,1.202f,0},.402f,.008f,bronze,Finish::Metal,identity,20);
        for (float s : {-1.f,1.f}) {
            p.rod({s*.39f,1.04f,0},{s*.67f,1.15f,0},.048f,gilt,Finish::Metal);
            p.rod({s*.67f,1.15f,0},{s*.61f,.85f,0},.044f,gilt,Finish::Metal);
            p.rod({s*.61f,.85f,0},{s*.32f,.63f,0},.04f,gilt,Finish::Metal);
        }
        p.cylinder({0,.88f,.407f},.155f,.06f,bronze,Finish::Metal,rx(.5f*PI),16);
        p.mark({{0,.88f,.44f}},{.15f,.2f},"1",gilt);
        break;
    case 1:
        p.cylinder({0,.31f,0},.29f,.62f,silver,Finish::Chrome,identity,20,1.12f);
        p.cylinder({0,.62f,0},.29f,.01f,walnut,Finish::Enamel,identity,20);
        for (float y : {.15f,.51f}) p.rod({.26f,y,0},{.53f,y,0},.05f,silver,Finish::Chrome);
        p.rod({.53f,.15f,0},{.53f,.51f,0},.05f,silver,Finish::Chrome);
        for (float x : {-.13f,.05f}) {
            p.rod({x,.62f,0},{x+.08f,.84f,0},.021f,gilt,Finish::Metal);
            p.rod({x+.08f,.84f,0},{x,1.04f,0},.021f,gilt,Finish::Metal);
        }
        break;
    case 2:
        p.loft({},{{0,.27f,.27f},{.14f,.22f,.22f},{.29f,.08f,.08f},{.52f,.37f,.37f},
                   {.81f,.32f,.32f},{1.23f,.001f,.001f}},jade,Finish::Chrome,6,1);
        p.cylinder({0,.52f,0},.38f,.06f,gilt,Finish::Metal,identity,6);
        break;
    case 3:
        p.cylinder({0,.09f,0},.18f,.18f,bronze,Finish::Metal);
        p.ball({0,.47f,0},{.89f,.68f,.65f},gold,Finish::Metal,identity,12);
        p.ball({.21f,.85f,0},{.5f,.5f,.5f},gilt,Finish::Metal);
        p.ball({.46f,.79f,0},{.35f,.14f,.36f},rgb(0xda6526),Finish::Enamel);
        for (float s : {-1.f,1.f}) {
            p.ball({.29f,.91f,s*.226f},{.07f,.07f,.07f},ebony,Finish::Ink,identity,8);
            p.ball({-.11f,.48f,s*.29f},{.53f,.3f,.14f},gilt,Finish::Metal,rz(-.28f),8);
        }
        break;
    case 4:
        p.rod({0,0,0},{0,.67f,0},.075f,bronze,Finish::Metal);
        p.ball({0,.62f,0},{.46f,.46f,.46f},silver,Finish::Chrome);
        for (int i=0;i<12;++i) {
            const Q q=rz(i*PI/6);
            p.rod(V{0,.62f,0}+rotate(q,{0,.2f,0}),V{0,.62f,0}+rotate(q,{0,i%2 ? .4f : .59f,0}),
                  .069f,gold,Finish::Metal,6,.05f);
        }
        break;
    case 5:
        p.loft({},{{0,.3f,.3f},{.14f,.28f,.28f},{.26f,.13f,.13f},{.73f,.11f,.11f},
                   {.77f,.29f,.29f},{.86f,.3f,.3f}},silver,Finish::Brushed,12,1);
        for (int i=0;i<8;++i) {
            const Q q=ry(i*PI/4);
            p.box(rotate(q,{0,.94f,.228f}),{.13f,.16f,.13f},silver,Finish::Brushed,0,q);
        }
        break;
    case 6:
        p.box({0,.054f,0},{.78f,.108f,.45f},bronze,Finish::Metal);
        p.cylinder({0,.28f,0},.097f,.37f,gold,Finish::Metal);
        p.box({0,.72f,0},{1,.67f,.18f},gold,Finish::Metal,.05f);
        p.box({0,.72f,.093f},{.91f,.58f,.03f},midnight,Finish::Enamel);
        p.mark({{0,.72f,.112f}},{.68f,.26f},"404",gilt,true);
        break;
    }
}

void trophyRoom(Level &level) {
    const Pose room=wing(level,false);
    constexpr const char *names[]{"Grand Prix","Lifetime Refill","Emerald of Excellence","Debugging Champion",
                                  "Order of the Sun","Master Strategist","Attendance Award"};
    for (int i=0;i<7;++i) {
        const float side=i%2 ? 1.f : -1.f;
        const Pose at=i<3 ? room.at({i==0 ? 0.f : side*2.35f,0,7.14f},ry(PI)) :
                            room.at({side*3.18f,0,i<5 ? 2.03f : 4.77f},ry(-side*PI*.5f));
        Parts p,award;
        p.box({0,1.94f,-.741f},{1.98f,3.82f,.12f},wine,Finish::Cloth);
        border(p,{0,1.94f,-.666f},1.86f,3.7f,.047f,.05f,gold);
        p.box({0,.59f,0},{1.19f,1.18f,.93f},ebony,Finish::Stone);
        for (float y : {.09f,1.16f}) {
            p.box({0,y,0},{1.38f,.17f,1.13f},marble,Finish::Stone);
            p.box({0,y+.085f,0},{1.41f,.033f,1.16f},gold,Finish::Metal);
        }
        p.box({0,.83f,.473f},{1.11f,.27f,.037f},gold,Finish::Brushed);
        p.mark({{0,.83f,.496f}},{1.01f,.116f},names[i],ebony);
        p.cylinder({0,1.314f,0},.44f,.11f,mahogany,Finish::Wood,identity,12);
        trophy(award,i);
        p.add(award,{{0,1.37f,0}});
        p.box({0,3.62f,-.22f},{1.63f,.13f,1.04f},walnut,Finish::Wood);
        p.cylinder({0,3.54f,0},.24f,.06f,flame,Finish::Light,identity,8);
        level.lights.push_back({at.point({0,3.42f,.29f}),flame,3.5f,.83f});
        level.fixed.add(p,at);
        level.solids.push_back({at.at({0,1.31f,-.11f}),{1.43f,2.62f,1.4f}});
    }
}

void bunker(Level &level) {
    const Pose room=wing(level,true);
    constexpr Color steel=rgb(0x37484e), green=rgb(0x516047), amber=rgb(0xff9f28), mint=rgb(0x7affcf);
    Parts shell;
    for (float side : {-1.f,1.f}) {
        for (float z : {1.5f,4.f,6.5f})
            shell.box({side*3.93f,1.63f,z},{.14f,3.26f,.22f},steel,Finish::Gunmetal);
        for (float x : {2.7f,3.06f}) {
            shell.rod({side*x,3,0},{side*x,3,8},.108f,x>3 ? steel : bronze,Finish::Brushed);
            for (float z : {1.5f,4.f,6.5f})
                shell.cylinder({side*x,3,z},.14f,.075f,ebony,Finish::Rubber,rx(PI*.5f),8);
        }
        shell.box({side*.64f,1.37f,.041f},{.21f,2.74f,.082f},steel,Finish::Metal);
        for (int i=0;i<11;++i)
            shell.box({side*.64f,.14f+i*.239f,.09f},{.19f,.103f,.02f},amber,Finish::Enamel,0,rz(side*.54f));
    }
    shell.box({0,2.75f,.07f},{1.5f,.16f,.14f},steel,Finish::Metal);
    shell.box({0,2.75f,.155f},{.91f,.079f,.044f},mint,Finish::Light);
    level.fixed.add(shell,room);

    Entity release;
    release.key="executive.release";
    release.use=Use::ClockRelease;
    release.label="Toggle bunker door";
    release.bounds={room.at({1.21f,1.47f,.08f}),{.72f,.51f,.16f}};
    release.parts.box({0,0,-.04f},{.72f,.51f,.08f},steel,Finish::Enamel);
    release.parts.mark({{0,.121f,.006f}},{.56f,.127f},"EXIT",mint);
    release.parts.box({0,-.081f,.04f},{.57f,.111f,.08f},amber,Finish::Brushed);
    level.add(std::move(release));

    const Pose end=room.at({0,0,8},ry(PI));
    Parts console;
    console.box({0,1.81f,.08f},{4.28f,2.02f,.16f},steel,Finish::Metal);
    console.box({0,1.81f,.17f},{4.03f,1.8f,.04f},rgb(0x0d3032),Finish::Enamel);
    console.mark({{0,2.49f,.2f}},{3.6f,.197f},"BUNKER   /   OPERATIONS",mint,true);
    for (int i=-8;i<=8;++i)
        console.box({i*.22f,1.74f,.195f},{.009f,1.21f,.01f},green,Finish::Ink);
    for (int i=-3;i<=3;++i)
        console.box({0,1.74f+i*.19f,.195f},{3.67f,.009f,.01f},green,Finish::Ink);
    V previous{-1.57f,1.45f,.221f};
    for (V node : {V{-.96f,2.16f,.221f},V{-.4f,1.8f,.221f},V{.36f,1.8f,.221f},
                   V{.91f,1.34f,.221f},V{1.6f,2.06f,.221f}}) {
        console.rod(previous,node,.014f,mint,Finish::Light,6);
        console.cylinder(node,.061f,.037f,amber,Finish::Light,rx(PI*.5f),8);
        previous=node;
    }
    console.box({0,.833f,.69f},{4.57f,.121f,1.34f},steel,Finish::Brushed);
    console.box({0,.84f,1.364f},{4.5f,.047f,.02f},amber,Finish::Enamel);
    for (float side : {-1.f,1.f}) {
        console.box({side*1.65f,.4f,.63f},{.89f,.8f,1.08f},steel,Finish::Gunmetal);
        console.box({side*1.62f,1.18f,.76f},{.98f,.58f,.64f},green,Finish::Metal);
        console.box({side*1.62f,1.28f,1.09f},{.79f,.18f,.03f},ebony,Finish::Enamel);
        for (int i=-4;i<=4;++i)
            console.box({side*1.62f+i*.08f,1.28f,1.11f},{.023f,i%2 ? .07f : .127f,.015f},mint,Finish::Light);
        for (int i=-1;i<=1;++i)
            console.cylinder({side*1.62f+i*.27f,1.042f,1.115f},.081f,.094f,ebony,Finish::Rubber,rx(.5f*PI));
        console.rod({side*1.99f,1.43f,.55f},{side*2.15f,2.22f,.55f},.018f,marble,Finish::Metal);
        for (int i=0;i<6;++i)
            console.box({side*(.21f+i*.13f),.929f,1.09f},{.096f,.072f,.14f},i==4 ? amber : marble,Finish::Plastic);
    }
    level.fixed.add(console,end);
    level.solids.push_back({end.at({0,.75f,.69f}),{4.57f,1.5f,1.38f}});
    level.lights.push_back({end.point({0,1.89f,.6f}),mint,3,.6f});

    for (int i=0;i<2;++i) {
        const Pose bunk=room.at({3.31f,0,2.7f+2.55f*i},ry(-PI*.5f));
        Parts bed;
        for (float x : {-1.06f,1.06f}) for (float z : {-.48f,.48f})
            bed.cylinder({x,1.09f,z},.037f,2.18f,steel,Finish::Metal,identity,6);
        for (float y : {.42f,1.53f}) {
            bed.box({0,y,0},{2.18f,.12f,1.03f},steel,Finish::Metal);
            bed.box({0,y+.14f,0},{2.03f,.17f,.94f},marble,Finish::Cloth);
            bed.box({-.29f,y+.179f,0},{1.49f,.19f,.97f},green,Finish::Cloth,.035f);
            bed.box({-.8f,y+.277f,0},{.105f,.023f,.94f},marble,Finish::Cloth);
            bed.box({.764f,y+.295f,0},{.424f,.15f,.78f},marble,Finish::Cloth,.06f);
        }
        bed.rod({-1.06f,2.12f,.48f},{1.06f,2.12f,.48f},.031f,steel,Finish::Metal);
        level.fixed.add(bed,bunk);
        level.solids.push_back({bunk.at({0,1.09f,0}),{2.2f,2.18f,1.06f}});

        const Pose rack=room.at({-3.39f,0,2.7f+2.55f*i},ry(PI*.5f));
        Parts supplies;
        for (float side : {-1.f,1.f}) supplies.box({side*1.04f,1.23f,0},{.08f,2.46f,.91f},steel,Finish::Metal);
        for (int row=0;row<3;++row) {
            const float y=.18f+.71f*row;
            supplies.box({0,y,0},{2.1f,.075f,.89f},steel,Finish::Metal);
            for (float x : {-.49f,.49f}) {
                supplies.box({x,y+.32f,0},{.91f,.56f,.76f},i ? green : mahogany,Finish::Wood);
                for (float side : {-1.f,1.f})
                    supplies.box({x+side*.336f,y+.32f,0},{.055f,.57f,.78f},ebony,Finish::Metal);
                supplies.mark({{x,y+.32f,.387f}},{.51f,.11f},i ? "RATIONS" : "COFFEE",marble,true);
            }
        }
        supplies.box({0,2.33f,0},{2.08f,.1f,.91f},amber,Finish::Enamel);
        level.fixed.add(supplies,rack);
        level.solids.push_back({rack.at({0,1.23f,0}),{2.16f,2.46f,.92f}});
    }
}

void royalLift(Level &level) {
    const Pose rear{{0,0,46},ry(PI)};
    level.wall(rear,{0,3.4f,-.1f},{20,6.8f,.2f},walnut,Finish::Wood);
    Parts backdrop;
    backdrop.box({0,3.46f,.07f},{19.9f,6.3f,.14f},midnight,Finish::Cloth);
    border(backdrop,{0,3.4f,.17f},19.3f,6.16f,.075f,.13f,gold);
    backdrop.companySign({{0,4.68f,.242f}},4.18f);
    border(backdrop,{0,4.68f,.247f},4.21f,1.52f,.051f,.082f,gold);
    level.fixed.add(backdrop,rear);
    for (float side : {-1.f,1.f}) {
        pilaster(level,rear.at({side*2.85f,0,.14f}));
        pilaster(level,rear.at({side*8.46f,0,.14f}));
        const Pose bay = rear.at({side*5.65f,0,.14f});
        Parts drape;
        curtain(drape,-side,wine);
        curtain(drape,side,rgb(0x203967));
        drape.rod({-2.25f,6,.37f},{2.25f,6,.37f},.078f,gold,Finish::Metal,16);
        drape.box({0,5.88f,.53f},{4.25f,.31f,.16f},rgb(0x203967),Finish::Cloth,.048f);
        drape.box({0,5.73f,.622f},{4.26f,.043f,.04f},gilt,Finish::Metal);
        level.fixed.add(drape,bay);
        level.solids.push_back({bay.at({0,3,.32f}),{4.48f,6,.64f}});
    }

    Entity lift;
    lift.key = "executive/lift";
    lift.use = Use::Executive;
    lift.value = -1;
    lift.label = "Main office";
    lift.bounds = {rear.at({0,1.67f,.39f}),{3.24f,3.34f,.5f}};
    Parts &p = lift.parts;
    p.box({0,0,-.093f},{3.24f,3.34f,.314f},ebony,Finish::Wood,.04f);
    border(p,{0,0,.11f},2.75f,2.88f,.17f,.18f,gold);
    border(p,{0,0,.17f},2.67f,2.8f,.04f,.13f,bronze);
    for (float side : {-1.f,1.f}) {
        p.box({side*.672f,0,.098f},{1.332f,2.84f,.062f},gold,Finish::Brushed);
        border(p,{side*.672f,0,.143f},1.086f,2.52f,.026f,.04f,bronze);
        p.box({side*.672f,0,.164f},{.43f,.43f,.036f},bronze,Finish::Metal,0,rz(PI*.25f));
        p.box({side*.672f,0,.185f},{.33f,.33f,.025f},gilt,Finish::Metal,0,rz(PI*.25f));
    }
    p.box({0,1.45f,.221f},{1.97f,.37f,.056f},midnight,Finish::Enamel,.019f);
    p.mark({{0,1.45f,.256f}},{1.69f,.2f},"Main office",WHITE);
    level.add(std::move(lift));
    level.landmarks.push_back({"Executive office",{{1.44f,1.62f,44.22f},ry(.16f)}});
}

void chandelier(Level &level) {
    Parts &p = level.fixed;
    const Pose centre{{0,0,36}};
    p.loft(centre,{{4.16f,.061f,.061f},{4.48f,.33f,.33f},{4.62f,.29f,.29f},
           {5.12f,.115f,.115f},{5.32f,.25f,.25f},{5.65f,.067f,.067f},
           {6.42f,.065f,.065f},{6.58f,.39f,.39f}},gold,Finish::Metal,24,1);
    for (int tier=0;tier<2;++tier) {
        const int count = tier ? 10 : 16;
        const float radius = tier ? .98f : 1.77f;
        const float height = tier ? 5.34f : 4.65f;
        for (int i=0;i<count;++i) {
            const float angle = 2*PI*i/count;
            const Pose arm = centre.at({0,height,0},ry(angle));
            const V cup = arm.point({radius,0,0});
            const V bend = arm.point({radius*.72f,-.27f,0});
            p.rod(arm.pos,bend,.046f,gold,Finish::Metal);
            p.rod(bend,cup,.046f,gold,Finish::Metal);
            p.rod(cup,centre.point(rotate(ry(angle+2*PI/count),{radius,height,0})),.028f,gilt,Finish::Metal);
            p.cylinder(cup,.066f,.127f,gold,Finish::Metal,identity,12,2.1f);
            p.cylinder(cup+up*.18f,.053f,.26f,marble,Finish::Ceramic);
            p.ball(cup+up*.37f,{.127f,.23f,.127f},flame,Finish::Light,identity,10);
            for (V hook : {cup,bend}) {
                p.rod(hook,hook-up*.12f,.013f,gilt,Finish::Metal);
                p.loft({hook},{{-.43f,.009f,.009f},{-.24f,.074f,.074f},{-.12f,.025f,.025f}},
                       rgb(0xd7edff),Finish::Chrome,6,1);
            }
        }
    }
    level.lights.push_back({{0,4.84f,36},flame,11,.99f});
    for (float x : {-5.f,5.f}) for (float z : {30.f,42.f})
        level.lights.push_back({{x,6.2f,z},rgb(0xffedcf),7,.74f});
}

} // namespace

Parts pendulum() {
    Parts p;
    p.box({0,-.775f,0},{.035f,1.55f,.033f},gilt,Finish::Metal);
    p.cylinder({0,-1.546f,.01f},.24f,.06f,gold,Finish::Metal,rx(.5f*PI),28,.91f);
    p.cylinder({0,-1.546f,.059f},.183f,.04f,gilt,Finish::Brushed,rx(.5f*PI),24,.68f);
    p.cylinder({0,-1.546f,.09f},.057f,.031f,bronze,Finish::Metal,rx(.5f*PI));
    return p;
}

Pose slideClock(Pose home,float fraction) {
    return home.at({clockTravel*fraction*fraction*(3-2*fraction),0,0});
}

bool clockBlocked(Pose home,V eye) {
    // Include the player capsule along the entire rail, on both sides of the threshold.
    const V local=home.local(eye);
    return local.x>-.9f && local.x<clockTravel+.9f && std::abs(local.z)<.58f;
}

void addExecutive(Level &level) {
    floorAndCeiling(level);
    gallery(level,{{-10,0,36},ry(PI*.5f)},{Bay::Archives,Bay::Trophies,Bay::Landscape,Bay::Standard});
    gallery(level,{{10,0,36},ry(-PI*.5f)},{Bay::Library,Bay::Founder,Bay::Clock,Bay::Library});
    level.wall({}, {0,3.4f,25.9f},{20,6.8f,.2f},walnut,Finish::Wood);
    commandWall(level);
    trophyRoom(level);
    bunker(level);
    royalLift(level);
    chandelier(level);
    addThrone(level);
}

} // namespace office
