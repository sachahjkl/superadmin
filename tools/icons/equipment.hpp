#pragma once
#include "../previews.hpp"
#include "../../native/icons.hpp"

namespace office::equipmentIcons {

using F = Finish;
constexpr Color steel=rgb(0xb5c6db), dark=rgb(0x293449), gold=rgb(0xffb620);
constexpr Color scarlet=rgb(0xef2020), porcelain=rgb(0xfffdf3);

// Vary the section along a bend so the hook can taper to a forged point.
struct Section { float x,y,width,depth; };

inline void bend(Parts &parts,Pose pose,const vector<Section> &path,Color color,F finish,float exponent=1) {
    auto &mesh=parts.surfaces.emplace_back();
    mesh.finish=finish;
    constexpr int sides=24;
    auto power=[](float v,float e) { return std::copysign(std::pow(std::abs(v),e),v); };
    for (size_t i=0;i<path.size();++i) {
        auto a=path[i?i-1:i],b=path[std::min(i+1,path.size()-1)],s=path[i];
        V across=Vector3Normalize({b.y-a.y,a.x-b.x,0});
        for (int j=0;j<sides;++j) {
            float angle=2*PI*j/sides,c=std::cos(angle),t=std::sin(angle);
            V point=V{s.x,s.y,s.depth*power(t,exponent)}+across*(s.width*power(c,exponent));
            V normal=across*(power(c,2-exponent)/s.width)+V{0,0,power(t,2-exponent)/s.depth};
            mesh.vertices.push_back({pose.point(point),rotate(pose.rot,Vector3Normalize(normal)),color});
            if (!i) continue;
            unsigned short u=i*sides+j,v=i*sides+(j+1)%sides,p=u-sides,q=v-sides;
            mesh.indices.insert(mesh.indices.end(),{p,u,v,p,v,q});
        }
    }
}

inline void point(Parts &parts,Pose frame,float width,float height,float depth,Color color) {
    parts.loft(frame,{{0,width*.46f,depth*.4f},{depth*.16f,width*.5f,depth*.5f},
        {height*.91f,width*.06f,depth*.5f},{height,width*.012f,depth*.37f}},color,F::Enamel,32,.23f);
}

inline void arrow(Parts &parts,Pose frame,float length,Color color) {
    parts.box(frame.point({0,-length*.2f,0}),{length*.31f,length*.6f,length*.17f},
              color,F::Enamel,length*.036f,frame.rot);
    point(parts,frame.at({0,length*.035f,0}),length*.78f,length*.465f,length*.19f,color);
}

inline Parts deliver() {
    Parts p;
    p.box({0,-.25f,0},{2.24f,1.34f,.13f},rgb(0xd49b51),F::Paper,.06f);
    p.loft({},{{.36f,1.12f,.06f},{1.07f,.13f,.06f},{1.10f,.04f,.05f}},rgb(0xf4cb86),F::Paper,24,.16f);
    Parts letter;
    letter.box({},{1.87f,1.34f,.06f},porcelain,F::Paper,.025f);
    for (int i=0;i<4;++i)
        letter.box({-.15f,.4f-.15f*i,.032f},{i?1.19f:.7f,.043f,.009f},rgb(0x6481a2),F::Ink);
    letter.loft({{.93f,.34f,.04f},rz(PI*.25f)},{{0,.225f,.017f},{.225f,.005f,.017f}},
                rgb(0xcbdef4),F::Paper,16,.14f);
    p.add(letter,{{-.04f,.32f,.11f},rz(.085f)});
    for (float sign:{-1.f,1.f}) {
        p.loft({},{{-.88f,.55f,.045f,sign*.55f,.19f},{-.22f,.55f,.045f,sign*.55f,.19f},
            {.42f,.008f,.045f,sign*1.10f,.19f}},rgb(0xffdb94),F::Paper,24,.12f);
    }
    p.loft({},{{-.915f,1.10f,.05f,0,.254f},{-.86f,1.11f,.06f,0,.254f},
        {-.105f,.14f,.06f,0,.254f},{-.08f,.04f,.05f,0,.254f}},rgb(0xffedb5),F::Paper,24,.13f);
    arrow(p,{{.62f,-.41f,.47f},rz(-1.25f)},1.64f,rgb(0x21d94c));
    return p;
}

inline Parts note() {
    Parts p;
    p.box({0,0,-.08f},{1.67f,2.1f,.14f},rgb(0x74422a),F::Leather,.05f);
    for (int i=0;i<4;++i)
        p.box({0,.007f*i,.041f*i},{1.6f,2.f,.041f},i==3?porcelain:rgb(0xecd9aa),F::Paper,.012f);
    for (int i=0;i<10;++i)
        p.box({0,.61f-i*.158f,.146f},{1.52f,.018f,.004f},rgb(0x78a6d9),F::Ink);
    p.box({-.55f,-.09f,.149f},{.018f,1.76f,.005f},rgb(0xf07568),F::Ink);
    for (int i=-3;i<=3;++i) {
        float x=.215f*i;
        p.cylinder({x,.875f,.15f},.062f,.01f,dark,F::Ink,rx(PI/2));
        p.rod({x,.875f,.175f},{x,1.07f,.175f},.042f,steel,F::Chrome,16);
        p.rod({x,1.07f,.175f},{x,1.07f,-.09f},.042f,steel,F::Chrome,16);
    }
    Parts pencil;
    pencil.cylinder({},.143f,1.66f,gold,F::Enamel,identity,6);
    pencil.box({-.083f,0,.115f},{.035f,1.63f,.022f},rgb(0xffed75),F::Enamel,.01f);
    pencil.cylinder({0,-.98f,0},.034f,.30f,rgb(0xffd294),F::Wood,identity,12,4.2f);
    pencil.cylinder({0,-1.19f,0},.008f,.12f,dark,F::Gunmetal,identity,12,5);
    pencil.cylinder({0,.91f,0},.148f,.21f,steel,F::Brushed,identity,32);
    for (float y:{.83f,.89f,.99f}) pencil.cylinder({0,y,0},.154f,.024f,dark,F::Chrome,identity,32);
    pencil.cylinder({0,1.09f,0},.14f,.16f,rgb(0xff655c),F::Rubber,identity,24);
    p.add(pencil,{{.34f,-.14f,.31f},rz(-.60f)});
    return p;
}

inline Parts removeBin() {
    Parts p;
    p.cylinder({},.76f,1.65f,rgb(0x8597ad),F::Brushed,identity,64,1.17f);
    for (int i=0;i<24;++i) {
        Q q=ry(PI*i/12);
        p.rod(rotate(q,{0,-.67f,.762f}),rotate(q,{0,.65f,.866f}),.04f,steel,F::Brushed,12);
    }
    for (float y:{-.8f,-.7f,.67f,.8f})
        p.cylinder({0,y,0},.873f+.08f*y,.067f,steel,F::Chrome,identity,64);
    p.cylinder({0,.87f,0},.965f,.09f,rgb(0x8e1117),F::Enamel,identity,64);
    p.loft({},{{.90f,.98f,.98f},{.99f,.98f,.98f},{1.04f,.91f,.91f},{1.15f,.52f,.52f},
        {1.16f,.45f,.45f}},scarlet,F::Enamel,64,1);
    for (float x:{-.24f,.24f}) p.box({x,1.23f,0},{.11f,.2f,.15f},dark,F::Gunmetal,.03f);
    p.box({0,1.34f,0},{.59f,.104f,.15f},steel,F::Chrome,.036f);
    for (float angle:{-.79f,.79f}) {
        p.box({.15f,.05f,.95f},{.36f,1.54f,.15f},rgb(0x800718),F::Enamel,.04f,rz(angle));
        p.box({.15f,.05f,1.04f},{.315f,1.5f,.14f},scarlet,F::Enamel,.048f,rz(angle));
    }
    return p;
}

inline Parts offer() {
    Parts p;
    p.loft({{-.84f,-.66f,0},rz(-1.12f)},{{-.47f,.36f,.42f},{-.42f,.39f,.44f},
        {.29f,.30f,.35f},{.32f,.27f,.32f}},rgb(0x235bc4),F::Cloth,32,.65f);
    p.cylinder({-.49f,-.50f,0},.305f,.17f,porcelain,F::Cloth,rz(-1.12f),32);
    p.ball({-.6f,-.69f,.335f},{.105f,.105f,.055f},gold,F::Metal);
    constexpr Color skin=rgb(0xffbb87);
    p.ball({.035f,-.37f,0},{1.15f,.54f,.68f},skin,F::Skin,rz(.29f),28);
    for (int i=0;i<4;++i) {
        float z=.235f-i*.15f;
        p.ball({.56f,-.256f,z},{i==0?.73f:.88f,.183f,.17f},skin,F::Skin,rz(.36f),20);
    }
    p.ball({-.03f,-.29f,.308f},{.78f,.235f,.24f},skin,F::Skin,rz(.42f),20);
    p.loft({},{{-.08f,.84f,.84f},{-.045f,1.08f,1.08f},{.05f,1.23f,1.23f},
        {.11f,1.24f,1.24f},{.14f,1.20f,1.20f}},rgb(0x869ab5),F::Chrome,64,1);
    p.cylinder({0,.14f,0},1.09f,.008f,rgb(0x687a95),F::Brushed,identity,64);
    p.cylinder({0,.077f,0},1.247f,.022f,dark,F::Gunmetal,identity,64);
    bend(p,{},{{.54f,.85f,.087f,.09f},{.81f,.90f,.09f,.09f},{.95f,.84f,.09f,.09f},
        {1,.70f,.09f,.09f},{.91f,.51f,.085f,.085f},{.75f,.39f,.08f,.08f},{.48f,.34f,.08f,.08f}},
        porcelain,F::Ceramic);
    p.loft({},{{.14f,.41f,.41f},{.19f,.45f,.45f},{.28f,.56f,.56f},{.47f,.65f,.65f},
        {1.02f,.72f,.72f},{1.06f,.70f,.70f},{1.07f,.65f,.65f}},porcelain,F::Ceramic,64,1);
    p.cylinder({0,1.07f,0},.64f,.008f,rgb(0xb86726),F::Enamel,identity,64);
    p.cylinder({0,1.075f,0},.59f,.006f,rgb(0x411907),F::Enamel,identity,64);
    p.cylinder({0,.96f,0},.716f,.034f,gold,F::Metal,identity,64);
    return p;
}

inline Parts crate() {
    Parts p,face;
    p.box({},{1.4f,1.4f,1.4f},rgb(0x633417),F::Wood,.02f);
    for (int i=-2;i<=2;++i)
        face.box({.26f*i,0,.717f},{.248f,1.32f,.05f},rgb(i%2?0xb56a2f:0xd08b4c),F::Wood,.009f);
    for (float sign:{-1.f,1.f}) {
        face.box({sign*.67f,0,.77f},{.193f,1.54f,.104f},rgb(0xf1b773),F::Wood,.02f);
        face.box({0,sign*.67f,.77f},{1.14f,.193f,.104f},rgb(0xe1a258),F::Wood,.02f);
        for (float y:{-.66f,.66f})
            face.cylinder({sign*.67f,y,.826f},.046f,.024f,dark,F::Metal,rx(PI/2));
    }
    face.box({0,0,.78f},{.196f,1.53f,.09f},rgb(0xf4b969),F::Wood,.017f,rz(-PI/4));
    for (Q q:{identity,ry(PI/2),ry(-PI/2),rx(-PI/2)}) p.add(face,{{},q});
    return p;
}

inline Parts rotateCrate() {
    Parts p;
    p.add(crate(),{{},compose(rx(.28f),ry(-.48f))});
    constexpr Color amber=rgb(0xff7306);
    for (float angle:{.15f,PI+.15f}) {
        Pose frame{{0,0,1.34f},rz(angle)};
        vector<Section> path;
        for (int i=0;i<=36;++i) {
            float a=PI-i*.062f;
            path.push_back({1.33f*std::cos(a),1.33f*std::sin(a),i?.19f:.14f,i?.145f:.105f});
        }
        bend(p,frame,path,amber,F::Enamel,.29f);
        p.box(frame.point({-1.33f,.02f,0}),{.36f,.10f,.27f},amber,F::Enamel,.04f,frame.rot);
        point(p,frame.at({.78f,1.09f,0},rz(-2.54f)),1.12f,.97f,.34f,amber);
    }
    return p;
}

inline Parts distance(bool near) {
    Parts p=crate();
    arrow(p,{{.97f,near?-.17f:.80f,1.47f},compose(rz(.46f),rx(near?2.54f:-.58f))},
          1.94f,near?gold:rgb(0x198eff));
    return p;
}

inline Parts doorTarget() {
    Parts p,door;
    for (float x:{-.79f,.79f}) {
        p.box({x,0,0},{.18f,2.38f,.26f},rgb(0xb77542),F::Wood,.03f);
        p.box({x,0,.14f},{.105f,2.38f,.058f},rgb(0xffcb81),F::Wood,.02f);
    }
    p.box({0,1.16f,0},{1.84f,.19f,.32f},rgb(0xefa762),F::Wood,.03f);
    p.box({0,-1.16f,0},{1.76f,.075f,.38f},steel,F::Brushed,.02f);
    door.box({.68f,0,0},{1.36f,2.19f,.13f},rgb(0x9a461c),F::Wood,.03f);
    for (float y:{-.57f,.51f}) {
        door.box({.68f,y,.072f},{1.08f,.83f,.062f},rgb(0xf0a255),F::Wood,.026f);
        door.box({.68f,y,.103f},{.94f,.70f,.04f},rgb(0x743114),F::Wood,.018f);
        door.box({.68f,y,.127f},{.84f,.6f,.06f},rgb(0xc97633),F::Wood,.027f);
    }
    door.box({1.21f,-.06f,.13f},{.18f,.39f,.072f},gold,F::Metal,.03f);
    door.ball({1.21f,0,.26f},{.23f,.23f,.23f},gold,F::Chrome,identity,24);
    p.add(door,{{-.71f,-.015f,.13f},ry(-.68f)});
    Pose pin{{.89f,-.015f,.69f},ry(.34f)};
    p.loft(pin,{{-.92f,.015f,.02f},{-.38f,.34f,.15f},{-.09f,.513f,.19f},
        {.17f,.54f,.2f},{.38f,.49f,.18f},{.57f,.32f,.135f},{.67f,.13f,.069f},{.68f,.03f,.02f}},
        scarlet,F::Enamel,48,1);
    p.cylinder(pin.point({0,.16f,.19f}),.283f,.06f,rgb(0x950b18),F::Enamel,compose(pin.rot,rx(PI/2)),48);
    p.cylinder(pin.point({0,.16f,.22f}),.231f,.05f,porcelain,F::Enamel,compose(pin.rot,rx(PI/2)),48);
    return p;
}

inline Parts hook() {
    Parts p;
    for (float x:{-.46f,.46f}) {
        p.cylinder({x,1.2f,0},.085f,.54f,steel,F::Brushed,identity,20);
        p.cylinder({x,1.18f,0},.133f,.22f,dark,F::Gunmetal,identity,20);
    }
    p.box({0,.80f,0},{1.72f,.84f,.74f},dark,F::Gunmetal,.115f);
    p.box({0,.80f,.37f},{1.56f,.66f,.075f},gold,F::Enamel,.034f);
    for (float x:{-.49f,0.f,.49f})
        p.loft({},{{.48f,.123f,.015f,x-.154f,.411f},{1.12f,.123f,.015f,x+.154f,.411f}},
               rgb(0x11151c),F::Enamel,20,.14f);
    for (float x:{-.72f,.72f}) for (float y:{.55f,1.05f})
        p.cylinder({x,y,.42f},.057f,.055f,steel,F::Chrome,rx(PI/2),6);
    p.cylinder({0,.29f,0},.32f,.23f,steel,F::Chrome,identity,48);
    p.cylinder({0,.19f,0},.34f,.085f,gold,F::Enamel,identity,48);
    bend(p,{},{{0,.24f,.19f,.18f},{0,.02f,.19f,.18f},{-.08f,-.15f,.19f,.18f},
        {-.32f,-.34f,.20f,.17f},{-.47f,-.57f,.22f,.17f},{-.49f,-.81f,.23f,.18f},
        {-.38f,-1.03f,.22f,.18f},{-.18f,-1.16f,.215f,.18f},{.07f,-1.19f,.19f,.17f},
        {.31f,-1.11f,.17f,.155f},{.48f,-.92f,.148f,.13f},{.55f,-.68f,.12f,.105f},
        {.60f,-.5f,.07f,.07f},{.72f,-.36f,.008f,.009f}},steel,F::Chrome,.74f);
    p.rod({.02f,-.13f,0},{.51f,-.69f,0},.049f,gold,F::Metal,16);
    p.cylinder({0,-.12f,.17f},.092f,.047f,dark,F::Gunmetal,rx(PI/2),16);
    p.cylinder({0,-.12f,.2f},.058f,.034f,gold,F::Metal,rx(PI/2),6);
    return p;
}

inline void render(Image &out) {
    renderPreview(out,int(Icon::Deliver),deliver(),{-13,12,5});
    renderPreview(out,int(Icon::Note),note(),{-13,19,-9});
    renderPreview(out,int(Icon::Remove),removeBin(),{-9,15});
    renderPreview(out,int(Icon::Offer),offer(),{-9,14});
    renderPreview(out,int(Icon::Rotate),rotateCrate(),{-4,6});
    renderPreview(out,int(Icon::Near),distance(true),{-25,19});
    renderPreview(out,int(Icon::Far),distance(false),{-25,19});
    renderPreview(out,int(Icon::DoorTarget),doorTarget(),{-21,10});
    renderPreview(out,int(Icon::Hook),hook(),{-15,9,-8});
}

} // namespace office::equipmentIcons
