#pragma once
#include "lift.hpp"

namespace office::lift {

inline void executivePlaque(Entity &button) {
    constexpr Color gold=rgb(0xffce56), velvet=rgb(0x421537), ink=rgb(0x282e2d);
    const Q axis=rx(PI*.5f);
    const float width=button.bounds.size.x;
    const bool wide=width>.5f;
    Parts &p=button.parts;
    p.box({0,0,.038f},{width,.44f,.044f},gold,Finish::Brushed,.016f);
    p.box({0,0,.013f},{width-.027f,.413f,.012f},velvet,Finish::Enamel,.005f);
    p.mark({{0,.137f,.004f},ry(PI)},{width-.06f,wide ? .069f : .044f},"Executive office",gold);
    p.cylinder({0,-.045f,0},.133f,.018f,gold,Finish::Brushed,axis,40);
    p.cylinder({0,-.045f,-.012f},.116f,.009f,ink,Finish::Rubber,axis,40);
    p.cylinder({0,-.045f,-.029f},.106f,.03f,gold,Finish::Metal,axis,40);
    p.cylinder({0,-.045f,-.045f},.087f,.006f,velvet,Finish::Enamel,axis,40);
    p.box({0,-.082f,-.051f},{.096f,.012f,.008f},gold,Finish::Brushed,.003f);
    for (float side:{-1.f,1.f}) {
        const V tip{side*.057f,-.019f,-.051f};
        const V foot{side*.041f,-.068f,-.051f};
        p.rod(tip,foot,.007f,gold,Finish::Brushed);
        p.rod(foot,{0,.006f,-.051f},.007f,gold,Finish::Brushed);
        p.ball(tip,{.019f,.019f,.015f},gold,Finish::Metal);
        if (wide) {
            p.box({side*.235f,-.045f,.004f},{.137f,.006f,.006f},gold,Finish::Brushed);
            p.box({side*.319f,-.045f,.002f},{.023f,.023f,.009f},gold,Finish::Brushed,.002f,rz(PI*.25f));
        }
    }
    p.ball({0,.006f,-.051f},{.021f,.021f,.016f},gold,Finish::Metal);
}

inline void cabin(Level &level,Deck deck) {
    constexpr Color brass=rgb(0xd5a659), dark=rgb(0x19282b), lamp=rgb(0xffedbf), wood=rgb(0x85482d);
    const Pose base{sill(deck)};
    const bool executive=deck==Deck::Executive;
    const string keyPrefix=prefix(deck);
    auto button=[&](Button code,string key,string text,V at,V size)->Entity& {
        Entity e;
        e.key=keyPrefix+key;
        e.label=text;
        e.use=Use::Lift;
        e.value=code;
        e.bounds={base.at(at),size};
        level.add(std::move(e));
        return level.objects.back();
    };
    Parts p;
    const auto wall=[&](V at,V size,Color color,Finish finish) {
        level.wall(base,at,size,color,finish);
    };
    if (deck!=Deck::Staff) wall({0,-.08f,1.48f},{2.8f,.16f,3},dark,Finish::Stone);
    wall({0,2.52f,1.2f},{2.8f,.12f,2.8f},dark,Finish::Metal);
    wall({0,1.24f,2.43f},{2.8f,2.48f,.16f},dark,Finish::Metal);
    wall({0,2.47f,0},{2.8f,.34f,.34f},dark,Finish::Metal);
    p.box({0,.003f,1.24f},{2.33f,.006f,2.22f},rgb(0x195352),Finish::Carpet);
    p.box({0,.005f,0},{1.4f,.01f,.26f},brass,Finish::Brushed);
    for (float z:{-.065f,0.f,.065f}) p.box({0,.011f,z},{1.4f,.003f,.012f},dark,Finish::Metal);
    for (float side:{-1.f,1.f}) {
        wall({side*1.27f,1.23f,1.3f},{.2f,2.46f,2.4f},wood,Finish::Wood);
        for (float z:{-.108f,.108f})
            wall({side*1.045f,1.15f,z},{.71f,2.3f,.11f},executive ? brass : dark,Finish::Brushed);
        auto &door=button(Call,side<0 ? "doors" : "right","Call lift",
                          {side*.345f,1.15f,0},{.69f,2.30f,.092f});
        level.liftDoors[int(deck)][side>0]=int(level.objects.size())-1;
        door.parts.box({},{.689f,2.30f,.088f},executive ? brass : rgb(0xb7bfbc),Finish::Brushed,.009f);
        for (float face:{-.046f,.046f}) {
            door.parts.box({-side*.324f,0,face},{.033f,2.29f,.004f},dark,Finish::Rubber);
            door.parts.box({0,-.96f,face},{.63f,.19f,.004f},dark,Finish::Metal);
            door.parts.box({0,.22f,face},{.24f,.24f,.004f},dark,Finish::Metal,0,rz(PI*.25f));
            door.parts.box({0,.22f,face*1.08f},{.16f,.16f,.004f},brass,Finish::Metal,0,rz(PI*.25f));
        }
        p.box({side*1.13f,1.22f,1.25f},{.044f,2.44f,2.14f},wood,Finish::Wood);
        for (int i=0;i<6;++i)
            p.box({side*1.106f,1.23f,.23f+i*.41f},{.012f,2.42f,.018f},brass,Finish::Brushed);
        for (float y:{.115f,2.32f})
            p.box({side*1.10f,y,1.25f},{.023f,.18f,2.15f},brass,Finish::Brushed);
        for (float z:{.48f,1.97f})
            p.rod({side*1.12f,.93f,z},{side*1.015f,.93f,z},.022f,brass,Finish::Metal);
        p.rod({side*1.015f,.93f,.34f},{side*1.015f,.93f,2.11f},.036f,brass,Finish::Chrome);
        p.box({side*.69f,2.425f,1.2f},{.34f,.047f,1.97f},lamp,Finish::Light,.016f);
        p.box({side*.98f,.007f,1.24f},{.025f,.004f,2.16f},brass,Finish::Metal);
    }
    for (float x:{-.24f,-.12f,0.f,.12f,.24f})
        p.box({x,2.44f,1.2f},{.045f,.055f,1.74f},brass,Finish::Metal);
    p.box({.46f,1.35f,2.30f},{1.10f,1.66f,.075f},brass,Finish::Brushed);
    p.box({.46f,1.35f,2.25f},{1.02f,1.58f,.04f},rgb(0x091315),Finish::Rubber);
    for (float x:{.045f,.875f}) p.box({x,1.35f,2.208f},{.028f,1.56f,.03f},brass,Finish::Chrome);
    p.box({-.62f,1.325f,2.29f},{.92f,1.63f,.10f},brass,Finish::Metal,.026f);
    p.box({-.62f,1.335f,2.228f},{.855f,1.56f,.04f},dark,Finish::Enamel,.02f);
    p.box({-.62f,1.85f,2.195f},{.81f,.42f,.032f},rgb(0x081919),Finish::Rubber);
    p.box({0,2.373f,.18f},{1.28f,.16f,.04f},dark,Finish::Enamel);
    auto control=[&](Button code,string key,string text,string mark,float x,float y,float width) {
        auto &e=button(code,key,text,{x,y,2.17f},{width,.215f,.064f});
        e.parts.box({},{width,.215f,.064f},brass,Finish::Brushed,.02f);
        e.parts.box({0,0,-.034f},{width-.026f,.189f,.012f},code==Go ? rgb(0x117464) : dark,Finish::Enamel,.008f);
        if (code==Research) {
            e.parts.box({.196f,0,-.044f},{.145f,.14f,.008f},brass,Finish::Brushed);
            e.parts.mark({{.196f,0,-.05f},ry(PI)},{.121f,.079f},"-1",dark);
            e.parts.mark({{-.083f,0,-.042f},ry(PI)},{.34f,.085f},mark,lamp);
        } else {
            e.parts.mark({{0,0,-.042f},ry(PI)},{width-.046f,.085f},mark,lamp);
        }
    };
    control(Previous,"previous","Previous floor","-",-.417f,1.47f,.37f);
    control(Next,"next","Next floor","+",-.823f,1.47f,.37f);
    control(Go,"go","Ride to selected floor","GO",-.417f,1.21f,.37f);
    control(Open,"open","Open doors","OPEN",-.823f,1.21f,.37f);
    auto &royal=button(Office,"office","Ride to executive office",{-.62f,.838f,2.148f},{.78f,.44f,.12f});
    executivePlaque(royal);
    control(Research,"research","Ride to the research floor","R&D",-.62f,.47f,.77f);
    auto &service=level.objects.back().parts;
    for (float side:{-1.f,1.f})
        service.box({side*.314f,0,-.046f},{.029f,.137f,.005f},rgb(0xff8a36),Finish::Light,0,rz(-.28f));
    auto &call=button(Call,"call","Call lift",{1.14f,1.22f,-.214f},{.19f,.38f,.085f});
    call.parts.box({},{.19f,.38f,.08f},brass,Finish::Brushed,.016f);
    call.parts.cylinder({0,-.041f,-.046f},.066f,.024f,lamp,Finish::Light,rx(PI*.5f),24);
    call.parts.mark({{0,.098f,-.044f},ry(PI)},{.16f,.047f},"CALL",dark);
    level.fixed.add(p,base);
    level.lights.push_back({base.point({0,2.23f,1.18f}),lamp,3.3f,.92f});
}

} // namespace office::lift
