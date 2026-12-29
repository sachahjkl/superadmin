#pragma once
#include "physics.hpp"

namespace office {
namespace research { struct PortalSet; }

struct Motion {
    float forward = 0, right = 0;
    bool run = false, crouch = false, jump = false, walk = false;
    bool caffeinated = false;
    float gravity = 1;
};
struct Step {
    float foot = 0, land = 0;
    bool jumped = false;
    int portal = -1;
};
class Player {
public:
    Player();
    Pose eye(bool bob = false) const;
    Pose arrival(const Physics &physics, Pose requested, Pose fallback) const;
    void warp(Pose eye);
    void translate(V offset) { feet+=offset; }
    void turn(Vector2 mouseDelta, float sensitivity = 0.0025f, bool invert = false);
    void kick(float pitch);
    Step step(const Physics &physics,Motion input,float dt,const research::PortalSet *portals=nullptr);
    void fly(bool enabled);
    bool flying() const;
    bool crouched() const;
    bool grounded() const;
    float stride() const;
    float speed() const;
    float heading() const { return yaw; }
    void steer(float radians) { yaw=std::remainder(yaw+radians,2*PI); }
    bool follow(const Physics &physics, V target, float dt);
private:
    V feet{}, velocity{};
    float yaw = 0, pitch = 0, roll = 0;
    float duck = 0, eyeOffset = 0, phase = 0, walkBob = 0, jumpBuffer = 0, planarSpeed = 0;
    bool noclip = false, ground = false, jumpHeld = false;
};

} // namespace office
