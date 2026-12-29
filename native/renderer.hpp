#pragma once
#include "building.hpp"
#include "equipment.hpp"
#include "effects.hpp"
#include "command_wall.hpp"
#include "avatar.hpp"
#include "coffee.hpp"
#include "defibrillator.hpp"
#include "lift.hpp"
#include "toys.hpp"
#include "forks.hpp"
#include "portal.hpp"

namespace office {

struct Teleport {
    static constexpr float duration=.84f;
    float phase=1;

    static Teleport at(double elapsed) {
        return {std::clamp(float(elapsed)/duration,0.f,1.f)};
    }
    bool active() const { return phase<1; }
    // The scan starts above the head and reverses below the shoes.
    float flight() const { return phase<.36f ? 1-phase/.36f : (phase-.36f)/.64f; }
    float height(float hip) const { return hip-1.10f+2.32f*flight(); }
    float strength() const { return std::min(1.f,(1-flight())*5); }
};

struct Frame {
    Pose eye;
    float fov = 69;
    double time = 0;
    Tool tool = Tool::Hands;
    Pose weapon;
    bool showWeapon = true;
    float muzzle = 0, alarm = 0;
    Teleport teleport;
    int highlight = -1;
    bool instant = false;
    WallTime local;
    int safeDays = 0;
    float wrist = 0;
    string subject;
    float strike = 0;
    Photo strikePhoto = Photo::None;
    float repair = -1;
    bool approved = false;
    float travel=0;
    Pose pressure;
    float pressureDistance=0;
    V muzzlePoint() const { return heldPoint(toolTip(tool)); }
    Pose slidePose(Pose base) const {
        return base.at(rotate(equipment::viewFrame(tool).rot,{0,0,travel}));
    }
    CommandWall wall;
    lift::Car car;
    std::optional<Pose> cart;
    research::Bench bench;
    research::PortalSet gates;
    research::PortalAim preview;
    bool portalMode=false;
    std::optional<avatar::Frame> portalAvatar;
    ForkView forks;
    std::optional<avatar::Frame> avatar;
    V surface{0,0,.042f};
    float wave = 0;
    std::span<const Drop> drops;
    std::span<const Missile> missiles;
    bool thrown=false;

    const std::optional<avatar::Frame> &actor(const View &view) const {
        return view.throughPortal() && !avatar ? portalAvatar : avatar;
    }

    V heldPoint(V point) const {
        if (avatar) return avatar->tool.point(point);
        return equipment::project(eye,fov,weapon.point(point)-up*(wrist*.88f));
    }
};

struct Signs {
    explicit Signs(Artwork &art);
    ~Signs();
    Signs(const Signs &)=delete;
    Signs &operator=(const Signs &)=delete;
    Type fonts;
    Texture froment{}, neon{}, panorama{};
    std::array<Texture,pictureFiles.size()> pictures{};
};

class Renderer {
public:
    Renderer(const Signs &signs,Resources &assets);
    ~Renderer();
    const Type &type() const;
    int painted(const Floor &floor,int slot) const;
    void upload(Prepared &scene);
    void forget(const Floor &floor);
    void draw(const Frame &frame, const Settings &settings, const Floor &floor,
              const Snapshot &state, const Effects &effects);
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace office
