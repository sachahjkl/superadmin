#include "avatar.hpp"
#include "hands.hpp"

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

void checkCart() {
    const Pose trolley{{2,1.53f,-4},ry(2.84f)};
    av::Motion m;
    m.cart=trolley;
    m.eye=trolley.at({0,1.62f+cart::floor,1.14f},rx(-.65f));
    m.punch=1;
    m.move=1;
    m.gait=PI/2;
    const Vector2 screen{1440,900};
    for (float yaw:{0.f,.44f,-.44f,PI}) {
        m.eye.rot=compose(trolley.rot,compose(ry(yaw),rx(-.65f)));
        const auto frame=av::animate(m);
        check(frame.left==av::LeftGrip && frame.right==av::RightGrip,"Cart needs two closed hands");
        for (auto foot:{av::LeftFoot,av::RightFoot})
            check(Vector3DotProduct(rotate(frame.poses[foot].rot,front),rotate(trolley.rot,front))>.99f,
                  "Feet followed the camera instead of the cart");
        for (float fov:{60.f,90.f}) {
            const auto arms=cartHands(screen,m.eye,fov,trolley);
            for (float s:{-1.f,1.f}) {
                const Pose hand=frame.poses[s<0 ? frame.left : frame.right];
                const Arm &photo=s<0 ? arms.left : arms.right;
                const V centre=trolley.point(cart::handle+V{s*.218f,0,0});
                check(Vector3Distance(hand.pos,centre)<.0001f,"Hand left the rubber grip");
                check(Vector3DotProduct(rotate(hand.rot,up),rotate(trolley.rot,{-s,0,0}))>.999f,
                      "Fingers point away from the bell");
                const V cuff=trolley.local(hand.point({0,0,.13f}));
                check(cuff.z>cart::handle.z && cuff.y>cart::handle.y,"Wrist points away from driver");
                const V v=m.eye.local(centre);
                const float focal=screen.y*.5f/std::tan(fov*.5f*DEG2RAD);
                const Vector2 pixel=screen*.5f+Vector2{v.x,-v.y}*(focal/-v.z);
                if (v.z>=0 || pixel.x<0 || pixel.x>=screen.x || pixel.y<0 || pixel.y>=screen.y) {
                    check(photo.photo==Photo::None,"Off-screen grip left a photo");
                } else {
                    check(photo.photo==(s<0 ? Photo::CartLeft : Photo::CartRight),"Missing cart grip");
                    check(Vector2Distance(photo.point(photo.pivot),pixel)<.01f,"Photo moved off the bar");
                    check(photo.scale>0 && std::isfinite(photo.angle),"Invalid grip transform");
                    for (float x:{80.f,740.f})
                        check(photo.point({x,776}).y>screen.y,"A sleeve ends in the frame");
                    check(std::abs(Vector2Distance(photo.point({410,269}),pixel)-100*photo.scale)<.01f,
                          "Extending a sleeve stretched the fist");
                }
            }
        }
    }
    m.eye.rot=compose(trolley.rot,rx(-.65f));
    const auto narrow=cartHands({420,900},m.eye,60,trolley);
    check(narrow.left.photo==Photo::CartLeft && narrow.right.photo==Photo::CartRight,"Portrait grips");
    m.eye.rot=compose(trolley.rot,compose(ry(.32f),rx(-.65f)));
    const auto edge=cartHands({420,900},m.eye,60,trolley);
    check(edge.left.photo==Photo::CartLeft && edge.right.photo==Photo::None,"Clip each grip independently");
    m.eye.rot=trolley.rot;
    const auto ahead=cartHands(screen,m.eye,65,trolley);
    check(ahead.left.photo==Photo::None && ahead.right.photo==Photo::None,"Grips below the view");
    m.cart.reset();
    m.punch=0;
    const auto free=av::animate(m);
    check(free.left==av::LeftHand && free.right==av::RightHand,"Hands stayed on the released cart");
}

int main() {
    checkCart();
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
    for (auto part:{av::LeftHand,av::RightHand,av::LeftGrip,av::RightGrip,av::RightFist})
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
    m.eye.pos.y=1.23f;
    const auto seated=av::animate(m);
    check(seated.poses[av::LeftShin].pos.z<-.38f,"Seated knee");
    for (auto foot:{av::LeftFoot,av::RightFoot})
        check(std::abs(seated.poses[foot].pos.y-.09f)<.001f,"Seated foot below the floor");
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
            if (m.tool==Tool::Extinguisher)
                check(Vector3Distance(frame.poses[av::LeftHand].pos,
                      model.point(equipment::supportGrip(m.tool,m.travel)))<.0001f,"Detached nozzle grip");
            if (officeToy(m.tool)) {
                const V release=frame.tool.point(toolTip(m.tool));
                check(model.local(release).z<model.local(hand.pos).z-.12f,"Toy points back at the player");
                const Vector2 screen{1440,900};
                const Pose recoil{{.013f,.02f*use,.01f},rx(.12f*use)};
                const auto photos=placeHands(screen,m.tool,recoil,0);
                const auto aligned=[&](Pose wrist,const Arm &photo) {
                    const V v=recoil.point(frame.tool.local(wrist.pos));
                    const float scale=screen.y*.5f/(-v.z*std::tan(equipment::field*.5f*DEG2RAD));
                    return Vector2Distance(photo.position,screen*.5f+Vector2{v.x,-v.y}*scale)<.01f;
                };
                check(aligned(hand,photos.right),"Right photo misses the avatar grip");
                if (m.tool==Tool::Extinguisher)
                    check(aligned(frame.poses[av::LeftHand],photos.left),"Left photo misses the nozzle");
            }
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
