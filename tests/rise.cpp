#include "rise.hpp"
#include "grumbo_model.hpp"
#include "physics.hpp"

#include <cstdlib>
#include <iostream>

namespace {
using namespace office;
using Sizes = std::array<V,BoneCount>;

void require(bool ok, const char *why) {
    if (!ok) {
        std::cerr << "Rise: " << why << '\n';
        std::exit(1);
    }
}

float bottom(Pose p, V size) {
    const V vertical = rotate(QuaternionInvert(p.rot),up);
    return p.pos.y-.5f*(std::abs(vertical.x)*size.x+std::abs(vertical.y)*size.y+std::abs(vertical.z)*size.z);
}

V tip(const Skeleton &pose, const Sizes &sizes, int j) {
    return pose[j].point(up*(-.5f*sizes[j].y));
}

float angle(Q a, Q b) {
    const Q q = compose(QuaternionInvert(a),b);
    return 2*std::atan2(Vector3Length({q.x,q.y,q.z}),std::abs(q.w));
}

void checkNeck(const Skeleton &pose) {
    const Q neck = compose(QuaternionInvert(pose[Chest].rot),pose[Head].rot);
    // Allow the small residual at the physics stop when the paddles interrupt a fall.
    require(Vector3Angle(up,rotate(neck,up)) < 61*DEG2RAD,"neck flexion");
    const float twist = std::remainder(2*std::atan2(neck.y,neck.w),2*PI);
    require(std::abs(twist) < 86*DEG2RAD,"neck twist");
}

constexpr float floorY = 3.25f;
constexpr int frames = 200;

void sample(const Skeleton &standing, const Sizes &sizes, Skeleton fallen, bool grumbo, bool high) {
    const V heading = riseFacing(fallen,front);
    require(std::abs(Vector3Length(heading)-1)<1e-5f && heading.y==0,"horizontal heading");
    const Q yaw = ry(std::atan2(-heading.x,-heading.z));
    Skeleton upright;
    V ground = fallen[Hips].pos;
    if (!high) ground += V{.145f,0,-.116f};
    ground.y = floorY;
    for (int j = 0; j < BoneCount; ++j) upright[j] = Pose{ground,yaw}*standing[j];
    const bool left = rotate(fallen[Chest].rot,{1,0,0}).y >= 0;
    const int rear = left ? LShin : RShin, lead = left ? RShin : LShin;
    const int hand = left ? LForearm : RForearm, free = left ? RForearm : LForearm;
    const float dt = (grumbo ? 1.15f : 1.55f)/frames;
    Skeleton last = fallen;
    for (int i = 0; i <= frames; ++i) {
        const float t = float(i)/frames;
        const Skeleton pose = risePose(fallen,upright,sizes,floorY,t,grumbo);
        checkNeck(pose);
        float support = 100;
        for (int j = 0; j < BoneCount; ++j) {
            require(angle(last[j].rot,pose[j].rot) < 28*dt,"angular speed");
            require(Vector3Distance(last[j].pos,pose[j].pos) < 5.5f*dt,"linear speed");
            support = std::min(support,bottom(pose[j],sizes[j])-floorY);
            if (t <= .04f || t == 1) {
                const Pose expected = t == 1 ? upright[j] : fallen[j];
                require(Vector3Distance(pose[j].pos,expected.pos)==0 &&
                        QuaternionEquals(pose[j].rot,expected.rot),"endpoint");
            }
        }
        require(support > -.005f,"ground penetration");
        require(support < .09f,"no support under body or shoes");
        for (int j : {LArm,RArm,LThigh,RThigh}) {
            const int parent = j < LThigh ? Chest : Hips;
            const V offset = up*(sizes[j].y*.5f);
            const V socket = standing[parent].local(standing[j].point(offset));
            require(Vector3Distance(pose[parent].point(socket),pose[j].point(offset)) < 1e-5f,"socket");
            require(Vector3Distance(tip(pose,sizes,j),pose[j+1].point(up*(sizes[j+1].y*.5f))) < 1e-5f,"joint");
            const float bend = Vector3Angle(rotate(pose[j].rot,up),rotate(pose[j+1].rot,up));
            require(bend < (j < LThigh ? 150 : 140)*DEG2RAD,"hinge limit");
        }
        const V neck = standing[Chest].local(standing[Head].pos);
        require(Vector3Distance(pose[Chest].point(neck),pose[Head].pos) < 1e-5f,"neck");
        const V waist = up*(grumbo ? -.167f : -sizes[Chest].y*.468f);
        const V base = standing[Hips].local(standing[Chest].point(waist));
        require(Vector3Distance(pose[Hips].point(base),pose[Chest].point(waist)) < 1e-5f,"spine");
        if (i == 21) {
            require(angle(pose[Chest].rot,fallen[Chest].rot) > .12f,"chest response");
            require(angle(pose[Hips].rot,fallen[Hips].rot) < .001f,"hips moved before chest");
        }
        if (high) {
            require(pose[Hips].pos.y >= std::min(fallen[Hips].pos.y,upright[Hips].pos.y)-.03f,"lost balance");
        } else {
            if (i == 85) {
                require(tip(pose,sizes,hand).y < floorY+.13f,"hand brace");
                require(tip(pose,sizes,free).y > floorY+.18f,"free hand");
                require(tip(pose,sizes,rear-1).y < floorY+.14f,"kneeling support");
                require(tip(pose,sizes,lead-1).y > floorY+.29f,"raised knee");
            }
            if (i == 126) require(tip(pose,sizes,hand).y > floorY+.27f,"hand release");
            if (i >= 85) require(Vector3Distance(tip(pose,sizes,lead),tip(upright,sizes,lead)) < .002f,"lead plant");
            if (i >= 149) require(Vector3Distance(tip(pose,sizes,rear),tip(upright,sizes,rear)) < .002f,"rear plant");
            if (i == 182 && grumbo) require(pose[Hips].pos.y < upright[Hips].pos.y-.02f,"Grumbo rebound");
        }
        if (i == 52 || i == 115) {
            const Skeleton restart = risePose(pose,upright,sizes,floorY,.041f,grumbo);
            for (int j = 0; j < BoneCount; ++j) {
                require(Vector3Distance(restart[j].pos,pose[j].pos) < .001f &&
                        angle(restart[j].rot,pose[j].rot) < .001f,"second impact");
            }
        }
        last = pose;
    }
}

void movingFall() {
    Physics physics;
    Level level;
    level.solids.push_back({{{0,-.1f,0}},{30,.2f,30}});
    for (const char *id:{"ses_training01","worker-8"}) {
        Person person;
        person.id=id;
        person.duty=Duty::Working;
        const auto sizes=makeStaff(person).sizes;
        physics.reset(level);
        physics.staff(0,standingPose(person,{},.86),sizes);
        physics.topple(0,Chest,{0,61,-204});
        for (int step=1;step<=218;++step) {
            physics.step(1.f/120);
            // Paddle contact can interrupt a roll before the body comes to rest.
            if (step!=76 && step!=114 && step!=218) continue;
            const auto fallen=physics.pose(0);
            const V dir=riseFacing(fallen,front);
            V anchor=fallen[Hips].pos-dir*standingReach;
            anchor.y=0;
            const Pose feet{anchor,ry(std::atan2(-dir.x,-dir.z))};
            const auto upright=standingPose(person,feet,.86);
            Skeleton last=fallen;
            for (int i=1;i<=188;++i) {
                const auto pose=risePose(fallen,upright,sizes,0,float(i)/188,false);
                checkNeck(pose);
                float lowest=100;
                for (int j=0;j<BoneCount;++j) {
                    lowest=std::min(lowest,bottom(pose[j],sizes[j]));
                    require(Vector3Distance(pose[j].pos,last[j].pos)<.065f,"jump during a roll");
                    require(angle(last[j].rot,pose[j].rot)<.27f,"turn during a roll");
                }
                if (i>=44) require(lowest>-.005f && lowest<.09f,"support during a roll");
                for (int j:{LForearm,RForearm,LShin,RShin}) {
                    const float bend=Vector3Angle(rotate(pose[j-1].rot,up),rotate(pose[j].rot,up));
                    require(bend<(j<LThigh ? 150 : 140)*DEG2RAD,"hinge during a roll");
                }
                last=pose;
            }
        }
    }
}
} // namespace

int main() {
    movingFall();
    const V previous{1,0,0};
    require(Vector3Distance(riseFacing({},previous),previous) < 1e-6f,"vertical fall changed heading");
    for (const char *id : {"alice","bob","grumbo"}) {
        Person person;
        person.id = id;
        person.duty = Duty::Working;
        const bool grumbo = person.id == "grumbo";
        const Sizes sizes = grumbo ? makeGrumbo().sizes : makeStaff(person).sizes;
        Skeleton standing = grumbo ? animateGrumbo({},0,0,0,Errand::Collect,0,0,0) : animate(person,{},0,1,0,0);
        const V shift{standing[Hips].pos.x,0,standing[Hips].pos.z};
        for (auto &p : standing) p.pos -= shift;
        if (!grumbo) sample(standing,sizes,animate(person,{{0,floorY,0},identity},0,0,0,0),false,true);
        for (Q fall : {rx(-PI/2),rx(PI/2),rz(PI/2),rz(-PI/2),compose(ry(2.8f),rx(-1.32f)),identity}) {
            Skeleton fallen;
            float low = 100;
            for (int i = 0; i < BoneCount; ++i) {
                fallen[i] = Pose{{},fall}*standing[i];
                low = std::min(low,bottom(fallen[i],sizes[i]));
            }
            for (auto &p : fallen) p.pos.y += floorY-low;
            require(Vector3DotProduct(riseFacing(fallen,front),rotate(ry(fall.y == 0 ? 0 : 2.8f),front)) > .95f,
                    "heading reversed");
            sample(standing,sizes,fallen,grumbo,fall.w == 1);
        }
    }
}
