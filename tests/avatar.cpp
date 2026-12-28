#include "avatar.hpp"
#include "equipment.hpp"

#include <cstdlib>
#include <iostream>

using namespace office;
namespace av=office::avatar;

void check(bool valid,const char *reason) {
    if (!valid) {
        std::cerr << reason << '\n';
        std::exit(EXIT_FAILURE);
    }
}

int main() {
    const auto parts=av::build();
    int triangles=0;
    for (const auto &part:parts) {
        const auto mesh=tessellate(part);
        check(mesh.opaque.triangles()>0,"Empty avatar part");
        for (float v:mesh.opaque.vertices) check(std::abs(v)<.7f,"Avatar extent");
        for (float n:mesh.opaque.normals) check(std::isfinite(n),"Avatar normal");
        triangles+=mesh.opaque.triangles();
    }
    check(triangles<50000,"Avatar triangle budget");
    for (auto part:{av::LeftHand,av::RightHand,av::RightGrip,av::RightFist})
        for (const auto &loft:parts[part].lofts)
            check(loft.open==Loft::Closed,"Open wrist");

    av::Motion m;
    m.eye.pos={0,1.62f,0};
    const auto idle=av::animate(m);
    check(idle.right==av::RightHand,"Rest pose");
    for (float crouch:{0.f,.5f,1.f}) {
        m.crouch=crouch;
        m.eye.pos.y=1.62f-.67f*crouch;
        const auto frame=av::animate(m);
        for (auto foot:{av::LeftFoot,av::RightFoot})
            check(std::abs(frame.poses[foot].pos.y-.09f)<.001f,"Foot above floor");
    }
    m.crouch=0;
    m.seated=true;
    m.eye.pos.y=1.26f;
    check(av::animate(m).poses[av::LeftShin].pos.z<-.38f,"Seated knee");
    m.seated=false;
    m.eye.pos.y=1.62f;
    m.move=1;
    m.gait=PI/2;
    const auto walk=av::animate(m);
    check(walk.poses[av::RightFoot].pos.z<walk.poses[av::LeftFoot].pos.z &&
          walk.poses[av::RightHand].pos.z>walk.poses[av::LeftHand].pos.z,"Contralateral swing");
    m.punch=1;
    const auto strike=av::animate(m);
    check(strike.right==av::RightFist && strike.poses[strike.right].pos.z<-.7f,"Punch reach");
    m.slap=true;
    check(av::animate(m).right==av::RightHand,"Open slap");

    m.eye={{4,2,-3},compose(ry(.86f),rx(-.31f))};
    m.punch=0;
    for (int i=1;i<int(Tool::Count);++i) {
        m.tool=Tool(i);
        Pose grip;
        for (float use:{0.f,.5f,1.f}) {
            m.use=use;
            m.sip=m.tool==Tool::Coffee?use:0;
            const auto frame=av::animate(m);
            check(frame.right==av::RightGrip,"Missing grip");
            const Pose model=frame.tool*equipment::viewFrame(m.tool);
            const Pose hand=frame.poses[frame.right];
            if (use==0) grip={model.local(hand.pos),compose(QuaternionInvert(model.rot),hand.rot)};
            check(Vector3Length(grip.pos)<.16f,"Handle out of reach");
            check(Vector3Distance((model*grip).point(front),hand.point(front))<.0001f,"Grip drift");
            if (m.sip==1)
                check(Vector3Distance(model.point({0,.052f,.0485f}),
                      frame.poses[av::Head].point({0,-.083f,-.163f}))<.002f,"Cup misses mouth");
        }
    }
    std::cout << "Avatar: " << triangles << " triangles including alternate hands\n";
}
