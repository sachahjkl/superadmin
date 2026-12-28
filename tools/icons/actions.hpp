#pragma once
#include "../previews.hpp"
#include "../../native/icons.hpp"

namespace office::actions {

constexpr Color steel=rgb(0xb7d2e7), black=rgb(0x1a2431), slate=rgb(0x415469);
constexpr Color scarlet=rgb(0xff2112), orange=rgb(0xff7207), gold=rgb(0xffcc18);
constexpr Color ivory=rgb(0xfff9e6), navy=rgb(0x183365);

inline void capsule(Parts &p,V a,V b,float r,Color color,Finish finish=Finish::Leather) {
    p.rod(a,b,r,color,finish,20);
    for (V v:{a,b}) p.ball(v,{2*r,2*r,2*r},color,finish,identity,20);
}

inline void disc(Parts &p,V centre,float radius,float depth,Color color,Finish finish=Finish::Chrome) {
    p.cylinder(centre,radius,depth,color,finish,rx(PI/2),64);
}

inline Parts optics(bool sight) {
    Parts p;
    if (sight) {
        for (float a:{0.f,PI/2,PI}) {
            Parts dial;
            dial.cylinder({0,1,0},.23f,.23f,black,Finish::Gunmetal,identity,32);
            dial.cylinder({0,1.08f,0},.24f,.03f,steel,Finish::Chrome,identity,32);
            for (int i=0;i<16;++i) {
                Q q=ry(i*PI/8);
                dial.box(rotate(q,{0,1,.228f}),{.05f,.12f,.03f},slate,Finish::Metal,.012f,q);
            }
            p.add(dial,{{},rz(a)});
        }
    } else {
        const Pose grip{{},rz(.78f)};
        Parts h;
        h.cylinder({0,-1.13f,0},.128f,.61f,steel,Finish::Chrome,identity,32);
        h.loft({},{{-2.67f,.14f,.14f},{-2.63f,.21f,.21f},{-2.55f,.245f,.245f},
            {-2.36f,.25f,.25f},{-1.6f,.2f,.2f},{-1.43f,.225f,.225f},{-1.38f,.19f,.19f}},
            scarlet,Finish::Enamel,32,1);
        for (float y:{-1.36f,-2.61f})
            h.cylinder({0,y,0},.221f,.078f,steel,Finish::Chrome,identity,32);
        for (int i=0;i<4;++i)
            h.cylinder({0,-2.45f+i*.079f,0},.254f,.026f,rgb(0xb00d14),Finish::Rubber,identity,32);
        p.add(h,grip);
    }
    disc(p,{},1,.29f,sight?black:slate);
    disc(p,{0,0,.115f},.981f,.145f,sight?slate:steel);
    disc(p,{0,0,.18f},.914f,.054f,sight?black:ivory);
    disc(p,{0,0,.2f},.849f,.04f,black);
    disc(p,{0,0,.22f},.801f,.028f,rgb(0x093880));
    p.ball({0,0,.22f},{1.566f,1.566f,.277f},rgb(sight?0x257dd2:0x47caff,222),Finish::Glass,identity,48);
    p.ball({-.38f,.41f,.329f},{.49f,.132f,.032f},ivory,Finish::Light,rz(.69f),24);
    p.ball({-.12f,.568f,.326f},{.103f,.068f,.032f},WHITE,Finish::Light,identity,16);
    if (sight) {
        for (int i=0;i<4;++i) {
            Q q=rz(i*PI/2);
            p.box(rotate(q,{0,.438f,.372f}),{.09f,.716f,.048f},rgb(0x8c0513),Finish::Enamel,.02f,q);
            p.box(rotate(q,{0,.44f,.398f}),{.065f,.715f,.027f},scarlet,Finish::Light,.01f,q);
            for (float y:{.32f,.53f})
                p.box(rotate(q,{0,y,.392f}),{.204f,.039f,.021f},scarlet,Finish::Light,.008f,q);
        }
        disc(p,{0,0,.395f},.074f,.05f,scarlet,Finish::Light);
    }
    return p;
}

inline void cuff(Parts &p,Pose frame,float width) {
    Parts sleeve;
    sleeve.box({},{width,.48f,.65f},navy,Finish::Denim,.124f);
    sleeve.box({0,.165f,0},{width+.043f,.13f,.697f},steel,Finish::Brushed,.051f);
    disc(sleeve,{width*.28f,-.062f,.33f},.077f,.036f,gold);
    p.add(sleeve,frame);
}

inline Parts press() {
    Parts p;
    p.cylinder({0,-.32f,0},.85f,.25f,black,Finish::Rubber,identity,48);
    p.cylinder({0,-.23f,0},.87f,.14f,steel,Finish::Chrome,identity,48,.94f);
    p.cylinder({0,-.147f,0},.708f,.06f,black,Finish::Metal,identity,48);
    p.loft({},{{-.14f,.635f,.635f},{.12f,.635f,.635f},{.2f,.59f,.59f},{.23f,.47f,.47f}},
           scarlet,Finish::Enamel,48,1);
    cuff(p,{{1.26f,1.38f,0},rz(-.98f)},.97f);
    p.box({.716f,1.067f,0},{1.05f,.83f,.71f},gold,Finish::Leather,.298f,rz(.35f));
    capsule(p,{.31f,1.096f,.16f},{.035f,.949f,.18f},.181f,gold);
    capsule(p,{.035f,.949f,.18f},{-.036f,.38f,.18f},.16f,gold);
    for (int i=0;i<3;++i) {
        const float x=.354f+i*.277f;
        capsule(p,{x,.87f+i*.077f,.19f},{x+.073f,.558f+i*.09f,.16f},.148f,rgb(0xffaf05));
    }
    capsule(p,{.945f,1.14f,.274f},{.502f,.979f,.4f},.181f,gold);
    return p;
}

inline Parts chair(bool lift) {
    Parts p;
    const Color fabric=lift?rgb(0x414855):rgb(0x156cf1);
    p.cylinder({0,-.424f,0},.1f,.685f,steel,Finish::Chrome,identity,24);
    p.cylinder({0,-.59f,0},.148f,.359f,black,Finish::Rubber,identity,24);
    for (int i=0;i<5;++i) {
        Q q=ry(i*2*PI/5);
        p.box(rotate(q,{0,-.733f,.356f}),{.119f,.118f,.773f},steel,Finish::Chrome,.052f,compose(q,rx(.094f)));
        p.ball(rotate(q,{0,-.857f,.664f}),{.21f,.231f,.25f},black,Finish::Rubber,identity,20);
        p.cylinder(rotate(q,{0,-.857f,.664f}),.053f,.208f,steel,Finish::Chrome,compose(q,rz(PI/2)),16);
    }
    p.box({0,.279f,-.52f},{.211f,.792f,.109f},slate,Finish::Metal,.045f,rx(-.12f));
    p.box({0,-.1f,0},{1.4f,.189f,1.26f},black,Finish::Plastic,.09f);
    p.box({},{1.47f,.259f,1.32f},fabric,Finish::Cloth,.128f);
    p.box({0,.819f,-.657f},{1.4f,1.01f,.26f},black,Finish::Plastic,.129f,rx(-.129f));
    p.box({0,.83f,-.548f},{1.365f,.986f,.29f},fabric,Finish::Cloth,.144f,rx(-.129f));
    for (float s:{-1.f,1.f}) {
        p.box({s*.733f,.163f,0},{.092f,.567f,.15f},steel,Finish::Chrome,.04f);
        p.box({s*.733f,.435f,0},{.196f,.154f,.771f},black,Finish::Rubber,.071f);
    }
    if (lift) {
        cuff(p,{{.07f,2.139f,-.67f},rz(-.245f)},1.12f);
        p.box({0,1.591f,-.657f},{1.27f,.786f,.817f},gold,Finish::Leather,.27f);
        for (int i=0;i<4;++i) {
            const float x=(i-1.5f)*.299f;
            capsule(p,{x,1.556f,-.366f},{x,1.09f+.063f*std::abs(i-1),-.273f},.166f,gold);
        }
        capsule(p,{-.516f,1.573f,-.712f},{-.766f,1.129f,-.59f},.2f,orange);
    } else {
        Parts arrow;
        arrow.loft({},{{0,.035f,.085f},{.69f,.704f,.115f},{.728f,.704f,.118f},
            {.762f,.661f,.12f},{.764f,.279f,.12f},{1.508f,.279f,.12f},{1.551f,.238f,.089f}},
            orange,Finish::Enamel,32,.21f);
        arrow.box({-.184f,1.122f,.119f},{.052f,.691f,.023f},gold,Finish::Light,.011f);
        p.add(arrow,{{.112f,.2f,.362f},ry(-29*DEG2RAD)});
    }
    return p;
}

inline Parts revive() {
    Parts p;
    p.box({0,.86f,-.2f},{1.16f,.164f,.248f},scarlet,Finish::Enamel,.072f);
    for (float s:{-1.f,1.f}) {
        p.box({s*.51f,.669f,-.2f},{.157f,.45f,.23f},scarlet,Finish::Enamel,.069f);
        V last{s*.838f,-.39f,0};
        for (int i=1;i<=16;++i) {
            const float a=PI*i/16;
            V next{s*(1.134f-.296f*std::cos(a)),-.39f-.563f*std::sin(a),.214f*i/16};
            p.rod(last,next,.05f,black,Finish::Rubber,12);
            last=next;
        }
        Parts paddle;
        paddle.box({},{.605f,1.102f,.226f},steel,Finish::Chrome,.109f);
        paddle.box({0,0,.107f},{.57f,1.04f,.126f},slate,Finish::Gunmetal,.061f);
        for (float y:{-.313f,.313f})
            paddle.box({0,y,.227f},{.41f,.231f,.287f},orange,Finish::Enamel,.073f);
        paddle.box({0,0,.36f},{.275f,.801f,.252f},orange,Finish::Enamel,.122f);
        disc(paddle,{0,.266f,.481f},.095f,.061f,scarlet,Finish::Enamel);
        p.add(paddle,{{s*1.193f,.076f,.284f},rz(-s*.233f)});
    }
    p.box({},{1.968f,1.393f,.778f},scarlet,Finish::Rubber,.175f);
    p.box({0,.039f,.182f},{1.913f,1.346f,.644f},ivory,Finish::Plastic,.151f);
    p.box({0,.112f,.513f},{1.286f,.974f,.125f},slate,Finish::Metal,.061f);
    p.box({0,.112f,.565f},{1.172f,.865f,.066f},rgb(0x102e39),Finish::Enamel,.032f);
    p.loft({{0,.118f,.63f}},{{-.49f,.015f,.033f,-.159f},{.054f,.191f,.041f,.134f},
        {.057f,.099f,.041f,-.05f},{.45f,.158f,.041f,.191f}},gold,Finish::Light,24,.23f);
    p.loft({{0,.118f,.638f}},{{-.061f,.186f,.04f,-.113f},{.451f,.156f,.04f,.167f}},
           gold,Finish::Light,24,.23f);
    for (int i=0;i<5;++i)
        disc(p,{(i-2)*.214f,-.468f,.507f},.077f,.063f,i==0?rgb(0x31e36f):i==4?scarlet:slate,Finish::Enamel);
    return p;
}

inline Parts shot() {
    Parts p;
    p.box({0,.086f,0},{2.014f,.398f,.371f},rgb(0x374963),Finish::Gunmetal,.079f);
    p.box({-.011f,-.123f,0},{1.916f,.197f,.314f},black,Finish::Metal,.058f);
    p.box({-.089f,.184f,.183f},{1.731f,.033f,.016f},steel,Finish::Chrome,.007f);
    p.box({-.385f,.09f,.181f},{.481f,.135f,.04f},black,Finish::Metal,.018f);
    for (float x:{-.851f,.808f})
        p.box({x,.3f,0},{.152f,.111f,.142f},black,Finish::Metal,.022f);
    for (int i=0;i<7;++i)
        p.box({.447f+i*.072f,.069f,.185f},{.035f,.243f,.032f},black,Finish::Metal,.012f,rz(-.208f));
    p.box({.841f,-.72f,0},{.63f,1.339f,.38f},black,Finish::Gunmetal,.097f,rz(.348f));
    p.box({.867f,-.749f,.178f},{.488f,.938f,.149f},rgb(0x81503b),Finish::Leather,.07f,rz(.348f));
    for (float y:{-.449f,-1.043f}) disc(p,{.59f-y*.366f,y,.254f},.053f,.021f,steel);
    p.box({1.064f,-1.32f,0},{.709f,.144f,.43f},slate,Finish::Metal,.047f,rz(.348f));
    capsule(p,{-.294f,-.16f,0},{-.215f,-.604f,0},.051f,rgb(0x8097ae),Finish::Metal);
    capsule(p,{-.215f,-.604f,0},{.619f,-.547f,0},.051f,rgb(0x8097ae),Finish::Metal);
    capsule(p,{.211f,-.189f,0},{.05f,-.429f,0},.064f,steel,Finish::Chrome);
    p.cylinder({-1,.094f,0},.127f,.221f,slate,Finish::Chrome,rz(PI/2),32);
    V muzzle{-1.093f,.092f,0};
    for (V tip: {V{-2.114f,.098f,0},V{-1.807f,.652f,0},V{-1.721f,-.487f,0},
                 V{-1.32f,.704f,0},V{-1.37f,-.599f,0}}) {
        p.rod(muzzle,tip,.217f,orange,Finish::Light,16,.014f);
        p.rod(muzzle+V{0,0,.108f},Vector3Lerp(muzzle,tip,.731f)+V{0,0,.1f},.144f,gold,Finish::Light,16,.015f);
    }
    p.ball(muzzle+V{-.142f,0,.242f},{.418f,.224f,.1f},ivory,Finish::Light,identity,20);
    return p;
}

inline Parts push() {
    Parts p;
    cuff(p,{{0,-.789f,0}},1.067f);
    p.box({0,-.127f,0},{1.371f,1.172f,.524f},orange,Finish::Leather,.261f);
    p.ball({-.215f,-.194f,.173f},{.835f,.699f,.312f},rgb(0xff8c17),Finish::Leather,rz(-.49f),24);
    capsule(p,{-.433f,-.282f,.061f},{-.954f,.283f,.138f},.189f,orange);
    constexpr float lengths[]{1.316f,1.462f,1.365f,1.052f};
    for (int i=0;i<4;++i) {
        const float x=(i-1.5f)*.337f;
        capsule(p,{x,.288f,0},{x*1.34f,lengths[i],.065f},i==3?.137f:.157f,orange);
    }
    for (int i=0;i<3;++i)
        p.rod({1.704f-.218f*std::abs(i-1),.603f-i*.348f,-.105f},{.759f,.603f-i*.348f,-.105f},
              .008f,gold,Finish::Light,12,8);
    return p;
}

inline Parts fist() {
    Parts p;
    constexpr Color skin=rgb(0xe99b5c), knuckle=rgb(0xffbb79);
    cuff(p,{{0,-.869f,-.171f}},1.315f);
    p.box({0,-.142f,-.106f},{1.624f,1.26f,1.041f},skin,Finish::Skin,.391f);
    for (int i=0;i<4;++i) {
        const float x=(i-1.5f)*.438f,y=.316f-.076f*std::abs(i-1),z=.353f-.055f*std::abs(i-1);
        p.box({x,y,z},{.465f,.794f,.701f},knuckle,Finish::Skin,.214f,rx(.164f));
        p.box({x,y-.374f,z-.013f},{.451f,.43f,.571f},skin,Finish::Skin,.193f,rx(-.334f));
    }
    capsule(p,{-.726f,.058f,.162f},{-.764f,-.315f,.571f},.24f,skin,Finish::Skin);
    capsule(p,{-.764f,-.315f,.571f},{-.048f,-.256f,.688f},.208f,knuckle,Finish::Skin);
    p.box({-.077f,-.246f,.884f},{.236f,.223f,.046f},rgb(0xffd0a1),Finish::Skin,.023f,rz(.116f));
    return p;
}

inline Parts toss() {
    Parts p;
    for (int i=0;i<3;++i) {
        V last{};
        for (int j=0;j<=24;++j) {
            const float t=j/24.f;
            V v{-1.933f+.238f*std::abs(i-1)+1.98f*t,.205f*i-.922f+1.6f*t-.936f*t*t,-.123f};
            if (j) p.rod(last,v,.012f+t*.095f,i==0?orange:gold,Finish::Light,16,1.08f);
            last=v;
        }
    }
    p.ball({.265f,.035f,0},{1.526f,1.526f,1.526f},scarlet,Finish::Rubber,identity,48);
    p.ball({-.061f,.412f,.586f},{.402f,.162f,.063f},rgb(0xffd8b8),Finish::Enamel,compose(ry(-.495f),rz(.525f)),24);
    return p;
}

inline void render(Image &out) {
    renderPreview(out,int(Icon::Inspect),optics(false),{-12,13});
    renderPreview(out,int(Icon::Use),press(),{-12,24});
    renderPreview(out,int(Icon::Pickup),chair(true),{31,13,-13});
    renderPreview(out,int(Icon::Sit),chair(false),{29,19});
    renderPreview(out,int(Icon::Revive),revive(),{-9,13});
    renderPreview(out,int(Icon::Shot),shot(),{-12,13,-13});
    renderPreview(out,int(Icon::Aim),optics(true),{0,0});
    renderPreview(out,int(Icon::Push),push(),{-14,5,11});
    renderPreview(out,int(Icon::Throw),toss(),{0,0,13});
    renderPreview(out,int(Icon::Hands),fist(),{18,22,-11});
}

} // namespace office::actions
