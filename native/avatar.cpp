#include "avatar.hpp"
#include "hands.hpp"
#include "mug.hpp"

namespace office::avatar {
namespace {

constexpr Color skin=rgb(0xd99868), navy=rgb(0x243b59), rib=rgb(0x182b47);
constexpr Color shirt=rgb(0xe4edf0), jeans=rgb(0x232e40), black=rgb(0x191b21);
constexpr float leg=.41f;

void pullover(Parts &p) {
    p.loft({},{{-.098f,.14f,.10f},{-.07f,.188f,.14f},{.08f,.18f,.134f}},jeans,Finish::Denim);
    p.loft({},{{.02f,.195f,.15f},{.06f,.21f,.164f},{.14f,.227f,.177f,0,-.01f},
        {.31f,.216f,.162f},{.43f,.231f,.16f},{.49f,.216f,.149f},{.535f,.164f,.12f},
        {.555f,.09f,.082f}},navy,Finish::Cloth,28,.85f);
    p.loft({},{{.007f,.193f,.148f},{.015f,.201f,.154f},{.06f,.212f,.165f},
        {.069f,.208f,.16f}},rib,Finish::Cloth,28,.85f);
    p.cylinder({0,.565f,0},.081f,.13f,skin,Finish::Skin);
    p.loft({},{{.522f,.136f,.12f},{.539f,.139f,.118f},{.574f,.095f,.089f}},shirt,Finish::Cloth);
    for (float s:{-1.f,1.f})
        p.box({s*.055f,.506f,-.139f},{.074f,.082f,.017f},shirt,Finish::Cloth,.007f,
              compose(rx(.43f),rz(-s*.55f)));

    Pose badge{{-.101f,.341f,-.154f},compose(ry(PI+.25f),rx(-.13f))};
    p.box(badge.pos,{.115f,.084f,.009f},shirt,Finish::Plastic,.004f,badge.rot);
    p.box(badge.point({0,.016f,.005f}),{.109f,.043f,.002f},rib,Finish::Ink,0,badge.rot);
    p.froment(badge.at({0,.016f,.0062f}),.098f);
    p.mark(badge.at({0,-.021f,.005f}),{.089f,.014f},"ADMIN",rib,true);
    p.box(badge.point({0,.046f,.002f}),{.026f,.027f,.009f},rgb(0x899096),Finish::Brushed,.003f,badge.rot);
}

void face(Parts &p) {
    constexpr Color hair=rgb(0x392824);
    p.loft({},{{-.152f,.073f,.076f},{-.14f,.128f,.117f},{-.108f,.159f,.143f},
        {-.046f,.173f,.153f},{.06f,.172f,.152f},{.129f,.141f,.13f},{.154f,.09f,.095f}},
        skin,Finish::Skin,32,.74f);
    for (float s:{-1.f,1.f}) {
        p.ball({s*.172f,-.027f,0},{.056f,.083f,.052f},skin,Finish::Skin);
        p.ball({s*.062f,0,-.15f},{.025f,.042f,.018f},black);
        p.ball({s*.065f,.007f,-.159f},{.006f,.009f,.004f},WHITE);
        p.ball({s*.065f,.044f+(s>0?.012f:0),-.149f},{.056f,.013f,.012f},hair,
               Finish::Matte,rz(-.14f*s));
        p.ball({s*.155f,.065f,0},{.054f,.146f,.192f},hair);
    }
    p.ball({0,-.038f,-.155f},{.063f,.051f,.047f},rgb(0xd08759),Finish::Skin);
    p.ball({.009f,-.084f,-.149f},{.059f,.009f,.008f},hair,Finish::Matte,rz(.09f));
    p.loft({},{{.082f,.168f,.144f},{.096f,.182f,.163f},{.142f,.169f,.158f},
        {.174f,.126f,.126f},{.188f,.068f,.072f}},hair,Finish::Matte,28,.72f);
    p.ball({0,.044f,.105f},{.329f,.251f,.14f},hair);
    p.ball({-.052f,.129f,-.127f},{.237f,.089f,.096f},hair,Finish::Matte,rz(.19f),18);
    p.ball({.057f,.18f,.009f},{.062f,.108f,.051f},hair,Finish::Matte,rz(-.72f));
}

void trousers(Parts &thigh, Parts &shin, Parts &foot) {
    thigh.loft({},{{-leg-.059f,.041f,.047f},{-leg-.025f,.078f,.084f},{-.31f,.085f,.091f},
        {-.096f,.095f,.116f},{0,.09f,.11f},{.055f,.069f,.083f}},jeans,Finish::Denim,16);
    shin.loft({},{{-leg-.021f,.074f,.084f},{-.38f,.079f,.087f},{-.34f,.074f,.076f},
        {-.136f,.084f,.089f},{-.018f,.08f,.088f},{.045f,.058f,.07f}},jeans,Finish::Denim,16);
    shin.loft({},{{-.423f,.079f,.089f},{-.391f,.081f,.091f}},rgb(0x354459),Finish::Denim,16);
    foot.loft({},{{-.09f,.084f,.145f},{-.061f,.087f,.149f}},rgb(0x101115),Finish::Rubber,20,.62f);
    foot.loft({},{{-.064f,.086f,.148f},{-.027f,.084f,.145f},{-.003f,.081f,.124f,0,.015f},
        {.048f,.074f,.084f,0,.053f}},black,Finish::Leather,20,.69f);
    for (float z:{-.066f,-.045f,-.024f})
        foot.rod({-.046f,.019f+z*.44f,z},{.046f,.019f+z*.44f,z},.004f,rgb(0x404044),Finish::Cloth);
}

void watch(Parts &p) {
    p.loft({{0,0,.079f},rx(PI/2)},{{-.012f,.032f,.041f},{.012f,.032f,.041f}},
           black,Finish::Rubber,18);
    const Pose dial{{-.032f,0,.079f},ry(-PI/2)};
    p.box(dial.pos,{.04f,.04f,.013f},black,Finish::Plastic,.005f,dial.rot);
    p.box(dial.point({0,0,.0066f}),{.034f,.028f,.001f},rgb(0x466481),Finish::Metal,0,dial.rot);
    p.box(dial.point({0,0,.0073f}),{.029f,.017f,.001f},rgb(0x98aa99),Finish::Plastic,0,dial.rot);
    for (float y:{-.009f,.009f})
        p.cylinder({-.032f,y,.057f},.003f,.006f,rgb(0xbbbec1),Finish::Brushed,rx(PI/2));
}

// Local +Z runs back to the cuff. The handle axis passes through the origin along +Y.
void hand(Parts &p, Part part) {
    const bool left=part==LeftHand || part==LeftGrip, grip=part==RightGrip || part==LeftGrip, fist=part==RightFist;
    const float s=left?-1.f:1.f, x=grip?s*.037f:fist?.022f:0;
    p.loft({{0,0,0},rx(PI/2)},{{-.016f,.012f,.037f,x},{0,.018f,.046f,x},
        {.035f,.023f,.047f,x*.8f},{.062f,.024f,.038f,x*.24f},{.109f,.027f,.036f}},
        skin,Finish::Skin,18);
    p.loft({{0,0,0},rx(PI/2)},{{.093f,.032f,.041f},{.097f,.035f,.045f},
        {.131f,.038f,.047f},{.137f,.033f,.042f}},rib,Finish::Cloth,18);
    p.loft({{0,0,0},rx(PI/2)},{{.104f,.036f,.046f},{.111f,.037f,.047f}},navy,Finish::Cloth,18);
    if (left) watch(p);

    auto digit=[&](V a,V b,V c,V d,float r) {
        auto joint=[&](V v,float radius) {
            p.ball(v,{2*radius,2*radius,2*radius},skin,Finish::Skin,identity,8);
        };
        joint(a,r);
        p.rod(a,b,r,skin,Finish::Skin,10,.94f);
        joint(b,r*.94f);
        p.rod(b,c,r*.94f,skin,Finish::Skin,10,.87f);
        joint(c,r*.87f);
        p.rod(c,d,r*.87f,skin,Finish::Skin,10,.79f);
        joint(d,r*.79f);
    };
    constexpr float lengths[]{.069f,.078f,.073f,.054f};
    for (int i=0;i<4;i++) {
        const float y=.032f-i*.021f, r=.0115f-.0006f*i, length=lengths[i];
        const V a{x,y,i==3?.002f:-.006f};
        if (grip || fist) {
            const float z=grip?-.038f:-.032f, edge=grip?-s*.025f:-.022f;
            digit(a,{x-s*.012f,y,z},{edge+s*.013f,y,z-.002f},{edge,y,grip?-.014f:.002f},r);
        } else {
            const V b{-.005f*s,y*1.08f,-length*.53f};
            digit(a,b,{-.015f*s,y*1.14f,-length*.84f},{-.029f*s,y*1.17f,-length},r);
            if (left && i==2) {
                const V centre=a+(b-a)*.49f, axis=Vector3Normalize(b-a)*.004f;
                p.rod(centre-axis,centre+axis,.0118f,rgb(0xffcc63),Finish::Metal,18);
            }
        }
    }
    if (grip || fist)
        digit({s*.009f,.024f,.049f},{-s*.025f,.035f,.035f},{-s*.036f,.035f,.002f},
              {-s*.034f,.012f,fist?-.025f:-.014f},.016f);
    else
        digit({-.011f*s,.023f,.041f},{-.035f*s,.04f,.018f},{-.047f*s,.046f,-.005f},
              {-.048f*s,.042f,-.026f},.016f);
}

void legs(Frame &frame, Pose hip, float gait, float move, float crouch, bool seated) {
    for (int i=0;i<2;++i) {
        const float side=i?1.f:-1.f;
        const Pose joint=hip.at({side*.101f,0,0});
        const float stride=side*std::sin(gait)*move;
        const float lift=std::max(0.f,side*std::cos(gait))*move;
        const float drop=seated?.44f:.8f-.626f*crouch-.099f*lift;
        const float reach=seated?.426f:.176f*stride*(1-.65f*crouch)+.078f*crouch;
        // Solve two equal segments so both pieces meet at the knee in a deep squat.
        const float bend=std::acos(std::min(1.f,std::hypot(drop,reach)/(2*leg)));
        const float angle=std::atan2(reach,drop);
        auto &thigh=frame.poses[LeftThigh+i], &shin=frame.poses[LeftShin+i];
        thigh=joint.at({},rx(angle+bend));
        shin=thigh.at({0,-leg,0},rx(-2*bend));
        const Pose ankle{shin.point({0,-leg,0}),compose(hip.rot,ry(-side*.087f))};
        frame.poses[LeftFoot+i]=ankle.at({0,0,-.053f});
    }
}

Pose handle(Tool tool) {
    switch (tool) {
        case Tool::Pistol: return {{0,-.055f,.061f},rx(-.22f)};
        case Tool::Shotgun: case Tool::Cannon: return {{0,-.058f,.044f},rx(-.22f)};
        case Tool::Stapler: return {equipment::staplerGrip,rx(PI/2)};
        case Tool::Band: return {equipment::bandGrip,rx(-.17f)};
        case Tool::Plane: return {equipment::planeGrip,compose(rx(.39f),rz(-PI/2))};
        case Tool::Extinguisher: return {equipment::extinguisherGrip};
        case Tool::Grab: return {{0,-.078f,.042f},rx(-.21f)};
        case Tool::Door: return {{0,-.047f,.052f},rx(-.19f)};
        case Tool::Clipboard: return {{.112f,-.044f,0},ry(PI/2)};
        case Tool::Coffee: return {ceramic::held.point(ceramic::held.grip,0,0)};
        case Tool::Baton: return {{.004f,-.009f,.005f},ry(PI/2)};
        default: return {};
    }
}

Pose inverse(Pose p) { return {p.local({}),QuaternionInvert(p.rot)}; }

void hold(Frame &frame, Pose base, const Motion &m, float swing, float pitch) {
    const float use=m.use;
    Pose item;
    switch (m.tool) {
        case Tool::Coffee: {
            const float sip=m.sip;
            const Q tilt=rx(sip*.88f);
            const V rim=frame.poses[Head].point({0,-.083f,-.163f});
            const V start=base.point({.229f,-.371f+.021f*swing,-.324f});
            const Q turn=compose(frame.poses[Head].rot,tilt);
            const V end=rim-rotate(turn,ceramic::held.point(0,52,ceramic::held.wall(50)));
            item={Vector3Lerp(start,end,sip),QuaternionSlerp(base.rot,turn,sip)};
            break;
        }
        case Tool::Clipboard:
            item=base.at({.159f,-.275f+.03f*use,-.415f},compose(ry(.17f),rx(-.48f)));
            break;
        case Tool::Baton:
            item=base.at({.27f,-.293f-.19f*use,-.37f-.19f*use},rx(.23f*(1-use)));
            break;
        default:
            item=base.at({.292f,-.283f,-.11f},rx(pitch*.6f))
                     .at({0,-.058f+.024f*swing+.082f*use,-.301f+.066f*use},rx(.16f*use));
            break;
    }
    if (sandboxWeapon(m.tool) || m.tool==Tool::Extinguisher)
        frame.poses[LeftHand]=item.at(equipment::supportGrip(m.tool,m.travel),compose(ry(.45f),rx(-.74f)));
    frame.right=RightGrip;
    frame.poses[RightGrip]=item*handle(m.tool);
    frame.tool=item*inverse(equipment::viewFrame(m.tool));
}

} // namespace

std::array<Parts,Count> build() {
    std::array<Parts,Count> parts;
    pullover(parts[Torso]);
    face(parts[Head]);
    for (int i=0;i<2;++i) trousers(parts[LeftThigh+i],parts[LeftShin+i],parts[LeftFoot+i]);
    for (Part part:{LeftHand,RightHand,RightGrip,RightFist,LeftGrip}) hand(parts[part],part);
    return parts;
}

Frame animate(const Motion &m) {
    Frame frame{};
    const V right=rotate(m.eye.rot,{1,0,0}), look=rotate(m.eye.rot,front);
    const float pitch=std::asin(std::clamp(look.y,-1.f,1.f));
    const float gaze=std::atan2(-right.z,right.x);
    const float facing=m.cart ? cart::yaw(*m.cart) : gaze;
    const Pose base{m.eye.pos,ry(facing)};
    const bool seated=m.seated && !m.cart;
    const float move=seated?0:m.move, crouch=(seated || m.cart)?0:m.crouch;
    const float swing=move*std::sin(m.gait), breath=.005f*std::sin(m.time*2.7f);
    const float strike=m.tool==Tool::Hands && !m.cart?m.punch:0;
    const Pose hip=base.at({0,seated?-.70f:-.73f+.044f*crouch,.235f*crouch});
    legs(frame,hip,m.gait,move,crouch,seated);
    frame.poses[Torso]=hip.at({},compose(ry(.105f*swing+.31f*strike),rx(-.33f*crouch)));
    if (m.cart) {
        // Ease the head back to centre when the camera crosses behind the driver.
        const float turn=std::clamp(std::sin(gaze-facing)*1.48f,-1.25f,1.25f);
        frame.poses[Head]=base.at({0,breath,0},compose(ry(turn),rx(.52f*pitch)));
        frame.left=LeftGrip;
        frame.right=RightGrip;
        for (float side:{-1.f,1.f}) {
            // The thumbs point inwards and the cuffs point back towards the shoulders.
            const Q wrist=compose(rx(-.59f),rz(side*PI/2));
            frame.poses[side<0 ? frame.left : frame.right]=m.cart->at(cartGrip(side),wrist);
        }
        return frame;
    }
    frame.poses[Head]=base.at({0,breath,0},compose(rx(.52f*pitch+.17f*m.sip),rz(.041f*swing)));
    const float depth=seated?-.317f:-.168f-.12f*crouch;
    const float height=(seated?-.452f:-.543f+.14f*crouch)+breath+.042f*move;
    frame.poses[LeftHand]=base.at({-.322f,height+.047f*swing+.071f*strike,depth-.173f*swing},
                                  compose(ry(-.22f),rx(-.53f+.29f*swing)));
    if (m.tool!=Tool::Hands) {
        hold(frame,base,m,swing,pitch);
        return frame;
    }
    frame.right=strike>.06f && !m.slap?RightFist:RightHand;
    const Pose rest{{.322f,height-.047f*swing,depth+.173f*swing},compose(ry(.22f),rx(-.53f-.29f*swing))};
    const Pose hit=Pose{{},rx(.65f*pitch)}.at({.073f,-.132f,-.79f},m.slap?rx(.91f):rz(1.37f));
    frame.poses[frame.right]=base.at(Vector3Lerp(rest.pos,hit.pos,strike),
                                     QuaternionSlerp(rest.rot,hit.rot,strike));
    return frame;
}

} // namespace office::avatar
