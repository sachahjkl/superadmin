#include "equipment.hpp"

namespace office::equipment {
namespace {

constexpr auto graphite = rgb(0x41403f);
constexpr auto gripBlack = rgb(0x242526);
constexpr auto socket = rgb(0x212222);
constexpr auto castAluminum = rgb(0x92938e);
constexpr auto steel = rgb(0x838581);
constexpr V cableExit{0,.048f,-.310f};

const Q alongZ = rx(PI/2);
const Q left = ry(-PI/2);
const Q frontFace = ry(PI);

void screw(Parts &parts, Pose face, float radius) {
    const Q axis = face.at({},alongZ).rot;
    parts.cylinder(face.point({0,0,.00013f}),radius,.00038f,steel,Finish::Brushed,axis,16);
    parts.box(face.point({0,0,.00034f}),{radius*1.35f,.00039f,.00012f},
              socket,Finish::Matte,0,face.at({},rz(.37f)).rot);
}

void housing(Parts &parts) {
    const Pose axis{{0,.039f,0},alongZ};
    parts.loft(axis,{{-.233f,.036f,.027f,0,-.005f},{-.222f,.040f,.031f,0,-.004f},
        {-.194f,.044f,.034f,0,-.002f},{-.137f,.044f,.036f},{.070f,.044f,.036f},
        {.091f,.041f,.033f},{.101f,.037f,.030f},{.105f,.034f,.028f}},
        graphite,Finish::Enamel,36,.48f);

    // The shallow insert screens the motor vents at the back of the housing.
    const Pose rear{{0,.042f,.105f}};
    parts.box(rear.pos,{.045f,.021f,.0016f},socket,Finish::Matte,.001f);
    for (int i = 0; i < 6; ++i) {
        const float y = -.009f+i*.0036f;
        parts.box(rear.point({0,y,.00115f}),{.041f,.00175f,.00125f},
                  graphite,Finish::Enamel,.00038f);
    }
    for (float x : {-.0213f,.0213f}) {
        parts.box(rear.point({x,0,.0009f}),{.0026f,.020f,.0014f},
                  graphite,Finish::Enamel,.00035f);
        screw(parts,rear.at({x*1.34f,.018f,0}),.0018f);
        screw(parts,rear.at({x*1.34f,-.018f,0}),.0018f);
    }

    const Pose plate{{-.044f,.042f,.042f},left};
    parts.box(plate.pos,{.039f,.014f,.00105f},rgb(0x83837e),Finish::Brushed,.00048f,plate.rot);
    parts.mark(plate.at({0,.0027f,.00065f}),{.030f,.0041f},"ATELIER LV12",socket,true);
    parts.mark(plate.at({0,-.0031f,.00065f}),{.030f,.0033f},"PORTABLE LIFT",socket,true);
    for (float x : {-.0168f,.0168f}) {
        parts.cylinder(plate.point({x,0,.00054f}),.0010f,.0003f,steel,Finish::Brushed,
                       plate.at({},alongZ).rot,12);
    }
}

void handles(Parts &parts) {
    const Pose primary{{0,-.083f,.043f},rx(-.21f)};
    parts.loft(primary,{{-.045f,.020f,.027f,0,.007f},{-.042f,.022f,.029f,0,.006f},
        {-.024f,.021f,.027f,0,.003f},{.005f,.020f,.025f},
        {.033f,.021f,.028f,0,-.003f},{.079f,.023f,.029f,0,-.006f},
        {.101f,.023f,.032f,0,-.006f}},gripBlack,Finish::Plastic,24,.47f);
    parts.loft(primary,{{-.039f,.021f,.028f,0,.006f},{-.035f,.023f,.030f,0,.005f},
        {-.015f,.022f,.027f,0,.003f},{.008f,.021f,.026f},
        {.030f,.022f,.029f,0,-.003f},{.033f,.021f,.027f,0,-.003f}},
        gripBlack,Finish::Rubber,24,.57f);

    // The thumb rocker sits inside a raised rim on the handle shoulder.
    const Pose control = primary.at({-.022f,.058f,-.008f},left);
    parts.box(control.pos,{.025f,.016f,.0032f},gripBlack,Finish::Plastic,.0017f,control.rot);
    parts.box(control.point({0,0,.00161f}),{.018f,.011f,.0006f},socket,Finish::Matte,.00025f,control.rot);
    parts.box(control.point({0,0,.0021f}),{.015f,.008f,.0017f},rgb(0x51514e),
              Finish::Plastic,.0007f,control.at({},ry(.09f)).rot);

    const Pose support{{-.023f,-.051f,-.100f},rz(-.62f)};
    parts.loft(support,{{-.029f,.015f,.019f},{-.026f,.017f,.021f},
        {-.012f,.016f,.020f},{.026f,.016f,.019f},{.063f,.017f,.020f},
        {.087f,.020f,.022f}},gripBlack,Finish::Plastic,24,.56f);
    parts.loft(support,{{-.023f,.016f,.020f},{-.020f,.018f,.022f},
        {.021f,.017f,.021f},{.024f,.016f,.019f}},gripBlack,Finish::Rubber,24,.61f);
}

void nose(Parts &parts) {
    const Pose axis{{0,.039f,0},alongZ};
    parts.loft(axis,{{-.296f,.018f,.011f,0,-.009f},{-.292f,.024f,.016f,0,-.008f},
        {-.278f,.030f,.022f,0,-.007f},{-.255f,.033f,.025f,0,-.005f},
        {-.233f,.036f,.027f,0,-.005f}},castAluminum,Finish::Brushed,32,.48f);

    parts.box(cableExit+V{0,0,.013f},{.025f,.017f,.011f},steel,Finish::Brushed,.0018f);
    parts.cylinder(cableExit+V{0,0,.0045f},.0064f,.0089f,steel,Finish::Brushed,alongZ,28);
    // Keep the cable attachment on the face of the unlit guide bore.
    parts.cylinder(cableExit+V{0,0,.00022f},.0028f,.00044f,socket,Finish::Matte,alongZ,24);
    for (float x : {-.0085f,.0085f})
        screw(parts,{cableExit+V{x,0,.0075f},frontFace},.00145f);
}

} // namespace

Parts magnet() {
    Parts parts;
    housing(parts);
    handles(parts);
    nose(parts);
    return parts;
}

} // namespace office::equipment