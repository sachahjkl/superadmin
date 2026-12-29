#include "player.hpp"
#include "portal.hpp"

#include <algorithm>

namespace office {
namespace {

constexpr float tick = 1.0f / 120.0f;
constexpr float eyeHeight = 1.62f;
constexpr float bodyHeight = 1.77f;
constexpr float radius = 0.29f;
constexpr float duckDepth = 0.67f;
constexpr float walkSpeed = 3.95f;
constexpr float runSpeed = 6.6f;
constexpr float gravity = 13.5f;
constexpr V side{1, 0, 0};

V horizontal(V v) { return {v.x, 0, v.z}; }

V limit(V v, float maximum) {
    const float length = Vector3Length(v);
    return length > maximum ? v * (maximum / length) : v;
}

float smooth(float value, float target, float rate, float dt) {
    const float result = target + (value - target) * std::exp(-rate * dt);
    return std::abs(result - target) < 0.001f ? target : result;
}

Q view(float yaw, float pitch, float roll) {
    return compose(compose(ry(yaw), rx(pitch)), rz(roll));
}

} // namespace

Player::Player() = default;

Pose Player::eye(bool bob) const {
    V position = feet + up * (eyeHeight - duck + eyeOffset);
    if (bob) {
        position += rotate(ry(yaw), side) * (0.014f * walkBob * std::sin(phase));
        position.y += 0.023f * walkBob * std::cos(2 * phase);
    }
    return {position, view(yaw, pitch, roll)};
}

Pose Player::arrival(const Physics &physics, Pose requested, Pose fallback) const {
    const float norm = QuaternionLength(requested.rot);
    if (!std::isfinite(norm) || norm <= 0) requested.rot = fallback.rot;
    // Each world contains one storey. Probe at its floor even after crouching or flying.
    auto search = [&](V origin, int rings) -> std::optional<Pose> {
        if (!std::isfinite(Vector3LengthSqr(origin)) || std::abs(origin.y - fallback.pos.y) > bodyHeight)
            return {};
        const float savedHeight = origin.y;
        origin.y = fallback.pos.y - eyeHeight;
        for (int ring = 0; ring <= rings; ++ring) {
            const int count = std::max(1, ring * 6);
            for (int i = 0; i < count; ++i) {
                const float angle = i * 2 * PI / count;
                const V offset = V{std::cos(angle), 0, std::sin(angle)} * (ring * 0.25f);
                const auto ground = physics.standing(origin + offset, bodyHeight, radius);
                if (!ground) continue;
                V eye = *ground + up * eyeHeight;
                if (std::abs(savedHeight - eye.y) <= 0.025f) eye.y = savedHeight;
                return Pose{eye, requested.rot};
            }
        }
        return {};
    };
    if (auto pose = search(requested.pos, 8)) return *pose;
    if (auto pose = search(fallback.pos, 16)) return *pose;
    return {fallback.pos, requested.rot};
}

void Player::warp(Pose destination) {
    const Q orientation = QuaternionNormalize(destination.rot);
    const V direction = rotate(orientation, front);
    const float level = Vector3Length(horizontal(direction));
    yaw = level > 0.000001f ? std::atan2(-direction.x, -direction.z) : 0;
    pitch = std::atan2(direction.y, level);
    const V right = rotate(QuaternionInvert(view(yaw, pitch, 0)), rotate(orientation, side));
    roll = std::atan2(right.y, right.x);
    feet = destination.pos - up * eyeHeight;
    velocity = {};
    duck = eyeOffset = phase = walkBob = jumpBuffer = planarSpeed = 0;
    ground = false;
}

void Player::turn(Vector2 mouseDelta, float sensitivity, bool invert) {
    if (std::isfinite(mouseDelta.x * sensitivity)) {
        yaw = std::remainder(yaw - mouseDelta.x * sensitivity, 2 * PI);
    }
    kick(mouseDelta.y * sensitivity * (invert ? 1 : -1));
}

void Player::kick(float angle) {
    if (std::isfinite(angle)) pitch = std::clamp(pitch + angle, -PI / 2, PI / 2);
}

void Player::fly(bool enabled) {
    if (noclip == enabled) return;
    feet.y += eyeOffset - duck;
    noclip = enabled;
    velocity = {};
    duck = eyeOffset = phase = walkBob = jumpBuffer = planarSpeed = 0;
    ground = false;
}

bool Player::flying() const { return noclip; }
bool Player::crouched() const { return duck > 0; }
bool Player::grounded() const { return ground; }
float Player::stride() const { return phase; }
float Player::speed() const { return noclip ? Vector3Length(velocity) : planarSpeed; }

bool Player::follow(const Physics &physics,V target,float dt) {
    // Let the same capsule stop the driver if the handle swings through a partition.
    const V before=feet;
    const V delta=limit(horizontal(target-feet),4.6f*dt);
    feet=physics.move(feet,delta-up*(1.6f*dt),bodyHeight,radius,ground);
    planarSpeed=Vector3Length(horizontal(feet-before))/dt;
    phase=std::fmod(phase+planarSpeed*dt*3.93f,2*PI);
    walkBob=smooth(walkBob,ground ? std::min(1.f,planarSpeed/walkSpeed) : 0,16,dt);
    return Vector3LengthSqr(horizontal(feet-target))<.32f*.32f && std::abs(feet.y-target.y)<.22f;
}

Step Player::step(const Physics &physics,Motion input,float dt,const research::PortalSet *portals) {
    if (!std::isfinite(dt) || dt <= 0) return {};
    dt = std::min(dt, tick);

    const float forward = std::isfinite(input.forward) ? std::clamp(input.forward, -1.0f, 1.0f) : 0;
    const float right = std::isfinite(input.right) ? std::clamp(input.right, -1.0f, 1.0f) : 0;
    const float pace = input.run ? runSpeed*(input.caffeinated ? 1.25f : 1.f) : input.walk ? 2.0f : walkSpeed;
    const Q heading = ry(yaw);
    const V strafe = rotate(heading, side) * right;
    if (noclip) {
        const V direction = rotate(view(yaw, pitch, roll), front) * forward
            + strafe + up * float(int(input.jump) - int(input.crouch));
        const V target = limit(direction, 1) * pace;
        velocity += limit(target - velocity, 42 * dt);
        feet += velocity * dt;
        jumpHeld = input.jump;
        return {};
    }

    // Sweep the short capsule up before extending it. SetShape alone hides a blocked resize.
    Step event;
    auto move=[&](V delta,bool &supported) {
        return portals ? portals->move(physics,feet,delta,bodyHeight-duck,radius,supported,event.portal) :
                         physics.move(feet,delta,bodyHeight-duck,radius,supported);
    };
    const bool weightless=input.gravity==0;
    const bool crouch=input.crouch && !weightless;
    const float nextDuck = smooth(duck, crouch ? duckDepth : 0, crouch ? 24 : 19, dt);
    if (nextDuck < duck) {
        const float rise = duck - nextDuck;
        bool supported = false;
        const V raised=move(up*rise,supported);
        if (raised.y >= feet.y + rise - 0.0001f) duck = nextDuck;
    } else {
        duck = nextDuck;
    }

    jumpBuffer = input.jump && !jumpHeld ? 0.085f : std::max(0.0f, jumpBuffer - dt);
    jumpHeld = input.jump;
    const bool wasGrounded = ground;
    if (weightless) {
        const float thrust=3.1f*float(int(input.jump)-int(input.crouch));
        if (input.jump || input.crouch) velocity.y=smooth(velocity.y,thrust,6,dt);
        jumpBuffer=0;
    } else if (wasGrounded && jumpBuffer > 0) {
        event.jumped = true;
        velocity.y = 4.5f;
        jumpBuffer = 0;
        ground = false;
    } else {
        velocity.y = wasGrounded ? -1.6f : std::max(velocity.y - gravity * input.gravity * dt, -40.0f);
    }

    const V wish = limit(rotate(heading, front) * forward + strafe, 1);
    const float crouchBlend = duck / duckDepth;
    const V target = wish * std::lerp(pace, 1.65f, crouchBlend);
    const bool moving = Vector3LengthSqr(wish) > 0;
    if (wasGrounded || moving) {
        const float acceleration = wasGrounded ? (moving ? 44.0f : 38.0f) : 9.0f;
        velocity += limit(target - horizontal(velocity), acceleration * dt);
    }

    const float verticalSpeed = velocity.y;
    const V oldFeet = feet;
    feet=move(velocity*dt,ground);
    const V travel = feet - oldFeet;
    // Keep the motor pushing at a riser so Jolt can detect the stair and clear its edge.
    const float distance = std::min(Vector3Length(horizontal(travel)), Vector3Length(horizontal(velocity)) * dt);
    planarSpeed = distance / dt;
    if (verticalSpeed > 0) {
        ground = false;
        if (travel.y < verticalSpeed * dt - 0.001f) velocity.y = 0;
    } else if (ground) {
        velocity.y = 0;
        if (wasGrounded) eyeOffset -= travel.y;
        else if (verticalSpeed < -2.0f) {
            event.land = std::clamp((1 - verticalSpeed) / 10, 0.0f, 1.0f);
            eyeOffset -= 0.032f * event.land;
        }
    }

    eyeOffset = smooth(eyeOffset, 0, 21, dt);
    const float movement = std::clamp((planarSpeed - 0.12f) / walkSpeed, 0.0f, 1.0f);
    walkBob = smooth(walkBob, ground ? movement * (1 - 0.68f * crouchBlend) : 0, 13, dt);
    if (ground && movement > 0) {
        const float runBlend = std::clamp((speed() - walkSpeed) / (runSpeed - walkSpeed), 0.0f, 1.0f);
        const float strideLength = std::lerp(std::lerp(1.60f, 2.10f, runBlend), 1.15f, crouchBlend);
        const float nextPhase = phase + 2 * PI * distance / strideLength;
        if (int(nextPhase / PI) != int(phase / PI)) {
            event.foot = (0.26f + 0.43f * movement + 0.21f * runBlend) * (1 - 0.62f * crouchBlend);
        }
        phase = std::fmod(nextPhase, 2 * PI);
    }
    if (event.portal>=0) {
        // Count only this stride. The distance between openings is not a step or a landing.
        const auto link=portals->link(event.portal);
        feet=link.point(feet);
        velocity=rotate(link.turn,velocity);
        steer(link.angle());
    }
    return event;
}

} // namespace office
