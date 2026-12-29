#pragma once
#include "scene.hpp"

namespace office::research {

enum Control { Gravity, Magnet, TogglePortals, Previous, Next, Print };
inline constexpr V field{0,3.2f,71};
inline constexpr V extent{10.84f,3.28f,8.85f};
inline constexpr V magnet{0,3.95f,71};
inline constexpr V bed{6.5f,.64f,66};
inline constexpr V arrival{0,1.62f,82.4f};
inline constexpr V west{-10.83f,1.34f,69};
inline constexpr V east{10.83f,1.34f,73};
inline constexpr float portalWidth = 2.4f;
inline constexpr float portalHeight = 2.68f;
inline bool inside(V p) {
    const auto d = p-field;
    return std::abs(d.x)<extent.x && std::abs(d.y)<extent.y && std::abs(d.z)<extent.z;
}
struct Bench {
    float gravity=1, pull=0;
    bool portals=false;
    int model=0;
    string name;
    V size{};
    float mass=0, progress=-1;
    uint64_t revision=0;

    bool printing() const { return progress>=0; }
    void select(int index,const Entity &prototype) {
        model=index;
        name=prototype.model;
        size=prototype.bounds.size;
        mass=prototype.mass;
        ++revision;
    }
    void cycleGravity() {
        gravity=gravity==1 ? .16f : gravity==.16f ? 0 : gravity==0 ? 1.8f : 1;
        ++revision;
    }
    void cycleMagnet() {
        pull=pull==0 ? 24 : pull>0 ? -15 : 0;
        ++revision;
    }
    void toggle() {
        portals=!portals;
        ++revision;
    }
};

void build(Level &level);

} // namespace office::research
