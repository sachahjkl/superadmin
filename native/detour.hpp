#pragma once
#include "physics.hpp"
#include <unordered_set>

namespace office {

bool clearOfPlayer(V from,V to,V eye);

// Only walkers who lose sight of their return route need a search.
class Detour {
public:
    std::optional<V> next(const Physics &physics,int index,V from,V to,V eye,float height,float radius);
    bool searching() const { return turn<0 && !open.empty(); }

private:
    struct Cell {
        int x,z,parent;
        V point;
        float distance,score;
    };
    vector<Cell> cells;
    vector<int> open;
    std::unordered_set<int> seen;
    int turn=-1;
};

} // namespace office
