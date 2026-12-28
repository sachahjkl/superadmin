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
    unsigned spray;
    int source=-1;
    V centre(SpillView view) const;
};

class Coffee {
public:
    static constexpr float spillSpeed=3.2f;
    void reset();
    void stop();
    void refill();
    void drink();
    bool empty() const { return level<-.028f; }
    void jolt(float strength);
    void move(Pose vessel,float stride,float speed,bool sipping,float dt,Audio &audio,
              std::optional<SpillView> view={});
    static V deskSurface(Pose vessel,float fill);
    void pour(Floor &floor,int index,Audio &audio,float impact=0);
    void step(Floor &floor,Effects &effects,Audio &audio,float dt);
    std::span<const Drop> drops() const { return {pool.data(),count}; }
    V surface() const { return {slope.x,slope.y,level}; }
    float waves() const { return wave; }

private:
    void spill(Pose vessel,Vector2 edge,float volume,Audio &audio,std::optional<SpillView> view);
    static constexpr float full=.042f;
    float level=full, wave=0, spillDelay=0, soundDelay=0, disturbance=0;
    Vector2 slope{}, rate{};
    std::optional<Pose> previous;
    V velocity{};
    bool trackingVelocity=false;
    std::array<Drop,32> pool{};
    size_t count=0;
    unsigned sequence=0, spray=0;
};

} // namespace office
