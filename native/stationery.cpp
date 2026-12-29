#include "equipment.hpp"
#include "mug.hpp"

namespace office::equipment {
namespace {

constexpr Color nickel = rgb(0x929895);
constexpr Color steel = rgb(0x5d635f);
constexpr Color oxide = rgb(0x646d71);
constexpr Color pencil = rgb(0x534e49);
constexpr float turn = 2*PI;

void scratch(Parts &parts, V at, float length, float width, float angle, Color color,
             Q face = identity) {
    parts.box(at,{length,width,.00013f},color,Finish::Matte,0,compose(face,rz(angle)));
}

void screw(Parts &parts, V at, Q face, float radius, float angle) {
    const Pose frame{at,face};
    parts.cylinder(at,radius,.0012f,nickel,Finish::Brushed,compose(face,rx(PI/2)),24,.88f);
    scratch(parts,frame.point({0,0,.00062f}),radius*1.52f,radius*.25f,angle,steel,face);
}

void coil(Parts &parts, Pose frame, float radius, float length, int turns, float wire, Color color) {
    constexpr int stepsPerTurn = 16;
    const int steps = turns*stepsPerTurn;
    const auto point = [&](int step) {
        const float angle = turn*step/stepsPerTurn;
        return frame.point({radius*std::cos(angle),length*step/steps,radius*std::sin(angle)});
    };
    V previous = point(0);
    for (int step = 1; step <= steps; ++step) {
        const V next = point(step);
        const V overlap = Vector3Normalize(next-previous)*wire*.24f;
        parts.rod(previous-overlap,next+overlap,wire,color,Finish::Gunmetal,8);
        previous = next;
    }
}

void dispositionForm(Parts &parts) {
    constexpr Color ink = rgb(0x3e403a);
    constexpr Color rule = rgb(0x8c8271);
    constexpr float z = .00896f;
    const auto print = [&](float x, float y, float width, float height, const char *text, bool mono = false) {
        parts.mark({{x,y,z}},{width,height},text,ink,mono);
    };
    print(-.004f,.103f,.177f,.008f,"OFFICE OF INTERNAL SERVICES");
    print(-.004f,.082f,.185f,.015f,"SESSION REVIEW");
    print(-.051f,.064f,.075f,.006f,"FORM 024-B",true);
    print(.042f,.064f,.075f,.006f,"WORKING COPY",true);
    scratch(parts,{-.004f,.053f,z},.181f,.00062f,0,rule);
    print(-.004f,.037f,.177f,.0109f,"$NAME");
    print(-.004f,.021f,.179f,.0095f,"$SESSION");
    print(-.051f,.000f,.075f,.0066f,"OFFICE");
    print(.042f,.000f,.075f,.0066f,"STATUS");
    print(-.051f,-.015f,.075f,.0105f,"$OFFICE",true);
    print(.042f,-.015f,.078f,.0105f,"$STATUS");
    print(-.051f,-.035f,.075f,.0066f,"TOKENS");
    print(.042f,-.035f,.075f,.0066f,"COST");
    print(-.051f,-.049f,.075f,.0105f,"$TOKENS",true);
    print(.042f,-.049f,.078f,.0105f,"$COST",true);
    for (float x:{-.051f,.042f}) for (float y:{-.024f,-.058f})
        scratch(parts,{x,y,z},.081f,.00043f,0,rule);
    print(-.004f,-.076f,.175f,.0068f,"REASON FOR TAKING NO ACTION");
    parts.mark({{-.008f,-.093f,z+.00012f},rz(-.038f)},{.155f,.008f},"Pending receipt of this form.",pencil);
    scratch(parts,{-.004f,-.101f,z},.181f,.00033f,0,rule);
    print(-.014f,-.124f,.146f,.0057f,"RETAIN UNTIL DISPOSAL APPROVED",true);
    print(.063f,-.135f,.054f,.0047f,"COPY 2 OF 2",true);
}

} // namespace

Parts clipboard() {
    Parts parts;
    constexpr Color board = rgb(0xbba27c);
    constexpr Color page = rgb(0xf7f7f3);
    const Q back = ry(PI);
    parts.box({0,0,0},{.231f,.312f,.0087f},board,Finish::Wood,.0024f);
    parts.box({-.061f,-.098f,-.00457f},{.068f,.026f,.00046f},rgb(0xbeb08e),Finish::Tape,.00018f,rz(.07f));
    parts.mark({{-.061f,-.098f,-.00488f},compose(back,rz(-.07f))},{.058f,.0059f},
               "STORES  02194",rgb(0x5d5342),true);

    parts.loft({{-.001f,0,.0050f},rz(-.023f)},{
        {-.145f,.100f,.00060f,0,-.00018f},{-.138f,.105f,.00063f},
        {.100f,.104f,.00061f},{.125f,.096f,.00062f}
    },rgb(0xe1e4dc),Finish::Paper,40,.16f);
    parts.loft({{.004f,0,.00625f},rz(.047f)},{
        {-.144f,.102f,.00061f,0,.00041f},{-.131f,.102f,.00052f},
        {.096f,.103f,.00052f},{.127f,.103f,.00051f}
    },rgb(0xd3ddd8),Finish::Paper,40,.16f);
    parts.loft({{-.006f,0,.0073f},rz(.014f)},{
        {-.147f,.095f,.00053f,.002f,.00017f},{-.134f,.104f,.00048f},
        {.106f,.104f,.00048f},{.129f,.103f,.00047f}
    },rgb(0xedece4),Finish::Paper,40,.16f);
    parts.loft({{0,0,.00836f}},{
        {-.143f,.088f,.00035f,.009f},{-.121f,.100f,.00035f,-.003f},
        {.108f,.100f,.00035f,-.003f},{.129f,.100f,.00035f,-.003f}
    },page,Finish::Paper,48,.15f);
    parts.loft({{-.090f,-.133f,.0092f},rz(-.80f)},{
        {-.010f,.012f,.00033f},{-.003f,.0095f,.00034f,0,.0006f},
        {.006f,.0003f,.00028f,0,.0010f}
    },rgb(0xdbdad2),Finish::Paper,24,.23f);
    dispositionForm(parts);

    parts.box({-.006f,.140f,.0067f},{.096f,.026f,.0047f},steel,Finish::Gunmetal,.0012f);
    for (float x : {-.045f,.033f}) {
        parts.box({x,.141f,.0110f},{.012f,.021f,.0096f},oxide,Finish::Patina,.0012f);
        screw(parts,{x,.143f,.0161f},identity,.0030f,x*19);
        parts.cylinder({x,.143f,-.0052f},.0043f,.0019f,oxide,Finish::Patina,rx(PI/2),26,.88f);
    }
    parts.rod({-.052f,.144f,.0136f},{.041f,.144f,.0136f},.00255f,nickel,Finish::Brushed,32);
    coil(parts,{{-.029f,.144f,.0136f},rz(-PI/2)},.0038f,.020f,4,.00076f,nickel);
    parts.rod({-.027f,.139f,.0158f},{-.027f,.126f,.0158f},.00081f,steel,Finish::Gunmetal);
    parts.box({-.006f,.124f,.0159f},{.075f,.012f,.0045f},nickel,Finish::Brushed,.00085f,rx(-.22f));
    parts.box({-.006f,.117f,.0124f},{.065f,.0041f,.0051f},steel,Finish::Brushed,.00051f,rx(-.46f));
    parts.mark({{-.007f,.126f,.0189f},rx(-.22f)},{.038f,.0033f},"STAFF SUPPLY",rgb(0x5a5d58));

    constexpr Color pen = rgb(0x282e2e);
    parts.loft({{.105f,0,.0130f},rz(-.046f)},{
        {-.053f,.00055f,.00055f},{-.047f,.0011f,.0011f},
        {-.045f,.0024f,.0024f},{-.036f,.0042f,.0042f},
        {-.034f,.00455f,.00455f},{.060f,.00445f,.00445f},
        {.063f,.0034f,.0034f},{.070f,.00335f,.00335f}
    },pen,Finish::Bakelite,32,1);
    const Pose penFrame{{.105f,0,.0130f},rz(-.046f)};
    parts.cylinder(penFrame.point({0,-.023f,0}),.00462f,.020f,rgb(0x3c3934),Finish::Rubber,penFrame.rot,32);
    for (float y : {-.032f,-.028f,-.024f,-.020f,-.016f,-.012f})
        parts.cylinder(penFrame.point({0,y,0}),.00483f,.0007f,pen,Finish::Rubber,penFrame.rot,24);
    parts.cylinder(penFrame.point({0,.057f,0}),.00458f,.0016f,nickel,Finish::Brushed,penFrame.rot,32);
    parts.box(penFrame.point({0,.046f,.0046f}),{.003f,.028f,.0011f},nickel,Finish::Brushed,.00036f,penFrame.rot);
    parts.box(penFrame.point({0,.055f,.0025f}),{.0035f,.0035f,.005f},steel,Finish::Metal,.00047f,penFrame.rot);
    parts.box({.106f,.029f,.0053f},{.018f,.015f,.0022f},rgb(0x5a5846),Finish::Canvas,.0007f,rz(-.046f));
    return parts;
}

Parts emptyCup() {
    Parts parts;
    constexpr auto cup=ceramic::held;
    ceramic::shell(parts,cup,96,12);
    ceramic::handle(parts,cup,32,56,8);
    for (float yaw:{-.748f,PI-.748f})
        parts.froment({cup.point(0,5,0),ry(yaw)},.047f,cup.taper);
    return parts;
}

Parts coffee() {
    Parts parts=emptyCup();
    ceramic::coffeeSurface(parts,ceramic::held,96,32);
    return parts;
}

Parts stamp(bool approved) {
    Parts parts;
    constexpr Color shell=rgb(0x263542), rubber=rgb(0x303337), label=rgb(0xf1f1ea);
    const Color head=approved ? rgb(0x22664a) : rgb(0x932e38);
    const Color ink=approved ? rgb(0x10623e) : rgb(0x9a1926);
    const Q back=ry(PI), top=rx(-PI/2), axle=rz(-PI/2);
    // The top travels along the two guide rails to invert the pad.
    parts.loft({{.004f,0,.005f}},{
        {-.041f,.029f,.016f},{-.039f,.0308f,.0176f},{-.029f,.031f,.0178f},
        {-.022f,.028f,.0168f},{.001f,.027f,.0161f},{.008f,.029f,.017f},
        {.013f,.034f,.019f},{.024f,.035f,.019f},{.027f,.034f,.018f},{.029f,.031f,.016f}
    },head,Finish::Plastic,36,.31f);
    parts.box({.004f,.0291f,.005f},{.052f,.0009f,.022f},label,Finish::Paper,.00039f);
    parts.mark({{.004f,.0298f,.005f},top},{.046f,.010f},approved ? "ACCEPTÉ" : "REFUSÉ",ink);
    parts.box({.004f,.0301f,.005f},{.056f,.0012f,.026f},rgb(0xceeffb,29),Finish::Glass,.00055f);
    parts.box({.004f,-.041f,.005f},{.063f,.004f,.036f},shell,Finish::Plastic,.0013f);
    for (float x:{-.024f,.032f}) {
        parts.box({x,-.062f,.005f},{.0038f,.041f,.029f},shell,Finish::Plastic,.0007f);
        parts.box({x,-.062f,.004f},{.0015f,.033f,.033f},nickel,Finish::Brushed,.0004f);
    }
    parts.rod({.004f,-.074f,.005f},{.004f,-.04f,.005f},.004f,nickel,Finish::Brushed,24);
    coil(parts,{{.004f,-.071f,.005f}},.0075f,.026f,6,.00086f,nickel);
    parts.box({.004f,-.069f,.005f},{.055f,.006f,.029f},steel,Finish::Brushed,.0005f);
    parts.box({.004f,-.073f,.005f},{.053f,.003f,.025f},ink,Finish::Ink,.0008f);
    for (float sign:{-1.f,1.f}) {
        const float x=.004f+sign*.034f;
        const Q side=ry(sign*PI/2);
        parts.box({x,-.078f,.005f},{.0043f,.059f,.041f},shell,Finish::Plastic,.0019f);
        parts.box({x+sign*.0022f,-.077f,.005f},{.00085f,.036f,.0091f},rubber,Finish::Rubber,.0004f);
        parts.cylinder({x+sign*.0031f,-.084f,.005f},.0038f,.002f,nickel,Finish::Brushed,axle,22);
        screw(parts,{x+sign*.0041f,-.084f,.005f},side,.0028f,.78f*sign);
        for (float z:{-.010f,.020f}) {
            parts.box({x-sign*.002f,-.083f,z},{.0024f,.046f,.0031f},nickel,Finish::Brushed,.00055f);
        }
    }
    parts.box({.004f,-.056f,-.014f},{.066f,.016f,.0038f},shell,Finish::Plastic,.0012f);
    parts.mark({{.004f,-.054f,-.016f},back},{.051f,.0052f},"SELF-INKING",label,true);
    parts.mark({{.004f,-.060f,-.016f},back},{.042f,.0029f},"HUMAN RESOURCES",rgb(0xc3d0db),true);
    parts.box({.004f,-.055f,.0235f},{.067f,.011f,.003f},shell,Finish::Plastic,.0008f);
    parts.mark({{.004f,-.055f,.0252f}},{.055f,.0044f},"PRESS TO REFILL",label,true);
    for (float x:{-.024f,.032f})
        parts.box({x,-.066f,.0237f},{.008f,.008f,.004f},head,Finish::Plastic,.0012f);
    parts.rod({-.034f,-.084f,.005f},{.042f,-.084f,.005f},.0028f,nickel,Finish::Brushed,24);
    for (int i=0;i<6;++i) {
        const float x=-.016f+.008f*i;
        parts.cylinder({x,-.084f,.005f},.0095f,.0068f,rubber,Finish::Rubber,axle,24);
        parts.cylinder({x+.003f,-.084f,.005f},.0105f,.0015f,nickel,Finish::Brushed,axle,24);
        for (int tooth=0;tooth<10;++tooth) {
            Pose wheel{{x,-.084f,.005f},rx(turn*tooth/10)};
            parts.box(wheel.point({0,0,.0095f}),{.0055f,.0049f,.0015f},rubber,Finish::Rubber,.00027f,wheel.rot);
        }
    }
    parts.box({.004f,-.101f,.005f},{.059f,.0045f,.027f},steel,Finish::Gunmetal,.001f);
    parts.box({.004f,-.104f,.005f},{.056f,.0026f,.025f},ink,Finish::Ink,.00042f);
    parts.box({.004f,-.108f,.005f},{.075f,.007f,.044f},shell,Finish::Plastic,.0015f);
    parts.box({.004f,-.112f,.005f},{.073f,.002f,.043f},rubber,Finish::Rubber,.00085f);
    return parts;
}

Parts stapler() {
    Parts p;
    constexpr Color base=rgb(0x242732),red=rgb(0xd53626),grip=rgb(0x88251f);
    p.box({0,-.021f,-.039f},{.058f,.009f,.231f},base,Finish::Rubber,.004f);
    p.box({0,-.014f,-.039f},{.061f,.012f,.233f},red,Finish::Enamel,.005f);
    p.box({0,-.007f,-.124f},{.044f,.004f,.047f},nickel,Finish::Brushed,.002f);
    for (float side:{-1.f,1.f}) {
        p.box({side*.008f,-.0048f,-.133f},{.013f,.0006f,.004f},steel,Finish::Gunmetal,.0002f);
        p.box({side*.019f,.004f,.043f},{.007f,.037f,.045f},steel,Finish::Brushed,.003f);
        screw(p,{side*.023f,.011f,.048f},ry(side*PI/2),.009f,.47f);
    }
    const Pose magazine{{0,.011f,.048f},rx(.067f)};
    p.box(magazine.point({0,0,-.097f}),{.033f,.016f,.202f},nickel,Finish::Brushed,.002f,magazine.rot);
    for (float side:{-1.f,1.f}) {
        p.box(magazine.point({side*.0166f,0,-.127f}),{.0006f,.006f,.079f},
              base,Finish::Gunmetal,0,magazine.rot);
        for (int i=0;i<19;++i)
            p.box(magazine.point({side*.017f,0,-.163f+i*.003f}),{.0004f,.005f,.0024f},
                  nickel,Finish::Metal,0,magazine.rot);
    }
    p.box(stapleSlot+V{0,.007f,.006f},{.032f,.018f,.012f},steel,Finish::Brushed,.001f);
    p.box(stapleSlot+V{0,0,.002f},{.024f,.003f,.004f},base,Finish::Gunmetal);
    coil(p,{{0,.001f,-.008f}},.007f,.016f,4,.0011f,oxide);
    // A broad thumb pad tapers down to the rear hinge.
    p.loft({{0,.027f,0},rx(PI/2)},{
        {-.155f,.020f,.010f,0,-.016f},{-.149f,.027f,.017f,0,-.016f},
        {-.125f,.028f,.019f,0,-.016f},{-.048f,.025f,.017f,0,-.009f},
        {.033f,.023f,.015f,0,.001f},{.061f,.024f,.017f,0,.003f},
        {.074f,.017f,.010f,0,.006f}},red,Finish::Enamel,28,.46f);
    for (int i=0;i<7;++i)
        p.box({0,.0596f-i*.00058f,-.105f+i*.005f},{.031f,.003f,.0026f},grip,Finish::Rubber,.001f);
    p.box({0,.051f,-.031f},{.027f,.003f,.043f},base,Finish::Enamel,.001f,rx(.14f));
    p.mark({{0,.053f,-.031f},rx(.14f-PI/2)},{.025f,.009f},"24/6",WHITE,true);
    return p;
}

Parts bandLauncher() {
    Parts p;
    constexpr Color maple=rgb(0xe4b76d),oak=rgb(0xab6438),ink=rgb(0x493428);
    constexpr Color tape=rgb(0x157b83),elastic=rgb(0xff9821);
    const Pose grip{bandGrip,rx(-.17f)};
    p.box(grip.pos,{.038f,.127f,.049f},oak,Finish::Wood,.007f,grip.rot);
    for (int i=-3;i<=3;++i)
        p.box(grip.point({0,i*.012f,0}),{.041f,.011f,.052f},tape,Finish::Tape,.004f,grip.rot);
    p.box({0,0,-.046f},{.043f,.025f,.212f},maple,Finish::Wood,.004f);
    // A ruler doubles as the spine. A binder clip holds the stretched loop.
    for (int i=0;i<=18;++i) {
        const float width=i%5==0?.014f:.007f;
        p.box({.017f-width*.5f,.0127f,.043f-i*.010f},{width,.0005f,.001f},ink,Finish::Ink);
    }
    const V latch{0,.033f,.048f};
    p.box(latch,{.046f,.041f,.021f},rgb(0x2d3740),Finish::Metal,.003f);
    for (float side:{-1.f,1.f}) {
        const V foot{side*.009f,0,-.143f}, tip=forkCentre+V{side*.075f,0,0};
        const Q angle=rz(-side*.654f);
        p.box((foot+tip)*.5f,{.025f,.142f,.026f},maple,Finish::Wood,.003f,angle);
        p.cylinder(foot,.009f,.038f,steel,Finish::Metal,rx(PI/2));
        screw(p,foot+V{0,0,.020f},identity,.007f,side*.4f);
        p.box(tip,{.030f,.024f,.031f},tape,Finish::Tape,.004f,angle);
        for (float layer:{-.004f,.004f}) {
            const V offset{0,layer,0};
            p.rod(tip+offset,latch+offset+V{side*.016f,.010f,.012f},.0031f,elastic,Finish::Rubber,10);
            p.cylinder(tip+offset,.018f,.005f,elastic,Finish::Rubber,angle,16);
        }
        p.rod(latch+V{side*.018f,.014f,.012f},latch+V{side*.011f,-.034f,.028f},
              .0017f,nickel,Finish::Chrome);
    }
    p.rod(latch+V{-.011f,-.034f,.028f},latch+V{.011f,-.034f,.028f},.0017f,nickel,Finish::Chrome);
    return p;
}

Parts paperPlane() {
    Parts p;
    constexpr Color white=rgb(0xfff8de),fold=rgb(0xded7bf),blue=rgb(0x196399),red=rgb(0xe04c35);
    Surface sheet;
    sheet.finish=Finish::Paper;
    // Give each crease its own normal. The underside is visible when the player banks the plane.
    const auto panel=[&](V a,V b,V c,Color color) {
        V normal=Vector3Normalize(Vector3CrossProduct(b-a,c-a));
        if (normal.y<0) { std::swap(b,c); normal=normal*(-1.f); }
        for (float side:{1.f,-1.f}) {
            for (V v:{a,b,c}) {
                sheet.indices.push_back((unsigned short)sheet.vertices.size());
                sheet.vertices.push_back({v+normal*(side*.00018f),normal*side,color});
            }
            std::swap(b,c);
        }
    };
    const V keel{0,-.037f,.111f};
    for (float side:{-1.f,1.f}) {
        const V root{side*.006f,.006f,.111f}, seam{side*.041f,.019f,.111f};
        const V edge{side*.115f,.035f,.111f},winglet{side*.126f,.055f,.111f};
        panel(planeNose,keel,root,fold);
        panel(planeNose,root,seam,white);
        panel(planeNose,seam,edge,side<0 ? rgb(0xf3ebd3) : white);
        panel(planeNose,edge,winglet,blue);
        for (V end:{root,seam,edge})
            p.rod(planeNose,end,.00065f,fold,Finish::Paper,6);
        p.rod(root,edge,.00065f,white,Finish::Paper,6);
        // Diagonal air-mail bars run along the trailing edge of each outer panel.
        for (int i=0;i<7;++i) {
            const V base=Vector3Lerp(seam,edge,.08f+i*.13f);
            const V from=base+V{0,.0007f,0};
            const V to=Vector3Lerp(base+V{side*.006f,.0013f,0},planeNose,.055f)+V{0,.0007f,0};
            p.rod(from,to,.0012f,i%2 ? red : blue,Finish::Ink,6);
        }
    }
    p.rod(planeNose,keel,.0008f,white,Finish::Paper,6);
    p.surfaces.push_back(std::move(sheet));
    return p;
}

Parts extinguisher() {
    Parts p;
    constexpr Color red=rgb(0xc92921),black=rgb(0x25292e),yellow=rgb(0xffbd25),paper=rgb(0xfff4db);
    const Pose tank{{0,0,-.042f}};
    p.loft(tank,{{-.298f,.053f,.053f},{-.286f,.068f,.068f},{-.272f,.071f,.071f},
                 {-.058f,.071f,.071f},{-.041f,.068f,.068f},{-.025f,.054f,.054f},
                 {-.015f,.028f,.028f}},red,Finish::Enamel,32,1);
    p.cylinder(tank.point({0,-.292f,0}),.073f,.024f,black,Finish::Rubber,identity,32);
    p.cylinder(tank.point({0,-.011f,0}),.029f,.024f,nickel,Finish::Brushed,identity,20);
    p.box(tank.point({0,.019f,0}),{.048f,.046f,.069f},steel,Finish::Metal,.007f);
    p.box(extinguisherGrip,{.034f,.117f,.036f},black,Finish::Rubber,.008f);
    p.box({0,.012f,.038f},{.039f,.020f,.101f},steel,Finish::Brushed,.005f);
    p.box({0,.048f,.025f},{.041f,.014f,.142f},red,Finish::Enamel,.005f,rx(-.15f));
    p.box({0,-.093f,.043f},{.038f,.016f,.069f},steel,Finish::Brushed,.004f);
    for (int i=0;i<6;++i)
        p.box(extinguisherGrip+V{0,i*.012f-.03f,0},{.037f,.005f,.039f},oxide,Finish::Rubber,.002f);
    const Pose gauge{{-.054f,.021f,-.037f},ry(-.88f)};
    p.rod(gauge.pos,{0,.021f,-.037f},.009f,nickel,Finish::Brushed);
    p.cylinder(gauge.pos,.027f,.032f,nickel,Finish::Chrome,compose(gauge.rot,rx(PI/2)),24);
    p.cylinder(gauge.point({0,0,.016f}),.023f,.002f,paper,Finish::Plastic,compose(gauge.rot,rx(PI/2)),24);
    for (int i=-5;i<=5;++i) {
        const Pose tick=gauge.at({},rz(i*.33f));
        p.box(tick.point({0,.017f,.0172f}),{.003f,.006f,.0006f},
              std::abs(i)<3 ? rgb(0x168854) : red,Finish::Ink,0,tick.rot);
    }
    p.rod(gauge.point({0,0,.018f}),gauge.point({.005f,.016f,.018f}),.0012f,black,Finish::Metal);
    for (int i=-10;i<=10;++i) {
        const Pose strip=tank.at({},ry(-1.25f+i*.076f));
        p.box(strip.point({0,-.162f,.071f}),{.0055f,.143f,.001f},paper,Finish::Paper,0,strip.rot);
        p.box(strip.point({0,-.111f,.0717f}),{.0055f,.029f,.0006f},red,Finish::Ink,0,strip.rot);
        for (int j=0;j<7;++j) if (std::abs(i)<9-j%3)
            p.box(strip.point({0,-.141f-j*.012f,.0717f}),{.0055f,.003f,.0006f},black,Finish::Ink,0,strip.rot);
    }
    p.cylinder({0,.022f,-.132f},.018f,.134f,nickel,Finish::Brushed,rx(PI/2),20);
    p.cylinder({0,.022f,-.181f},.026f,.113f,black,Finish::Rubber,rx(PI/2),20);
    for (int i=0;i<8;++i)
        p.cylinder({0,.022f,-.139f-i*.012f},.028f,.006f,steel,Finish::Rubber,rx(PI/2),20);
    p.cylinder({0,.022f,-.239f},.031f,.013f,yellow,Finish::Enamel,rx(PI/2),24);
    p.loft({hornMouth,rx(PI/2)},{{0,.063f,.063f},{.01f,.063f,.063f},{.098f,.033f,.033f},
           {.112f,.030f,.030f}},black,Finish::Gunmetal,32,1);
    p.lofts.back().open=Loft::Bottom;
    // The flared mouth needs an inner wall when viewed from the front.
    Surface bore;
    bore.finish=Finish::Gunmetal;
    for (int i=0;i<=32;++i) {
        const V radial=rotate(rz(turn*i/32),up);
        const V inward=Vector3Normalize(front*.33f-radial);
        const V rim=hornMouth+radial*.057f;
        bore.vertices.push_back({hornMouth+radial*.063f,front,nickel});
        bore.vertices.push_back({rim,front,nickel});
        bore.vertices.push_back({rim,inward,black});
        bore.vertices.push_back({hornMouth+radial*.020f-front*.110f,inward,rgb(0x0d1114)});
        if (i==32) break;
        for (int j:{0,2}) for (int index:{0,1,4,4,1,5})
            bore.indices.push_back((unsigned short)(i*4+j+index));
    }
    p.surfaces.push_back(std::move(bore));
    return p;
}

} // namespace office::equipment
