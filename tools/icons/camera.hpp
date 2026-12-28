#pragma once
#include "../previews.hpp"
#include "../../native/icons.hpp"

namespace office::cameraIcon {

inline void render(Image &out) {
    using F=Finish;
    constexpr Color silver=rgb(0xdce3ec), graphite=rgb(0x282932), black=rgb(0x090b14);
    Parts p;
    p.box({0,0,0},{130,78,40},silver,F::Brushed,5);
    p.box({0,-6,0},{131,55,41},graphite,F::Leather,4);
    p.box({-51,-6,17},{27,56,22},graphite,F::Leather,7);
    for (int x=-58;x<=-44;x+=4)
        p.box({float(x),-6,28},{2,43,2},rgb(0x44464e),F::Leather,.8f);

    // Keep the prism above the lens so the silhouette survives at phone size.
    p.loft({{6,37,0},identity},{{0,26,21},{5,24,21},{18,15,19},{20,13,17}},
           silver,F::Brushed,32,.25f);
    p.box({6,46,20},{25,12,4},black,F::Rubber,1.8f);
    p.box({6,46,22},{19,7,2},rgb(0x244565),F::Enamel,.8f);
    p.box({3,48,23},{10,2,1},rgb(0xa6f9ff),F::Light);
    p.cylinder({-46,41,4},12,6,black,F::Gunmetal,identity,32);
    p.cylinder({-46,45,4},10,4,silver,F::Chrome,identity,32);
    p.cylinder({-46,49,4},8,5,rgb(0xff2913),F::Enamel,identity,32);
    p.cylinder({46,42,0},13,8,graphite,F::Rubber,identity,32);
    p.cylinder({46,46,0},12,2,silver,F::Chrome,identity,32);
    p.cylinder({47,28,21},5,2,rgb(0xef1609),F::Enamel,rx(PI/2),24);

    auto ring=[&](float z,float radius,float depth,Color color,F finish) {
        p.cylinder({6,-3,z},radius,depth,color,finish,rx(PI/2),64);
    };
    ring(23,38,7,silver,F::Chrome);
    ring(35,35,18,black,F::Rubber);
    for (int i=0;i<56;++i) {
        const Q q=rz(i*2*PI/56);
        p.box(V{6,-3,35}+rotate(q,{0,35,0}),{2,2,14},graphite,F::Leather,.6f,q);
    }
    ring(45,35,3,silver,F::Chrome);
    ring(48,33,4,black,F::Rubber);
    ring(50,28,2,rgb(0x889cc0),F::Metal);
    ring(51,26,2,rgb(0x142050),F::Matte);
    ring(52,23,1,rgb(0x3269bc),F::Enamel);
    ring(53,20,1,rgb(0x342678),F::Matte);
    ring(54,16,1,rgb(0x070621),F::Matte);

    // The tinted front element catches a cool window and a violet bounce.
    p.ball({6,-3,51},{50,50,12},rgb(0x2367c6,68),F::Glass,identity,48);
    p.ball({-5,8,57},{21,8,2},rgb(0x38ecff),F::Light,rz(.72f),32);
    p.ball({-7,9,58},{11,4,1},WHITE,F::Light,rz(.72f),24);
    p.ball({10,13,57},{5,5,2},WHITE,F::Light,identity,20);
    p.ball({17,-15,57},{16,5,2},rgb(0xbf72ff),F::Light,rz(.72f),24);
    renderPreview(out,int(Icon::Camera),p,{-17,12,-5});
}

} // namespace office::cameraIcon
