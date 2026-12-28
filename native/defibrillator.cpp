#include "defibrillator.hpp"

namespace office {
namespace {

constexpr Color ivory = rgb(0xeee9d5);
constexpr Color amber = rgb(0xff6316);
constexpr Color rubber = rgb(0x23252a);
constexpr Color steel = rgb(0xc3cdd1);
constexpr float handle = .066f;

void warning(Parts &parts, V origin) {
    // The bolt reads in the same direction on both mouldings.
    Surface decal;
    decal.finish = Finish::Enamel;
    auto triangle = [&](V a, V b, V c, Color color) {
        for (auto v : {a,b,c}) {
            decal.indices.push_back(decal.vertices.size());
            decal.vertices.push_back({origin+v*.001f,{0,0,1},color});
        }
    };
    constexpr Color black = rgb(0x131310);
    triangle({-20,-16,0},{20,-16,0},{0,19,0},black);
    triangle({-16,-14,.2f},{16,-14,.2f},{0,15,.2f},rgb(0xffd600));
    triangle({-6,-4,.4f},{1,-2,.4f},{3,10,.4f},black);
    triangle({-6,-4,.4f},{6,0,.4f},{0,0,.4f},black);
    triangle({-3,-12,.4f},{6,0,.4f},{0,-1,.4f},black);
    parts.surfaces.push_back(std::move(decal));
}

void lead(Parts &parts, float side) {
    const V socket{-.029f*side,-.068f,.012f};
    const Pose boot{socket,rx(PI)};
    parts.loft(boot,{{0,.008f,.008f},{.009f,.008f,.008f},{.030f,.004f,.004f},
                     {.038f,.003f,.003f}},rubber,Finish::Rubber,20,1);
    for (int i=0;i<5;++i)
        parts.cylinder(boot.point({0,.011f+.004f*i,0}),.0086f-.00078f*i,.002f,
                       rgb(0x383939),Finish::Rubber,identity,20);

    // Sweep a round cord along a helix. The straight ends keep the cable continuous to below the frame.
    Surface cord;
    cord.finish = Finish::Rubber;
    constexpr int sides = 8, steps = 18*16;
    constexpr float radius = .008f, pitch = .010f/(2*PI);
    const V start = boot.point({0,.037f,0});
    for (int i=0;i<=steps;++i) {
        const float angle = 2*PI*i/16;
        const V radial{std::cos(angle),0,std::sin(angle)};
        const V tangent = Vector3Normalize({-radius*radial.z,-pitch,radius*radial.x});
        const V across = Vector3CrossProduct(tangent,radial);
        const V centre = start+radial*radius-V{radius,angle*pitch,0};
        for (int j=0;j<sides;++j) {
            const float a = 2*PI*j/sides;
            const V normal = radial*std::cos(a)+across*std::sin(a);
            cord.vertices.push_back({centre+normal*.0027f,normal,rubber});
            if (!i) continue;
            const int u = (i-1)*sides+j, v = (i-1)*sides+(j+1)%sides;
            for (int index : {u,v,u+sides,v,v+sides,u+sides}) cord.indices.push_back(index);
        }
    }
    parts.surfaces.push_back(std::move(cord));
    const V end = start-V{0,.180f,0};
    parts.rod(end,end+V{0,-.52f,0},.0027f,rubber,Finish::Rubber,12);
}

void bridge(Parts &parts, float x, bool right) {
    const Pose grip{{x,0,handle}};
    parts.loft(grip,{{-.051f,.017f,.017f},{-.042f,.017f,.017f},{-.029f,.014f,.015f},
                     {-.004f,.014f,.016f},{.022f,.015f,.016f},{.040f,.016f,.017f},
                     {.047f,.018f,.017f}},rgb(0x454947),Finish::Rubber,32,.78f);
    for (float end : {-1.f,1.f}) {
        const Pose support{{x,.052f*end,0},rx(PI/2)};
        parts.loft(support,{{.013f,.024f,.018f},{.024f,.023f,.017f},{.042f,.019f,.013f},
                            {.060f,.020f,.015f,0,.002f*end},{.074f,.020f,.015f,0,.002f*end},
                            {.081f,.018f,.014f,0,.003f*end},{.084f,.014f,.011f,0,.003f*end}},
                   ivory,Finish::Plastic,32,.58f);
    }
    const Q axis = rx(PI/2);
    for (int i=0;i<2;++i) {
        const float radius = i ? .006f : .0095f;
        const float offset = (i ? -.013f : .0075f)*(right ? 1.f : -1.f);
        const V centre{x+offset,.049f,.084f};
        parts.cylinder(centre,radius+.0016f,.003f,rubber,Finish::Rubber,axis,24);
        parts.loft({centre,axis},{{.001f,radius,radius},{.004f,radius,radius},
                   {.0055f,radius*.92f,radius*.92f},{.006f,radius*.77f,radius*.77f}},
                   i ? rgb(0x12b957) : rgb(0xe32619),Finish::Plastic,28,1);
    }
    parts.cylinder({x,-.049f,.084f},.004f,.0009f,steel,Finish::Brushed,axis,20);
    for (float a : {0.f,PI/2})
        parts.box({x,-.049f,.0845f},{.005f,.001f,.0002f},rubber,Finish::Matte,0,rz(a));
}

float phase(float time,float begin,float end) {
    const float t = std::clamp((time-begin)/(end-begin),0.f,1.f);
    return t*t*(3-2*t);
}

} // namespace

Parts makePaddle(bool right) {
    Parts parts;
    const float side = right ? 1.f : -1.f;
    const Pose axis{{},rx(PI/2)};
    parts.loft(axis,{{-.012f,.048f,.063f},{-.011f,.051f,.066f},{-.009f,.052f,.067f},
                     {-.002f,.052f,.067f},{0,.051f,.066f}},steel,Finish::Chrome,48,.48f);
    parts.loft(axis,{{-.003f,.053f,.068f},{.001f,.055f,.070f},{.005f,.055f,.070f}},
               ivory,Finish::Plastic,48,.47f);
    parts.loft(axis,{{.004f,.055f,.070f},{.005f,.059f,.074f},{.007f,.060f,.075f},
                     {.010f,.060f,.075f},{.012f,.057f,.072f}},amber,Finish::Plastic,48,.44f);
    parts.loft(axis,{{.011f,.056f,.071f},{.014f,.055f,.070f},{.018f,.052f,.067f},
                     {.020f,.047f,.062f}},ivory,Finish::Plastic,48,.46f);
    warning(parts,{-.024f*side,.031f,.0202f});
    parts.mark({{-.024f*side,-.009f,.0202f}},{.036f,.007f},right ? "APEX" : "STERNUM",rubber,true);
    bridge(parts,.017f*side,right);
    lead(parts,side);
    return parts;
}

Resuscitation defibrillate(Vector2 screen, float seconds) {
    const float raised = phase(seconds,0,.235f)-phase(seconds,.57f,defibrillatorDuration);
    const float press = phase(seconds,.265f,defibrillatorShock)-phase(seconds,.485f,.64f);
    const float kick = phase(seconds,defibrillatorShock,.45f)-phase(seconds,.45f,.485f);
    const float flash = 1-phase(seconds,defibrillatorShock,defibrillatorShock+.055f);
    const float focal = screen.y*.5f/std::tan(equipment::field*.5f*DEG2RAD);
    const float depth = (.348f+.090f*press-.012f*kick)*std::max(1.f,1.26f*screen.y/screen.x);
    const float y = -.056f-.021f*press+.008f*kick-(1-raised)*depth;
    const auto paddle = [&](float side) {
        const float spread = .151f-.040f*press+.034f*(1-raised);
        const Q turn = compose(rz(side*(.21f-.13f*press)),ry(side*(.50f-.46f*press)));
        return Pose{{side*spread,y,-depth},compose(turn,rx(.14f-.12f*press))};
    };
    const Pose left = paddle(-1), right = paddle(1);
    const auto arm = [&](Pose pose,bool rightHand) {
        const V p = pose.point({rightHand ? .017f : -.017f,0,handle});
        const float scale = focal/-p.z;
        const V axis = rotate(pose.rot,up);
        const float roll = std::atan2(axis.x,axis.y);
        // Angle the forearms down so the cropped sleeves run off the display during the press.
        const float wrist = rightHand ? .38f : -.49f;
        return Arm{rightHand ? Photo::RightGrip : Photo::LeftGrip,
                   rightHand ? Vector2{132,169} : Vector2{877,190},
                   screen*.5f+Vector2{p.x,-p.y}*scale,scale*.00039f,roll+wrist};
    };
    return {left,right,{arm(left,false),arm(right,true)},seconds<defibrillatorShock ? 0.f : flash};
}

} // namespace office
