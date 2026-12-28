#include "hands.hpp"
#include "sip.hpp"
#include <cassert>

using namespace office;

int main() {
    const Pose rest=equipment::viewFrame(Tool::Coffee);
    constexpr V lip{0,.052f,.0465f},grip{.101f,0,.006f};
    for (float aspect:{4.f/3,1.6f,16.f/9,21.f/9}) {
        const Vector2 screen{900*aspect,900};
        const auto project=[&](V p) {
            assert(p.z<-.06f);
            return screen*.5f+Vector2{p.x,-p.y}*(450/(-p.z*std::tan(equipment::field*.5f*DEG2RAD)));
        };
        for (int i=0;i<=185;++i) {
            const float t=i*.01f;
            const Pose offset=sipPose(t);
            const Pose mug=offset*rest;
            const auto near=project(mug.point(lip));
            const auto far=project(mug.point({0,.052f,-.0465f}));
            const auto centre=project(mug.point({0,.042f,0}));
            assert(near.y<900 && far.y>390);
            assert(centre.y>far.y && centre.y<near.y);
            assert(centre.x>0 && centre.x<screen.x);
            const auto hand=placeHands(screen,Tool::Coffee,offset,0).right;
            assert(hand.photo==Photo::Pinch);
            assert(Vector2Distance(hand.point({112,84}),project(mug.point(grip)))<.01f);
            if (t>=.66f && t<=1.17f) {
                assert(Vector3Distance(mug.point(lip),{0,-.045f,-.116f})<.0021f);
                assert(near.y-far.y>100);
            }
            if (i==0 || i==185) assert(Vector3Distance(mug.point(grip),rest.point(grip))<.00001f);
        }
    }
}
