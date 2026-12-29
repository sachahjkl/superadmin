#include "toy_view.hpp"
#include "equipment.hpp"
#include <rlgl.h>

namespace office {
namespace {

void vertex(V p, Color c) {
    rlColor4ub(c.r,c.g,c.b,c.a);
    rlVertex3f(p.x,p.y,p.z);
}

struct Flight {
    V forward, right, vertical;

    Flight(V velocity, float roll) {
        forward = Vector3LengthSqr(velocity) > .00001f ? Vector3Normalize(velocity) : front;
        const V axis = std::abs(forward.y) < .999f ? up : front;
        const V across = Vector3Normalize(Vector3CrossProduct(forward,axis));
        right = across*std::cos(roll)+Vector3CrossProduct(across,forward)*std::sin(roll);
        vertical = Vector3CrossProduct(right,forward);
    }
};

// A ribbon faces the eye even when the camera looks along the flight path.
void ribbon(V a, V b, V eye, float width, Color from, Color to) {
    const V edge = Vector3CrossProduct(eye-a,b-a);
    if (Vector3LengthSqr(edge) < 1.e-12f) return;
    const V d = Vector3Normalize(edge)*width;
    vertex(a-d,from); vertex(b-d,to); vertex(b+d,to);
    vertex(a-d,from); vertex(b+d,to); vertex(a+d,from);
}

void plane(const Missile &m, V eye, bool effects) {
    const Flight f(m.velocity,-.22f*std::cos(4.8f*m.age));
    const auto point = [&](V p) {
        const V d = p-equipment::planeNose;
        return m.point+f.right*d.x+f.vertical*d.y-f.forward*d.z;
    };
    constexpr Color white = rgb(0xfff8de), fold = rgb(0xded7bf), blue = rgb(0x196399), red = rgb(0xe04c35);
    const V nose = m.point, keel = point({0,-.037f,.111f});
    // Wind each panel toward the viewer so the underside needs no culling change.
    const auto panel = [&](V a, V b, Color c) {
        if (Vector3DotProduct(Vector3CrossProduct(a-nose,b-nose),eye-nose) < 0) std::swap(a,b);
        vertex(nose,c); vertex(a,c); vertex(b,c);
    };
    for (float side : {-1.f,1.f}) {
        const V root = point({side*.006f,.006f,.111f}), seam = point({side*.041f,.019f,.111f});
        const V edge = point({side*.115f,.035f,.111f}), tip = point({side*.126f,.055f,.111f});
        panel(keel,root,side < 0 ? fold : rgb(0xbbb399));
        panel(root,seam,white);
        panel(seam,edge,side < 0 ? rgb(0xf3ebd3) : rgb(0xece4cc));
        panel(edge,tip,blue);
        const V offset = Vector3Normalize(eye-seam)*.001f;
        // A distant trailing edge can otherwise fit between two rows of pixels.
        const float thickness = std::max(.00065f, .00165f*std::abs(Vector3DotProduct(eye-nose,f.forward)));
        ribbon(root,edge,eye,thickness,white,white);
        if (effects) {
            ribbon(root+offset,nose+offset,eye,.0009f,fold,fold);
            ribbon(seam+offset,nose+offset,eye,.0008f,fold,white);
        }
        for (int i = 0; i < 7; i += effects ? 1 : 3) {
            const V base = Vector3Lerp(seam,edge,.08f+i*.13f);
            const V end = Vector3Lerp(base+f.right*(side*.006f),nose,.055f);
            const Color ink = i%2 ? red : blue;
            ribbon(base+offset,end+offset,eye,.0018f,ink,ink);
        }
    }
}

void band(const Missile &m, V eye, bool effects) {
    const Flight f(m.velocity,m.age*9.f+m.bounces*1.7f);
    const float tension = std::exp(-m.age*8.f)*std::cos(m.age*27.f);
    const V major = (f.forward*.82f+f.right*.57f)*(.065f+.048f*tension);
    const V minor = f.vertical*(.044f-.026f*tension);
    const float width = std::max(.006f,.0013f*Vector3Distance(m.point,eye));
    const int count = effects ? 20 : 10;
    auto edge = [&](float angle) {
        return m.point+major*std::cos(angle)+minor*std::sin(angle)
               +f.right*(.009f*std::sin(2*angle+m.age*17.f));
    };
    V a = edge(0);
    for (int i = 1; i <= count; ++i) {
        const V b = edge(i*(2*PI/count));
        const Color amber = i <= count/2 ? rgb(0xffd139) : rgb(0xff9821);
        ribbon(a,b,eye,width,amber,amber);
        if (effects) {
            const V lift = Vector3Normalize(eye-a)*.001f;
            ribbon(a+lift,b+lift,eye,.002f,rgb(0xffef86),amber);
        }
        a = b;
    }
}

void staple(const Missile &m, V eye, float time, bool effects) {
    const Flight f(m.velocity,m.age*14.f);
    const V back = m.point-f.forward*.025f;
    const V leg = f.forward*.025f-f.vertical*.011f;
    const float width = std::max(.0038f,.0018f*Vector3Distance(m.point,eye));
    constexpr Color steel = rgb(0x788eab), silver = rgb(0xe2f3ff);
    ribbon(back-f.right*.017f,back+f.right*.017f,eye,width,silver,WHITE);
    for (float side : {-1.f,1.f}) {
        const V root = back+f.right*(side*.017f);
        ribbon(root,root+leg,eye,width*.88f,steel,WHITE);
    }
    if (effects) {
        const V sparkle = back+f.right*(.012f*std::sin(time*37.f));
        ribbon(sparkle-f.vertical*.012f,sparkle+f.vertical*.012f,eye,.0017f,silver,WHITE);
    }
}

struct Spray {
    V right, vertical, toward;

    void flake(V centre, float radius, Color core, Color rim) const {
        constexpr float diagonal = .707107f;
        constexpr Vector2 ring[]{{1,0},{diagonal,diagonal},{0,1},{-diagonal,diagonal},
                                 {-1,0},{-diagonal,-diagonal},{0,-1},{diagonal,-diagonal},{1,0}};
        const V lit = centre+(vertical*.26f-right*.18f+toward*.24f)*radius;
        V a = centre+right*radius;
        for (int i = 1; i <= 8; ++i) {
            const V b = centre+(right*ring[i].x+vertical*ring[i].y)*radius;
            vertex(lit,core); vertex(a,rim); vertex(b,rim);
            a = b;
        }
    }

    void foam(const Missile &m, float time, bool effects) const {
        const float radius = .024f+.084f*m.age;
        flake(m.point,radius,WHITE,rgb(0xa6c8d6));
        if (!effects) return;
        const float phase = time*3.f+m.age*8.f+m.point.x*7.f+m.point.z*4.f;
        for (int i = 0; i < 4; ++i) {
            const float angle = phase+i*2.4f;
            const V offset = right*std::cos(angle)+vertical*std::sin(angle);
            const V p = m.point+(offset*(.74f+i*.22f)+toward*(.35f-i*.19f))*radius;
            flake(p,radius*(.61f-i*.15f),WHITE,rgb(0xc4dce4));
        }
    }
};

} // namespace

void drawMissiles(std::span<const Missile> missiles, Pose eye, float time, bool effects) {
    if (missiles.empty()) return;
    const Spray spray{rotate(eye.rot,{1,0,0}),rotate(eye.rot,up),rotate(eye.rot,{0,0,1})};
    bool trails = false;
    for (const auto &m : missiles) {
        rlCheckRenderBatchLimit(240);
        rlBegin(RL_TRIANGLES);
        switch (m.tool) {
            case Tool::Plane: plane(m,eye.pos,effects); break;
            case Tool::Band: band(m,eye.pos,effects); break;
            case Tool::Stapler: staple(m,eye.pos,time,effects); trails = true; break;
            case Tool::Extinguisher: spray.foam(m,time,effects); trails = true; break;
            default: break;
        }
        rlEnd();
    }
    if (!effects || !trails) return;

    // Flush on each side so transparent edges never write into the scene depth buffer.
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlBegin(RL_TRIANGLES);
    for (const auto &m : missiles) {
        if (m.tool == Tool::Stapler) {
            ribbon(m.point,m.previous,eye.pos,.006f,rgb(0xfff7ce,210),rgb(0xd6edff,0));
        } else if (m.tool == Tool::Extinguisher) {
            const float radius = .024f+.084f*m.age;
            const V tail = m.point-m.velocity*std::min(m.age,.065f);
            ribbon(m.point,tail,eye.pos,radius*.85f,rgb(0xf3fcff,162),rgb(0xc4dee9,0));
            spray.flake(m.point,radius*1.92f,rgb(0xffffff,117),rgb(0xd9f4ff,0));
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

} // namespace office
