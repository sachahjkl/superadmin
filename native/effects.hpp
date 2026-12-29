#pragma once
#include "robot.hpp"

namespace office {

struct Hit;
struct Floor;
class Physics;
struct View;

enum class Effect {
    Impact, Spark, Dust, Glass, Smoke, Steam, Splash, Paper, GripContact,
    PushContact, DoorFit, Shot, Casing, Arrival, Coffee, Confetti, Alarm, Firefly
};
struct Beam {
    V from{}, to{};
    Color color = WHITE;
    float width = .01f;
    bool travelling = false;
};
class Effects {
public:
    Effects();
    ~Effects();
    void reset();
    void stamp(const Hit &hit, const Floor &floor, bool approved, V right);
    void stain(const Hit &hit, const Floor &floor, float size);
    void toyMark(const Hit &hit, const Floor &floor, Tool tool);
    void impact(const Hit &hit, const Floor &floor, float scale = 1);
    void collision(const Entity &object, V point, V normal, float speed);
    void follow(const Floor &floor);
    void emit(Effect effect, V pos, V normal = up, float scale = 1, Color tint = WHITE);
    void trace(Beam beam, float lifetime);
    // Both endpoints are world positions. One cable stays live until cleared.
    void cable(V from, V to);
    void clearCable();
    std::optional<V> update(float dt, const Physics *world = nullptr);
    // The active 3D target must have a sampleable depth texture.
    void project(const View &view, RenderTexture scene, Shader shader) const;
    // Called in a depth-tested 3D pass. Keep the current framebuffer and camera.
    void draw(Pose eye, float time, bool transients = true) const;
    void discharge(Pose eye, const RobotOpening &damage, Pose bone) const;
    void flash(Pose eye, V barrel, V axis, float strength) const;
    size_t count() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace office
