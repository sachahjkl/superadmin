#include "research.hpp"

namespace office::research {
namespace {

constexpr Color teal=rgb(0x146565), steel=rgb(0x899799), ink=rgb(0x21333c);
constexpr Color yellow=rgb(0xffbf32), orange=rgb(0xff692e), ice=rgb(0x8be8de);
constexpr Color white=rgb(0xf5f2df), concrete=rgb(0xbabdb6);

void sign(Level &l,Pose face,Vector2 size,string text,Color color=white) {
    l.signs.push_back({face,size,std::move(text),color,true,0,{}});
}

void hall(Level &l) {
    auto &p=l.fixed;
    l.wall({},{0,-.1f,73.5f},{22,.2f,23},rgb(0x586566),Finish::Concrete);
    l.wall({},{0,6.5f,73.5f},{22,.2f,23},ink,Finish::Ceiling);
    l.wall({},{0,3.2f,62.06f},{22,6.4f,.12f},concrete,Finish::Concrete);
    l.wall({},{0,4.425f,84.94f},{2.8f,3.95f,.12f},concrete,Finish::Concrete);
    for (float s:{-1.f,1.f}) {
        l.wall({},{6.2f*s,3.2f,84.94f},{9.6f,6.4f,.12f},concrete,Finish::Concrete);
        l.wall({},{10.94f*s,3.2f,69},{.12f,6.4f,14},concrete,Finish::Concrete);
        l.wall({},{10.94f*s,3.2f,82.5f},{.12f,6.4f,5},concrete,Finish::Concrete);
        l.wall({},{10.94f*s,4.75f,78},{.12f,3.3f,4},concrete,Finish::Concrete);
        Pose door{{10.88f*s,0,78},ry(-s*PI/2)};
        Parts trim;
        for (float x:{-2.12f,2.12f}) {
            trim.box({x,1.55f,.06f},{.24f,3.1f,.12f},teal,Finish::Enamel);
            trim.box({x,1.38f,.126f},{.18f,.52f,.014f},yellow,Finish::Tape);
        }
        trim.box({0,3.5f,.06f},{4.48f,.8f,.12f},ink,Finish::Enamel);
        trim.box({0,3.16f,.127f},{3.92f,.04f,.02f},white,Finish::Light);
        p.add(trim,door);
        sign(l,door.at({0,3.54f,.125f}),{3.8f,.37f},s<0?"FORKS":"CHAIR CIRCUIT");
        p.box({s*6.2f,1,84.85f},{9.6f,2,.06f},teal,Finish::Enamel);
        p.box({s*1.5f,1.225f,84.79f},{.2f,2.45f,.08f},yellow,Finish::Enamel);
        p.box({s*1.36f,.004f,81.4f},{.065f,.008f,6.8f},yellow,Finish::Tape);
        p.box({s*6.1f,.004f,78},{9.4f,.008f,.065f},yellow,Finish::Tape);
        sign(l,{{s*3.4f,.014f,78.55f},rx(-PI/2)},{2.95f,.42f},s<0?"<  FORKS":"CHAIRS  >",white);
    }
    p.box({0,2.86f,84.8f},{3.2f,.82f,.16f},ink,Finish::Enamel);
    sign(l,{{0,2.86f,84.71f},ry(PI)},{2.8f,.42f},"LIFT",yellow);
    p.box({0,2.25f,62.16f},{21.76f,4.5f,.08f},teal,Finish::Enamel);
    p.companySign({{0,2.35f,62.27f}},5.6f);
    p.box({-8.45f,2.35f,62.22f},{1.28f,1.14f,.04f},yellow,Finish::Enamel);
    sign(l,{{-8.45f,2.35f,62.25f}},{1.1f,.76f},"-1",ink);
    constexpr Pose title{{-5.8f,2.35f,62.21f}};
    sign(l,title.at({0,.805f,0}),{3.5f,.29f},"PARIS");
    sign(l,title,{3.5f,.96f},"R&D");
    sign(l,title.at({0,-.78f,0}),{3.5f,.24f},"RESTRICTED ACCESS",yellow);

    for (int i=-7;i<=7;++i) {
        const auto color=std::abs(i)==7?yellow:steel;
        float width=std::abs(i)==7?.07f:.022f;
        p.box({float(i),.002f,71},{width,.004f,14},color,Finish::Tape);
        p.box({0,.003f,71.f+i},{14,.006f,width},color,Finish::Tape);
    }
    for (int i=0;i<16;++i) {
        Q turn=ry(i*PI/8);
        p.box(field-up*3.19f+rotate(turn,{0,0,2.35f}),{.72f,.006f,.095f},yellow,Finish::Tape,0,turn);
    }
    sign(l,{{0,.014f,74.18f},rx(-PI/2)},{3.8f,.32f},"KEEP CLEAR",yellow);
    for (float z:{64.f,71.f,78.f,83.f}) {
        p.box({0,6.19f,z},{21.76f,.42f,.18f},steel,Finish::Metal);
        p.box({0,6,z},{21.76f,.08f,.38f},ink,Finish::Metal);
        for (float x:{-4.9f,4.9f}) {
            p.box({x,5.87f,z},{3.8f,.18f,.66f},ink,Finish::Metal);
            for (float offset:{-.17f,.17f})
                p.box({x,5.76f,z+offset},{3.6f,.06f,.19f},white,Finish::Light);
            l.lights.push_back({{x,5.53f,z},rgb(0xfff6e2),9,.93f});
        }
    }
    for (float s:{-1.f,1.f}) {
        p.box({s*9.9f,5.57f,73.5f},{1.04f,.74f,22.72f},steel,Finish::Brushed);
        for (float z:{64.f,68.f,72.f,76.f,80.f,84.f})
            p.box({s*9.9f,5.57f,z},{1.1f,.78f,.1f},ink,Finish::Metal);
        p.rod({s*9,5.55f,62.12f},{s*9,5.55f,84.88f},.12f,orange,Finish::Enamel);
    }
}

void crane(Level &l) {
    auto &p=l.fixed;
    for (float s:{-1.f,1.f}) {
        l.wall({},{s*7.9f,5.72f,71},{.46f,.48f,17.6f},ink,Finish::Metal);
        p.box({s*7.9f,5.39f,71},{.76f,.28f,2.14f},yellow,Finish::Enamel);
        l.wall({},{0,5.16f,71+s*.62f},{16.2f,.48f,.31f},yellow,Finish::Enamel);
        p.box({0,4.94f,71+s*.62f},{16.2f,.075f,.42f},ink,Finish::Gunmetal);
        for (float x:{-6.f,6.f})
            p.box({x,5.18f,71+s*.784f},{1.32f,.21f,.02f},ink,Finish::Tape);
        p.rod({s*.49f,4.99f,71},{s*.72f,4.44f,71},.055f,steel,Finish::Metal);
    }
    sign(l,{{0,5.17f,71.782f}},{4,.27f},"MISTRAL",ink);
    sign(l,{{3.7f,5.17f,71.782f}},{2.5f,.23f},"MAX LOAD 5 t",ink);
    p.box({0,5.08f,71},{1.55f,.68f,1.18f},teal,Finish::Enamel);
    p.cylinder(magnet+up*.47f,.84f,.27f,ink,Finish::Gunmetal,identity,20,.71f);
    p.cylinder(magnet+up*.23f,1.12f,.34f,yellow,Finish::Enamel,identity,24);
    p.cylinder(magnet+up*.045f,1.04f,.09f,ink,Finish::Metal,identity,24);
    for (int i=0;i<12;++i) {
        Q q=ry(i*PI/6);
        p.box(magnet+rotate(q,{0,.23f,1.108f}),{.16f,.31f,.038f},ink,Finish::Tape,0,q);
    }
    l.solids.push_back({{magnet+up*.3f},{1.94f,.6f,1.94f}});
}

void portal(Level &l,V centre,bool first) {
    Pose frame{centre,ry(first?PI/2:-PI/2)};
    Color glow=first?ice:orange;
    float half=portalHeight/2;
    Parts p;
    for (float s:{-1.f,1.f}) {
        float x=s*(portalWidth/2+.19f);
        l.wall(frame,{x,0,.19f},{.38f,portalHeight,.46f},ink,Finish::Metal);
        p.box({x-s*.13f,0,.428f},{.074f,portalHeight,.025f},glow,Finish::Light);
        if (first) {
            for (float y:{-.95f,0.f,.95f})
                p.box({x+s*.05f,y,.45f},{.23f,.69f,.1f},teal,Finish::Enamel,.018f);
        } else {
            p.rod({x+s*.044f,-half,.415f},{x+s*.044f,half,.415f},.111f,steel,Finish::Brushed);
            for (int i=-3;i<=3;++i)
                p.cylinder({x+s*.044f,i*.375f,.415f},.135f,.105f,orange,Finish::Enamel);
        }
        p.box({s*1.18f,.007f-half,1.6f},{.05f,.012f,2.34f},glow,Finish::Tape);
    }
    l.wall(frame,{0,half+.28f,.19f},{portalWidth+.76f,.56f,.46f},first?teal:ink,Finish::Enamel);
    p.box({0,half+.06f,.428f},{portalWidth+.335f,.074f,.025f},glow,Finish::Light);
    p.box({-.98f,half+.31f,.43f},{.38f,.36f,.02f},white,Finish::Enamel);
    l.fixed.add(p,frame);
    sign(l,frame.at({-.98f,half+.31f,.447f}),{.3f,.25f},first?"A":"B",ink);
    sign(l,frame.at({.36f,half+.31f,.428f}),{2,.23f},first?"TO B":"TO A");
    l.lights.push_back({frame.point({0,half,.77f}),glow,4,.58f});
}

void printer(Level &l) {
    Pose base{bed};
    auto &p=l.fixed;
    l.wall(base,{0,-.36f,0},{2.74f,.56f,2.6f},teal,Finish::Enamel);
    l.wall(base,{0,-.04f,0},{2.32f,.08f,2.32f},ink,Finish::Brushed);
    for (float s:{-1.f,1.f}) {
        p.box(base.point({s*1.04f,.002f,0}),{.04f,.004f,2.1f},yellow,Finish::Tape);
        p.box(base.point({0,.003f,s*1.04f}),{2.1f,.006f,.04f},yellow,Finish::Tape);
        for (float z:{-1.17f,1.17f})
            l.wall(base,{s*1.26f,1.26f,z},{.2f,2.68f,.24f},ink,Finish::Metal);
        p.box(base.point({s*1.22f,2.57f,0}),{.26f,.26f,2.6f},steel,Finish::Brushed);
        p.rod(base.point({s*1.1f,2.56f,-1.15f}),base.point({s*1.1f,2.56f,1.15f}),.047f,white,Finish::Light);
    }
    l.wall(base,{0,2.65f,1.17f},{2.74f,.43f,.28f},teal,Finish::Enamel);
    sign(l,base.at({-.38f,2.65f,1.32f}),{1.78f,.19f},"3D PRINTER");
    p.box(base.point({.95f,2.65f,1.32f}),{.67f,.28f,.02f},white,Finish::Enamel);
    sign(l,base.at({.95f,2.65f,1.337f}),{.57f,.15f},"P-01",ink);
    sign(l,base.at({0,-.34f,1.31f}),{1.94f,.14f},"CLEAR BED BEFORE PRINTING",yellow);
    l.wall(base,{0,2.57f,-.5f},{2.46f,.17f,.23f},steel,Finish::Metal);
    p.box(base.point({.46f,2.49f,-.5f}),{.52f,.51f,.48f},orange,Finish::Enamel,.036f);
    p.cylinder(base.point({.46f,2.16f,-.5f}),.048f,.18f,yellow,Finish::Metal,identity,10,3);
    p.rod(base.point({.46f,2.71f,-.5f}),base.point({.46f,3.19f,-.5f}),.058f,ink,Finish::Rubber);
    p.rod(base.point({.46f,3.19f,-.5f}),base.point({1.26f,2.66f,-1.17f}),.058f,ink,Finish::Rubber);
    l.lights.push_back({base.point({0,2.2f,.6f}),ice,3.4f,.7f});
}

void console(Level &l,V origin,bool print) {
    Pose base{origin};
    l.wall(base,{0,.49f,0},{1.97f,.98f,.7f},teal,Finish::Enamel,.034f);
    l.wall(base,{0,1.165f,0},{2.16f,.37f,.8f},ink,Finish::Metal,.024f);
    l.wall(base,{0,1.92f,-.19f},{2.16f,1.14f,.22f},ink,Finish::Enamel,.035f);
    l.screens.push_back({base.at({0,1.92f,-.073f}),{2,1},Display::Research,{},print ? 1 : 0});
    for (int i=0;i<5;++i)
        l.fixed.box(base.point({-.58f,.33f+i*.055f,.354f}),{.48f,.023f,.015f},ink,Finish::Metal);
    l.fixed.froment(base.at({.47f,.45f,.354f}),.72f);
    auto button=[&](int slot,Control control,const char *key,const char *label,const char *legend,Color color) {
        Entity e;
        e.key=string("research.")+key;
        e.label=label;
        e.use=Use::Research;
        e.value=control;
        e.material=Finish::Metal;
        e.bounds={base.at({slot*.68f,1.165f,.46f}),{.61f,.31f,.12f}};
        e.parts.box({0,0,-.034f},{.61f,.31f,.052f},steel,Finish::Brushed,.011f);
        e.parts.cylinder({-.175f,0,.008f},.112f,.035f,ink,Finish::Rubber,rx(PI/2),16);
        e.parts.cylinder({-.175f,0,.04f},.081f,.046f,color,Finish::Enamel,rx(PI/2),16);
        e.parts.mark({{.1f,0,-.005f}},{.32f,.067f},legend,ink,true);
        l.add(std::move(e));
    };
    if (print) {
        button(-1,Previous,"previous","Previous model","PREV",white);
        button(0,Next,"next","Next model","NEXT",white);
        button(1,Print,"print","Print model","PRINT",orange);
    } else {
        button(-1,Gravity,"gravity","Toggle gravity","GRAVITY",ice);
        button(0,Magnet,"magnet","Toggle magnet","MAGNET",yellow);
        button(1,TogglePortals,"portals","Toggle portals","PORTALS",orange);
    }
}

} // namespace

void build(Level &level) {
    hall(level);
    crane(level);
    portal(level,west,true);
    portal(level,east,false);
    printer(level);
    console(level,{-2.95f,0,75.4f},false);
    console(level,{3.68f,0,66.9f},true);
}

} // namespace office::research
