#include "portal.hpp"
#include "lift.hpp"
#include "research.hpp"

namespace office::research {
namespace {

// Keep the print in front of skirting, acoustic panels and door handles.
constexpr float faceOffset=.12f;
constexpr float edge=.035f;
constexpr float approach=.72f;

Opening fixed(int side) {
    return {{side==0 ? west : east,ry(side==0 ? PI/2 : -PI/2)},-1,portalWidth*.5f,portalHeight*.5f};
}

int support(const Physics &physics,const Opening &opening) {
    const V n=opening.normal();
    return physics.wall({opening.pose.pos+n*.01f,n*(-1.f)},faceOffset+.02f);
}

bool supported(const Level &level,const Opening &opening) {
    if (opening.wall<0 || size_t(opening.wall)>=level.solids.size()) return false;
    const auto &wall=level.solids[opening.wall];
    const V half=wall.size*.5f;
    const V normal=rotate(QuaternionInvert(wall.pose.rot),opening.normal());
    if (std::max(std::abs(normal.x),std::abs(normal.z))<.99999f) return false;
    // One convex box must support every corner. Separate strips around a door are not a wall.
    for (float x:{-1.f,1.f}) for (float y:{0.f,2*opening.halfHeight}) {
        const V p=wall.pose.local(opening.pose.point({x*(opening.halfWidth+edge),y-opening.halfHeight,-faceOffset}));
        if (std::abs(p.x)>half.x+.002f || std::abs(p.y)>half.y+.002f || std::abs(p.z)>half.z+.002f) return false;
        const float gap=std::abs(normal.x)>.5f ? p.x*normal.x-half.x : p.z*normal.z-half.z;
        if (std::abs(gap)>.003f) return false;
    }
    return true;
}

bool floorAt(const Physics &physics,const Opening &opening) {
    for (float x:{-.75f,0.f,.75f}) for (float z:{.05f,.58f}) {
        const V feet=opening.pose.point({x,-opening.halfHeight,z});
        const auto floor=physics.ground(feet);
        if (!floor || std::abs(floor->y-feet.y)>.035f) return false;
    }
    return true;
}

bool inLift(const Opening &opening) {
    const V delta=opening.pose.pos-lift::sill(lift::deckAt(opening.pose.pos));
    const auto span=rotatedExtent(opening.pose.rot,{opening.halfWidth,opening.halfHeight,.2f});
    return std::abs(delta.x)<1.24f+span.x && delta.z>-.37f-span.z && delta.z<2.45f+span.z;
}

} // namespace

bool Opening::overlaps(const Opening &other) const {
    // Keep a clear strip on both sides of the rim, including at a corner or across a thin partition.
    const V d=pose.pos-other.pose.pos;
    const V a=right(),b=other.right();
    for (V axis:{a,b,normal(),other.normal()}) {
        const float spans=halfWidth*std::abs(Vector3DotProduct(axis,a))+
                          other.halfWidth*std::abs(Vector3DotProduct(axis,b));
        if (std::abs(Vector3DotProduct(axis,d))>spans+.58f) return false;
    }
    return std::abs(d.y)<halfHeight+other.halfHeight;
}

void PortalSet::laboratory(const Physics &physics,bool enabled) {
    for (int side:{0,1}) {
        auto &opening=ends[2+side];
        opening=enabled ? fixed(side) : Opening{};
        if (enabled) opening.wall=support(physics,opening);
    }
}

void PortalSet::resume(const Level &level,const Physics &physics) {
    // The builder can insert solids before a retained wall, or replace it with an occupied suite.
    for (int side:{0,1}) {
        auto &opening=ends[side];
        if (!opening.placed()) continue;
        opening.wall=support(physics,opening);
        if (!supported(level,opening) || !floorAt(physics,opening)) opening={};
    }
}

PortalAim PortalSet::aim(const Level &level,const Physics &physics,const Hit &hit) const {
    if (hit.kind!=HitKind::Wall || hit.solid<0 || std::abs(hit.normal.y)>.001f ||
        hit.point.y<0 || hit.point.y>3.32f) return {{}, "Aim at an upright wall."};
    if (hit.distance>portalReach) return {{}, "Move closer to the wall."};
    const V normal=Vector3Normalize({hit.normal.x,0,hit.normal.z});
    Opening opening;
    opening.wall=hit.solid;
    opening.pose={{hit.point.x,opening.halfHeight,hit.point.z},ry(std::atan2(normal.x,normal.z))};
    opening.pose.pos+=normal*faceOffset;
    if (inLift(opening)) return {opening,"Choose a wall outside the lift."};
    if (!supported(level,opening) || !floorAt(physics,opening))
        return {opening,"Find a clear wall with floor space on this side."};
    for (int i:{0,1})
        if (opening.overlaps(fixed(i))) return {opening,"Keep the laboratory gates clear."};
    const V half{opening.halfWidth+edge,opening.halfHeight-.025f,(approach+faceOffset)*.5f};
    const V centre=opening.pose.point({0,0,(approach-faceOffset)*.5f});
    if (physics.fixedOccupied(centre,half,opening.pose.rot,opening.wall) ||
        physics.occupied(centre,rotatedExtent(opening.pose.rot,half)))
        return {opening,"Clear the space in front of the wall."};
    unsigned allowed=0;
    for (int i:{0,1})
        if (!ends[i^1].placed() || !opening.overlaps(ends[i^1])) allowed|=1u<<i;
    return {opening,allowed ? nullptr : "Move away from the other opening.",allowed};
}

bool PortalSet::covers(const Opening &opening) const {
    for (const auto &end:ends) if (end.placed() && end.overlaps(opening)) return true;
    return false;
}

bool PortalSet::straddles(V eye) const {
    for (int side:{0,1}) {
        if (!linked(side)) continue;
        const auto &o=ends[side];
        const V p=o.pose.local(eye);
        if (p.z>=-.05f && p.z<.34f && std::abs(p.x)<o.halfWidth && std::abs(p.y)<o.halfHeight) return true;
    }
    return false;
}

V PortalSet::move(const Physics &physics,V feet,V delta,float height,float radius,bool &ground,int &crossed) const {
    const float r=radius+.02f;
    for (int i=0;i<count;++i) {
        if (!linked(i)) continue;
        const Opening &gate=ends[i];
        const float gap=gate.distance(feet);
        if (gap<-.001f || gap>r+.16f) continue;
        const V at=gate.pose.local(feet);
        const float width=gate.halfWidth-r-edge;
        const float top=gate.halfHeight-height-edge;
        if (std::abs(at.x)>width+.001f || at.y>top+.001f || at.y< -gate.halfHeight-.04f) continue;

        // Only this capsule can ignore its support. Keep the two jambs and the lintel solid.
        const V next=physics.move(feet,delta,height,radius,ground,gate.wall);
        V local=gate.pose.local(next);
        if (local.z>r) return next;
        local.x=std::clamp(local.x,-width,width);
        local.y=std::min(local.y,top);
        if (local.z<=0 && local.z<at.z) {
            const Opening &exit=ends[i^1];
            // Reserve enough space to walk out, including the half of the capsule still in the wall.
            const V half{r,height*.5f,.5f};
            const V centre=exit.pose.point({-local.x,local.y+half.y+.02f,.21f});
            if (physics.occupied(centre,rotatedExtent(exit.pose.rot,half)) ||
                physics.fixedOccupied(centre,half,exit.pose.rot,exit.wall)) {
                local.z=std::min(.06f,std::max(.004f,at.z));
            } else {
                crossed=i;
                local.z=std::min(local.z,-.0005f);
            }
        }
        // Avoid round-off in the vertical distance used for landing and crouch animation.
        V result=gate.pose.point(local);
        result.y=std::min(next.y,gate.pose.pos.y+top);
        return result;
    }
    return physics.move(feet,delta,height,radius,ground);
}

} // namespace office::research
