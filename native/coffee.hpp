#pragma once
#include "scene.hpp"
#include <span>

namespace office {

class Audio;
class Effects;
struct Floor;

struct SpillView {
    Pose eye;
    float fov;
};

struct Drop {
    V position, velocity;
    float radius, lifetime;
    bool splash;
    std::optional<V> launch;
    V centre(SpillView view) const;
};

class Coffee {
public:
    void reset();
    void stop();
    void refill();
    void drink();
    bool empty() const { return level<-.028f; }
    void jolt(float strength);
    void move(Pose vessel,float stride,float speed,bool sipping,float dt,Audio &audio,
              std::optional<SpillView> view={});
    void tip(Pose vessel,V normal,Audio &audio);
    void step(const Floor &floor,Effects &effects,Audio &audio,float dt);
    std::span<const Drop> drops() const { return {pool.data(),count}; }
    V surface() const { return {slope.x,slope.y,level}; }
    float waves() const { return wave; }

private:
    void spill(Pose vessel,Vector2 edge,float speed,Audio &audio,std::optional<SpillView> view);
    static constexpr float full=.042f;
    float level=full, wave=0, spillDelay=0, soundDelay=0, disturbance=0;
    Vector2 slope{}, rate{};
    V previous{}, velocity{};
    bool following=false;
    std::array<Drop,32> pool{};
    size_t count=0;
    unsigned sequence=0;
};

} // namespace office
