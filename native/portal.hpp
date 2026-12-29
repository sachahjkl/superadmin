#pragma once
#include "physics.hpp"

namespace office::research {

inline constexpr float portalReach=38;
inline constexpr Color portalColour(int end) { return rgb(end%2 ? 0xff993d : 0x4fe6ff); }

inline V rotatedExtent(Q rotation,V half) {
    const V x=rotate(rotation,{half.x,0,0}),z=rotate(rotation,{0,0,half.z});
    return {std::abs(x.x)+std::abs(z.x),half.y,std::abs(x.z)+std::abs(z.z)};
}

struct Opening {
    Pose pose;
    int wall=-1;
    float halfWidth=.90f, halfHeight=1.22f;

    bool placed() const { return wall>=0; }
    V normal() const { return rotate(pose.rot,{0,0,1}); }
    V right() const { return rotate(pose.rot,{1,0,0}); }
    float distance(V point) const { return Vector3DotProduct(point-pose.pos,normal()); }
    bool overlaps(const Opening &other) const;
};

// Both openings face +Z. Turning halfway maps an inward ray to an outward ray without mirroring it.
struct Link {
    Opening entry,exit;
    Q turn;

    Link(Opening a,Opening b) : entry(a),exit(b),
        turn(QuaternionNormalize(compose(b.pose.rot,compose({0,1,0,0},QuaternionInvert(a.pose.rot))))) {}
    V point(V p) const { return exit.pose.pos+rotate(turn,p-entry.pose.pos); }
    Pose pose(Pose p) const { return {point(p.pos),compose(turn,p.rot)}; }
    float angle() const {
        const V z=rotate(turn,{0,0,1});
        return std::atan2(z.x,z.z);
    }
};

struct PortalAim {
    Opening opening;
    const char *error=nullptr;
    unsigned allowed=0;

    bool fits(int side) const { return (allowed & (1u<<side))!=0; }
};

struct PortalSet {
    // The label maker owns A and B. The two fixed openings belong to the laboratory panel.
    static constexpr int count=4;
    std::array<Opening,count> ends{};

    bool labelled() const { return ends[0].placed() || ends[1].placed(); }
    bool linked(int side) const { return ends[side].placed() && ends[side^1].placed(); }
    bool active() const { return linked(0) || linked(2); }
    Link link(int side) const { return {ends[side],ends[side^1]}; }
    void clear() { ends[0]=ends[1]={}; }
    void laboratory(const Physics &physics,bool enabled);
    void resume(const Level &level,const Physics &physics);
    PortalAim aim(const Level &level,const Physics &physics,const Hit &hit) const;
    bool covers(const Opening &opening) const;
    bool straddles(V eye) const;
    V move(const Physics &physics,V feet,V delta,float height,float radius,bool &ground,int &crossed) const;
};

} // namespace office::research
