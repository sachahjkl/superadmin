#include "game.hpp"
#include "research.hpp"

namespace office {

bool Game::clearBed() const {
    // The operator has a virtual capsule and is absent from the moving-body query.
    const V area=research::bed+up*1.04f;
    const V local=player.eye().pos-area;
    if (!player.flying() && std::abs(local.x)<1.17f && std::abs(local.z)<1.17f &&
        local.y> -1.27f && local.y<2.74f) return false;
    return !floor->physics.occupied(area,{.89f,1.055f,.89f});
}

void Game::experiment(int control) {
    auto &bench=floor->bench;
    auto &physics=floor->physics;
    switch (control) {
        case research::Gravity:
            bench.cycleGravity();
            notify(bench.gravity==1 ? "Earth gravity" : bench.gravity==.16f ? "Lunar gravity" :
                   bench.gravity==0 ? "Zero gravity. Jump to rise. Crouch to descend." : "Gravity increased to 1.8 g.");
            break;
        case research::Magnet:
            bench.cycleMagnet();
            notify(bench.pull>0 ? "The magnet attracts metal." : bench.pull<0 ? "The magnet repels metal." : "Magnet off");
            break;
        case research::TogglePortals:
            bench.toggle();
            portals.reset();
            notify(bench.portals ? "Portals linked" : "Portals off");
            break;
        case research::Previous:
        case research::Next: {
            if (bench.printing()) { notify("Wait for the printer to finish."); return; }
            const int count=int(printModels.size());
            const int i=(bench.model+count+(control==research::Next ? 1 : -1))%count;
            bench.select(i,catalog.at(printModels[i]));
            break;
        }
        case research::Print:
            if (bench.printing()) {
                bench.progress=-1;
                notify("Print cancelled.");
            } else {
                if (!clearBed()) { notify("Clear the printer bed first.",true); return; }
                bench.progress=0;
                audio.at(Sound::Printer,research::bed);
            }
            ++bench.revision;
            break;
        case race::resetControl: {
            const int i=floor->raceChair;
            if (i<0 || !physics.present(i)) {
                notify("The race chair left the floor. Use an office chair from Equipment.");
                return;
            }
            const Pose at=floor->objects[i].home;
            const auto eye=player.eye().pos;
            if (floor->pushing>=0 || seated || physics.holding() || Vector3DistanceSqr(at.pos,eye)<1.86f ||
                !physics.clearChair(i,at)) {
                notify("Clear the starting grid first.",true);
                return;
            }
            physics.moveObject(i,at);
            lap.cancel();
            disturbance(i);
            effects.emit(Effect::Arrival,at.pos,up,.35f);
            audio.at(Sound::Portal,at.pos,.62f);
            break;
        }
        default: return;
    }
    audio.sound(Sound::Switch,.63f);
}

void Game::stepExperiments(float dt) {
    auto &bench=floor->bench;
    if (bench.portals) {
        const int carrying=held.kind==HitKind::Object ? held.index : -1;
        portals.step(floor->physics,player,carrying,seated ? seatIndex : floor->pushing,
                     !seated && floor->pushing<0 && !floor->physics.holding() && !player.flying(),dt);
        for (const auto &crossing:portals.crossings()) {
            if (crossing.index>=0) disturbance(crossing.index);
            else {
                hit={};
                aim={};
                chase={};
                touch.cancel();
                blockClick=true;
                cup.stop();
                lap.cancel();
            }
            effects.emit(Effect::Arrival,crossing.from,up,.35f);
            effects.emit(Effect::Arrival,crossing.to,up,.42f);
            audio.at(Sound::Portal,crossing.to,.55f);
        }
    }
    if (!bench.printing()) return;
    bench.progress+=dt/(1.4f+bench.size.y);
    if (bench.progress<1) return;
    bench.progress=-1;
    ++bench.revision;
    if (!clearBed()) {
        notify("Print stopped. The bed is blocked.",true);
        return;
    }
    spawn(bench.name,Pose{research::bed+up*(bench.size.y*.5f+.014f)});
}

} // namespace office
