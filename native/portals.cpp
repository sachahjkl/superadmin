#include "portals.hpp"

namespace office::research {
namespace {

constexpr float threshold=.12f;
constexpr float clearance=.26f;
constexpr float padding=.02f;

bool overlaps(V eye,V centre,V half) {
    const V d=eye-centre;
    return std::abs(d.x)<half.x+.31f && std::abs(d.z)<half.z+.31f &&
           d.y<half.y+1.67f && d.y> -half.y-.23f;
}

bool clearExit(const Physics &physics,V centre,V half,Q turn) {
    if (physics.occupied(centre,rotatedExtent(turn,half))) return false;
    // Grounded props keep their floor contact without testing the padding below them.
    const float bottom=std::max(.002f,centre.y-half.y);
    const float top=centre.y+half.y;
    centre.y=(bottom+top)*.5f;
    half.y=(top-bottom)*.5f;
    return !physics.fixedOccupied(centre,half,turn);
}

} // namespace

void Portals::reset() {
    cursor={};
    events.clear();
    candidates.clear();
    neighbours.clear();
}

void Portals::step(Physics &physics,const Player &player,int heldObject,int drivenObject,float dt) {
    events.clear();
    if (!(dt>0) || !std::isfinite(dt)) return;
    const V eye=player.eye().pos;
    // Linear casts cap prop speed at 65 m/s. Catch fast throws one tick before wall contact.
    dt=std::min(dt,1.f/120);
    const float reach=threshold+65*dt;
    for (int side=0;side<PortalSet::count;++side) {
        if (!gates.linked(side)) continue;
        const auto link=gates.link(side);
        const auto &gate=link.entry;
        const V normal=gate.normal();
        const Q inverse=QuaternionInvert(gate.pose.rot);
        const V area=rotatedExtent(gate.pose.rot,{gate.halfWidth,gate.halfHeight,reach});
        physics.occupants(gate.pose.pos,area,candidates);
        // Resume at the next body so a blocked stack cannot starve the rest.
        int checks=8;
        for (size_t i=0;i<candidates.size() && checks>0;++i) {
            if (cursor[side]>=candidates.size()) cursor[side]=0;
            const auto &item=candidates[cursor[side]++];
            if (item.kind!=HitKind::Object || item.index==heldObject || item.index==drivenObject) continue;
            const V centre=(item.low+item.high)*.5f;
            const V half=(item.high-item.low)*.5f;
            const V size=rotatedExtent(inverse,half);
            const V at=gate.pose.local(centre);
            if (size.z>gate.halfWidth || std::abs(at.x)+size.x>gate.halfWidth-padding ||
                at.y-size.y< -gate.halfHeight-padding || at.y+size.y>gate.halfHeight-padding) continue;
            const float distance=at.z-size.z;
            const float speed=-Vector3DotProduct(physics.pointVelocity(item.index,centre),normal);
            if (distance<-.08f || speed<-.01f || distance>threshold+speed*dt) continue;

            const V target=link.exit.pose.point({-at.x,at.y,size.z+clearance});
            const V margin=half+V{padding,padding,padding};
            if (overlaps(eye,centre,margin) || overlaps(eye,target,rotatedExtent(link.turn,margin))) continue;
            --checks;
            // Keep a stack, its support and any passenger together on the source side.
            physics.occupants(centre,margin,neighbours);
            if (neighbours.size()!=1 || !clearExit(physics,target,margin,link.turn)) continue;
            const Pose from=physics.object(item.index);
            const Pose to{target+rotate(link.turn,from.pos-centre),compose(link.turn,from.rot)};
            physics.transfer(item.index,to,link.turn);
            events.push_back({item.index,from.pos,physics.object(item.index).pos});
        }
    }
}

} // namespace office::research
