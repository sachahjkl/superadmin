#include "skinning.hpp"

namespace office {
namespace {

constexpr Bone parent[]{
    Hips,Hips,Chest, Chest,LArm,Chest,RArm, Hips,LThigh,Hips,RThigh, LShin,RShin
};
static_assert(std::size(parent)==SkinCount && SkinCount<=16);

float smooth(float t) {
    t=std::clamp(t,0.f,1.f);
    return t*t*(3-2*t);
}

void merge(MeshData &out,MeshData &in,const Staff &staff,int bone) {
    // Edge coordinates in [-1,1] belong to unskinned geometry. Tools keep both coordinates.
    const V origin=staff.rest[bone];
    const bool limb=bone>=LArm && bone<BoneCount;
    const bool distal=limb && (bone-LArm)%2;
    const int lower=distal ? bone : bone+1;
    const float half=limb ? staff.sizes[bone].y*.5f : 0;
    const float spread=limb ? std::min(staff.sizes[lower].y*.42f,staff.sizes[lower].x*.97f) : 0;
    for (size_t i=0;i<in.vertices.size()/3;++i) {
        const float y=in.vertices[3*i+1];
        const float inside=(bone==RArm || bone==RThigh ? -1.f : 1.f)*in.vertices[3*i];
        in.vertices[3*i]+=origin.x;
        in.vertices[3*i+1]+=origin.y;
        in.vertices[3*i+2]+=origin.z;
        int first=bone;
        float weight=in.edges[2*i]==-2.f ? in.edges[2*i+1] : 0;
        if (limb) {
            const float distance=distal ? y-half : y+half;
            if (distal || distance<spread) {
                first=lower;
                weight=smooth(.5f+.5f*distance/spread);
            } else {
                // Let the inside of a sleeve stay at the shoulder as the hand rises.
                const float width=staff.sizes[bone].x;
                const float band=std::min(half*.73f,width*.76f);
                const float anchor=std::clamp(.65f+inside/width,.17f,1.f);
                weight=smooth(.7f+(y-half)/band)*anchor;
            }
        }
        in.edges[2*i]=-2.f-float(16*first+parent[first]);
        in.edges[2*i+1]=weight;
    }
    out.vertices.insert(out.vertices.end(),in.vertices.begin(),in.vertices.end());
    out.normals.insert(out.normals.end(),in.normals.begin(),in.normals.end());
    out.edges.insert(out.edges.end(),in.edges.begin(),in.edges.end());
    out.uv.insert(out.uv.end(),in.uv.begin(),in.uv.end());
    out.colors.insert(out.colors.end(),in.colors.begin(),in.colors.end());
}

} // namespace

SkinMesh bindSkin(const Staff &staff) {
    SkinMesh skin;
    skin.rest=staff.rest;
    auto &mesh=skin.geometry;
    // Badges and embroidered name tags use chest coordinates even when the head turns.
    mesh.marks=staff.body[Chest].marks;
    for (int b=0;b<SkinCount;++b) {
        auto parts=tessellate(staff.body[b]);
        merge(mesh.opaque,parts.opaque,staff,b);
        merge(mesh.glass,parts.glass,staff,b);
    }
    return skin;
}

Palette skinPose(const Skeleton &bones,const RestPose &rest,Vector2 planted) {
    Palette result;
    for (int b=0;b<SkinCount;++b) {
        Pose joint;
        if (b<BoneCount) joint=bones[b];
        else {
            const auto &shin=bones[parent[b]];
            const float plant=b==LeftShoe ? planted.x : planted.y;
            joint.pos=shin.point(rest[b]-rest[parent[b]]);
            joint.rot=plant==1 ? bones[Hips].rot : QuaternionSlerp(shin.rot,bones[Hips].rot,plant);
        }
        const auto q=QuaternionNormalize(joint.rot);
        const V t=(joint.pos-rotate(q,rest[b]))*.5f;
        result[2*b]=q;
        result[2*b+1]=compose({t.x,t.y,t.z,0},q);
    }
    return result;
}

} // namespace office
