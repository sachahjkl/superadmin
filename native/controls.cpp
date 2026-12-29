#include "game.hpp"
#include "device.hpp"

namespace office {
namespace {
using B = PadButton;
}

void Game::resetInput(bool resetPad) {
    if (resetPad) gamepads.reset();
    pad={};
    wheel.cancel();
    centreLook=false;
    touch.cancel();
    fingers={};
    blockClick=true;
    aligning=false;
    aim={};
    mouseX=mouseY=0;
}

void Game::readController(const PadSamples &samples,bool enabled) {
#if defined(__EMSCRIPTEN__)
    enabled=enabled && !device::cancelled();
#endif
    pad=gamepads.update(samples,enabled);
    if (pad.cancelled) {
        if (enabled && pad.id<0) padHints=false;
        centreLook=false;
        wheel.cancel();
        aim={};
        aligning=false;
        blockClick=true;
        release(false);
        return;
    }
    if (!enabled || (!padHints && !pad.used)) return;
    // Let the selecting thumb return to rest before the stick drives the camera again.
    if (centreLook) {
        centreLook=Vector2LengthSqr(pad.right)>.01f;
        pad.right={};
    }
    bool pointer=false;
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
    const auto &mouse=device::mouse();
    pointer=!device::touches().empty() || mouse.pressed || mouse.alternate ||
            mouse.middle || mouse.wheel!=0 || Vector2LengthSqr(mouse.delta)>0;
#else
    pointer=IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) ||
            IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE) || GetMouseWheelMove()!=0 || Vector2LengthSqr(GetMouseDelta())>0;
#endif
    const bool previous=padHints;
    if (wheel.open()) padHints=wheel.controller();
    else if (pad.used) padHints=true;
    else if (pointer || GetKeyPressed()!=KEY_NULL) padHints=false;
    // A touch that brings the buttons back cannot also press one of them.
    if (previous!=padHints) touch.cancel();
}

bool Game::atExecutiveOffice() const {
    const auto eye=player.eye().pos;
    return inExecutiveOffice(eye) || lift::inside(eye-lift::sill(lift::Deck::Executive));
}

void Game::choose(const WheelChoice &choice) {
    switch (choice.action) {
        case WheelAction::None: return;
        case WheelAction::Equip: equip(choice.tool); return;
        case WheelAction::Place: spawn(choice.prop); return;
        case WheelAction::Equipment: open(Page::Tools); return;
        case WheelAction::Camera:
            thirdPerson=!thirdPerson;
            chase={};
            audio.sound(Sound::Switch,.5f);
            return;
        case WheelAction::Noclip:
            cancelLift();
            letGo();
            unseat();
            if (player.flying()) {
                player.warp(player.arrival(floor->physics,player.eye(),floor->level.spawn));
                player.fly(false);
            } else player.fly(true);
            audio.sound(Sound::Switch,.5f);
            notify(player.flying() ? "Noclip on" : "Noclip off");
            return;
        case WheelAction::Executive: executive(!atExecutiveOffice()); return;
        case WheelAction::Attention: attention(); return;
        case WheelAction::Back: back(); return;
        case WheelAction::Note: open(Page::Note); return;
        case WheelAction::Help: open(Page::Help); return;
    }
}

bool Game::wheelInput(const device::Mouse &mouse) {
    const bool request=pad.pressed(B::LeftBumper) || IsKeyPressed(KEY_Z);
    if (!wheel.open()) {
        if (!request || repairTarget>=0 || pad.cancelled || fingers.cancelled) return false;
        padHints=pad.pressed(B::LeftBumper);
        wheel.begin(padHints);
        touch.cancel();
        aim={};
        aligning=false;
        mouseX=mouseY=0;
        audio.sound(Sound::Page,.44f);
    }
    fingers={};
    blockClick=true;
    const bool controller=wheel.controller();
    const bool down=controller ? pad.held(B::LeftBumper) : IsKeyDown(KEY_Z);
    const bool released=controller ? pad.released(B::LeftBumper) : IsKeyReleased(KEY_Z);
    const bool cancel=(!controller && pad.used) || pad.pressed(B::East) || pad.pressed(B::Start) || pad.pressed(B::View) ||
                      mouse.alternate || mouse.back || backPressed || IsKeyPressed(KEY_ESCAPE) || IsWindowResized();
    if (floor->physics.holding() && (mouse.released || pad.released(B::RightTrigger))) release(false);
    if (cancel || !down) {
        centreLook=controller;
        // A cancelled or lost input has no release edge. Only commit the last choice the player saw.
        if (!cancel && released) choose(wheel.finish());
        else wheel.cancel();
        return true;
    }
    const int page=controller ? int(pad.pressed(B::RightBumper) || pad.pressed(B::Right))-int(pad.pressed(B::Left))
                              : int(mouse.wheel<-.1f)-int(mouse.wheel>.1f);
    if (page) {
        if (controller) wheel.point(pad.right);
        wheel.page(page);
        audio.sound(Sound::Page,.37f);
    } else if (controller) wheel.point(pad.right);
    else wheel.move(mouse.delta,float(std::min(GetScreenWidth(),GetScreenHeight())));
    return true;
}

} // namespace office
