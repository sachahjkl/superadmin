#include "game.hpp"
#include "cart.hpp"

namespace office {
namespace {

V driver(Pose at) {
    return at.point({0,cart::floor,1.14f});
}

} // namespace

bool Game::drivingChair() const {
    return seated && floor && seatIndex>=0 && size_t(seatIndex)<floor->level.objects.size() &&
           rollingChair(floor->level.objects[seatIndex]);
}

void Game::ringBell(int index) {
    if (!floor || !floor->physics.present(index) || floor->level.objects[index].use!=Use::Cart) return;
    const auto at=floor->physics.object(index);
    audio.at(Sound::Bell,at.point(cart::bell),.89f);
    notify(floor->grumbo.callCart(*floor,index));
}

void Game::takeHandle(int index) {
    auto &physics=floor->physics;
    const Pose at=physics.object(index);
    if (!cart::upright(at) || std::abs(driver(at).y)>.12f) {
        notify("Set the cart on its wheels first.");
        return;
    }
    const auto eye=player.eye();
    const auto local=at.local(eye.pos);
    if (player.flying() || player.crouched() || local.z<.75f ||
        std::abs(local.x)>.95f || local.z>2.65f || std::abs(eye.pos.y-1.62f)>.15f) {
        notify("Stand behind the handle to push. Ring the red bell for Grumbo.");
        return;
    }
    const V feet=eye.pos-up*1.62f;
    const auto spot=physics.standing(driver(at),1.77f,.29f);
    if (!spot || !physics.passage(-1,feet,*spot,1.77f,.29f)) {
        notify("Make room behind the handle.");
        return;
    }
    cancelLift();
    if (floor->grumbo.cartIndex==index) floor->grumbo.cancelCart();
    equip(Tool::Hands);
    floor->pushing=index;
    player.warp({*spot+up*1.62f,compose(ry(cart::yaw(at)),rx(-.4f))});
    wrist=attack=0;
    blockClick=true;
    disturbance(index);
    audio.sound(Sound::Grab,.51f);
}

void Game::letGo() {
    if (!floor || floor->pushing<0) return;
    const int index=std::exchange(floor->pushing,-1);
    disturbance(index);
    blockClick=true;
    audio.sound(Sound::Drop,.28f);
}

void Game::drive(Motion &motion,float dt) {
    auto &physics=floor->physics;
    const int cartIndex=floor->pushing;
    const bool chair=drivingChair();
    if (!chair && cartIndex<0) return;
    const int index=chair ? seatIndex : cartIndex;
    if (!physics.present(index) || !cart::upright(physics.object(index))) {
        if (chair) unseat();
        else letGo();
        return;
    }
    player.steer(-std::clamp(motion.right,-1.f,1.f)*(chair ? 2.45f : 1.65f)*dt);
    const float throttle=motion.crouch ? 0.f : std::clamp(motion.forward,-1.f,1.f);
    if (chair) {
        const float speed=throttle<0 ? 2.9f : motion.run ? 6.5f : 4.65f;
        const V speedVector=rotate(ry(player.heading()),front)*(speed*throttle);
        physics.driveChair(index,speedVector,player.heading(),dt);
    } else {
        // The driver can look around. The wheels follow the handle, even while reversing.
        const auto at=physics.object(index);
        const float speed=motion.walk ? .54f : motion.run ? 2.22f : 1.32f;
        physics.driveCart(index,rotate(ry(cart::yaw(at)),front)*(throttle*speed),player.heading(),dt);
    }
}

void Game::followVehicle(V before,float dt) {
    auto &physics=floor->physics;
    if (floor->pushing>=0) {
        if (!player.follow(physics,driver(physics.object(floor->pushing)),dt)) letGo();
    } else if (drivingChair()) {
        const V centre=physics.object(seatIndex).pos;
        player.translate(centre+up*.72f-player.eye().pos);
        // Back returns to the place where the player left the moving chair.
        standUp={centre+up*1.105f,player.eye().rot};
        flightBeforeSeat=false;
        switch (lap.step(before,centre,dt)) {
            case race::Transition::Start: audio.sound(Sound::Bell,.7f); break;
            case race::Transition::Gate: audio.sound(Sound::Click); break;
            case race::Transition::Finish: audio.sound(Sound::Success); break;
            case race::Transition::Cancel: notify("Off course. Cross the start line again."); break;
            case race::Transition::None: break;
        }
    }
}

} // namespace office
