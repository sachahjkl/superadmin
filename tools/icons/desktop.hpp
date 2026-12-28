#pragma once
#include "../previews.hpp"
#include "../../native/icons.hpp"

namespace office::desktop {

constexpr Color steel=rgb(0xd5e4f2), ink=rgb(0x102542), gold=rgb(0xffbb27), paper=rgb(0xfff9e9);
constexpr Color green=rgb(0x41eb49), pine=rgb(0x006e33);

inline void stroke(Parts &p,V a,V b,float radius,Color color,Finish finish=Finish::Enamel) {
    p.rod(a,b,radius,color,finish,16);
    for (V v:{a,b}) p.ball(v,V{2,2,2}*radius,color,finish,identity,16);
}

inline void arc(Parts &p,V centre,float radius,float start,float end,float width,Color color,Finish finish) {
    const auto point=[&](float a) { return centre+V{std::cos(a),std::sin(a),0}*radius; };
    for (int i=0;i<32;++i) {
        const float step=(end-start)/32;
        stroke(p,point(start+i*step),point(start+(i+1)*step),width,color,finish);
    }
}

inline Parts hire() {
    Parts p;
    constexpr Color skin=rgb(0xf6ae78),hair=rgb(0x50291c);
    p.loft({},{{-50,37,18},{-47,42,21},{-36,41,20},{-24,36,17},{-17,25,14},{-12,11,11}},
           WHITE,Finish::Cloth,32);
    p.cylinder({0,-9,0},10,19,skin,Finish::Skin,identity,24);
    for (float s:{-1,1}) {
        p.loft({},{{-31,1,1,12*s,20},{-20,8,4,10*s,15},{-12,6,3,10*s,10}},
               rgb(0xe4efff),Finish::Cloth,16,.45f);
        p.ball({22*s,15,0},{9,15,9},skin,Finish::Skin);
        p.ball({23*s,15,3},{5,9,4},rgb(0xde805c),Finish::Skin);
    }
    p.loft({},{{-50,6,2,0,21},{-46,8,3,0,21},{-29,4,3,0,19},{-26,3,2,0,18}},
           ink,Finish::Cloth,16,.42f);
    p.loft({},{{-29,4,3,0,19},{-21,8,5,0,17},{-19,6,4,0,16}},rgb(0x20497c),Finish::Cloth,16,.45f);
    p.loft({},{{-8,6,6,0,5},{-5,13,12,0,3},{5,20,17},{19,22,20},{32,21,19},{40,14,13}},
           skin,Finish::Skin,36,.86f);
    p.ball({0,26,-6},{48,47,37},hair,Finish::Leather,identity,32);
    p.ball({-6,40,9},{42,20,29},hair,Finish::Leather,rz(.25f),32);
    p.ball({16,36,8},{18,19,22},hair,Finish::Leather,rz(.5f),24);
    for (float s:{-1,1}) {
        p.ball({21*s,26,6},{6,20,9},hair,Finish::Leather,rz(.12f*s));
        p.ball({9*s,17,18},{5,8,4},rgb(0x281913),Finish::Enamel);
        p.ball({9*s-1,19,20},{1.6f,1.6f,1},WHITE,Finish::Light);
        stroke(p,{5*s,25,19},{13*s,25,16},1.6f,hair,Finish::Leather);
        stroke(p,{0,3,17},{6*s,5,16},1,rgb(0x843524),Finish::Skin);
    }
    p.ball({0,12,19},{6,7,6},skin,Finish::Skin);
    for (float z:{25,29}) for (V size:{V{37,13,8},V{13,37,8}})
        p.box({31,-31,z},size,z==25?pine:green,Finish::Enamel,2.4f);
    return p;
}

inline Parts folder() {
    Parts p;
    p.box({0,0,0},{114,82,5},rgb(0xe68c11),Finish::Leather,2);
    p.box({-32,42,0},{48,16,5},gold,Finish::Leather,2.5f);
    p.box({0,-39,8},{114,6,19},rgb(0xc36a09),Finish::Leather,3);
    for (int i=0;i<4;++i) {
        const float angle=.045f+i*.072f;
        const Pose page{{0,-36,4+i*2.f},compose(rx(angle),rz(i%2?.052f:-.04f))};
        const float h=83-i*4.f;
        p.box(page.point({0,h/2,0}),{103,h,2.5f},i%2?WHITE:rgb(0xcddff3),Finish::Paper,1,page.rot);
    }
    const Pose cover{{0,-39,16},rx(.42f)};
    p.box(cover.point({0,32,0}),{115,67,6},gold,Finish::Leather,3,cover.rot);
    p.box(cover.point({0,63,2}),{112,3,3},rgb(0xffdf73),Finish::Enamel,1.5f,cover.rot);
    for (float y:{5,10})
        p.box(cover.point({0,y,3}),{108,2,1},rgb(0xe69418),Finish::Leather,.5f,cover.rot);
    p.box(cover.point({-30,46,3}),{36,13,2},paper,Finish::Paper,1,cover.rot);
    return p;
}

inline Parts chat() {
    Parts p;
    for (float s:{-1,1}) {
        Parts bubble;
        const Color face=s<0?rgb(0x8ddaff):WHITE;
        bubble.loft({},{{-25,24,5},{-22,33,10},{-13,40,13},{0,42,14},{13,40,13},{22,33,10},{25,24,5}},
                    face,Finish::Enamel,40,.64f);
        bubble.loft({},{{-40,1,1,32*s},{-32,7,5,24*s},{-18,13,9,17*s}},face,Finish::Enamel);
        for (float x:{-19,0,19})
            bubble.ball({x,0,x?13.f:14.f},{11,11,6},rgb(0x124781),Finish::Enamel,identity,24);
        p.add(bubble,{{16*s,-17*s,15*s},rz(-s*.08f)});
    }
    return p;
}

inline Parts approve() {
    Parts p;
    p.box({0,0,0},{82,104,10},rgb(0xb56a10),Finish::Leather,5);
    p.box({0,0,4},{81,103,7},gold,Finish::Enamel,3);
    p.box({0,-2,9},{69,87,5},paper,Finish::Paper,2);
    for (float y:{22,3,-16}) {
        p.box({-22,y,12},{12,12,2},rgb(0x426285),Finish::Ink,1);
        p.box({-22,y,13},{7,7,1},WHITE,Finish::Paper);
        p.box({7,y,12},{39,4,1},rgb(0x7087aa),Finish::Ink);
    }
    p.ball({0,48,9},{24,24,9},steel,Finish::Chrome,identity,24);
    p.ball({0,51,13},{9,9,3},ink,Finish::Gunmetal);
    p.box({0,39,13},{45,14,10},steel,Finish::Chrome,4);
    p.box({0,35,18},{40,4,3},rgb(0x687889),Finish::Brushed,1);
    for (float z:{17,22}) {
        const Color c=z==17?pine:green;
        stroke(p,{-14,-15,z},{7,-36,z},8,c);
        stroke(p,{7,-36,z},{50,19,z},8,c);
    }
    return p;
}

inline Parts inbox() {
    Parts p;
    constexpr Color blue=rgb(0x1e4f9b),lip=rgb(0x568de0);
    p.box({0,-32,0},{110,10,76},blue,Finish::Enamel,4);
    p.box({0,-13,-34},{109,44,8},blue,Finish::Enamel,4);
    for (float s:{-1,1}) {
        p.box({51*s,-14,0},{9,42,76},blue,Finish::Enamel,4);
        p.box({51*s,6,0},{10,5,75},lip,Finish::Metal,2.5f);
    }
    for (int i=0;i<4;++i) {
        Parts letter;
        letter.box({0,0,0},{88,55,5},i%2?paper:rgb(0xffdfa0),Finish::Paper,2);
        for (float s:{-1,1}) {
            stroke(letter,{42*s,25,2},{0,-5,2},1.6f,rgb(0xc18545),Finish::Paper);
            stroke(letter,{42*s,-25,2},{10*s,1,2},1,rgb(0xd7ae74),Finish::Paper);
        }
        letter.ball({0,-5,3},{13,13,4},rgb(0xc62d1e),Finish::Enamel);
        p.add(letter,{{0,16-i*6.f,-18+i*12.f},compose(rx(-.28f-i*.09f),rz(i%2?.06f:-.05f))});
    }
    p.box({0,-21,34},{109,28,9},blue,Finish::Enamel,4);
    p.box({0,-9,34},{109,5,10},lip,Finish::Metal,2);
    p.box({0,-22,39},{46,15,4},steel,Finish::Chrome,2);
    p.box({0,-22,41},{37,9,1},paper,Finish::Paper);
    return p;
}

inline Parts power() {
    Parts p;
    p.box({0,0,0},{101,103,24},rgb(0x566272),Finish::Gunmetal,9);
    p.box({0,0,9},{99,101,12},steel,Finish::Brushed,6);
    for (float x:{-41,41}) for (float y:{-42,42}) {
        p.ball({x,y,15},{10,10,4},rgb(0x738399),Finish::Chrome);
        p.box({x,y,17},{7,1.7f,1},ink,Finish::Rubber,.5f,rz(.65f));
    }
    p.box({0,0,16},{79,92,16},rgb(0x161b23),Finish::Bakelite,8);
    Parts rocker;
    rocker.box({0,0,0},{68,79,30},rgb(0x990612),Finish::Enamel,9);
    rocker.box({0,0,9},{67,78,17},rgb(0xff1720),Finish::Enamel,8);
    arc(rocker,{0,-3,18},20,2.21f,7.21f,4,WHITE,Finish::Light);
    stroke(rocker,{0,0,18},{0,24,18},4,WHITE,Finish::Light);
    p.add(rocker,{{0,0,19},rx(.27f)});
    return p;
}

inline Parts help() {
    Parts p;
    p.box({0,0,0},{14,93,26},ink,Finish::Leather,6);
    for (float s:{-1,1}) {
        Parts cover;
        cover.box({30,0,-12},{58,91,5},ink,Finish::Leather,2);
        for (int i=0;i<5;++i)
            cover.box({29,0,-8+i*3.8f},{54,86,3.8f},i%2?rgb(0xe9cc91):paper,Finish::Paper,1);
        cover.box({30,0,11},{60,93,7},rgb(0x163f80),Finish::Leather,3);
        for (float y:{-39,39})
            cover.box({30,y,14},{52,2,2},gold,Finish::Metal,1);
        cover.box({54,0,14},{2,78,2},gold,Finish::Metal,1);
        if (s>0) {
            arc(cover,{29,14,16},14,-1.23f,3.02f,5,gold,Finish::Metal);
            stroke(cover,{34,1,16},{28,-6,16},5,gold,Finish::Metal);
            stroke(cover,{28,-6,16},{28,-11,16},5,gold,Finish::Metal);
            cover.ball({28,-25,16},{12,12,8},gold,Finish::Metal,identity,24);
        } else {
            for (float y:{-28,28}) cover.box({30,y,14},{41,2,2},gold,Finish::Metal,1);
        }
        p.add(cover,{{s*3,0,0},compose(ry(s*.48f),rz(s>0?0:PI))});
    }
    return p;
}

inline Parts restore() {
    Parts p,hammer,wrench;
    hammer.loft({},{{-62,6,5},{-60,10,8},{-51,10,8},{-24,7,6},{15,8,6},{46,10,8}},
                rgb(0xe99437),Finish::Wood,24,.75f);
    hammer.box({0,37,0},{34,24,23},rgb(0x56687b),Finish::Gunmetal,4);
    hammer.cylinder({22,37,0},9,16,steel,Finish::Chrome,rz(PI/2),24);
    hammer.cylinder({29,37,0},14,10,steel,Finish::Chrome,rz(PI/2),24);
    hammer.loft({{-12,37,0},rz(PI/2)},{{0,11,11},{12,8,11,1},{25,2,10,-7}},steel,Finish::Brushed,24,.4f);
    p.add(hammer,{{0,0,-17},rz(.78f)});

    wrench.loft({},{{-45,10,5},{-35,9,6},{12,8,6},{25,14,7},{31,15,7}},
                steel,Finish::Chrome,24,.5f);
    wrench.box({0,-9,5},{9,56,3},rgb(0x8097ae),Finish::Brushed,1.5f);
    arc(wrench,{0,-50,0},11,0,2*PI,5,steel,Finish::Chrome);
    Parts jaws;
    jaws.loft({},{{-20,9,5},{-14,18,8},{-4,22,8},{0,22,8}},steel,Finish::Chrome,32,.5f);
    for (float s:{-1,1})
        jaws.loft({},{{-4,6,8,16*s},{6,6,8,16*s},{15,4,7,14*s},{22,1,5,11*s}},
                  steel,Finish::Chrome,20,.4f);
    wrench.add(jaws,{{0,42,0},rz(.29f)});
    p.add(wrench,{{0,0,6},rz(-.78f)});
    return p;
}

inline void render(Image &out) {
    renderPreview(out,int(Icon::Hire),hire(),{-10,5});
    renderPreview(out,int(Icon::Folder),folder(),{-31,9,4});
    renderPreview(out,int(Icon::Chat),chat(),{10,7});
    renderPreview(out,int(Icon::Approve),approve(),{-15,9,-9});
    renderPreview(out,int(Icon::Inbox),inbox(),{-22,20});
    renderPreview(out,int(Icon::Power),power(),{-21,9,-6});
    renderPreview(out,int(Icon::Help),help(),{-19,18,-5});
    renderPreview(out,int(Icon::Restore),restore(),{-11,11});
}

} // namespace office::desktop
