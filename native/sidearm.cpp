#include "equipment.hpp"

namespace office::equipment {
namespace {

constexpr Color blue = rgb(0x353c41);
constexpr Color frameBlue = rgb(0x303638);
constexpr Color dark = rgb(0x242829);
constexpr Color walnut = rgb(0x5e3d2c);
constexpr Color checkering = rgb(0x55382a);

void slide(Parts &parts) {
    const Pose axis{{0,.027f,0},rx(PI/2)};
    parts.loft(axis,{
        {-.097f,.0138f,.0110f},{-.094f,.0160f,.0131f},{-.087f,.0170f,.0146f},
        {-.079f,.0178f,.0152f},{.056f,.0182f,.0152f},
        {.071f,.0178f,.0148f},{.080f,.0168f,.0135f},{.083f,.0150f,.0122f}
    },blue,Finish::Metal,36,.58f);
    const Q face = rx(-PI/2);
    parts.cylinder({0,.030f,-.0962f},.0083f,.0068f,blue,Finish::Metal,face,32);
    parts.cylinder({0,.030f,-.09975f},.0051f,.0005f,dark,Finish::Matte,face,32);

    parts.box({.0105f,.0390f,-.011f},{.011f,.0015f,.027f},dark,Finish::Metal,.00052f,rz(-.28f));
    parts.box({.0113f,.0394f,-.0125f},{.0065f,.0017f,.021f},blue,Finish::Metal,.00055f,rz(-.28f));
    parts.mark({{-.01815f,.0285f,-.034f},ry(-PI/2)},{.050f,.0038f},
               "MANUFACTURE FRANCAISE",rgb(0x676b6a),true);

    for (float side : {-1.f,1.f}) {
        for (int line = 0; line < 7; ++line) {
            const float z = .041f + line*.00375f;
            parts.box({side*.0180f,.0275f,z},{.00048f,.0145f,.00083f},
                      dark,Finish::Matte,.00012f,rx(-.13f));
        }
    }

    parts.box({0,.0448f,-.084f},{.0041f,.0064f,.009f},dark,Finish::Metal,.00055f,rx(.14f));
    parts.box({0,.0430f,.071f},{.024f,.0043f,.010f},blue,Finish::Metal,.0006f);
    for (float side : {-1.f,1.f})
        parts.box({side*.008f,.0467f,.072f},{.0078f,.0048f,.007f},dark,Finish::Metal,.00048f);
    parts.box({0,.023f,.084f},{.009f,.011f,.006f},frameBlue,Finish::Metal,.0007f,rx(-.27f));
}

void frame(Parts &parts) {
    parts.loft({{0,.006f,0},rx(PI/2)},{
        {-.083f,.012f,.0045f},{-.079f,.015f,.0055f},{-.061f,.016f,.0075f},
        {.022f,.0176f,.009f},{.057f,.0186f,.010f},{.072f,.0168f,.009f},
        {.083f,.0125f,.005f,0,.002f},{.087f,.009f,.003f,0,.0025f}
    },frameBlue,Finish::Metal,32,.50f);
    parts.loft({},{
        {-.098f,.0146f,.0220f,0,.071f},{-.094f,.0160f,.0240f,0,.070f},
        {-.073f,.0172f,.0245f,0,.066f},{-.052f,.0177f,.0250f,0,.060f},
        {-.025f,.0175f,.0246f,0,.055f},{-.005f,.0160f,.0240f,0,.049f},
        {.005f,.0150f,.0230f,0,.045f}
    },frameBlue,Finish::Metal,32,.53f);

    const V guard[] = {{0,-.001f,-.044f},{0,-.015f,-.041f},{0,-.025f,-.035f},
                       {0,-.032f,-.026f},{0,-.035f,-.014f},{0,-.035f,.002f},
                       {0,-.032f,.018f},{0,-.026f,.033f}};
    for (size_t link = 1; link < std::size(guard); ++link) {
        const V step = guard[link]-guard[link-1];
        parts.box((guard[link]+guard[link-1])*.5f,
                  {.0105f,.0048f,Vector3Length(step)+.0041f},
                  frameBlue,Finish::Metal,.00135f,rx(-std::atan2(step.y,step.z)));
    }
    parts.box({0,-.014f,-.008f},{.0075f,.020f,.005f},dark,Finish::Metal,.00165f,rx(-.49f));
    parts.cylinder({-.0173f,.004f,.035f},.00225f,.0009f,dark,Finish::Metal,rz(PI/2),24);
    parts.box({-.018f,.0028f,.053f},{.0024f,.0062f,.010f},frameBlue,Finish::Metal,.0008f,rx(.27f));
}

void panels(Parts &parts) {
    for (float side : {-1.f,1.f}) {
        const Pose panel{{side*.01625f,-.054f,.060f},rx(-.23f)};
        parts.loft(panel,{
            {-.036f,.0017f,.0158f},{-.033f,.0031f,.0199f},
            {-.024f,.0037f,.0213f},{.018f,.0037f,.0210f},
            {.028f,.0032f,.0183f},{.034f,.0018f,.0145f}
        },walnut,Finish::Wood,28,.56f);

        // A border of smooth walnut leaves the checkering clear of the seam.
        for (int row = -7; row <= 7; ++row) {
            const float y = row*.00325f;
            for (int column = -4; column <= 4; ++column) {
                const float z = column*.00315f + (row%2 == 0 ? 0.f : .00155f);
                if (y < -.012f && std::abs(z) < .006f) continue;
                const Pose tip = panel.at({side*.00365f,y,z},rx(PI/4));
                parts.box(tip.pos,{.00058f,.0019f,.0019f},checkering,Finish::Wood,.00020f,tip.rot);
            }
        }
        const Pose screw = panel.at({side*.0036f,-.020f,0},rz(-side*PI/2));
        parts.cylinder(screw.pos,.0027f,.00115f,blue,Finish::Metal,screw.rot,24);
        const Pose slot = panel.at({side*.00423f,-.020f,0},rx(-.47f));
        parts.box(slot.pos,{.00017f,.00395f,.00059f},dark,Finish::Matte,0,slot.rot);
    }
}

} // namespace

Parts sidearm() {
    Parts parts;
    slide(parts);
    frame(parts);
    panels(parts);
    return parts;
}

} // namespace office::equipment
