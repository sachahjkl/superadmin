#include "comparison_room.hpp"

namespace office {
namespace {

constexpr Color mint=rgb(0x82e0c3), amber=rgb(0xffbf55), cream=rgb(0xffeed2);
constexpr Color ink=rgb(0x151c29), felt=rgb(0x303847), walnut=rgb(0x754836);
const Pose stage{{-30,0,74.5f},ry(PI/2)};

void shell(Level &level) {
    auto &p=level.fixed;
    level.wall({},{-20.5f,-.1f,74.5f},{19,.2f,17},rgb(0x433941),Finish::Carpet);
    level.wall({},{-20.5f,4.75f,74.5f},{19,.2f,17},ink,Finish::Ceiling);
    level.wall(stage,{0,2.325f,.075f},{17,4.65f,.15f},ink,Finish::Cloth);
    for (float side:{-1.f,1.f}) {
        level.wall(stage,{side*8.425f,2.325f,9.5f},{.15f,4.65f,19},ink,Finish::Cloth);
        for (int i=0;i<15;++i) {
            float x=-29.3f+i*1.22f;
            p.box({x,2.35f,74.5f-side*8.27f},{1.18f,3.8f,.16f},i%3?felt:rgb(0x434455),Finish::Cloth);
            p.box({x-.55f,2.35f,74.5f-side*8.17f},{.065f,3.8f,.065f},walnut,Finish::Wood);
        }
        for (int i=0;i<5;++i) {
            float z=74.5f-side*(4.78f+i*.79f);
            p.box({-29.75f,2.33f,z},{.17f,4.3f,.75f},felt,Finish::Cloth);
            p.box({-29.65f,2.33f,z},{.05f,3.76f,.055f},walnut,Finish::Wood);
        }
        p.box({-20.5f,.28f,74.5f-side*8.2f},{18.7f,.45f,.24f},walnut,Finish::Wood);
        p.box({-20.5f,.11f,74.5f-side*8.07f},{18.7f,.036f,.028f},cream,Finish::Light);
        p.box({-20.5f,4.45f,74.5f-side*7.9f},{18.7f,.4f,.94f},ink,Finish::Metal);
        p.box({-20.5f,4.24f,74.5f-side*7.75f},{18.6f,.035f,.09f},cream,Finish::Light);
        for (float x:{-25.f,-16.f})
            level.lights.push_back({{x,3.98f,74.5f-side*7.25f},cream,8,.68f});
    }
    for (int i=0;i<8;++i)
        p.box({-11.21f,2.33f,66.8f+i*1.2f},{.18f,3.92f,1.15f},felt,Finish::Cloth);
    p.box({-11.21f,2.33f,81.4f},{.18f,3.92f,2.45f},felt,Finish::Cloth);
    Pose exit{{-11.25f,3.65f,78},ry(-PI/2)};
    p.box(exit.pos,{.16f,.74f,4},ink,Finish::Enamel);
    level.signs.push_back({exit.at({0,0,.09f}),{3.5f,.32f},"LIFT VIA R&D",cream,true,0,{}});
}

void projection(Level &level) {
    auto &p=level.fixed;
    Entity screen;
    screen.key="forks.screen";
    screen.label="Compare forks";
    screen.use=Use::Forks;
    screen.bounds={stage.at({0,2.325f,.34f}),{8.24f,4.24f,.38f}};
    screen.parts.box({},screen.bounds.size,ink,Finish::Enamel,.045f);
    level.screens.push_back({screen.bounds.pose.at({0,0,.2f}),{8,4},Display::Forks,{}});
    level.add(std::move(screen));
    for (float side:{-1.f,1.f}) {
        const auto color=side<0?mint:amber;
        p.box(stage.point({4.21f*side,2.325f,.36f}),{.08f,4.08f,.055f},color,Finish::Light);
        level.lights.push_back({stage.point({3.7f*side,2.35f,1}),color,6,.55f,-1,Source::Screen});
    }
    level.landmarks.push_back({"Fork room",stage.at({0,1.62f,6.5f},rx(std::atan2(.705f,5.96f)))});
}

void sessionTree(Level &level) {
    Parts relief;
    relief.box({0,0,0},{8.9f,2.96f,.09f},ink,Finish::Enamel);
    relief.froment({{-2.49f,.31f,.05f}},3.17f);
    relief.mark({{-2.49f,-.53f,.05f}},{3.1f,.21f},"PROTOTYPE REVIEW",cream,true);
    relief.mark({{-2.49f,-.91f,.05f}},{1.4f,.15f},"PARIS",cream,true);
    auto node=[&](V at,float radius,Color color) {
        relief.cylinder(at,radius,.06f,color,Finish::Enamel,rx(PI/2),16);
        relief.cylinder(at+V{0,0,.034f},radius*.55f,.015f,ink,Finish::Metal,rx(PI/2),16);
    };
    node({-.2f,0,.1f},.23f,cream);
    relief.box({.26f,0,.069f},{.87f,.072f,.035f},cream,Finish::Light);
    for (float side:{-1.f,1.f}) {
        Color color=side>0?mint:amber;
        float y=.79f*side;
        relief.rod({.69f,0,.069f},{1.48f,y,.069f},.044f,color,Finish::Light);
        relief.box({2.28f,y,.069f},{1.65f,.075f,.035f},color,Finish::Light);
        node({1.48f,y,.1f},.155f,color);
        node({3.1f,y,.1f},.25f,color);
        relief.mark({{3.8f,y,.05f}},{.45f,.4f},side>0?"A":"B",color);
    }
    level.fixed.add(relief,{{-20.5f,2.34f,66.41f}});
}

void workbench(Level &level) {
    auto &p=level.fixed;
    Pose table=stage.at({0,0,9.4f});
    level.wall(table,{0,.75f,0},{5.4f,.1f,1.42f},walnut,Finish::Wood,.033f);
    for (float s:{-1.f,1.f}) {
        Color color=s<0?mint:amber;
        level.wall(table,{s*2.35f,.35f,0},{.16f,.7f,1.15f},ink,Finish::Metal);
        p.box(table.point({s*1.56f,.806f,0}),{2.04f,.012f,1.22f},color,Finish::Leather,0,table.rot);
        p.box(table.point({s*1.56f,.752f,.713f}),{2.04f,.045f,.012f},color,Finish::Enamel,0,table.rot);
        p.mark(table.at({s*2.29f,.815f,.32f},rx(-PI/2)),{.35f,.35f},s<0?"A":"B",ink);
        level.add(makeProp("Office chair",s<0?"forks.seat.a":"forks.seat.b",table.at({s*1.44f,.515f,1.42f})));
        p.box(table.point({s*1.44f,4.17f,0}),{2.36f,.15f,.34f},ink,Finish::Metal,0,table.rot);
        p.box(table.point({s*1.44f,4.09f,0}),{2.25f,.025f,.24f},cream,Finish::Light,0,table.rot);
        for (float dx:{-.82f,.82f})
            p.rod(table.point({s*1.44f+dx,4.24f,0}),table.point({s*1.44f+dx,4.65f,0}),.014f,ink);
        level.lights.push_back({table.point({s*1.44f,3.96f,0}),cream,5.2f,.69f});
    }
    Entity button;
    button.key="forks.compare";
    button.label="Compare forks";
    button.use=Use::Forks;
    button.material=Finish::Metal;
    button.bounds={table.at({0,.975f,.45f}),{.94f,.35f,.5f}};
    auto &panel=button.parts;
    panel.box({0,0,-.045f},{.94f,.35f,.41f},ink,Finish::Enamel,.025f);
    panel.cylinder({-.303f,0,.176f},.126f,.045f,cream,Finish::Brushed,rx(PI/2),20);
    panel.cylinder({-.303f,0,.218f},.097f,.055f,amber,Finish::Enamel,rx(PI/2),20);
    panel.mark({{.135f,0,.162f}},{.52f,.105f},"COMPARE",cream,true);
    level.add(std::move(button));
}

} // namespace

void comparisonRoom(Level &level) {
    shell(level);
    projection(level);
    sessionTree(level);
    workbench(level);
}

} // namespace office
