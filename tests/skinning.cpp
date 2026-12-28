#include "skinning.hpp"
#include "grumbo_model.hpp"

#include <cstdio>
#include <cstdlib>

using namespace office;

namespace {

void require(bool ok,const char *reason) {
    if (ok) return;
    std::fprintf(stderr,"Skin: %s\n",reason);
    std::exit(1);
}

// Replay the two weighted transforms from the shader at the original indexed vertices.
Pose pose(const Palette &palette,int a,int b,float w) {
    const auto &qa=palette[2*a], &qb=palette[2*b];
    const float sign=Vector4DotProduct(qa,qb)<0 ? -1.f : 1.f;
    auto q=Vector4Add(Vector4Scale(qa,1-w),Vector4Scale(qb,w*sign));
    auto d=Vector4Add(Vector4Scale(palette[2*a+1],1-w),Vector4Scale(palette[2*b+1],w*sign));
    const float inv=1/Vector4Length(q);
    q=Vector4Scale(q,inv);
    const auto t=compose(Vector4Scale(d,2*inv),QuaternionInvert(q));
    return {{t.x,t.y,t.z},q};
}

void checkPose(const Staff &staff,const Skeleton &bones,bool facilities) {
    const auto palette=skinPose(bones,staff.rest);
    auto flipped=bones;
    flipped[Head].rot=Vector4Scale(flipped[Head].rot,-1);
    const auto opposite=skinPose(flipped,staff.rest);
    const auto &surfaces=staff.body[Head].surfaces;
    const auto skin=std::ranges::find(surfaces,Finish::Skin,&Surface::finish);
    require(skin!=surfaces.end(),"no neck");
    int anchors=0,blended=0;
    for (const auto &v:skin->vertices) {
        const float w=v.parentWeight;
        const auto point=staff.rest[Head]+v.point;
        const auto draw=pose(palette,Head,Chest,w);
        const auto placed=draw.point(point);
        require(w>=0 && w<=1,"invalid weight");
        if (w==0) {
            require(Vector3Distance(placed,bones[Head].point(v.point))<.00003f,"a facial feature moved");
            continue;
        }
        require(Vector3Distance(placed,pose(opposite,Head,Chest,w).point(point))<.00003f,
                "changing a quaternion sign changed the silhouette");
        if (w==1) {
            const auto collar=bones[Chest].local(placed);
            require(Vector3Distance(collar,point-staff.rest[Chest])<.00003f,"collar slipped");
            if (facilities) {
                require(collar.y<.199f && std::abs(collar.x)<.074f && std::abs(collar.z)<.065f,
                        "the base of Grumbo's neck protrudes from his shirt");
            }
            ++anchors;
        } else ++blended;
    }
    require(anchors>=8 && blended>=16,"missing transition between skull and collar");
}

void checkShoes(const Staff &staff,const Skeleton &bones) {
    const auto upright=skinPose(bones,staff.rest);
    const auto fallen=skinPose(bones,staff.rest,{});
    const auto step=skinPose(bones,staff.rest,{1,0});
    const auto rising=skinPose(bones,staff.rest,{.5f,.5f});
    for (int shoe:{LeftShoe,RightShoe}) {
        const Bone shin=shoe==LeftShoe ? LShin : RShin;
        const auto ankle=staff.rest[shoe];
        const auto draw=pose(upright,shoe,shin,0);
        const auto loose=pose(fallen,shoe,shin,0);
        const auto planted=pose(step,shoe,shin,0);
        const auto half=pose(rising,shoe,shin,0);
        require(std::abs(Vector4DotProduct(planted.rot,shoe==LeftShoe ? draw.rot : loose.rot))>.99999f,
                "feet must plant independently");
        require(Vector3Distance(half.point(ankle),loose.point(ankle))<.00001f,"shoe moved off the ankle");
        for (float z:{-.15f,.07f}) {
            const auto sole=ankle+V{0,-.065f,z};
            require(std::abs(draw.point(sole).y)<.0001f,"heel or toe lifts off the floor");
            require(Vector3Distance(loose.point(sole),bones[shin].point(sole-staff.rest[shin]))<.0001f,
                    "shoe detaches from fallen employee");
        }
    }
}

void checkJoint(const Staff &staff,const MeshData &mesh,int upper) {
    const int lower=upper+1;
    const auto &proximal=staff.body[upper].lofts, &distal=staff.body[lower].lofts;
    const auto a=std::ranges::find(proximal,Loft::Bottom,&Loft::open);
    const auto b=std::ranges::find(distal,Loft::Top,&Loft::open);
    require(a!=proximal.end() && b!=distal.end(),"a joint still has a cap");
    require(a->sides==b->sides && a->finish==b->finish,"contours use different samples or materials");
    const auto &top=a->rings.front(), &bottom=b->rings.back();
    const float y=staff.rest[upper].y+top.y;
    require(std::abs(y-staff.rest[lower].y-bottom.y)<.000001f,"joint positions differ");
    require(top.radiusX==bottom.radiusX && top.radiusZ==bottom.radiusZ && top.x==bottom.x &&
            top.z==bottom.z && a->exponent==b->exponent,"the joint has two outlines");
    struct Sample { V position,normal; int hits; };
    vector<Sample> samples;
    for (size_t i=0;i<mesh.vertices.size()/3;++i) {
        const auto *v=mesh.vertices.data()+3*i;
        const int code=int(-mesh.edges[2*i])-2;
        if ((code>>4)!=lower || std::abs(v[1]-y)>.000001f || int(mesh.uv[2*i])!=int(a->finish)) continue;
        require((code&15)==upper && std::abs(mesh.edges[2*i+1]-.5f)<.00001f,"unmatched weight on the join");
        const auto *n=mesh.normals.data()+3*i;
        const V p{v[0],v[1],v[2]}, normal{n[0],n[1],n[2]};
        auto it=std::ranges::find_if(samples,[&](const Sample &s) { return Vector3Distance(s.position,p)<.000001f; });
        if (it==samples.end()) samples.push_back({p,normal,1});
        else {
            require(Vector3DotProduct(it->normal,normal)>.99999f,"a shading seam crosses the joint");
            ++it->hits;
        }
    }
    require(int(samples.size())==a->sides,"a gap or cap remains at the joint");
    for (auto &s:samples) require(s.hits==6,"the joint has an open edge or an extra face");
}

void checkMesh(const Staff &staff) {
    const auto skin=bindSkin(staff);
    const auto &mesh=skin.geometry.opaque;
    size_t vertices=mesh.vertices.size()/3;
    require(vertices>3000 && mesh.edges.size()==2*vertices,"missing bone indices");
    require(mesh.colors.size()==4*vertices && mesh.uv.size()==2*vertices,"broken material attributes");
    require(skin.geometry.marks.size()==staff.body[Chest].marks.size(),"missing chest lettering");
    std::array<int,SkinCount> counts{};
    for (size_t i=0;i<vertices;++i) {
        const int code=int(-mesh.edges[2*i])-2;
        const float w=mesh.edges[2*i+1];
        require(code>=0 && (code>>4)<SkinCount && (code&15)<BoneCount,"palette index out of bounds");
        require(w>=0 && w<=1,"invalid GPU weight");
        if (w>0 && w<1) ++counts[code>>4];
    }
    require(counts[Head]>48,"neck weights lost during upload");
    for (int upper:{LArm,RArm,LThigh,RThigh}) {
        require(counts[upper]>10,"missing the shoulder or hip blend");
        require(counts[upper+1]>60,"missing the elbow or knee blend");
        checkJoint(staff,mesh,upper);
    }
}

} // namespace

int main() {
    Person person;
    person.id="ses_sleeve1";
    auto employee=makeStaff(person);
    for (int i=32;i<=100;++i)
        checkShoes(employee,animate(person,{{3,0,-2},ry(.78f)},i*.01f,i*.01f,0,0));
    auto goblin=makeGrumbo();
    checkMesh(goblin);
    for (int i=0;i<16;++i) {
        Person other;
        other.id="ses_sleeve"+std::to_string(i);
        checkMesh(makeStaff(other));
    }
    const Pose origin{{-13,0,8},ry(-.92f)};
    for (float look:{-1.11f,-.58f,0.f,.67f,1.08f}) {
        for (float recoil:{0.f,1.f}) {
            for (auto job:{Errand::Mop,Errand::Collect,Errand::Coffee,Errand::Deliver})
                checkPose(goblin,animateGrumbo(origin,1.4f,1,1,job,1,look,recoil),true);
            checkPose(employee,animate(person,origin,1.5,0,look,recoil),false);
        }
    }
    std::puts("Skin: 68 continuous joints and 50 poses with stable collars and attached faces");
}
