#include "robot.hpp"
#include <cassert>
#include <iostream>
#include <limits>

using namespace office;

int main() {
    RobotDamage damage;
    assert(!damage.active());
    Skeleton pose{};
    const Pose standing{{2,1,-3},compose(ry(.73f),rx(.21f))};
    const Pose fallen{{-1,.12f,4},compose(rz(1.53f),rx(-.86f))};
    for (int i=0;i<BoneCount;++i) {
        const Bone bone=Bone(i);
        pose[bone]=standing;
        for (V normal:{up,front,V{1,0,0}}) {
            const V local=normal*.06f;
            damage.hit(bone,pose,standing.point(local),rotate(standing.rot,normal)*2.f);
            assert(damage.active() && damage.bone==bone && damage.age==0);
            assert(Vector3Distance(fallen.point(damage.point),fallen.point(local))<1e-5f);
            assert(Vector3Distance(rotate(fallen.rot,damage.normal),rotate(fallen.rot,normal))<1e-5f);
            assert(std::abs(Vector3DotProduct(damage.normal,damage.tangent))<1e-5f);
            assert(std::abs(Vector3Length(damage.tangent)-1)<1e-5f);
            damage.update(.1f);
            damage.update(-.1f);
            assert(damage.age==.1f);
            damage.update(60);
            assert(damage.active() && damage.age==RobotDamage::duration);
        }
    }
    damage.clear();
    damage.update(.2f);
    assert(!damage.active() && damage.age==0);
    damage.hit(BoneCount,pose,{},up);
    damage.hit(Chest,pose,{},{});
    damage.hit(Head,pose,{std::numeric_limits<float>::quiet_NaN(),0,0},front);
    assert(!damage.active());
    std::cout << "Robot damage checks passed.\n";
}
