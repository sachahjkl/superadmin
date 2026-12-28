#include "detour.hpp"

namespace office {

bool clearOfPlayer(V from,V to,V eye) {
    const V d=eye-from;
    if (d.y<-.15f || d.y>2.65f) return true;
    const V step=to-from;
    const V horizontal{d.x,0,d.z};
    const float along=Vector3DotProduct(horizontal,step);
    // Let a walker leave if the player just stepped into their way.
    if (along<=0 && Vector3LengthSqr(step)>.000001f) return true;
    const float t=std::clamp(along/std::max(.000001f,Vector3LengthSqr(step)),0.f,1.f);
    return Vector3LengthSqr(horizontal-step*t)>=.68f*.68f;
}

std::optional<V> Detour::next(const Physics &physics,int index,V from,V to,V eye,float height,float radius) {
    auto pass=[&](V a,V b) {
        return clearOfPlayer(a,b,eye) && physics.passage(index,a,b,height,radius);
    };
    // Search backwards. The parent of each cell is already the next step home.
    if (turn>=0) {
        // Skip grid corners while the longer leg stays clear. A chair can move between probes.
        for (int i=0;i<8 && turn!=0;++i) {
            const int parent=cells[turn].parent;
            if (!pass(from,cells[parent].point)) break;
            turn=parent;
        }
        const V point=cells[turn].point;
        if (Vector3DistanceSqr(from,point)>.0001f && pass(from,point)) return point;
        return {};
    }

    constexpr int limit=1536;
    constexpr float pitch=.4f;
    auto farther=[&](int a,int b) { return cells[a].score>cells[b].score; };
    auto add=[&](int x,int z,V point,int parent,float distance) {
        const int key=x+z*(2*limit);
        if (seen.contains(key) || !physics.ground(point) ||
            !pass(point,parent<0 ? point : cells[parent].point)) return;
        seen.insert(key);
        open.push_back(int(cells.size()));
        cells.push_back({x,z,parent,point,distance,distance+1.25f*Vector3Distance(point,from)});
        std::push_heap(open.begin(),open.end(),farther);
    };
    if (cells.empty()) add(0,0,to,-1,0);
    // Bound the number of capsule sweeps even if an entire room is sealed.
    for (int i=0;i<4 && !open.empty();++i) {
        std::pop_heap(open.begin(),open.end(),farther);
        const int current=open.back();
        open.pop_back();
        const auto cell=cells[current];
        if (pass(from,cell.point)) {
            turn=current;
            return cell.point;
        }
        if (cells.size()+4>limit) { open.clear(); break; }
        for (int side:{-1,1}) {
            add(cell.x+side,cell.z,cell.point+V{side*pitch,0,0},current,cell.distance+pitch);
            add(cell.x,cell.z+side,cell.point+V{0,0,side*pitch},current,cell.distance+pitch);
        }
    }
    return {};
}

} // namespace office
