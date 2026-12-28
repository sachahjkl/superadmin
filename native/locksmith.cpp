#include "equipment.hpp"

namespace office::equipment {
namespace {

constexpr Color putty = rgb(0xd3cbb9);
constexpr Color base = rgb(0xbeb6a5);
constexpr Color black = rgb(0x282929);
constexpr Color tape = rgb(0x36393a);
constexpr Color letters = rgb(0xf0eee5);
constexpr Color burgundy = rgb(0x683640);

void housing(Parts &parts) {
    parts.loft({{0,.047f,0},rx(PI/2)},{
        {-.168f,.016f,.008f},{-.164f,.020f,.010f},{-.149f,.022f,.012f},
        {-.121f,.031f,.019f},{-.097f,.043f,.022f},{-.055f,.045f,.022f},
        {-.025f,.039f,.021f},{-.003f,.029f,.019f},{.048f,.025f,.018f},
        {.082f,.024f,.018f},{.093f,.021f,.014f},{.096f,.017f,.010f}
    },putty,Finish::Plastic,32,.42f);
    parts.loft({{0,.027f,0},rx(PI/2)},{
        {-.123f,.024f,.004f},{-.097f,.039f,.007f},{-.055f,.042f,.008f},
        {-.025f,.036f,.009f},{-.003f,.026f,.009f},{.049f,.023f,.010f},
        {.084f,.021f,.008f},{.092f,.018f,.004f}
    },base,Finish::Plastic,28,.46f);

    parts.box({0,.048f,-.1677f},{.026f,.0046f,.0016f},black,Finish::Matte,.0005f);
    parts.box({0,.048f,-.1839f},{.016f,.0009f,.0322f},tape,Finish::Plastic,.00022f);

    parts.loft({{0,0,.043f}},{
        {-.111f,.016f,.024f,0,.022f},{-.108f,.0195f,.026f,0,.022f},
        {-.092f,.021f,.029f,0,.018f},{-.056f,.021f,.031f,0,.011f},
        {-.023f,.0195f,.029f,0,.004f},{.004f,.019f,.027f},
        {.021f,.021f,.027f}
    },black,Finish::Matte,32,.53f);
    parts.loft({{0,0,.015f}},{
        {-.088f,.010f,.0050f,0,.008f},{-.085f,.013f,.0062f,0,.007f},
        {-.064f,.014f,.0065f,0,.001f},{-.034f,.015f,.0070f,0,-.005f},
        {-.009f,.016f,.0075f,0,-.006f},{.014f,.015f,.010f,0,-.001f},
        {.023f,.014f,.010f}
    },black,Finish::Plastic,28,.51f);

    const Pose cutter{{-.027f,.0635f,.004f},rz(.34f)};
    parts.box(cutter.point({0,-.001f,0}),{.018f,.004f,.022f},base,Finish::Plastic,.0012f,cutter.rot);
    parts.box(cutter.point({0,.0018f,.0005f}),{.015f,.0048f,.017f},burgundy,Finish::Plastic,.00145f,cutter.rot);
    for (float z : {-.0035f,.0005f,.0045f})
        parts.box(cutter.point({0,.0041f,z}),{.008f,.0008f,.0009f},burgundy,Finish::Plastic,.00026f,cutter.rot);
}

void dial(Parts &parts) {
    const V centre{0,.076f,-.071f};
    parts.cylinder(centre+V{0,-.0048f,0},.046f,.0086f,base,Finish::Plastic,identity,56);
    parts.loft({centre},{
        {-.0008f,.0437f,.0437f},{.0006f,.0458f,.0458f},{.0055f,.0458f,.0458f},
        {.0074f,.0438f,.0438f}
    },black,Finish::Matte,56,1.f);
    parts.cylinder(centre+V{0,.0080f,0},.018f,.0016f,black,Finish::Plastic,identity,36);
    parts.box(centre+V{0,.0090f,0},{.0050f,.0004f,.0008f},rgb(0x191b1b),Finish::Matte,.00010f);

    const Pose face{centre+V{0,.00755f,0},rx(-PI/2)};
    constexpr std::string_view alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    for (size_t letter = 0; letter < alphabet.size(); ++letter) {
        const float angle = 2*PI*letter/alphabet.size();
        const Q turn = rz(angle);
        const V at = rotate(turn,{0,-.035f,0});
        parts.mark(face.at(at,turn),{.0060f,.0072f},string(1,alphabet[letter]),letters,true);
    }
    parts.box({0,.077f,-.0205f},{.0024f,.0012f,.004f},burgundy,Finish::Plastic,.00035f);
}

void tapePreview(Parts &parts) {
    // The preview sits on the tape path between the handle and the character dial.
    const Pose tray{{-.005f,.0658f,.045f},rz(.08f)};
    parts.box(tray.pos,{.022f,.0030f,.075f},base,Finish::Plastic,.00085f,tray.rot);
    parts.box(tray.point({0,.0016f,0}),{.017f,.0011f,.067f},tape,Finish::Plastic,.00022f,tray.rot);
    const Pose face = tray.at({0,.00225f,0},compose(ry(-PI/2),rx(-PI/2)));
    parts.mark(face,{.060f,.0075f},"$ROOM",letters,true);
}

} // namespace

Parts locksmith() {
    Parts parts;
    housing(parts);
    dial(parts);
    tapePreview(parts);
    return parts;
}

} // namespace office::equipment
