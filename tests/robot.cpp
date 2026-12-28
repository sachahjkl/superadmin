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
            const auto &hole=damage.openings().back();
            assert(damage.active() && hole.bone==bone && hole.age==0);
            assert(Vector3Distance(fallen.point(hole.point),fallen.point(local))<1e-5f);
            assert(Vector3Distance(rotate(fallen.rot,hole.normal),rotate(fallen.rot,normal))<1e-5f);
            assert(std::abs(Vector3DotProduct(hole.normal,hole.tangent()))<1e-5f);
            assert(std::abs(Vector3Length(hole.tangent())-1)<1e-5f);
            damage.update(.1f);
            damage.update(-.1f);
            assert(hole.age==.1f && damage.sparking());
            damage.update(60);
            assert(damage.active() && hole.age==RobotDamage::duration && !damage.sparking());
        }
    }
    assert(damage.openings().size()==3*BoneCount);
    damage.clear();
    const auto &holes=damage.openings();
    damage.hit(Chest,pose,standing.point(front*.1f),rotate(standing.rot,front));
    damage.update(.4f);
    pose[Chest]=fallen;
    damage.hit(Chest,pose,fallen.point(front*.1f+up*.15f),rotate(fallen.rot,front));
    damage.update(.3f);
    assert(holes.size()==2 && holes[0].age==RobotDamage::duration && holes[1].age==.3f);
    for (int i=0;i<100;++i)
        damage.hit(Chest,pose,fallen.point(front*.1f+up*.01f),rotate(fallen.rot,front));
    assert(holes.size()==2 && holes[0].age==0 && holes[1].age==.3f);
    assert(Vector3Distance(holes[0].point,front*.1f)<1e-5f);
    damage.hit(Hips,pose,standing.point(front*.1f),rotate(standing.rot,front));
    assert(holes.size()==3 && holes[0].bone==Hips && holes[1].bone==Chest);
    for (size_t i=0;i<RobotDamage::capacity*2;++i)
        damage.hit(Head,pose,standing.point(up*(.05f*i)),rotate(standing.rot,front));
    assert(holes.size()==RobotDamage::capacity && holes.front().bone==Hips);
    damage.update(2);
    damage.hit(Chest,pose,fallen.point(front*.1f),rotate(fallen.rot,front));
    assert(holes[1].age==0 && holes[2].age==RobotDamage::duration);
    damage.clear();
    damage.update(.2f);
    assert(!damage.active() && !damage.sparking());
    damage.hit(BoneCount,pose,{},up);
    damage.hit(Chest,pose,{},{});
    damage.hit(Head,pose,{std::numeric_limits<float>::quiet_NaN(),0,0},front);
    assert(!damage.active());
    std::cout << "Robot damage checks passed.\n";
}
