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
    p.box({0,2.98f,.152f},{.96f,3.12f,.294f},walnut,Finish::Wood,.028f);
    p.box({0,2.68f,.311f},{.72f,2.18f,.061f},ebony,Finish::Wood);
    border(p,{0,2.68f,.353f},.74f,2.18f,.032f,.037f,gold);
    p.box({0,2.94f,.367f},{.035f,1.57f,.033f},gilt,Finish::Metal);
    p.cylinder({0,2.174f,.385f},.254f,.06f,gold,Finish::Metal,rx(.5f*PI),28,.91f);
    p.cylinder({0,2.174f,.434f},.183f,.04f,gilt,Finish::Brushed,rx(.5f*PI),24,.68f);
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

enum class Bay { Library, Founder, Clock, Archives, Landscape, Standard };

void gallery(Level &level, Pose wall, std::array<Bay,4> bays) {
    level.wall(wall,{0,3.4f,-.1f},{20,6.8f,.2f},walnut,Finish::Wood);
    Parts trim;
    trim.box({0,3.61f,.029f},{20,4.96f,.058f},midnight,Finish::Cloth);
    for (float y : {.16f,1.15f,6.07f,6.48f}) {
        trim.box({0,y,.087f},{20,.2f,.174f},mahogany,Finish::Wood,.025f);
        trim.box({0,y+.04f,.18f},{20,.031f,.033f},gold,Finish::Metal);
    }
    level.fixed.add(trim,wall);
    level.solids.push_back({wall.at({0,.625f,.09f}),{20,1.25f,.18f}});
    for (int i=-2;i<=2;++i) pilaster(level,wall.at({4.55f*i,0,0}));
    for (int i=0;i<4;++i) {
        const Pose bay = wall.at({(i-1.5f)*4.55f,0,.06f});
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
        case Bay::Clock:
            longcase(art);
            level.fixed.add(art,bay);
            level.clocks.push_back(bay.at({0,4.36f,.52f}));
            break;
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

void addExecutive(Level &level) {
    floorAndCeiling(level);
    gallery(level,{{-10,0,36},ry(PI*.5f)},{Bay::Archives,Bay::Landscape,Bay::Library,Bay::Standard});
    gallery(level,{{10,0,36},ry(-PI*.5f)},{Bay::Library,Bay::Founder,Bay::Clock,Bay::Library});
    level.wall({}, {0,3.4f,25.9f},{20,6.8f,.2f},walnut,Finish::Wood);
    commandWall(level);
    royalLift(level);
    chandelier(level);
    addThrone(level);
}

} // namespace office
