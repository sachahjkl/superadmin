#include "defibrillator.hpp"

#include <cstdlib>
#include <iostream>

using namespace office;

namespace {

void check(bool condition,const char *message) {
    if (condition) return;
    std::cerr << message << '\n';
    std::exit(EXIT_FAILURE);
}

Vector2 project(Vector2 screen,V p) {
    const float focal = screen.y*.5f/std::tan(equipment::field*.5f*DEG2RAD);
    return screen*.5f+Vector2{p.x,-p.y}*(focal/-p.z);
}

void checkPaddle(bool right) {
    const float side = right ? 1.f : -1.f;
    const auto parts = makePaddle(right);
    const auto mesh = tessellate(parts).opaque;
    V low{1,1,1}, high{-1,-1,-1};
    for (size_t i=0;i<mesh.vertices.size();i+=3) {
        const V p{mesh.vertices[i],mesh.vertices[i+1],mesh.vertices[i+2]};
        check(std::isfinite(Vector3Length(p)),"Invalid vertex");
        low = Vector3Min(low,p);
        high = Vector3Max(high,p);
    }
    check(std::abs(high.x-low.x-.120f)<.001f && std::abs(high.y-.075f)<.001f,"Guard dimensions");
    check(low.z<-.011f && high.z>.085f && high.z<.095f,"Plate and bridge depth");
    check(low.y<-.65f,"Cable length");
    V grip{};
    for (const Loft &loft : parts.lofts)
        if (loft.finish==Finish::Rubber && loft.rings.front().y<-.04f) grip = loft.pose.pos;
    check(grip.x*side>.01f && grip.z>.060f,"Missing or reversed handle");

    for (Vector2 screen : {Vector2{1920,1080},Vector2{844,390},Vector2{390,844},Vector2{768,768}}) {
        for (int step=0;step<=40;++step) {
            const float seconds = defibrillatorDuration*step/40;
            const auto frame = defibrillate(screen,seconds);
            const Pose pose = right ? frame.right : frame.left;
            const Arm arm = right ? frame.hands.right : frame.hands.left;
            check(arm.photo==(right ? Photo::RightGrip : Photo::LeftGrip),"Wrong grip photo");
            const auto thumb = arm.point(right ? Vector2{132,169} : Vector2{877,190});
            const V at = pose.point(grip);
            check(Vector2Distance(thumb,project(screen,at))<.1f,"Thumb left the handle");
            const float width = Vector2Distance(project(screen,at),project(screen,at+V{.03f,0,0}));
            check(width>arm.scale*70 && width<arm.scale*85,"Photo scale");
            for (float t : {0.f,.5f,1.f}) {
                const auto edge = arm.point(right ? Vector2{949,435+410*t} : Vector2{0,370+349*t});
                check(edge.x<0 || edge.x>screen.x || edge.y>screen.y,"Visible sleeve cut");
            }
            const bool hidden = step==0 || step==40;
            if (hidden) check(thumb.y>screen.y,"Hand visible at endpoint");
            if (seconds>=.23f && seconds<=.57f)
                check(thumb.x>0 && thumb.x<screen.x && thumb.y<screen.y,"Grip outside display");
            for (size_t i=0;i<mesh.vertices.size();i+=3) {
                const auto p = pose.point({mesh.vertices[i],mesh.vertices[i+1],mesh.vertices[i+2]});
                const auto pixel = project(screen,p);
                check(p.z<-.1f,"Paddle crosses camera");
                if (hidden) check(pixel.y>screen.y,"Paddle visible at endpoint");
                check(side*(pixel.x-screen.x*.5f)>.05f*std::min(screen.x,screen.y),"Centre obstructed");
            }
        }
    }
}

} // namespace

int main() {
    checkPaddle(false);
    checkPaddle(true);
    constexpr Vector2 screen{1280,720};
    const auto ready = defibrillate(screen,.25f);
    const auto contact = defibrillate(screen,defibrillatorShock);
    const auto release = defibrillate(screen,.64f);
    check(defibrillatorDuration>=.7f && defibrillatorDuration<=.85f,"Duration");
    check(std::abs(defibrillatorShock-.42f)<.02f,"Contact timing");
    check(ready.right.pos.x>contact.right.pos.x && ready.right.pos.z>contact.right.pos.z,"Press");
    check(release.left.pos.x<contact.left.pos.x && release.left.pos.y<contact.left.pos.y,"Release");
    check(defibrillate(screen,defibrillatorShock-.001f).flash==0 && contact.flash==1 &&
          defibrillate(screen,defibrillatorShock+.06f).flash==0,"Shock pulse");
}
