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
    print(-.004f,.064f,.165f,.006f,"FORM 024-B  /  WORKING COPY",true);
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
    parts.mark({{.004f,-.060f,-.016f},back},{.042f,.0029f},"HR  12 / 24",rgb(0xc3d0db),true);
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

} // namespace office::equipment
