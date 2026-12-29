#pragma once
#include "scene.hpp"
#include <optional>

namespace office {

constexpr float farPlane=160, shadowRange=26, objectRange=40, staffRange=33;
constexpr float viewNearPlane=.045f;
inline float panelRadius(Vector2 size) { return std::max(size.x,size.y)*.71f; }
inline float objectRadius(const Entity &e) { return Vector3Length(e.bounds.size)*.68f; }

struct View {
    struct ExitPlane { V point, normal; };

    Pose eye;
    V right,upAxis,forward;
    float tanH,tanV,invCosH,invCosV;
    Camera camera;
    View(Pose pose,float fov,float aspect) : eye(pose),right(rotate(eye.rot,{1,0,0})),
        upAxis(rotate(eye.rot,up)),forward(rotate(eye.rot,front)) {
        tanV=std::tan(fov*.5f*DEG2RAD);
        tanH=tanV*aspect;
        invCosH=std::sqrt(1+tanH*tanH);
        invCosV=std::sqrt(1+tanV*tanV);
        camera={eye.pos,eye.pos+forward,upAxis,fov,CAMERA_PERSPECTIVE};
    }
    bool sees(V p,float radius,float limit=farPlane) const {
        V v=p-eye.pos;
        float z=Vector3DotProduct(v,forward);
        if (clip) {
            constexpr float tolerance=.0001f;
            const float reach=radius+tolerance;
            if (z< -reach || z>limit+reach ||
                Vector3DotProduct(p-clip->exit.point,clip->exit.normal)< -reach) return false;
            for (V normal:clip->sides)
                if (Vector3DotProduct(v,normal)< -reach) return false;
            return true;
        }
        return z>-radius && z<limit+radius &&
               std::abs(Vector3DotProduct(v,right))<tanH*z+radius*invCosH &&
               std::abs(Vector3DotProduct(v,upAxis))<tanV*z+radius*invCosV;
    }
    bool throughPortal() const { return clip.has_value(); }
    const ExitPlane *exitPlane() const { return clip ? &clip->exit : nullptr; }
    std::array<V,4> sidePlanes() const {
        return clip ? clip->sides : sidePlanes({-1,-1,2,2});
    }
    std::array<V,4> sidePlanes(Rectangle ndc) const {
        return {
            Vector3Normalize(right-forward*(ndc.x*tanH)),
            Vector3Normalize(forward*((ndc.x+ndc.width)*tanH)-right),
            Vector3Normalize(upAxis-forward*(ndc.y*tanV)),
            Vector3Normalize(forward*((ndc.y+ndc.height)*tanV)-upAxis)
        };
    }
    void clipToPortal(Rectangle ndc,ExitPlane exit) { clip=PortalClip{exit,sidePlanes(ndc)}; }
    bool reads(Pose p,Vector2 size,float limit) const {
        return sees(p.pos,panelRadius(size),limit) &&
               Vector3DotProduct(eye.pos-p.pos,rotate(p.rot,{0,0,1}))>.002f;
    }

    bool casts(V p,float radius) const {
        return Vector3DistanceSqr(p,eye.pos)<(shadowRange+radius)*(shadowRange+radius);
    }
    V movingExtent(float radius) const {
        // Enclose the expanded far corners, the shadow sphere and fallen hips on all sides.
        radius=std::max(radius,2.4f);
        const float z=objectRange+radius;
        const float x=tanH*z+radius*invCosH, y=tanV*z+radius*invCosV;
        auto axis=[&](float a,float b,float c) {
            return std::max({std::abs(a)*x+std::abs(b)*y+std::abs(c)*z,
                             shadowRange+radius,staffRange+1.f})+.01f;
        };
        return {axis(right.x,upAxis.x,forward.x),axis(right.y,upAxis.y,forward.y),
                axis(right.z,upAxis.z,forward.z)};
    }
private:
    struct PortalClip { ExitPlane exit; std::array<V,4> sides; };
    std::optional<PortalClip> clip;
};

// Preorder storage lets a rejected branch skip all descendants in one step.
class VisibilityIndex {
    struct Entry { V centre; float radius; int index; };
    struct Node { V centre; float radius; size_t end,skip; };
    vector<Entry> entries;
    vector<Node> nodes;

    void split(size_t first,size_t end) {
        V low=entries[first].centre,high=low;
        float radius=0;
        for (size_t i=first;i<end;++i) {
            low=Vector3Min(low,entries[i].centre);
            high=Vector3Max(high,entries[i].centre);
            radius=std::max(radius,entries[i].radius);
        }
        const size_t node=nodes.size();
        nodes.push_back({(low+high)*.5f,Vector3Distance(low,high)*.5f+radius+.01f,end,0});
        if (end-first>8) {
            const size_t mid=(first+end)/2;
            const bool x=high.x-low.x>high.z-low.z;
            std::nth_element(entries.begin()+first,entries.begin()+mid,entries.begin()+end,
                [x](const Entry &a,const Entry &b) {
                    return x ? a.centre.x<b.centre.x : a.centre.z<b.centre.z;
                });
            split(first,mid);
            split(mid,end);
        }
        nodes[node].skip=nodes.size();
    }
public:
    void add(V centre,float radius,int index) { entries.push_back({centre,radius,index}); }
    void build() {
        nodes.clear();
        if (!entries.empty()) split(0,entries.size());
    }
    template<class Test,class Visit>
    void query(Test accept,Visit visit) const {
        size_t first=0;
        for (size_t i=0;i<nodes.size();) {
            const auto &node=nodes[i++];
            if (!accept(node.centre,node.radius)) {
                i=node.skip;
                first=node.end;
            } else if (node.skip==i) {
                for (;first<node.end;++first) visit(entries[first].index);
            }
        }
    }
};

struct Visibility {
    VisibilityIndex fixed,objects,staff,signs,clocks,screens,walls;
    float movingRadius=0;

    void indexWalls(const Level &level) {
        walls={};
        for (int i:level.opaqueWalls) {
            const auto &wall=level.solids[i];
            walls.add(wall.pose.pos,Vector3Length(wall.size)*.5f,i);
        }
        walls.build();
    }
};

// Slot numbers also select the resolution. Never resize a distant slot to desk resolution.
struct ScreenSlots {
    static constexpr int detailed=8, capacity=128;
    struct Candidate { float distance; int panel; };
    std::array<Candidate,capacity> nearest{};
    std::array<int,capacity> panels{};
    std::array<int,capacity> order{};
    int count=0,visible=0;

    ScreenSlots() { panels.fill(-1); }
    void consider(int panel,float distance) {
        if (count==capacity && distance>nearest.back().distance) return;
        const Candidate candidate{distance,panel};
        auto pos=std::lower_bound(nearest.begin(),nearest.begin()+count,candidate,
            [](Candidate a,Candidate b) {
                return a.distance==b.distance ? a.panel<b.panel : a.distance<b.distance;
            });
        if (pos==nearest.end()) return;
        if (count<capacity) ++count;
        std::move_backward(pos,nearest.begin()+count-1,nearest.begin()+count);
        *pos=candidate;
    }

    // Reserve hits first so a miss cannot take another visible panel's target.
    template<class Assign>
    void select(Assign assign) {
        std::array<bool,capacity> reserved{};
        visible=count;
        for (int first:{0,detailed}) {
            const int end=first==0 ? detailed : capacity;
            const int limit=std::min(count,end);
            for (int i=first;i<limit;++i) {
                auto hit=std::find(panels.begin()+first,panels.begin()+end,nearest[i].panel);
                if (hit==panels.begin()+end) continue;
                order[i]=int(hit-panels.begin());
                reserved[order[i]]=true;
                nearest[i].panel=-1;
            }
            int free=first;
            for (int i=first;i<limit;++i) {
                if (nearest[i].panel<0) continue;
                while (reserved[free]) ++free;
                panels[free]=nearest[i].panel;
                order[i]=free;
                assign(free++);
            }
        }
        count=0;
    }
};

} // namespace office
